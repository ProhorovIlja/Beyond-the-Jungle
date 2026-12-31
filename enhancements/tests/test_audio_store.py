import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch
import wave

sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from audio_store import AudioStore, IncompatibleAudio, inspect
from save_store import SaveError, encode


class AudioTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cxx=shutil.which(os.environ.get('CXX','g++'))
        if not cxx:raise unittest.SkipTest('C++ compiler unavailable')
        tmp=tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        cls.probe=Path(tmp.name)/('audio.exe' if os.name=='nt' else 'audio')
        subprocess.run([cxx,'-std=c++17','-Wall','-Wextra','-Wpedantic','-Werror',
                        str(Path(__file__).with_name('audio_probe.cpp')),'-o',str(cls.probe)],check=True,timeout=60)
        cls.first=cls.run_probe('first')
        cls.second=cls.run_probe('second')

    @classmethod
    def run_probe(cls,command,raw=None):
        return subprocess.run([str(cls.probe),command],input=raw,capture_output=True,check=True,timeout=10).stdout

    def setUp(self):
        tmp=tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root=Path(tmp.name)/'audio'
        self.s=AudioStore(self.root,'a'*32)

    def test_roundtrip(self):
        self.assertIsNone(self.s.load())
        self.assertEqual(self.s.apply(self.first,0,False,0),1)
        self.assertEqual(self.s.apply(self.second,2,True,1),2)
        reopened=AudioStore(self.root,'a'*32)
        rev,raw,repeat,shuffle=reopened.load()
        self.assertEqual((rev,raw,repeat,shuffle),(2,self.second,2,True))
        self.assertEqual(self.run_probe('inspect',raw).strip(),b'80 35')

    def test_separate_profiles(self):
        other=AudioStore(self.root,'b'*32)
        self.s.apply(self.first,0,False,0);other.apply(self.second,1,True,0)
        self.assertEqual(self.s.load(),(1,self.first,0,False))
        self.assertEqual(other.load(),(1,self.second,1,True))

    def test_stale_idempotent(self):
        self.s.apply(self.first,0,False,0)
        self.assertEqual(self.s.apply(self.first,0,False,1),1)
        with self.assertRaises(SaveError):self.s.apply(self.second,1,True,0)
        with self.assertRaises(SaveError):self.s.apply(self.second,1,True,True)

    def test_corrupt_latest(self):
        self.s.apply(self.first,0,False,0);self.s.apply(self.second,1,True,1)
        self.s.store.slots[1].write_bytes(b'broken')
        self.assertEqual(self.s.load(),(1,self.first,0,False))

    def test_unknown_newer_preserved(self):
        self.s.apply(self.first,0,False,0);self.s.apply(self.second,1,True,1)
        state=self.s.store.load()['state'];state['schema']=2
        data=encode(2,state);self.s.store.slots[1].write_bytes(data)
        with self.assertRaises(IncompatibleAudio):self.s.load()
        self.assertEqual(self.s.store.slots[1].read_bytes(),data)

    def test_invalid_profiles(self):
        for raw in (b'',self.first[:-1],self.first+b'X',b'EAV\x01'+bytes([101])*7):
            with self.assertRaises(SaveError):inspect(raw)
        with self.assertRaises(SaveError):AudioStore(self.root,'../bad')
        with self.assertRaises(SaveError):self.s.apply(self.first,3,False,0)
        with self.assertRaises(SaveError):self.s.apply(self.first,0,1,0)

    def test_interrupted_replace(self):
        self.s.apply(self.first,0,False,0)
        with patch('save_store.os.replace',side_effect=OSError('disk error')):
            with self.assertRaises(OSError):self.s.apply(self.second,1,True,1)
        self.assertEqual(self.s.load(),(1,self.first,0,False))

    def test_real_file_decode(self):
        self.root.mkdir();path=self.root/'fixture.wav'
        with wave.open(str(path),'wb') as w:
            w.setnchannels(1);w.setsampwidth(2);w.setframerate(44100)
            w.writeframes(struct.pack('<hhh',32767,-32768,123))
        out=subprocess.run([str(self.probe),'wav',str(path)],capture_output=True,check=True,timeout=5).stdout
        self.assertEqual(struct.unpack('<8h',out),(32767,32767,-32768,-32768,123,123,0,0))
        path.write_bytes(b'bad')
        self.assertEqual(subprocess.run([str(self.probe),'wav',str(path)],capture_output=True,timeout=5).returncode,4)
