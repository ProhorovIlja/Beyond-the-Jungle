import json,re,unittest
from pathlib import Path
from audit_native_password_continue import header

HERE=Path(__file__).parent
class NativeCampaignContinue(unittest.TestCase):
    def test_all_original_branch_identities(self):
        evidence=json.loads((HERE/'evidence/v73-native-password-continue.json').read_text())
        rows=evidence['rows']
        self.assertEqual([x['level'] for x in rows],list(range(1,12)))
        self.assertEqual(len(set(x['pc'] for x in rows)),11)
        for row in rows:
            self.assertEqual(row['word']>>26,5)  # genuine native bne
            regs={(row['word']>>21)&31,(row['word']>>16)&31}
            self.assertEqual(regs,{row['mode_register'],row['minus_register']})
            self.assertRegex(row['sha256'],r'^[0-9a-f]{64}$')
        self.assertEqual(header(evidence),(HERE/'btj_native_password_continue_contract.h').read_text())
    def test_native_continue_only_new_stage_no_guest_writes(self):
        source=(HERE/'btj_native_ingress.c').read_text()
        block=source.split('static void campaign_password_continue(',1)[1].split('\n}\n',1)[0]
        self.assertIn('psx_netplay_active()',block)
        self.assertIn('P2_READY',block)
        self.assertIn('0xffffffe2u',block)
        self.assertIn('native_stage_read(d,0x804u)!=0u',block)
        self.assertIn('cpu->gpr[r->mode_reg]=cpu->gpr[r->minus_reg]',block)
        self.assertNotIn('psx_mod_write_',block)
        self.assertNotIn('psx_mod_call_guest',block)
    def test_original_scene_route_is_qa_only(self):
        source=(HERE/'btj_native_ingress.c').read_text()
        self.assertIn('#ifdef BTJ_COOP_TEST_SCENE_ROUTE\n/* Qualification only:',source)
        self.assertIn('#ifdef BTJ_COOP_TEST_SCENE_ROUTE\n    if(!psx_game_register_netplay_function_entry',source)
        rows=json.loads((HERE/'evidence/v73-original-campaign-scene-routes.json').read_text())['playable_routes']
        self.assertEqual([x['native_scene']for x in rows],list(range(3,17)))
        self.assertEqual([x['kind']for x in rows],['main']*11+['boss']*3)
    def test_unified_online_profile_excludes_fixture_route(self):
        builder=(HERE/'recover_native_linux.sh').read_text()
        match=re.search(r'if \[\[ "\$\{BTJ_BUILD_MODE\}" == native-campaign-probe \]\]; then printf ([^;]+); fi;',builder)
        self.assertIsNotNone(match)
        self.assertIn('BTJ_COOP_CAMPAIGN_UNIFIED',match[1])
        self.assertIn('BTJ_COOP_TEST_BOSS_MOTION',match[1])
        self.assertNotIn('BTJ_COOP_TEST_SCENE_ROUTE',match[1])
        self.assertNotIn('BTJ_COOP_TEST_BOSS_VALVE',match[1])
        self.assertNotIn('BTJ_COOP_TEST_CAMPAIGN_EXIT_ROUTE',match[1])
