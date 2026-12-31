import hashlib
import sys
import tempfile
import unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from baseline import inventory, compare

class BaselineTests(unittest.TestCase):
    def setUp(self):
        self.tmp=tempfile.TemporaryDirectory(); self.addCleanup(self.tmp.cleanup)
        self.root=Path(self.tmp.name)
        (self.root/'app.exe').write_bytes(b'test')
        (self.root/'config.toml').write_text('test=true')
    def test_hash(self):
        self.assertEqual(inventory(self.root,['app.exe'])['files']['app.exe']['sha256'],hashlib.sha256(b'test').hexdigest())
    def test_compare(self):
        a=inventory(self.root,['app.exe']); (self.root/'app.exe').write_bytes(b'new')
        b=inventory(self.root,['app.exe','config.toml']); self.assertEqual(compare(a,b),{'missing':[],'added':['config.toml'],'changed':['app.exe']})
    def test_escape(self):
        with self.assertRaises(ValueError): inventory(self.root,['../outside'])
    def test_missing(self):
        with self.assertRaises(OSError): inventory(self.root,['missing'])
    def test_duplicate(self):
        with self.assertRaises(ValueError): inventory(self.root,['app.exe','app.exe'])
    def test_symlink(self):
        with tempfile.TemporaryDirectory() as external:
            p=Path(external)/'external'; p.write_text('secret'); (self.root/'link').symlink_to(p)
            with self.assertRaises(ValueError): inventory(self.root,['link'])
