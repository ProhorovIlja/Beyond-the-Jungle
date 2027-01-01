"""One-shot synthetic log-contract negatives; no game code/ROM or network needed."""
import unittest
from qualify_live_receipt import receipt, native_checkpoint_reference
from qualify_live_evidence import DIGEST_FIELDS

DIG=" ".join(k+"=00000000" for k in DIGEST_FIELDS)
DRIVER="CONTEXT P2 UP_CROSS_PRESS\nCONTEXT P2 UP_CROSS_RELEASE\nRESULT [0, 0]"
MASKS={"CROUCH":0x0008,"ROLL":0x1008,"ATTACK":0x0080,"CROUCH_ATTACK":0x0088,"CYCLE":0x0010,"USE":0x0020,"HEALTH":0x0004}
BATCH=DRIVER+"\n"+"\n".join(f"BATCH P2 {name} observed_step=42" for name in MASKS)

def scenario(stage, rows, driver=DRIVER, payload=None):
    if payload is None:
        payload={60:"actual_native_actor=1 restore=1",61:"actual_native_actor=1 actual_native_collision=1 commits=24",
                 62:"native_grants=1 distinct_slots=1 state=2 ledger=3",
                 63:"native_grants=1 distinct_slots=1 cp=800 respawn=1 region_passes=20 region_restores=20"}[stage]
    text="\n".join([f"rb live dig local sim=0 {DIG}",*rows,
                     f"BTJ_FIXTURE_PASS stage={stage} tick=900 {payload}",
                     "BTJ_FIXTURE_COMPLETE",f"rb live dig local sim=928 {DIG}"])
    return text,driver

def steps(n):
    rows=[]
    for i in range(n):
        mask=0x1040 if i==0 else list(MASKS.values())[i-25] if 25<=i<32 else 0
        # These are arbitrary log values, not retail positions/physics.
        x=i+1
        rows.append(f"BTJ_NATIVE_PERSIST_STEP tick={100+3*i} step={i+1} state={1 if i<9 else 0} frame={i} input={mask:04x}/{mask:04x} position={x}/0 delta=1/0 base=4 floor=4 hp=255 p1_body_words=0 blocked=0/0 restored=1 charged=0/0/0 cycles=100/200/300 committed=1")
    return rows

PICKUP=["BTJ_NATIVE_PICKUP_CONTACT tick=180 id=962 d1=1000000 d2=1000 xyz=1/2/3 action=50",
        "BTJ_NATIVE_PICKUP_WITNESS tick=180 id=962 pc=80045920 state=0 timer=0 p1=0 p2=0 shared=0",
        "BTJ_NATIVE_PICKUP_COMMIT tick=181 id=962 state=2 timer=100 ledger=3 p1=1 p2=1 shared=1 count=1"]
CP=["BTJ_NATIVE_CP_PLACE tick=459 after_step=120 id=800 xyz=120/4/0 state=1 timer=1",
    "BTJ_NATIVE_CP_TIMER tick=460 id=800 before=1/1 after=0/0",
    "BTJ_NATIVE_CP_WITNESS tick=463 id=800 pc=80045780 state=0 timer=0 xyz=120/4/0",
    "BTJ_NATIVE_CP_TIMER tick=464 id=800 before=0/0 after=1/128",
    "BTJ_NATIVE_CP_COMMIT tick=464 id=800 state=1 timer=128 xyz=120/4/0 p1root=abcd",
    "BTJ_NATIVE_CP_RESPAWN_SEED tick=479 hp=0 lives=5 away=999/999 checkpoint=120/0",
    "BTJ_NATIVE_CP_RESPAWN tick=479 id=800 xyz=120/4/0 hp=255 lives=5/4 p1lives=5/5 p1hp=255/255 native_cycles=300 restored=1"]
CONTEXT=["BTJ_NATIVE_CONTEXT_PROBE tick=100 native_state=1 frame=0 input=1040/1040 root=1 delta=60/0 gp_words=8 other_words=3 private_words=10 p1_body_words=0 blocked=0/0 restored=1 charged=0 cycles=1234"]

def check(a, driver, profile=None, b=None):
    return receipt([a,a if b is None else b],driver,None,0,profile)

class NativeProfileTest(unittest.TestCase):
    def test_existing_profile_success(self):
        for stage,rows,driver,profile in (
            (60,CONTEXT,DRIVER,"context"),(61,steps(24),DRIVER,"persistent"),
            (62,steps(24)+PICKUP,"NATIVE_PROFILE pickup\n"+DRIVER,"pickup"),
            (62,steps(120)+PICKUP,BATCH,"batch"),
            (63,steps(240)+PICKUP+CP,BATCH,"world")):
            with self.subTest(profile=profile):
                a,drv=scenario(stage,rows,driver)
                for hint in (None,profile):
                    result=check(a,drv,hint)
                    self.assertTrue(result["full_pass"],result)
                    self.assertEqual(result["native_profile_gate"]["profile"],profile)

    def test_empty_optional_traces_cannot_qualify_any_native_stage(self):
        for stage in range(60,64):
            with self.subTest(stage=stage):
                a,drv=scenario(stage,[])
                r=check(a,drv)
                self.assertFalse(r["full_pass"])
                self.assertTrue(r["sampled_canonical"]["match"])
                self.assertTrue(r["native_profile_gate"]["errors"])

    def test_world_requires_each_independent_proof(self):
        for missing in ("BTJ_NATIVE_PERSIST_STEP","BTJ_NATIVE_PICKUP_","BTJ_NATIVE_CP_"):
            with self.subTest(missing=missing):
                a,drv=scenario(63,steps(240)+PICKUP+CP,BATCH)
                a="\n".join(line for line in a.splitlines() if not line.startswith(missing))
                r=check(a,drv,"world")
                self.assertFalse(r["full_pass"])
                self.assertTrue(r["native_profile_gate"]["errors"])

    def test_batch_does_not_downgrade_to_pickup(self):
        a,drv=scenario(62,steps(24)+PICKUP)
        self.assertTrue(check(a,drv,"pickup")["full_pass"])
        self.assertFalse(check(a,drv,"batch")["full_pass"])
        a,drv=scenario(62,steps(120)+PICKUP,DRIVER)
        r=check(a,drv)
        self.assertEqual(r["native_profile_gate"]["profile"],"batch")
        self.assertFalse(r["full_pass"])

    def test_stage_proof_counters_must_match_raw_events(self):
        a,drv=scenario(63,steps(240)+PICKUP+CP,BATCH)
        for replacement in ("native_grants=2 distinct_slots=1","native_grants=2 distinct_slots=2","native_grants=0 distinct_slots=0"):
            bad=a.replace("native_grants=1 distinct_slots=1",replacement)
            r=check(bad,drv)
            self.assertFalse(r["full_pass"])
            self.assertIn("grant_count_mismatch",r["native_profile_gate"]["errors"])
        b=a.replace("region_passes=20 region_restores=20","region_passes=21 region_restores=21")
        self.assertIn("stage_payload_mismatch",check(a,drv,b=b)["native_profile_gate"]["errors"])

    def test_checkpoint_timer_requires_same_actor_marker_and_grant_edge(self):
        a,drv=scenario(63,steps(240)+PICKUP+CP,BATCH)
        for bad in (a.replace(CP[3]+"\n",""),a.replace("tick=464 id=800 before","tick=464 id=801 before"),
                    a.replace(CP[3],CP[3]+"\n"+CP[3]),
                    a.replace(CP[1]+"\n","")):
            self.assertFalse(native_checkpoint_reference([bad,bad])["checkpoint_pass"])
            self.assertFalse(check(bad,drv)["full_pass"])

    def test_declared_profile_and_legacy_ambiguity(self):
        a,drv=scenario(62,steps(24)+PICKUP)
        self.assertIn("ambiguous_legacy_stage62_requires_profile",check(a,drv)["native_profile_gate"]["errors"])
        self.assertTrue(check(a,"NATIVE_PROFILE pickup\n"+drv)["full_pass"])
        self.assertFalse(check(a,"NATIVE_PROFILE batch\n"+drv)["full_pass"])
        self.assertFalse(check(a,"NATIVE_PROFILE pickup\nNATIVE_PROFILE batch\n"+drv)["full_pass"])
        self.assertFalse(check(a,"NATIVE_PROFILE mystery\n"+drv)["full_pass"])
        self.assertFalse(check(a,"NATIVE_PROFILE batch\n"+drv,"pickup")["full_pass"])

    def test_explicit_profile_never_falls_back_to_unrelated_stage(self):
        a,drv=scenario(60,CONTEXT)
        self.assertFalse(check(a,drv,"world")["full_pass"])
        a=a.replace("stage=60","stage=45")
        self.assertFalse(check(a,drv,"context")["full_pass"])

    def test_uncaptured_stage_receipt_not_requalified(self):
        a,drv=scenario(63,steps(240)+PICKUP+CP,BATCH)
        bad="\n".join(l for l in a.splitlines() if "BTJ_FIXTURE_PASS" not in l)
        self.assertFalse(check(bad,drv,"world")["full_pass"])

if __name__=="__main__":
    unittest.main()
