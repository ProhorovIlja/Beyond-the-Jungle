import copy
import socket
import unittest
from fixture_link import FixtureLink, PROFILES
from qualify_campaign_link import (LOAD_BARRIER,CampaignEvidenceError,campaign_profile,
                                   strict_resume_interval,verify_phases,verify_campaign_view_counters)
from qualify_live_evidence import DIGEST_FIELDS

def log(ticks,changed=None):
    rows=[]
    for t in ticks:
        digest=" ".join(k+"="+("00000001" if t==changed and k=="ram" else "00000000") for k in DIGEST_FIELDS)
        rows.append(f"rb live dig local sim={t} {digest}")
    return "\n".join(["old log ignored",LOAD_BARRIER,*rows])+"\n"

class CampaignLinkTest(unittest.TestCase):
    def test_exact_native_campaign_profile(self):
        normal=b"btj-native-coop-integrated-v68-campaign-probe\0"
        self.assertEqual(campaign_profile(b"prefix"+normal+b"suffix"),normal[:-1].decode())
        for data in (b"",normal[:-1],normal+b"btj-native-coop-integrated-v68-campaign-exit-fixture\0",
                     b"btj-native-coop-integrated-v68-campaign-exit-fixture\0",
                     b"btj-native-coop-integrated-v57-recovery-probe\0"):
            with self.assertRaises(CampaignEvidenceError):campaign_profile(data)

    def test_bracket_ignores_only_unshared_tail(self):
        a,b=log([0,32,64,96,128]),log([0,32,64,96])
        self.assertEqual(strict_resume_interval([a,b],5,80)[1],[0,32,64,96])
        self.assertIsNone(strict_resume_interval([a,b],5,100))
        self.assertIsNone(strict_resume_interval([log([32,64,96]),b],5,80))
        self.assertIsNone(strict_resume_interval(["no load barrier",b],5,80))

    def test_rejects_mismatch_and_hole(self):
        a=log([0,32,64,96])
        for bad in (log([0,32,64,96],changed=64),log([0,64,96]),
                    log([0,32,64,96])+ "\nrb live dig local sim=64 malformed\n"):
            with self.assertRaises(CampaignEvidenceError):strict_resume_interval([a,bad],1,80)

    def test_partial_live_tail_waits_until_newline(self):
        a=log([0,32,64,96])
        self.assertEqual(strict_resume_interval([a,a+"rb live dig local sim=128 part"],1,80)[1],[0,32,64,96])
        with self.assertRaises(CampaignEvidenceError):
            strict_resume_interval([a,a+"rb live dig local sim=128 part\n"],1,80)

    def test_prior_load_epoch_ignored(self):
        a=log([0,32,64],changed=32)+"\n"+log([0,32,64])
        self.assertEqual(strict_resume_interval([a,log([0,32,64])],1,40)[1],[0,32,64])

    def test_runtime_requires_both_verified_views(self):
        st=dict(local_attempts=10,local_views=10,verify_checks=10,verify_mismatch=0,
                vram_leaks=0,watchdog=0,aborted=0,nesting_repairs=0)
        rows=[list(range(6)),list(range(8))]
        self.assertTrue(verify_campaign_view_counters([st,dict(st)],rows))
        for field in ("local_views","verify_checks","verify_mismatch","watchdog","aborted"):
            self.assertFalse(verify_campaign_view_counters([st,dict(st,**{field:1})],rows))
        self.assertFalse(verify_campaign_view_counters([st,dict(st)],[[],rows[1]]))

    def test_real_udp_two_phases_with_existing_proxy(self):
        for profile in PROFILES:
            with self.subTest(profile=profile):
                peers=[socket.socket(socket.AF_INET,socket.SOCK_DGRAM) for _ in range(2)]
                link=None
                try:
                    for p in peers:p.bind(("127.0.0.1",0));p.settimeout(3)
                    link=FixtureLink([p.getsockname()[1] for p in peers],profile,11).start()
                    ep=[link.endpoint(i) for i in range(2)]
                    for i in range(2):
                        peers[i].sendto(b"handshake",ep[i])
                        self.assertEqual(peers[1-i].recvfrom(32),(b"handshake",ep[1-i]))
                    self.assertEqual(link.progress(),[dict(impaired_received=0,impaired_forwarded=0,dropped=0)]*2)
                    link.activate()
                    period=PROFILES[profile][2]
                    def exchange(phase):
                        for i in range(2):
                            for n in range(period):
                                peers[i].sendto(bytes([phase,n]),ep[i])
                        for i in range(2):
                            received=set()
                            for _ in range(period-1):
                                data,source=peers[1-i].recvfrom(32)
                                self.assertEqual(source,ep[1-i]);received.add(data)
                            self.assertEqual(received,{bytes([phase,n]) for n in range(period-1)})
                        return link.progress()
                    load=exchange(1);movement=exchange(2)
                    link.close();result=link.result()
                    self.assertTrue(verify_phases(result,profile,load,movement),result)
                    self.assertFalse(verify_phases(result,profile,load,load))
                    self.assertFalse(verify_phases(result,profile,movement,load))
                    bad=copy.deepcopy(movement);bad[0]["impaired_forwarded"]+=100
                    self.assertFalse(verify_phases(result,profile,load,bad))
                    self.assertFalse(link.thread.is_alive())
                finally:
                    if link:link.close()
                    for p in peers:p.close()

if __name__=="__main__":unittest.main()
