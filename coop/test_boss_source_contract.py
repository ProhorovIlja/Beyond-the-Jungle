import re,unittest
from pathlib import Path
from generate_native_boss_motion import PROFILES
class BossSourceContract(unittest.TestCase):
    def test_motion_banks_distinct_and_bounded(self):
        for level,gp,motion,call,state,frame,position,offsets,absolute in PROFILES:
            self.assertIn(level,(12,13,14))
            field=[gp+x for x in offsets]+[position,position+4,position+8]+absolute
            self.assertLessEqual(len(set(field)),60)
            self.assertIn(state,offsets);self.assertIn(frame,offsets)
            self.assertTrue(all(x%4==0 and 0x80000000<=x<0x80200000 for x in field))
            self.assertNotEqual(motion,call)
    def test_exact_five_original_input_candidates(self):
        p=Path(__file__).with_name('btj_native_boss_controller_contract.h')
        lines=[l for l in p.read_text().splitlines() if l.startswith('    {')]
        self.assertEqual(len(lines),5)
        for line in lines:
            v=[int(x,16)for x in re.findall(r'0x([0-9a-f]+)u',line)]
            self.assertEqual(v[4],v[3]+8)
            self.assertEqual(len(re.findall(r'"[0-9a-f]{64}"',line)),2)
    def test_motion_never_enabled_in_ordinary_ingress(self):
        i=Path(__file__).with_name('btj_native_ingress.c').read_text()
        self.assertIn('#ifdef BTJ_COOP_TEST_BOSS_HANDOFF\n#include "btj_native_boss_observe.h"',i)
        self.assertIn('v69-boss-motion-fixture',i)
if __name__=='__main__':unittest.main()
