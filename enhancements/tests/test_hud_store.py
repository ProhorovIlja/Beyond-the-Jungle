import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from hud_store import HudStore, IncompatibleHud, inspect
from save_store import SaveError, encode


class HudTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cxx=shutil.which(os.environ.get('CXX','g++'))
        if not cxx:raise unittest.SkipTest('C++ compiler unavailable')
        tmp=tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        cls.probe=Path(tmp.name)/('hud.exe' if os.name=='nt' else 'hud')
        subprocess.run([cxx,'-std=c++17','-Wall','-Wextra','-Wpedantic','-Werror',
                        str(Path(__file__).with_name('hud_probe.cpp')),'-o',str(cls.probe)],check=True,timeout=60)
        cls.first=cls.run_probe('first')
        cls.second=cls.run_probe('second')

    @classmethod
    def run_probe(cls,command,raw=None):
        return subprocess.run([str(cls.probe),command],input=raw,capture_output=True,check=True,timeout=10).stdout

    def setUp(self):
        tmp=tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root=Path(tmp.name)/'интерфейс'
        self.s=HudStore(self.root,'a'*32)

    def test_roundtrip(self):
        self.assertIsNone(self.s.load())
        self.assertEqual(self.s.apply(self.first,0),1)
        self.assertEqual(self.s.apply(self.second,1),2)
        reopened=HudStore(self.root,'a'*32)
        rev,raw=reopened.load()
        self.assertEqual((rev,raw),(2,self.second))
        self.assertEqual(self.run_probe('inspect',raw).strip(),b'1 150 1 1')

    def test_separate_profiles(self):
        other=HudStore(self.root,'b'*32)
        self.s.apply(self.first,0);other.apply(self.second,0)
        self.assertEqual(self.s.load(),(1,self.first))
        self.assertEqual(other.load(),(1,self.second))

    def test_stale_idempotent(self):
        self.s.apply(self.first,0)
        self.assertEqual(self.s.apply(self.first,1),1)
        with self.assertRaises(SaveError):self.s.apply(self.second,0)
        with self.assertRaises(SaveError):self.s.apply(self.second,True)

    def test_corrupt_latest(self):
        self.s.apply(self.first,0);self.s.apply(self.second,1)
        self.s.store.slots[1].write_bytes(b'broken')
        self.assertEqual(self.s.load(),(1,self.first))
        self.assertEqual(self.s.apply(self.second,1),2)

    def test_unknown_newer_preserved(self):
        self.s.apply(self.first,0);self.s.apply(self.second,1)
        state=self.s.store.load()['state'];state['schema']=2
        data=encode(2,state);self.s.store.slots[1].write_bytes(data)
        with self.assertRaises(IncompatibleHud):self.s.load()
        self.assertEqual(self.s.store.slots[1].read_bytes(),data)

    def test_invalid_profiles(self):
        for raw in (b'',self.first[:-1],self.first+b'X',b'EHD\x01\x05\x64\x00',b'EHD\x01\x01\x00\x00',b'EHD\x01\x01\x64\x80'):
            with self.assertRaises(SaveError):inspect(raw)
        with self.assertRaises(SaveError):HudStore(self.root,'../bad')

    def test_interrupted_replace(self):
        self.s.apply(self.first,0)
        with patch('save_store.os.replace',side_effect=OSError('disk error')):
            with self.assertRaises(OSError):self.s.apply(self.second,1)
        self.assertEqual(self.s.load(),(1,self.first))

    def test_preview(self):
        lines=self.run_probe('preview').decode().splitlines()
        self.assertGreaterEqual(len(lines),8)
        text='\n'.join(lines)
        for value in ('Team score 1250','FPS 60','Frame 16.7 ms','Ping 38 ms','Guest | 38 ms | Lives 4 | HP 72'):
            self.assertIn(value,text)
