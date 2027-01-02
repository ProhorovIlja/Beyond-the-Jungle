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
        self.blackout_start=None
        self.blackout_evidence=None
        self.blackout_before=None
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
        with self.lock:
            data,source=self.sockets[i].recvfrom(65535)
            if source!=self.peers[i]:
                self.stats[i]["foreign"]+=1
                return
            active=self.active
            counts=self.stats[i]
            counts["received"]+=1
            if self.blackout_start is not None:
                counts["blackout_received"]+=1
                return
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
                with self.lock:
                    now=time.monotonic()
                    while self.queue and self.queue[0][0]<=now:
                        _,_,i,data,active,delay=heapq.heappop(self.queue)
                        # Lock covers send as well as dequeue; blackout start
                        # is an exact forwarding boundary, not a race.
                        n=self.sockets[1-i].sendto(data,self.peers[1-i])
                        if n!=len(data):
                            raise RuntimeError("short UDP send")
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

    def _blackout_counts(self):
        fields=("forwarded","blackout_received","blackout_queued","blackout_impaired_queued")
        return [{k:c[k] for k in fields} for c in self.stats]

    def begin_blackout(self):
        """One synchronous, explicitly requested cut of both directions.
        Flush already queued packets, never replay them after reopening."""
        with self.lock:
            if not self.active or self.closed or self.blackout_start is not None or self.blackout_evidence is not None:
                raise RuntimeError("blackout requires an active link and may run once")
            self.blackout_start=time.monotonic_ns()
            self.blackout_before=self._blackout_counts()
            for _,_,i,_,active,_ in self.queue:
                self.stats[i]["blackout_queued"]+=1
                self.stats[i]["blackout_impaired_queued"]+=int(active)
            self.queue.clear()

    def end_blackout(self):
        with self.lock:
            if self.blackout_start is None or self.closed:
                raise RuntimeError("blackout not active")
            # Discard packets already queued by the kernel during the cut.
            # The worker receives under the same lock, so none can be
            # picked up between this drain and reopening.
            for i,sock in enumerate(self.sockets):
                for _ in range(4096):
                    try:_,source=sock.recvfrom(65535)
                    except BlockingIOError:break
                    if source!=self.peers[i]:
                        self.stats[i]["foreign"]+=1
                    else:
                        self.stats[i]["received"]+=1
                        self.stats[i]["blackout_received"]+=1
                else:raise RuntimeError("blackout socket drain exceeded bound")
            self.blackout_evidence={"duration_ms":(time.monotonic_ns()-self.blackout_start)//1000000,
                "before":self.blackout_before,"after":self._blackout_counts()}
            self.blackout_start=None
            return self.blackout_evidence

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
                    "scheduled_delay_min_ms","scheduled_delay_max_ms","blackout_received","blackout_queued","blackout_impaired_queued")
            return {"profile":self.profile,"seed":self.seed,"activated":self.active,
                    "directions":[{k:c[k] for k in fields} for c in self.stats],
                    "shutdown_pending":self.shutdown_pending,"error":self.error,"blackout":self.blackout_evidence,
                    "blackout_incomplete":self.blackout_start is not None}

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
    if result.get("blackout_incomplete",False):return False
    for d in ds:
        if not isinstance(d,dict) or any(type(d.get(k))!=int or d[k]<0 for k in fields):return False
        rx,q,iq=(d.get(k,0) for k in ("blackout_received","blackout_queued","blackout_impaired_queued"))
        if any(type(x)!=int or x<0 for x in (rx,q,iq)) or iq>q:return False
        if (rx or q) and not result.get("blackout"):return False
        if not (d["impaired_forwarded"]>0 and d["dropped"]>0 and
                d["impaired_received"]>=d["impaired_forwarded"]+d["dropped"]+iq and
                d["received"]>=d["impaired_received"] and d["forwarded"]>=d["impaired_forwarded"] and
                d["received"]>=d["forwarded"]+d["dropped"]+rx+q and
                d["received"]-d["impaired_received"]-rx>=d["forwarded"]-d["impaired_forwarded"]+q-iq and
                d["foreign"]==0 and
                d["dropped"]==d["impaired_received"]//period and
                delay-jitter<=d["scheduled_delay_min_ms"]<=d["scheduled_delay_max_ms"]<=delay+jitter):
            return False
        pending+=d["received"]-d["forwarded"]-d["dropped"]-rx-q
    return pending==result["shutdown_pending"]


def verify_blackout(result,requested_ms):
    """Prove a measured total packet cut, then resumed forwarding.
    The existing periodic-loss accounting remains separate."""
    if type(requested_ms)!=int or requested_ms not in (250,500,750):return False
    if not isinstance(result,dict) or not verify_link_result(result,result.get("profile")):return False
    cut=result.get("blackout")
    if not isinstance(cut,dict):return False
    duration=cut.get("duration_ms")
    if type(duration)!=int or not requested_ms<=duration<=1100:return False
    b,a=cut.get("before"),cut.get("after")
    if not all(isinstance(x,list) and len(x)==2 for x in (b,a)):return False
    for start,end,final in zip(b,a,result["directions"]):
        if not isinstance(start,dict) or not isinstance(end,dict):return False
        for k in ("forwarded","blackout_received","blackout_queued","blackout_impaired_queued"):
            x,y,z=start.get(k),end.get(k),final.get(k)
            if any(type(n)!=int or n<0 for n in (x,y,z)) or not x<=y<=z:return False
        if not (start["forwarded"]==end["forwarded"]<final["forwarded"] and
                start["blackout_received"]==0 and end["blackout_received"]>0 and
                end["blackout_received"]==final["blackout_received"] and
                end["blackout_queued"]==final["blackout_queued"] and
                end["blackout_impaired_queued"]==final["blackout_impaired_queued"]):return False
    return True
