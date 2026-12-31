import sys
import tomllib
import unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from graphics_profile import settings,candidate

class GraphicsTests(unittest.TestCase):
    def test_preserve(self):
        source='[video]\nrenderer = "opengl" # comment\nunknown = 3\n[disc]\npath="/private/disc.cue"\n[audio]\nvolume=50\n'
        output=candidate(source,settings('quality','opengl',4)); result=tomllib.loads(output)
        self.assertIn('# comment',output);self.assertEqual(result['audio'],{'volume':50});self.assertEqual(result['disc'],{'path':'/private/disc.cue'});self.assertEqual(result['video']['unknown'],3);self.assertEqual(result['video']['internal_resolution'],'4x')
    def test_new(self):
        self.assertEqual(tomllib.loads(candidate('[audio]\nvolume=50',settings('classic','software',8)))['video']['internal_resolution'],'1x')
    def test_reject_inline(self):
        with self.assertRaises(ValueError):candidate('video = {renderer="opengl"}',settings('performance','opengl',2))
    def test_reject_bad(self):
        with self.assertRaises(ValueError):settings('performance','software',2)
        with self.assertRaises(ValueError):settings('quality','opengl',0)
        with self.assertRaises(ValueError):candidate('[video\n',settings('quality','opengl',2))
    def test_crlf(self):
        output=candidate('[video]\r\nrenderer="opengl"\r\n',settings('quality','opengl',2));self.assertNotIn('\n',output.replace('\r\n',''))
    def test_multiline_rejected(self):
        with self.assertRaises(ValueError):candidate('[video]\npost_shader="""\nx\n"""\n',settings('quality','opengl',2))
