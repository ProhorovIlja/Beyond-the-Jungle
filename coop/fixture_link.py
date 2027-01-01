"""Scoped loopback UDP fault link for the existing two-peer test only.
No protocol parsing, retransmissions, external traffic or system changes.
"""
from collections import Counter
import heapq
import random
import selectors
import socket
import threading
import time

# One-way latency in ms, uniform jitter in ms, deterministic drop period.
PROFILES={"wan-light":(30,8,37),"wan-shaky":(65,20,17)}
LOOPBACK="127.0.0.1"

class FixtureLink:
    def __init__(self, peer_ports, profile, seed=1):
        if profile not in PROFILES:
            raise ValueError("unknown fixture link profile")
        if len(peer_ports)!=2 or len(set(peer_ports))!=2 or any(
                type(p)!=int or not 1<=p<=65535 for p in peer_ports):
            raise ValueError("two distinct local peer ports required")
        self.profile=profile
        self.seed=seed
        self.peers=[(LOOPBACK,p) for p in peer_ports]
        self.sockets=[]
        self.selector=selectors.DefaultSelector()
        self.lock=threading.Lock()
        self.stop_event=threading.Event()
        self.active=False
        self.closed=False
        self.thread=None
        self.error=None
        self.seq=[0,0]
        self.stats=[Counter(),Counter()]
        self.rng=[random.Random(seed),random.Random(seed+1)]
        self.queue=[]
        self.order=0
        self.shutdown_pending=0
        try:
            for i in range(2):
                s=socket.socket(socket.AF_INET,socket.SOCK_DGRAM)
                self.sockets.append(s)
                s.bind((LOOPBACK,0))
                s.setblocking(False)
                self.selector.register(s,selectors.EVENT_READ,i)
            if any(s.getsockname() in self.peers for s in self.sockets):
                raise RuntimeError("proxy port overlaps a peer port")
        except BaseException:
            self.close()
            raise

    def endpoint(self,i):
        return self.sockets[i].getsockname()

    def start(self):
        if self.thread is not None or self.closed:
            raise RuntimeError("fixture link cannot restart")
        thread=threading.Thread(target=self._run,name="fixture-loopback-link")
        thread.start()
        self.thread=thread
        return self

    def activate(self):
        # Begins at the driver's actual gameplay marker, not during boot.
        with self.lock:
            if self.active or self.closed:
                raise RuntimeError("fixture link already activated or closed")
            self.active=True

    def _receive(self,i):
        data,source=self.sockets[i].recvfrom(65535)
        if source!=self.peers[i]:
            with self.lock:self.stats[i]["foreign"]+=1
            return
        with self.lock:
            active=self.active
            counts=self.stats[i]
            counts["received"]+=1
            if active:
                counts["impaired_received"]+=1
                self.seq[i]+=1
                delay,jitter,period=PROFILES[self.profile]
                if self.seq[i]%period==0:
                    counts["dropped"]+=1
                    return
                delay+=self.rng[i].randint(-jitter,jitter)
            else:
                delay=0
        if len(self.queue)>=4096:
            raise RuntimeError("fixture link queue overflow")
        self.order+=1
        heapq.heappush(self.queue,(time.monotonic()+delay/1000,self.order,i,data,active,delay))

    def _run(self):
        try:
            while not self.stop_event.is_set():
                now=time.monotonic()
                while self.queue and self.queue[0][0]<=now:
                    _,_,i,data,active,delay=heapq.heappop(self.queue)
                    # Destination sees the socket it already configured as its
                    # remote endpoint; do not inject from a third source port.
                    n=self.sockets[1-i].sendto(data,self.peers[1-i])
                    if n!=len(data):
                        raise RuntimeError("short UDP send")
                    with self.lock:
                        c=self.stats[i];c["forwarded"]+=1
                        if active:
                            c["impaired_forwarded"]+=1
                            c["scheduled_delay_min_ms"]=min(c.get("scheduled_delay_min_ms",delay),delay)
                            c["scheduled_delay_max_ms"]=max(c.get("scheduled_delay_max_ms",delay),delay)
                timeout=min(.02,max(0,self.queue[0][0]-time.monotonic())) if self.queue else .02
                for key,_ in self.selector.select(timeout):
                    try:self._receive(key.data)
                    except BlockingIOError:pass
        except Exception as e:
            with self.lock:self.error=type(e).__name__+": "+str(e)

    def progress(self):
        """Read monotonic traffic counters during this one-shot test.
        Does not inspect or drain the packet queue or alter forwarding."""
        with self.lock:
            fields=("impaired_received","impaired_forwarded","dropped")
            return [{k:c[k] for k in fields} for c in self.stats]

    def close(self):
        if self.closed:return
        self.closed=True
        self.stop_event.set()
        if self.thread is not None:self.thread.join()
        self.shutdown_pending=len(self.queue)
        self.queue.clear()
        self.selector.close()
        for s in self.sockets:s.close()

    def result(self):
        if not self.closed:raise RuntimeError("close the link before reading final evidence")
        with self.lock:
            fields=("received","forwarded","impaired_received","impaired_forwarded","dropped","foreign",
                    "scheduled_delay_min_ms","scheduled_delay_max_ms")
            return {"profile":self.profile,"seed":self.seed,"activated":self.active,
                    "directions":[{k:c[k] for k in fields} for c in self.stats],
                    "shutdown_pending":self.shutdown_pending,"error":self.error}

def verify_link_result(result,profile):
    """Distinguish a real exercised fault link from an unused config flag."""
    if profile not in PROFILES or not isinstance(result,dict):
        return False
    if result.get("profile")!=profile or result.get("activated") is not True or "error" not in result or result["error"] is not None:
        return False
    if type(result.get("seed"))!=int or type(result.get("shutdown_pending"))!=int or result["shutdown_pending"]<0:
        return False
    ds=result.get("directions")
    if not isinstance(ds,list) or len(ds)!=2:return False
    delay,jitter,period=PROFILES[profile]
    fields=("received","forwarded","impaired_received","impaired_forwarded","dropped","foreign",
            "scheduled_delay_min_ms","scheduled_delay_max_ms")
    pending=0
    for d in ds:
        if not isinstance(d,dict) or any(type(d.get(k))!=int or d[k]<0 for k in fields):return False
        if not (d["impaired_forwarded"]>0 and d["dropped"]>0 and
                d["impaired_received"]>=d["impaired_forwarded"]+d["dropped"] and
                d["received"]>=d["impaired_received"] and d["forwarded"]>=d["impaired_forwarded"] and
                d["received"]>=d["forwarded"]+d["dropped"] and
                d["received"]-d["impaired_received"]>=d["forwarded"]-d["impaired_forwarded"] and
                d["foreign"]==0 and
                d["dropped"]==d["impaired_received"]//period and
                delay-jitter<=d["scheduled_delay_min_ms"]<=d["scheduled_delay_max_ms"]<=delay+jitter):
            return False
        pending+=d["received"]-d["forwarded"]-d["dropped"]
    return pending==result["shutdown_pending"]
