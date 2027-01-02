"""Regression fences for native source binding; runtime receipts are separate."""
import re
import unittest
from pathlib import Path
ROOT=Path(__file__).parent
class NativeBossContacts(unittest.TestCase):
    def test_scourge_uses_source_shared_contact_and_original_effect(self):
        src=(ROOT/'btj_native_scourge_hit.h').read_text()
        self.assertIn('now!=v->hits+1u',src)
        self.assertIn('v->timer||timer!=20u',src)
        self.assertIn('SCOURGE_IMPACTS+20u*v->slot',src)
        self.assertIn('psx_mod_read_word(SCOURGE_HITS)==v->hits',src)
        self.assertIn('scourge_rebase_targets',src)
    def test_djinn_only_accepts_native_melee_delta(self):
        src=(ROOT/'btj_native_kryll_contact.h').read_text()
        self.assertIn('h!=c->hits[i]+1u',src)
        self.assertIn('psx_mod_read_half(a+0x58u)!=7u',src)
        self.assertIn('psx_mod_read_word(a+0x48u)!=c->active[i]',src)
        self.assertIn('psx_mod_write_word(a+0x54u,c->hits[i]+1u)',src)
        self.assertNotIn('psx_mod_write_word(0x8006e968u',src)
    def test_all_bosses_share_original_result_vote(self):
        src=(ROOT/'btj_native_boss_result_contract.h').read_text()
        self.assertEqual(len(re.findall(r'0x80070b78u,7u,[23]u',src)),2)
        self.assertEqual(len(re.findall(r'0x80065dd4u,10u,[23]u',src)),2)
        s=(ROOT/'btj_native_ingress.c').read_text()
        self.assertIn('boss_result_vote(cpu,r->selection)',s)
        self.assertIn('boss_result_vote(cpu,choice)',s)
        self.assertIn('btj_autosave_note(2u,psx_mod_read_word(s+P2_CAMPAIGN_LEVEL)',s)
    def test_original_script_survivor_operand(self):
        src=(ROOT/'btj_native_boss_shared_gates.h').read_text()
        self.assertIn('boss_lifecycle_mask(s)==1u',src)
        self.assertIn('cpu->gpr[18]=actor[type]',src)
        self.assertIn('boss_camera_region_word(s,14u)',src)
        self.assertIn('native_scourge_script_site',src)
        self.assertIn('native_scourge_world_site',src)
        self.assertIn('cpu->gpr[2]=1u;',src)
    def test_fixtures_are_build_guarded(self):
        s=(ROOT/'btj_native_ingress.c').read_text()
        self.assertIn('#ifdef BTJ_COOP_TEST_KRYLL_GUN_FIXTURE',s)
        self.assertIn('#ifdef BTJ_COOP_TEST_SCOURGE_HIT_FIXTURE',s)
        sh=(ROOT/'recover_native_linux.sh').read_text()
        self.assertIn('Kryll gun fixture requires private LAN campaign QA',sh)
        self.assertIn('Scourge hit fixture requires private LAN campaign QA',sh)
if __name__=='__main__':unittest.main()
