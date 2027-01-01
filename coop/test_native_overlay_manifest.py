import json
import unittest
from pathlib import Path
from native_overlay_manifest import constructors, normalized_instruction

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
    def test_manifest_has_all_native_overlays(self):
        rows=json.loads((Path(__file__).parent/'evidence/v49-overlay-manifest.json').read_text())['overlays']
        self.assertEqual(set(rows),{f'level{i:02}' for i in range(1,12)})
        for row in rows.values():
            self.assertEqual(len(row['constructor_candidates']),1)
            self.assertEqual(len(row['personal_gp_candidates']),35)
            self.assertGreater(row['input']['held_candidates'][0]['connected_input_mask_uses'],150)
            self.assertTrue(all(len(v)==64 for v in row['identity_windows_sha256'].values()))
if __name__=='__main__':unittest.main()
