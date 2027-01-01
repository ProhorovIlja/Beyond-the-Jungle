"""Synthetic parser regressions only, not a game session."""
import copy
import socket
import time
import unittest
from qualify_integrated_session import ACTIONS, summarize
from qualify_live_evidence import DIGEST_FIELDS
from fixture_link import PROFILES, FixtureLink, verify_link_result

def sample():
    digest=" ".join(k+"=00000000" for k in DIGEST_FIELDS)
    rows=[f"rb live dig local sim=0 {digest}"]
    for n in range(1,25):
        tick=n*3;held=(0x1000,0x40,0x80,0x08)[(n-1)%4]
        rows.append(f"BTJ_NATIVE_PERSIST_STEP tick={tick} step={n} state=1 frame=1 input={held:04x}/0000 position={n}/0 delta=1/0 base=0 floor=0 hp=10 p1_body_words=0 blocked=0/0 restored=1 charged=0/0/0 cycles=1/2/3 committed=1")
        if n<=4:
            rows.append(f"BTJ_NATIVE_INTEGRATED_STEP tick={tick} step={n} p1input=2000 p2input={held:04x} p1={n}/0 x={n} z=0 hp=10 lives=3 camera=1")
    rows.extend(["BTJ_NATIVE_PICKUP_COMMIT tick=30 id=1 state=2 timer=100 ledger=3 p1=3 p2=3 shared=3 count=1",
                 "BTJ_SHARED_PAUSE tick=40 p1=0 p2=1 old=0","BTJ_SHARED_PAUSE tick=60 p1=0 p2=1 old=1",
                 f"rb live dig local sim=64 {digest}",f"rb live dig local sim=96 {digest}"])
    base="\n".join(rows)
    logs=[base,base+"\n"+"\n".join(f"BTJ_LOCAL_VIEW_RESULT tick={n} ok=1 digest=12345678/12345678" for n in range(10))]
    driver="\n".join(["INTEGRATED GAMEPLAY 100"]+
        [f"ACTUAL_INPUT {label} frame=[{100+t}, {100+t}] mask={mask:04x}" for t,seat,mask,label in ACTIONS]+
        ["INTEGRATED_ROUTE_COMPLETE [586, 586]","RESULT [0, 0]"])
    stats=[dict(local_attempts=n,local_views=n,verify_checks=n,verify_mismatch=0,vram_leaks=0,
                watchdog=0,aborted=0,nesting_repairs=0) for n in (0,10)]
    return logs,driver,stats,[0,10]

class IntegratedEvidence(unittest.TestCase):
    def test_complete(self):
        self.assertTrue(summarize(*sample())["full_gate"])
    def test_exact_terminal_tail_only_after_canonical_interval(self):
        logs,*rest=sample()
        final=next(l for l in logs[0].splitlines() if "tick=72 step=24" in l)
        last=final.replace("tick=72 step=24","tick=99 step=25").replace("position=24/0","position=25/0")
        self.assertTrue(summarize([logs[0]+"\n"+last,logs[1]],*rest)["full_gate"])
        self.assertFalse(summarize([logs[0]+"\n"+last.replace("tick=99","tick=90"),logs[1]],*rest)["full_gate"])
        self.assertFalse(summarize([logs[0]+"\n"+last.replace("restored=1","restored=0"),logs[1]],*rest)["full_gate"])
        self.assertFalse(summarize([logs[0],logs[1]+"\n"+last.replace("delta=1/0","delta=5000/0")],*rest)["full_gate"])
        self.assertFalse(summarize([logs[0]+"\n"+last+"\n"+last.replace("99 step=25","102 step=26"),logs[1]],*rest)["full_gate"])
        self.assertFalse(summarize([logs[0]+"\n"+last,logs[1].replace("position=2/0","position=22/0",1)],*rest)["full_gate"])
    def test_peer_integrated_mismatch(self):
        logs,*rest=sample()
        logs[1]=logs[1].replace("lives=3 camera=1","lives=4 camera=1",1)
        self.assertFalse(summarize(logs,*rest)["full_gate"])
    def test_both_integrated_disagree_with_native(self):
        logs,*rest=sample()
        logs=[t.replace("x=1 z=0 hp=10","x=999 z=0 hp=10") for t in logs]
        self.assertFalse(summarize(logs,*rest)["full_gate"])
    def test_no_route_or_wrong_input(self):
        logs,drv,*rest=sample()
        for bad in ("RESULT [0, 0]",drv.replace("mask=bfef","mask=ffff"),
                    drv.replace("INTEGRATED_ROUTE_COMPLETE [586, 586]",""),drv+"\nRESULT [0, 0]",
                    drv.replace("frame=[139, 139]","frame=[112, 112]")):
            with self.subTest(bad=bad[:80]):
                self.assertFalse(summarize(logs,bad,*rest)["full_gate"])
    def test_missing_or_bad_view_stats(self):
        logs,drv,stats,before=sample()
        for bad in (None,[{},{}],copy.deepcopy(stats)):
            if bad and bad[1]:bad[1]["vram_leaks"]=1
            self.assertFalse(summarize(logs,drv,bad,before)["full_gate"])
        self.assertFalse(summarize(logs,drv,stats,[0,11])["full_gate"])
    def test_cycles_required(self):
        logs,*rest=sample()
        self.assertFalse(summarize([t.replace("cycles=1/2/3","cycles=0/2/3") for t in logs],*rest)["full_gate"])
    def test_digest_bracketing_and_missing_samples(self):
        logs,*rest=sample()
        for bad in ([t.replace("sim=64 ","sim=32 ").replace("sim=96 ","sim=48 ") for t in logs],
                    [logs[0],logs[1].replace("sim=64 ","sim=63 ")],
                    [t.replace("rb live dig local sim=","ignored ") for t in logs]):
            self.assertFalse(summarize(bad,*rest)["full_gate"])
    def test_unexplained_native_displacement(self):
        logs,*rest=sample()
        changed=[t.replace("delta=1/0","delta=5000/0",1) for t in logs]
        self.assertFalse(summarize(changed,*rest)["full_gate"])
    def test_unrecovered_original_death_flag_is_not_a_pass(self):
        logs,*rest=sample()
        w="\nBTJ_NATIVE_DEATH_WITNESS tick=3 source=actor_collision flag=1 hp=239 state=39 lives=5"
        logs=[t+w for t in logs]
        self.assertFalse(summarize(logs,*rest)["full_gate"])
        logs=[t+"\nBTJ_NATIVE_CP_RESPAWN tick=6 id=0 xyz=1/2/3 hp=255 lives=5/4 p1lives=5/5 p1hp=255/255 native_cycles=246 restored=1" for t in logs]
        self.assertTrue(summarize(logs,*rest)["native_death_recovered"])
    def test_forbidden_fixture_log(self):
        logs,*rest=sample()
        logs[0]+="\nBTJ_NATIVE_CP_RESPAWN_SEED tick=30"
        self.assertFalse(summarize(logs,*rest)["full_gate"])
    def test_link_must_be_exercised(self):
        args=sample();profile="wan-shaky";period=PROFILES[profile][2]
        row=dict(received=period+1,forwarded=period,impaired_received=period,impaired_forwarded=period-1,
                 dropped=1,foreign=0,scheduled_delay_min_ms=45,scheduled_delay_max_ms=85)
        result=dict(profile=profile,seed=1,activated=True,directions=[row,dict(row)],shutdown_pending=0,error=None)
        self.assertTrue(summarize(*args,profile,result)["full_gate"])
        self.assertFalse(summarize(*args,profile,None)["full_gate"])
        self.assertFalse(summarize(*args,None,result)["full_gate"])
        result["directions"][0]["dropped"]=0
        self.assertFalse(summarize(*args,profile,result)["full_gate"])

class IntegratedLinkTest(unittest.TestCase):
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


if __name__=="__main__":unittest.main()
