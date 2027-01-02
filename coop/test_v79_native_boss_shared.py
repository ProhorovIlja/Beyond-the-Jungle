import re,unittest
from pathlib import Path
ROOT=Path(__file__).parent
class NativeBossShared(unittest.TestCase):
    def test_native_health_render_and_script_guards(self):
        contract=(ROOT/'btj_native_boss_shared_gates_contract.h').read_text()
        self.assertEqual(contract.split('native_scourge_distance_sites',1)[0].count('},'),6)
        self.assertEqual(contract.split('native_scourge_distance_sites',1)[1].count('},'),3)
        self.assertEqual(len(re.findall(r'"[0-9a-f]{64}"',contract)),15)
        render=(ROOT/'btj_native_boss_render.h').read_text()
        self.assertIn('psx_mod_call_guest(cpu,h->entry,h->call+8u',render)
        self.assertIn('psx_mod_write_word(gp+h->hp,old)',render)
        self.assertIn('b->seat!=1u||!psx_mod_local_view_scope()',render)
    def test_personal_reserves_shared_original_factory(self):
        source=(ROOT/'btj_native_kryll_gun.h').read_text()
        self.assertIn('KRYLL_PROJECTILE_COUNT 15u',source)
        self.assertIn('changed!=1u',source)
        self.assertIn('g->new_record[1]!=0x00020064u',source)
        self.assertIn('psx_mod_write_word(s+KRYLL_P2_AMMO,g->ammo_after)',source)
        self.assertNotIn('psx_mod_write_word(KRYLL_AMMO,g->ammo_after)',source)
        self.assertIn('psx_mod_read_word(KRYLL_AMMO)==g->owner_ammo',source)
        self.assertIn('kryll_gun_refresh',source)
    def test_fixture_lan_only_and_release_identity(self):
        source=(ROOT/'recover_native_linux.sh').read_text()
        self.assertIn('Kryll gun fixture requires private LAN campaign QA',source)
        self.assertIn('BTJ_COOP_TEST_KRYLL_GUN_FIXTURE 1',source)
        ingress=(ROOT/'btj_native_ingress.c').read_text()
        self.assertRegex(ingress,r'v[0-9]+-kryll-gun-fixture')
        self.assertRegex(ingress,r'v[0-9]+-campaign-probe')
    def test_invalid_visual_packet_fault_cannot_halt_simulation(self):
        patch=(ROOT/'psxrecomp-local-view-gpu-fault.patch').read_text()
        self.assertIn('!psx_mod_local_view_scope() || !s_abort_armed',patch)
        self.assertIn('longjmp(s_abort_jmp, 1)',patch)
        self.assertIn('if (render_pass_local_gpu_fault(val)) return;',patch)
        self.assertIn('local-view-gpu-fault', (ROOT/'recover_native_linux.sh').read_text())
if __name__=='__main__':unittest.main()
