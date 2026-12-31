import base64
from dataclasses import replace
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch
import zlib

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from campaign_store import CampaignStore, Identity, IncompatibleSave, inspect_packet
from save_store import SaveError, encode


class CampaignTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cxx = shutil.which(os.environ.get('CXX', 'g++'))
        if not cxx:
            raise unittest.SkipTest('C++ compiler unavailable')
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        cls.probe = Path(tmp.name) / ('campaign.exe' if os.name == 'nt' else 'campaign')
        subprocess.run([cxx,'-std=c++17','-Wall','-Wextra','-Wpedantic','-Werror',
                        str(Path(__file__).with_name('campaign_probe.cpp')), '-o', str(cls.probe)],
                       check=True, timeout=60)
        cls.first = cls.run_probe('first')
        cls.second = cls.run_probe('second')
        cls.resumed = cls.run_probe('resume', cls.second)

    @classmethod
    def run_probe(cls, command, raw=None):
        return subprocess.run([str(cls.probe), command], input=raw,
                              capture_output=True, check=True, timeout=5).stdout

    @classmethod
    def valid(cls, raw):
        result = subprocess.run([str(cls.probe),'validate'], input=raw,
                                capture_output=True, timeout=5)
        if result.returncode not in (0, 4):
            raise RuntimeError('validator failed')
        return result.returncode == 0

    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name) / 'кампания'
        self.identity = Identity('a'*32,'b'*64,'c'*64,'d'*64,'e'*32,'f'*32)
        self.s = CampaignStore(self.root,self.identity,self.valid)

    def commit(self, raw, generation, **kw):
        return self.s.commit(raw, **{'level':'stage_1','reason':'checkpoint',
                                    'expected_generation':generation, **kw})

    def test_roundtrip_cross_process(self):
        self.assertIsNone(self.s.load())
        self.assertEqual(self.commit(self.first,0),1)
        self.assertEqual(self.commit(self.second,1,reason='manual'),2)
        reopened = CampaignStore(self.root,self.identity,self.valid)
        saved = reopened.load()
        self.assertEqual((saved.generation,saved.reason,saved.level),(2,'manual','stage_1'))
        self.assertEqual(saved.packet.raw,self.second)
        self.assertEqual(self.run_probe('inspect',saved.packet.raw).strip(),
                         b'125 2 300 70 0 4 3 60 80 42')

    def test_recover_corrupt_latest(self):
        self.commit(self.first,0)
        self.commit(self.second,1)
        self.s.store.slots[1].write_bytes(b'torn disk write')
        self.assertEqual(self.s.load().packet.raw,self.first)
        self.assertEqual(self.commit(self.second,1),2)

    def test_semantically_corrupt_with_good_checksums(self):
        self.commit(self.first,0)
        self.commit(self.second,1)
        latest = self.s.store.load()['state']
        bad = bytearray(self.second)
        bad[25] = 255 # first player's health; valid envelope but impossible state
        struct.pack_into('<I',bad,len(bad)-4,zlib.crc32(bad[:-4]))
        bad = bytes(bad)
        self.assertEqual(inspect_packet(bad).revision,2)
        self.assertFalse(self.valid(bad))
        latest['packet']=base64.b64encode(bad).decode()
        self.s.store.slots[1].write_bytes(encode(2,latest))
        self.assertEqual(self.s.load().packet.raw,self.first)
        with self.assertRaises(SaveError): self.commit(bad,1)

    def test_incompatible_identity_no_fallback(self):
        self.commit(self.first,0)
        self.commit(self.second,1)
        body=self.s.store.load()['state']
        body['identity']['build']='1'*64
        self.s.store.slots[1].write_bytes(encode(2,body))
        before=self.s.store.slots[1].read_bytes()
        with self.assertRaises(IncompatibleSave): self.s.load()
        with self.assertRaises(IncompatibleSave): self.commit(self.second,1)
        self.assertEqual(self.s.store.slots[1].read_bytes(),before)

    def test_incompatible_schema_no_fallback(self):
        self.commit(self.first,0)
        self.commit(self.second,1)
        body=self.s.store.load()['state']
        body['schema']=2
        self.s.store.slots[1].write_bytes(encode(2,body))
        with self.assertRaises(IncompatibleSave): self.s.load()

    def test_wrong_content_rules_and_seats(self):
        self.commit(self.first,0)
        for key,value in [('content','1'*64),('rules','2'*64),('seat0','3'*32),('seat1','4'*32)]:
            with self.subTest(key=key):
                other=CampaignStore(self.root,replace(self.identity,**{key:value}),self.valid)
                with self.assertRaises(IncompatibleSave): other.load()
        other=CampaignStore(self.root,replace(self.identity,campaign='0'*32),self.valid)
        self.assertIsNone(other.load())

    def test_resume_new_epoch(self):
        self.commit(self.first,0)
        self.commit(self.second,1)
        old=self.s.load()
        with self.assertRaises(SaveError): self.commit(self.resumed,2)
        self.assertEqual(self.commit(self.resumed,2,resume_from=old.packet.digest),3)
        saved=self.s.load()
        self.assertEqual((saved.packet.epoch,saved.packet.revision),(126,0))
        self.assertEqual(self.run_probe('inspect',saved.packet.raw).strip(),
                         b'126 0 300 70 0 4 3 60 80 42')
        with self.assertRaises(SaveError): self.commit(self.second,3)

    def test_resume_must_match_previous_payload_and_level(self):
        self.commit(self.second,0)
        old=self.s.load()
        other=self.run_probe('resume',self.first)
        for raw,level in [(other,'stage_1'),(self.resumed,'stage_2')]:
            with self.assertRaises(SaveError):
                self.commit(raw,1,resume_from=old.packet.digest,level=level)
        with self.assertRaises(SaveError):
            self.commit(self.resumed,1,resume_from='0'*64)

    def test_duplicates_stale_and_conflicting_level(self):
        self.commit(self.first,0)
        self.assertEqual(self.commit(self.first,1,reason='manual'),1)
        with self.assertRaises(SaveError): self.commit(self.first,1,level='stage_2')
        self.commit(self.second,1)
        with self.assertRaises(SaveError): self.commit(self.first,2)
        with self.assertRaises(SaveError): self.commit(self.second,1)
        self.assertEqual(self.s.load().generation,2)

    def test_interrupted_replace(self):
        self.commit(self.first,0)
        with patch('save_store.os.replace',side_effect=OSError('disk error')):
            with self.assertRaises(OSError): self.commit(self.second,1)
        self.assertEqual(self.s.load().packet.raw,self.first)
        self.assertFalse(list(self.s.store.path.glob('.checkpoint-*')))

    @unittest.skipUnless(os.name == 'posix', 'POSIX process exit test')
    def test_process_exit_before_replace(self):
        self.commit(self.first,0)
        code = """
import os, sys
from pathlib import Path
sys.path.insert(0,sys.argv[1])
from save_store import SaveStore
import save_store
# Exit at the actual replacement boundary: payload file has been flushed.
save_store.os.replace = lambda *a: os._exit(91)
SaveStore(Path(sys.argv[2])).commit({'crash_fixture': True},1)
"""
        result=subprocess.run([sys.executable,'-c',code,
                               str(Path(__file__).resolve().parents[1]),
                               str(self.s.store.path)],timeout=5)
        self.assertEqual(result.returncode,91)
        self.assertEqual(self.s.load().packet.raw,self.first)
        # A hard exit may leave an orphan temporary file; it is never loaded.
        self.assertTrue(list(self.s.store.path.glob('.checkpoint-*')))
        self.assertEqual(self.commit(self.second,1),2)

    @unittest.skipUnless(os.name == 'posix', 'POSIX directory fsync injection')
    def test_directory_fsync_failure_requires_reopen(self):
        self.commit(self.first,0)
        real_fsync=os.fsync
        calls=[]
        def fail_second(fd):
            calls.append(fd)
            if len(calls)==2:
                raise OSError('directory flush failed')
            return real_fsync(fd)
        with patch('save_store.os.fsync',side_effect=fail_second):
            with self.assertRaises(OSError): self.commit(self.second,1)
        # Rename already happened; a retry at generation 1 would be stale.
        self.assertEqual(self.s.load().packet.raw,self.second)
        with self.assertRaises(SaveError): self.commit(self.second,1)

    def test_both_corrupt_preserved(self):
        self.commit(self.first,0)
        self.commit(self.second,1)
        for p in self.s.store.slots: p.write_bytes(b'broken')
        with self.assertRaises(SaveError): self.s.load()
        with self.assertRaises(SaveError): self.commit(self.second,0)
        self.assertTrue(all(p.read_bytes()==b'broken' for p in self.s.store.slots))

    def test_invalid_input(self):
        for raw in (b'',self.first[:-1],self.first+b'X',b'X'*100029):
            with self.assertRaises(SaveError): self.commit(raw,0)
        for level in ('../escape','x'*65,'',None):
            with self.assertRaises(SaveError): self.commit(self.first,0,level=level)
        with self.assertRaises(SaveError): self.commit(self.first,False)
        with self.assertRaises(SaveError): self.commit(self.first,0,reason=[])
        self.assertIsNone(self.s.load())

    def test_invalid_identity(self):
        for key,value in [('campaign','../escape'),('seat0',self.identity.seat1),('build','X'*64)]:
            with self.assertRaises(SaveError): replace(self.identity,**{key:value})
        with self.assertRaises(SaveError): CampaignStore(self.root,self.identity,None)
