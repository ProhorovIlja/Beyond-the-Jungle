"""Actual isolated UDP sockets; no retail game or persistent tasks."""
import copy
import socket
import time
import unittest
from fixture_link import FixtureLink,PROFILES,verify_link_result,verify_blackout

class BlackoutTest(unittest.TestCase):
    def test_real_bidirectional_cut_and_reopening(self):
        for profile in PROFILES:
            with self.subTest(profile=profile):
                peers=[socket.socket(socket.AF_INET,socket.SOCK_DGRAM) for _ in range(2)]
                link=None
                try:
                    for p in peers:p.bind(("127.0.0.1",0));p.settimeout(2)
                    link=FixtureLink([p.getsockname()[1] for p in peers],profile,17).start()
                    ep=[link.endpoint(i) for i in range(2)]
                    link.activate()
                    period=PROFILES[profile][2]
                    def exchange(tag,first,n):
                        for i in range(2):
                            for j in range(first,first+n):peers[i].sendto(bytes([tag,j]),ep[i])
                        expected={bytes([tag,j]) for j in range(first,first+n) if j%period}
                        for i in range(2):
                            actual=set()
                            for _ in expected:
                                data,source=peers[1-i].recvfrom(32)
                                self.assertEqual(source,ep[1-i]);actual.add(data)
                            self.assertEqual(actual,expected)
                    exchange(1,1,period)
                    link.begin_blackout()
                    for i in range(2):
                        for j in range(8):peers[i].sendto(bytes([9,j]),ep[i])
                    time.sleep(.26)
                    for p in peers:
                        p.setblocking(False)
                        with self.assertRaises(BlockingIOError):p.recvfrom(32)
                        p.settimeout(2)
                    cut=link.end_blackout()
                    self.assertEqual([x["blackout_received"] for x in cut["after"]],[8,8])
                    exchange(2,period+1,period)
                    link.close();result=link.result()
                    self.assertTrue(verify_link_result(result,profile),result)
                    self.assertTrue(verify_blackout(result,250),result)
                    self.assertFalse(verify_blackout(result,500))
                    self.assertEqual([d["dropped"] for d in result["directions"]],[2,2])
                    self.assertFalse(link.thread.is_alive())
                    for mutate in ("duration","forwarded","drops","unfinished"):
                        bad=copy.deepcopy(result)
                        if mutate=="duration":bad["blackout"]["duration_ms"]=1200
                        elif mutate=="forwarded":bad["blackout"]["after"][0]["forwarded"]+=1
                        elif mutate=="drops":bad["blackout"]["after"][1]["blackout_received"]=0
                        else:bad["blackout_incomplete"]=True
                        self.assertFalse(verify_blackout(bad,250),mutate)
                finally:
                    if link:link.close()
                    for p in peers:p.close()

    def test_queued_packets_discarded_not_replayed(self):
        peers=[socket.socket(socket.AF_INET,socket.SOCK_DGRAM) for _ in range(2)]
        link=None
        try:
            for p in peers:p.bind(("127.0.0.1",0));p.settimeout(1)
            link=FixtureLink([p.getsockname()[1] for p in peers],"wan-shaky")
            link.activate()
            # Use real UDP receives, but explicitly drive this one queue
            # boundary before starting the worker: no scheduler race.
            for i in range(2):
                peers[i].sendto(b"pre-cut",link.endpoint(i))
                link._receive(i)
            self.assertEqual(len(link.queue),2)
            link.begin_blackout()
            time.sleep(.26)
            cut=link.end_blackout()
            link.start()
            self.assertEqual([x["blackout_queued"] for x in cut["after"]],[1,1])
            for p in peers:
                p.settimeout(.1)
                with self.assertRaises(socket.timeout):p.recvfrom(32)
            link.close()
            self.assertEqual([x["blackout_impaired_queued"] for x in link.result()["directions"]],[1,1])
            self.assertEqual(link.result()["shutdown_pending"],0)
        finally:
            if link:link.close()
            for p in peers:p.close()

    def test_blackout_invalid_lifecycle(self):
        l=FixtureLink([50001,50002],"wan-light").start()
        try:
            with self.assertRaises(RuntimeError):l.begin_blackout()
            l.activate();l.begin_blackout()
            with self.assertRaises(RuntimeError):l.begin_blackout()
            l.end_blackout()
            with self.assertRaises(RuntimeError):l.begin_blackout()
            with self.assertRaises(RuntimeError):l.end_blackout()
        finally:l.close()
        self.assertFalse(verify_blackout(l.result(),250))
if __name__=="__main__":unittest.main()
