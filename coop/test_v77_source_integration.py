import re,unittest
from pathlib import Path
ROOT=Path(__file__).parent
class NativeIntegration(unittest.TestCase):
 def test_all_boss_native_contact_routes(self):
  from generate_native_boss_contact import PROFILES
  self.assertEqual([x[0]for x in PROFILES],[12,13,14])
  self.assertEqual([x[-1]for x in PROFILES],[10,6,12])
  hdr=(ROOT/'btj_native_boss_contact_contract.h').read_text()
  self.assertEqual(len(re.findall(r'^    \{0x',hdr,re.M)),3)
 def test_aim_reuses_native_angle_and_checks_original_position(self):
  from generate_native_boss_aim import PROFILES
  self.assertEqual({x[0]for x in PROFILES},{13,14})
  self.assertTrue(all(x[2]==x[1]+8 for x in PROFILES))
  src=(ROOT/'btj_native_boss_target.h').read_text()
  self.assertIn('p1x!=psx_mod_read_word(d->position)',src)
  self.assertIn('!(dead&2u)&&dist2!=UINT64_MAX',src)
 def test_normal_rollback_profile_and_pinned_patches(self):
  src=(ROOT/'btj_native_ingress.c').read_text()
  self.assertIn('defined(BTJ_COOP_TEST_ROLLBACK) || defined(BTJ_COOP_CAMPAIGN_UNIFIED)',src)
  build=(ROOT/'recover_native_linux.sh').read_text()
  for n in ('rb-load-restart','rb-confirmed-execution','rb-omitted-frame','rb-movie-gap','rb-retained-pin'):
   self.assertIn(n,build);self.assertTrue((ROOT/f'psxrecomp-{n}.patch').is_file())
 def test_autosave_source_only_stock_protocol(self):
  src=(ROOT/'btj_native_ingress.c').read_text()
  self.assertIn('psx_netplay_request_save(0)',src)
  self.assertIn('psx_netplay_resolved_through()<btj_autosave.tick',src)
  self.assertIn('psx_netplay_is_host()',src)
  self.assertIn('PSXSavestateStatus',src)
  self.assertIn('BTJ_COOP_CHECKPOINT_AUTOSAVE', (ROOT/'recover_native_linux.sh').read_text())
  cp=(ROOT/'btj_native_pickup_binding.h').read_text()
  self.assertIn('BTJ_CAMPAIGN_CHECKPOINT_SOURCE seat=0',cp)
if __name__=='__main__':unittest.main()
