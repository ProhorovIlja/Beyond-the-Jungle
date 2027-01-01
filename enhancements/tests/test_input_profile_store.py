import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from input_profile_store import InputStore, Calibration, IncompatibleInput, inspect
from save_store import SaveError, encode


class InputStoreTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cxx=shutil.which(os.environ.get('CXX','g++'))
        if not cxx:raise unittest.SkipTest('C++ compiler unavailable')
        temp=tempfile.TemporaryDirectory();cls.addClassCleanup(temp.cleanup)
        cls.probe=Path(temp.name)/('input.exe' if os.name=='nt' else 'input')
        subprocess.run([cxx,'-std=c++17','-Wall','-Wextra','-Wpedantic','-Werror',
                        str(Path(__file__).with_name('input_profile_probe.cpp')),'-o',str(cls.probe)],check=True,timeout=60)
        cls.raw=subprocess.check_output([str(cls.probe),'default'],timeout=5)

    def setUp(self):
        temp=tempfile.TemporaryDirectory();self.addCleanup(temp.cleanup)
        self.root=Path(temp.name)/'профиль';self.s=InputStore(self.root,'a'*32)

    def test_roundtrip(self):
        c=Calibration(25,30,70,50,80,40)
        self.assertIsNone(self.s.load())
        self.assertEqual(self.s.apply(self.raw,c,0),1)
        self.assertEqual(InputStore(self.root,'a'*32).load(),(1,self.raw,c))
        self.assertEqual(self.s.apply(self.raw,c,1),1)
        self.assertEqual(subprocess.run([str(self.probe),'validate'],input=self.s.load()[1],timeout=5).returncode,0)

    def test_stale_and_recovery(self):
        self.s.apply(self.raw,Calibration(),0);self.s.apply(self.raw,Calibration(30),1)
        with self.assertRaises(SaveError):self.s.apply(self.raw,Calibration(),1)
        self.s.store.slots[1].write_bytes(b'torn')
        self.assertEqual(self.s.load(),(1,self.raw,Calibration()))

    def test_future_and_wrong_profile_preserved(self):
        self.s.apply(self.raw,Calibration(),0);self.s.apply(self.raw,Calibration(30),1)
        state=self.s.store.load()['state'];state['schema']=2
        self.s.store.slots[1].write_bytes(encode(2,state))
        with self.assertRaises(IncompatibleInput):self.s.load()
        self.assertEqual(self.s.store.slots[1].read_bytes(),encode(2,state))

    def test_calibration(self):
        for kwargs in ({'left_deadzone':81},{'enter':40},{'exit':-1},{'trigger_enter':101},{'right_deadzone':True}):
            with self.subTest(kwargs=kwargs),self.assertRaises(SaveError):Calibration(**kwargs)

    def test_codec_parity_mutation(self):
        # Exhaustive one-byte replacement by boundary values. Compare actual
        # C++ semantic parser with Python storage parser, no original data.
        for n in range(len(self.raw)):
            for val in (0,255):
                b=bytearray(self.raw);b[n]=val;b=bytes(b)
                cpp=subprocess.run([str(self.probe),'validate'],input=b,timeout=5).returncode==0
                try:inspect(b);py=True
                except SaveError:py=False
                self.assertEqual(cpp,py,(n,val))

    def test_invalid_identity(self):
        with self.assertRaises(SaveError):InputStore(self.root,'../unsafe')
