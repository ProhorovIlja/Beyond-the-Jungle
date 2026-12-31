import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from save_store import SaveStore, SaveError, encode

class SaveTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.s = SaveStore(Path(self.tmp.name) / 'профиль')
    def test_roundtrip(self):
        self.assertIsNone(self.s.load())
        self.assertEqual(self.s.commit({'players':[1,2]},0),1)
        self.assertEqual(self.s.commit({'level':2},1),2)
        self.assertEqual(self.s.load()['state'],{'level':2})
    def test_recover(self):
        self.s.commit({'level':1},0)
        self.s.commit({'level':2},1)
        self.s.slots[1].write_text('broken')
        self.assertEqual(self.s.load()['revision'],1)
        self.assertEqual(self.s.commit({'level':3},1),2)
    def test_stale(self):
        self.s.commit({'level':1},0)
        with self.assertRaises(SaveError): self.s.commit({},0)
        self.assertEqual(self.s.load()['revision'],1)
    def test_all_corrupt(self):
        self.s.commit({},0)
        self.s.slots[0].write_text('broken')
        with self.assertRaises(SaveError): self.s.commit({},0)
        self.assertEqual(self.s.slots[0].read_text(),'broken')
    def test_conflict(self):
        self.s.commit({'a':1},0)
        self.s.slots[1].write_bytes(encode(1,{'a':2}))
        with self.assertRaises(SaveError): self.s.load()
    def test_interrupted_replace(self):
        self.s.commit({'a':1},0)
        with patch('save_store.os.replace',side_effect=OSError('disk error')):
            with self.assertRaises(OSError): self.s.commit({'a':2},1)
        self.assertEqual(self.s.load()['state'],{'a':1})
        self.assertFalse(list(self.s.path.glob('.checkpoint-*')))
    def test_limit(self):
        with self.assertRaises(SaveError): self.s.commit({'big':'x'*2100000},0)
        self.assertIsNone(self.s.load())
    def test_invalid(self):
        with self.assertRaises(SaveError): self.s.commit([],0)
        with self.assertRaises(ValueError): self.s.commit({'x':float('nan')},0)
        self.assertIsNone(self.s.load())
