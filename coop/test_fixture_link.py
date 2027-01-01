import copy
import json
import socket
import time
import unittest
from fixture_link import FixtureLink, PROFILES, verify_link_result
from qualify_live_receipt import receipt
from qualify_live_evidence import DIGEST_FIELDS

class FixtureLinkTest(unittest.TestCase):
    def test_real_bidirectional_udp_delay_loss_and_source_identity(self):
        for profile in PROFILES:
            with self.subTest(profile=profile):
                self.exercise_profile(profile)

    def exercise_profile(self,profile):
        peers=[socket.socket(socket.AF_INET,socket.SOCK_DGRAM) for _ in range(2)]
        link=None
        try:
            for p in peers:
                p.bind(("127.0.0.1",0));p.settimeout(2)
            link=FixtureLink([p.getsockname()[1] for p in peers],profile,17).start()
            endpoints=[link.endpoint(i) for i in range(2)]
            for i in range(2):
                peers[i].sendto(b"boot",endpoints[i])
                self.assertEqual(peers[1-i].recvfrom(32),(b"boot",endpoints[1-i]))
            link.activate()
            begin=time.monotonic()
            period=PROFILES[profile][2]
            count=period*2
            for i in range(2):
                for n in range(1,count+1):
                    peers[i].sendto(n.to_bytes(2,"big"),endpoints[i])
            expected=set(range(1,count+1))-{period,period*2}
            for i in range(2):
                received=set()
                for _ in expected:
                    data,source=peers[i].recvfrom(32)
                    self.assertEqual(source,endpoints[i])
                    self.assertGreaterEqual(time.monotonic()-begin,(PROFILES[profile][0]-PROFILES[profile][1]-4)/1000)
                    received.add(int.from_bytes(data,"big"))
                self.assertEqual(received,expected)
            link.close()
            result=link.result()
            self.assertTrue(verify_link_result(result,profile),result)
            self.assertEqual([d["dropped"] for d in result["directions"]],[2,2])
            self.assertEqual([d["impaired_forwarded"] for d in result["directions"]],[count-2]*2)
            self.assertFalse(link.thread.is_alive())
            self.assertEqual(link.shutdown_pending,0)
        finally:
            if link:link.close()
            for p in peers:p.close()

    def test_config_without_exercised_packets_does_not_pass(self):
        link=FixtureLink([50001,50002],"wan-shaky").start()
        try:link.activate()
        finally:link.close()
        self.assertFalse(verify_link_result(link.result(),"wan-shaky"))

    def test_invalid_peers_rejected(self):
        for args in (([1,1],"wan-light"),([0,5],"wan-light"),([1,2],"other")):
            with self.assertRaises(ValueError):FixtureLink(*args)

    def test_receipt_requires_measured_link_evidence(self):
        profile="wan-shaky";period=PROFILES[profile][2]
        row={"received":period+1,"forwarded":period,"impaired_received":period,
             "impaired_forwarded":period-1,"dropped":1,"foreign":0,
             "scheduled_delay_min_ms":45,"scheduled_delay_max_ms":85}
        result={"profile":profile,"seed":1,"activated":True,"directions":[row,dict(row)],
                "shutdown_pending":0,"error":None}
        self.assertTrue(verify_link_result(result,profile))
        digest=" ".join(k+"=00000000" for k in DIGEST_FIELDS)
        log=f"rb live dig local sim=0 {digest}\nBTJ_FIXTURE_PASS stage=45 tick=3\nBTJ_FIXTURE_COMPLETE\nrb live dig local sim=32 {digest}"
        drv="RESULT [0, 0]\nNET_FAULT_PROFILE "+profile+"\nNET_FAULT_RESULT "+json.dumps(result)
        self.assertTrue(receipt([log,log],drv,None,0,link_profile=profile)["full_pass"])
        self.assertFalse(receipt([log,log],"RESULT [0, 0]",None,0,link_profile=profile)["full_pass"])
        self.assertFalse(receipt([log,log],drv,None,0,link_profile="wan-light")["full_pass"])
        for field,value in (("dropped",0),("scheduled_delay_max_ms",100),("impaired_forwarded",0),("received",1),("foreign",1)):
            bad=copy.deepcopy(result);bad["directions"][0][field]=value
            self.assertFalse(verify_link_result(bad,profile))
            bad_drv="RESULT [0, 0]\nNET_FAULT_PROFILE "+profile+"\nNET_FAULT_RESULT "+json.dumps(bad)
            self.assertFalse(receipt([log,log],bad_drv,None,0)["full_pass"])
        self.assertFalse(receipt([log,log],drv+"\nNET_FAULT_RESULT {}",None,0)["full_pass"])

if __name__=="__main__":unittest.main()
