import unittest
from audit_native_checkpoint_contract import checkpoint_commits,restore_candidates
class NativeCheckpointContractTest(unittest.TestCase):
    def test_connected_xyz_snapshot_and_hp_restore(self):
        base=0x80010000
        # actual original instruction forms, synthetic addresses only
        w=[0x34020001,0xa2a20000,0x8f6307f4,0,0x34020080,0xa6c20000,
           0x8c620018,0x3c018009,0xac22aa00,0x8c62001c,0x3c018009,0xac22aa04,
           0x8c670020,0x3c018009,0xac27aa08]+[0]*32
        # root must be loaded through GP ($28), not another actor.
        w[2]=0x8f8307f4
        a=checkpoint_commits((base,b"",w),0x7f4)
        self.assertEqual(len(a),1);self.assertEqual(a[0]["snapshot_xyz"],"8008aa00")
        w[14]=0xac27aa0c
        self.assertEqual(checkpoint_commits((base,b"",w),0x7f4),[])
        w=[0xac620018,0,0xac62001c,0,0xac620020,0x340200ff,0xa78202c4,0xa78202bc]+[0]*8
        self.assertEqual(len(restore_candidates((base,b"",w))),1)

    def test_native_base_y_variant_not_overwritten_with_level01_root_y(self):
        base=0x80010000
        # The second source variant stores vertical base - 400.
        w=[0x34020001,0xa2a20000,0x8f8307f4,0x34020080,0xa6c20000,
           0x8f820294,0x2442fe70,0x3c018009,0xac22aa04,
           0x8c640018,0x3c018009,0xac24aa00,0x8c650020,0x3c018009,0xac25aa08]+[0]*35
        a=checkpoint_commits((base,b"",w),0x7f4)
        self.assertEqual(len(a),1);self.assertEqual(a[0]["native_y_mode"],"base_minus_400")
        self.assertEqual(a[0]["native_base_gp_offset"],0x294)
        w[6]=0x2442fe71
        self.assertEqual(checkpoint_commits((base,b"",w),0x7f4),[])
