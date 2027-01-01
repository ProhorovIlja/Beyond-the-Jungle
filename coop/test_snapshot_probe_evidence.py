import unittest
from qualify_integrated_session import PROFILE,SNAPSHOT_PROFILE,RECOVERY_PROFILE,executable_profile_valid,verify_snapshot_probe

class SnapshotProbeEvidence(unittest.TestCase):
    def setUp(self):
        self.reservation="BTJ_SNAPSHOT_RESERVATION actor=9f000000 gpu=80800000 actor_bytes=6144 gpu_bytes=589824"
        self.views="\n".join(f"BTJ_SNAPSHOT_VIEW_CHECK tick={i} ok=1\nBTJ_LOCAL_VIEW_RESULT tick={i} ok=1 digest=12345678/12345678" for i in range(10))
        self.logs=[self.reservation,self.reservation+"\n"+self.views]
    def test_exact_profile(self):
        self.assertTrue(executable_profile_valid(PROFILE))
        self.assertTrue(executable_profile_valid(SNAPSHOT_PROFILE,True))
        self.assertFalse(executable_profile_valid(SNAPSHOT_PROFILE))
        self.assertFalse(executable_profile_valid(PROFILE,True))
        self.assertFalse(executable_profile_valid(PROFILE+SNAPSHOT_PROFILE,True))
        self.assertFalse(executable_profile_valid(SNAPSHOT_PROFILE+b"BTJ_FIXTURE_COMPLETE",True))
    def test_recovery_profile_isolation(self):
        self.assertTrue(executable_profile_valid(RECOVERY_PROFILE,True,True))
        self.assertFalse(executable_profile_valid(RECOVERY_PROFILE))
        self.assertFalse(executable_profile_valid(RECOVERY_PROFILE,True))
        self.assertFalse(executable_profile_valid(RECOVERY_PROFILE+PROFILE,True,True))
        self.assertFalse(executable_profile_valid(SNAPSHOT_PROFILE,True,True))
    def test_positive(self):self.assertTrue(verify_snapshot_probe(self.logs))
    def test_reservation_mismatch(self):
        self.assertFalse(verify_snapshot_probe([self.logs[0],self.logs[1].replace("9f000000","9f000010")]))
        self.assertFalse(verify_snapshot_probe([self.logs[0]+"\n"+self.logs[0],self.logs[1]]))
        self.assertFalse(verify_snapshot_probe([self.logs[0],self.logs[1].replace("589824","589820")]))
    def test_missed_guard(self):
        self.assertFalse(verify_snapshot_probe([self.logs[0],self.logs[1].replace("BTJ_SNAPSHOT_VIEW_CHECK tick=3 ok=1\n","")]))
        self.assertFalse(verify_snapshot_probe([self.logs[0]+"\nBTJ_SNAPSHOT_VIEW_CHECK tick=1 ok=1",self.logs[1]]))
    def test_rejects(self):
        for marker in ("BTJ_LOCAL_VIEW_SNAPSHOT_UNREADY tick=4","BTJ_NATIVE_INTEGRATED_REJECT tick=4 reason=local view host escape"):
            self.assertFalse(verify_snapshot_probe([self.logs[0],self.logs[1]+"\n"+marker]))
    def test_duplicate_tick(self):
        self.assertFalse(verify_snapshot_probe([self.logs[0],self.logs[1].replace("tick=9","tick=8")]))
if __name__=="__main__":unittest.main()
