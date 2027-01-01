import json
import unittest
from pathlib import Path
from native_overlay_manifest import constructors, normalized_instruction, layout_candidates

def encode(o,s,t,v):
    return o<<26|s<<21|t<<16|(v&65535)

class NativeOverlayManifestTests(unittest.TestCase):
    def test_native_constructor_with_fifth_argument(self):
        base=0x80010000
        root,table=0x80071234,0x800a5678
        w=[0]*100
        w[:6]=[encode(15,0,4,0x8007),encode(9,4,4,0x1234),encode(15,0,6,0x800a),encode(13,6,6,0x5678),3<<26|((base+160)>>2)&0x3ffffff,encode(43,29,2,16)]
        w[40:43]=[encode(9,29,29,-96),encode(35,29,8,112),encode(9,0,4,76)]
        self.assertEqual(len(constructors((base,None,w),root,table)),1)
        w[41]=encode(35,29,8,108)
        self.assertEqual(constructors((base,None,w),root,table),[])
    def test_address_normalization_preserves_state_constant(self):
        self.assertEqual(normalized_instruction(encode(35,28,2,0x520)),normalized_instruction(encode(35,28,2,0x540)))
        self.assertNotEqual(normalized_instruction(encode(9,0,2,49)),normalized_instruction(encode(9,0,2,51)))
    def test_layout_is_corroboration_not_semantic_proof(self):
        rows=[{"level01_gp_offset":0x100,"candidate":0x108},
              {"level01_gp_offset":0x102,"status":"unresolved"},
              {"level01_gp_offset":0x104,"candidate":0x10c}]
        ref=(0,None,[encode(37,28,2,0x102), encode(41,28,2,0x102)])
        target=(0,None,[encode(37,28,2,0x10a)])
        layout_candidates(rows,ref,target)
        self.assertNotIn("candidate",rows[1])
        self.assertEqual(rows[1]["layout_candidate"]["gp_offset"],0x10a)
        target=(0,None,[encode(35,28,2,0x10a)])
        del rows[1]["layout_candidate"]
        layout_candidates(rows,ref,target)
        self.assertNotIn("layout_candidate",rows[1])
    def test_manifest_has_all_native_overlays(self):
        rows=json.loads((Path(__file__).parent/'evidence/v49-overlay-manifest.json').read_text())['overlays']
        self.assertEqual(set(rows),{f'level{i:02}' for i in range(1,12)})
        for row in rows.values():
            self.assertEqual(len(row['constructor_candidates']),1)
            self.assertEqual(len(row['personal_gp_candidates']),35)
            self.assertGreater(row['input']['held_candidates'][0]['connected_input_mask_uses'],150)
            self.assertTrue(all(len(v)==64 for v in row['identity_windows_sha256'].values()))
            snapshots=row["native_frame_root_snapshots"]
            for phase in ("before","after"):
                selected={r["snapshot_xyz"] for r in snapshots if r["relative_to_native_collision"]==phase and r["native_collision_corroborated"]}
                self.assertEqual(len(selected),1)
            previous={v["previous_xyz"] for x in snapshots if x["relative_to_native_collision"]=="before" and x["native_collision_corroborated"] for v in x["previous_history_copies"]}
            self.assertEqual(len(previous),1)
            for x in snapshots:
                if x["native_collision_corroborated"]:
                    self.assertGreater(x["direct_native_collision_loads_xyz"][0],0)
                    self.assertGreater(x["direct_native_collision_loads_xyz"][2],0)
if __name__=='__main__':unittest.main()
