import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from appearance_store import AppearanceStore, IncompatibleAppearance, inspect
from save_store import SaveError, encode


class AppearanceTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cxx=shutil.which(os.environ.get('CXX','g++'))
        if not cxx:raise unittest.SkipTest('C++ compiler unavailable')
        tmp=tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        cls.probe=Path(tmp.name)/('appearance.exe' if os.name=='nt' else 'appearance')
        subprocess.run([cxx,'-std=c++17','-Wall','-Wextra','-Wpedantic','-Werror',
                        str(Path(__file__).with_name('appearance_probe.cpp')),'-o',str(cls.probe)],check=True,timeout=60)
        cls.first=cls.run_probe('first')
        cls.second=cls.run_probe('second')

    @classmethod
    def run_probe(cls,command,raw=None):
        return subprocess.run([str(cls.probe),command],input=raw,capture_output=True,check=True,timeout=10).stdout

    def setUp(self):
        tmp=tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root=Path(tmp.name)/'цвет'
        self.s=AppearanceStore(self.root,'a'*32,'b'*64)

    def test_roundtrip(self):
        self.assertIsNone(self.s.load())
        self.assertEqual(self.s.apply(self.first,0),1)
        self.assertEqual(self.s.apply(self.second,1),2)
        reopened=AppearanceStore(self.root,'a'*32,'b'*64)
        rev,raw=reopened.load()
        self.assertEqual((rev,raw),(2,self.second))
        self.assertEqual(self.run_probe('inspect',raw).strip(),b'225 52 94 250 120 40 4')

    def test_separate_profiles(self):
        other=AppearanceStore(self.root,'c'*32,'b'*64)
        self.s.apply(self.first,0);other.apply(self.second,0)
        self.assertEqual(self.s.load(),(1,self.first))
        self.assertEqual(other.load(),(1,self.second))

    def test_idempotent_stale(self):
        self.s.apply(self.first,0)
        self.assertEqual(self.s.apply(self.first,1),1)
        with self.assertRaises(SaveError):self.s.apply(self.second,0)
        with self.assertRaises(SaveError):self.s.apply(self.first,True)

    def test_corrupt_latest(self):
        self.s.apply(self.first,0);self.s.apply(self.second,1)
        self.s.store.slots[1].write_bytes(b'broken')
        self.assertEqual(self.s.load(),(1,self.first))
        self.assertEqual(self.s.apply(self.second,1),2)

    def test_incompatible_material_schema(self):
        self.s.apply(self.first,0)
        other=AppearanceStore(self.root,'a'*32,'c'*64)
        with self.assertRaises(IncompatibleAppearance):other.load()
        with self.assertRaises(IncompatibleAppearance):other.apply(self.second,1)
        self.assertEqual(self.s.load(),(1,self.first))

    def test_unknown_newer_preserved(self):
        self.s.apply(self.first,0);self.s.apply(self.second,1)
        next_state=self.s.store.load()['state'];next_state['schema']=2
        data=encode(2,next_state)
        self.s.store.slots[1].write_bytes(data)
        with self.assertRaises(IncompatibleAppearance):self.s.load()
        self.assertEqual(self.s.store.slots[1].read_bytes(),data)

    def test_invalid_profiles(self):
        for raw in (b'',self.first[:-1],self.first+b'X',b'EAP\x01\x80\x00',b'EAP\x01\x00\x02'+b'abcabc'):
            with self.assertRaises(SaveError):inspect(raw)
        with self.assertRaises(SaveError):AppearanceStore(self.root,'../bad','b'*64)

    def test_interrupted_replace(self):
        self.s.apply(self.first,0)
        with patch('save_store.os.replace',side_effect=OSError('disk error')):
            with self.assertRaises(OSError):self.s.apply(self.second,1)
        self.assertEqual(self.s.load(),(1,self.first))

    def test_both_corrupt(self):
        self.s.apply(self.first,0);self.s.apply(self.second,1)
        for p in self.s.store.slots:p.write_bytes(b'broken')
        with self.assertRaises(SaveError):self.s.load()
        with self.assertRaises(SaveError):self.s.apply(self.first,0)

    def test_visual_surface(self):
        data=self.run_probe('preview')
        header=b'P6\n640 420\n255\n'
        self.assertTrue(data.startswith(header))
        self.assertEqual(len(data)-len(header),640*420*3)
        # More than simple flat swatches: full sampled hue and SV field.
        colors=data[len(header):]
        self.assertGreater(len({colors[i:i+3] for i in range(0,len(colors),3)}),5000)
