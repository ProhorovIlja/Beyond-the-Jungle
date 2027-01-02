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
        self.assertRegex(i,r'v[0-9]+-boss-contact-fixture')
        self.assertIn('defined(BTJ_COOP_TEST_BOSS_MOTION) && !defined(BTJ_COOP_CAMPAIGN_UNIFIED)',i)
    def test_native_target_and_four_crank_contracts(self):
        target=Path(__file__).with_name('btj_native_boss_target_contract.h').read_text()
        self.assertEqual(len(re.findall(r'^[ ]+\{0x',target,re.M)),18)
        phase=Path(__file__).with_name('btj_native_boss_phase_contract.h').read_text()
        self.assertEqual(re.findall(r'^[ ]+\{(\d+)u,(\d+)u,(\d+)u,',phase,re.M),
                         [('1','1','9'),('2','9','1'),('3','9','9'),('4','1','1')])
        src=Path(__file__).with_name('btj_native_ingress.c').read_text()
        self.assertTrue(all(len(x)<=63 for x in re.findall(r'compatibility_id="([^"]+)"',src)))
    def test_original_death_predicates_are_not_assumed_identical(self):
        import json
        rows=json.loads(Path(__file__).with_name('evidence').joinpath('v71-source-boss-death-paths.json').read_text())['profiles']
        self.assertEqual([x['level'] for x in rows],[12,13,14])
        self.assertEqual([x['native_survives'] for x in rows],['hp>=0','hp>=0','hp>0'])
        self.assertEqual([x['fatal_value'] for x in rows],[13,19,19])
        for row in rows:
            self.assertEqual(len(row['source_identity']),6)
            self.assertTrue(all(re.fullmatch(r'[0-9a-f]{64}',sha)for sha in row['source_identity'].values()))
    def test_motion_not_conditioned_on_diagnostic_trace(self):
        src=Path(__file__).with_name('btj_native_boss_observe.h').read_text()
        self.assertIn('if(!d)return;',src)
        self.assertLess(src.index('boss_motion_probe(cpu,d);'),src.index('if(!trace())return;'))
        self.assertNotIn('native_projection_probe_active||!trace()',Path(__file__).with_name('btj_native_boss_motion_probe.h').read_text())
if __name__=='__main__':unittest.main()
