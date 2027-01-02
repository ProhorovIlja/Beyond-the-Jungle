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
        self.assertIn('native_scourge_distance_sites',src)
        self.assertIn('cpu->gpr[3]=boss_bank_word(&native_boss_motion[2],s,0x80054df0u+a->reg)',src)
    def test_scourge_chute_uses_source_conveyor_at_script_entry(self):
        src=(ROOT/'btj_native_boss_motion_probe.h').read_text()
        helper=src.split('static void scourge_chute_enter',1)[1].split('static void boss_motion_probe',1)[0]
        self.assertIn('0x80065dfcu)==1u',helper)
        self.assertIn('command==27u&&psx_mod_read_word(0x80065f64u)==41u',helper)
        self.assertIn('command==25u||(mode==25u&&tz<12)',helper)
        self.assertIn('0x8005ccfcu',helper)
        self.assertIn('psx_mod_read_byte(tile+2u)&1u',helper)
        self.assertNotIn('psx_mod_write_word(0x80063dccu',helper)
        self.assertNotIn('psx_mod_write_word(0x80065dd4u',helper)
        self.assertIn('scourge_chute_enter(p2,1u)',src)
        gate=(ROOT/'btj_native_boss_shared_gates.h').read_text()
        self.assertIn('psx_mod_read_half(cond+2u)==239u',gate)
        self.assertIn('boss_bank_word(d,s,0x80054df0u)',gate)
        self.assertIn('BOSS_CHUTE_EXIT_READY',gate)
        self.assertIn('psx_mod_read_word(0x80065f14u)',gate)
        self.assertIn('cpu->gpr[18]=21u',gate)
        self.assertIn('native_scourge_mechanism_world_site',gate)
        self.assertIn('scourge_geometry>=0',src)
        self.assertIn('scourge_section_attach(p2,1u)',src)
        self.assertIn('psx_mod_call_guest_uncharged_counted(cpu,0x8001f464u',src)
        view=(ROOT/'btj_native_boss_render.h').read_text()
        self.assertIn('r->level==14u&&boss_lifecycle_mask(s)==1u',view)
        self.assertIn('boss_camera_project(c,s)',view)

    def test_fixtures_are_build_guarded(self):
        s=(ROOT/'btj_native_ingress.c').read_text()
        self.assertIn('#ifdef BTJ_COOP_TEST_KRYLL_GUN_FIXTURE',s)
        self.assertIn('#ifdef BTJ_COOP_TEST_SCOURGE_HIT_FIXTURE',s)
        sh=(ROOT/'recover_native_linux.sh').read_text()
        self.assertIn('Kryll gun fixture requires private LAN campaign QA',sh)
        self.assertIn('Scourge hit fixture requires private LAN campaign QA',sh)
if __name__=='__main__':unittest.main()
