import re,unittest
from pathlib import Path
BASE=Path(__file__).parent
class NativeCameraAudioOwnership(unittest.TestCase):
 def test_source_rows_all_levels_are_guarded(self):
  rows=[x for x in (BASE/'btj_native_camera_audio_contract.h').read_text().splitlines()if x.startswith('    {')]
  self.assertEqual(len(rows),11)
  for i,row in enumerate(rows,1):
   v=[int(x,16)for x in re.findall(r'0x([0-9a-f]+)u',row.split(',"')[0])]
   self.assertEqual(v[0],i);self.assertEqual(len(v),7)
   for word in (v[2],v[4]): self.assertEqual(word>>16,0x1440) # native BNE $v0,$zero
   self.assertEqual(len(re.findall(r'"[0-9a-f]{64}"',row)),3 if i==4 else 2)
   self.assertEqual(bool(v[5]),i==4)
 def test_source_camera_audio_guard_is_private_only(self):
  s=(BASE/'btj_native_camera_binding.h').read_text()
  self.assertIn('native_camera_local_target=d->level;',s);self.assertIn('native_camera_local_target=0u;',s)
  self.assertIn('!native_projection_probe_active',s);self.assertIn('identity(address,sha)',s)
  self.assertIn('cpu->gpr[2]=1u;',s)
  self.assertIn('native_camera_audio_contract.h',(BASE/'recover_native_linux.sh').read_text())
if __name__=='__main__':unittest.main()
