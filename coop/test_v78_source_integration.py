import re, unittest
from pathlib import Path
from generate_native_boss_camera import PROFILES as CAMERA
from generate_native_boss_render import PROFILES as RENDER
ROOT=Path(__file__).parent

class BossNativeView(unittest.TestCase):
    def test_real_camera_profiles_and_bounded_banks(self):
        self.assertEqual([x[0] for x in CAMERA],[12,13,14])
        for row in CAMERA:
            level,_,gp,*_=row
            native_fields={gp+v for v in row[-2]}|set(row[-1])
            self.assertLessEqual(len(native_fields),48)
            self.assertTrue(all(0x80000000<=x<0x80200000 and not x%4 for x in native_fields))
        self.assertIn('boss_camera_native(cpu,d,camera,camera_bank', (ROOT/'btj_native_boss_motion_probe.h').read_text())
    def test_source_scene_spans_ordered(self):
        self.assertEqual([x[0] for x in RENDER],[12,13,14])
        for row in RENDER:
            _,_,_,start,stop,*_=row
            split,split2,split3,last,tail=row[17:22]
            self.assertTrue(start<split<split2<split3<last<tail<stop)
        src=(ROOT/'btj_native_boss_render.h').read_text()
        self.assertIn('psx_mod_render_local_view(cpu,&rect,boss_draw_scene',src)
        self.assertIn('psx_mod_local_view_scope()',src)
        self.assertIn('psx_mod_run_guest_span(cpu,r->split3,r->last)',src)
        self.assertIn('boss_draw_submit(cpu,b,r->ot1+index*r->stride1)',src)
    def test_runtime_local_view_restores_authoritative_software_vram(self):
        src=(ROOT/'psxrecomp-local-view-cpu-vram.patch').read_text()
        self.assertIn('eye == RP_EYE_LOCAL',src)
        self.assertIn('memcpy(s_cpu_vram_copy, gpu_get_vram_ptr(), vram_bytes)',src)
        self.assertIn('memcpy(gpu_get_vram_ptr(), s_cpu_vram_copy, s_ck.cpu_vram_bytes)',src)
        self.assertIn('h = fnv(h, gpu_get_vram_ptr(), s_ck.cpu_vram_bytes)',src)
        self.assertIn('local-view-cpu-vram;', (ROOT/'recover_native_linux.sh').read_text())
    def test_death_retry_clears_private_camera(self):
        self.assertIn('psx_mod_write_word(s+BOSS_CAMERA_VALID,0u)',(ROOT/'btj_native_boss_lifecycle.h').read_text())
if __name__=='__main__':unittest.main()
