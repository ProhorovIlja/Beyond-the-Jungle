"""One-shot failures and actual process contention for the private save store."""
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from save_store import (SaveStore, SaveError, SaveBusy, UnsupportedSave,
                        CommitUncertain, canonical, encode, read_slot)


class DurabilityTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name) / 'кампания'
        self.s = SaveStore(self.root)
        self.s.commit({'progress': 1}, 0)
        self.s.commit({'progress': 2}, 1)

    def test_read_error_no_overwrite(self):
        old = [p.read_bytes() for p in self.s.slots]
        original = os.open

        def denied(path, *args, **kwargs):
            if Path(path) == self.s.slots[1]:
                raise PermissionError('synthetic denied')
            return original(path, *args, **kwargs)

        with patch('save_store.os.open', side_effect=denied):
            with self.assertRaises(SaveError):
                self.s.load()
            with self.assertRaises(SaveError):
                self.s.commit({'progress': 3}, 1)
        self.assertEqual([p.read_bytes() for p in self.s.slots], old)

    def test_future_envelope_no_rollback(self):
        body = {'schema': 2, 'revision': 3, 'state': {}, 'new_field': 0}
        raw = canonical({'body': body, 'sha256': hashlib.sha256(canonical(body)).hexdigest()})
        self.s.slots[1].write_bytes(raw)
        with self.assertRaises(UnsupportedSave):
            self.s.load()
        with self.assertRaises(UnsupportedSave):
            self.s.commit({'progress': 4}, 1)
        self.assertEqual(self.s.slots[1].read_bytes(), raw)

    def test_duplicate_keys(self):
        data = encode(2, {'progress': 2}).replace(b'"progress":2', b'"progress":1,"progress":2')
        self.s.slots[1].write_bytes(data)
        self.assertIsNone(read_slot(self.s.slots[1]))
        self.assertEqual(self.s.load()['revision'], 1)

    @unittest.skipUnless(os.name == 'posix', 'regular symlinks on POSIX')
    def test_symlink_never_follow(self):
        target = self.root / 'other.json'
        target.write_bytes(self.s.slots[1].read_bytes())
        self.s.slots[1].unlink()
        self.s.slots[1].symlink_to(target)
        with self.assertRaises(SaveError):
            self.s.load()
        with self.assertRaises(SaveError):
            self.s.commit({'progress': 3}, 1)
        self.assertTrue(self.s.slots[1].is_symlink())
        self.assertEqual(json.loads(target.read_bytes())['body']['revision'], 2)

    @unittest.skipUnless(os.name == 'posix', 'FIFO on POSIX')
    def test_fifo_rejected_without_blocking(self):
        self.s.slots[1].unlink()
        os.mkfifo(self.s.slots[1])
        with self.assertRaises(SaveError):
            self.s.load()

    @unittest.skipUnless(os.name == 'posix', 'POSIX directory fsync')
    def test_uncertain_commit_requires_reload(self):
        original = os.fsync
        calls = 0

        def fail_second(fd):
            nonlocal calls
            calls += 1
            if calls == 2:
                raise OSError('synthetic directory failure')
            original(fd)

        with patch('save_store.os.fsync', side_effect=fail_second):
            with self.assertRaises(CommitUncertain):
                self.s.commit({'progress': 3}, 2)
        self.assertEqual(self.s.load()['revision'], 3)
        with self.assertRaises(SaveError):
            self.s.commit({'progress': 4}, 2)

    def test_process_lock_and_crash_release(self):
        module_dir = str(Path(__file__).resolve().parents[1])
        code = ("import sys; sys.path.insert(0,sys.argv[1]); "
                "from save_store import _exclusive; from pathlib import Path\n"
                "with _exclusive(Path(sys.argv[2])):\n"
                " print('LOCKED',flush=True)\n"
                " sys.stdin.read()\n")
        child = subprocess.Popen([sys.executable, '-u', '-c', code, module_dir,
                                  str(self.s.lock_path)],
                                 stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                 stderr=subprocess.PIPE, text=True)
        try:
            self.assertEqual(child.stdout.readline().strip(), 'LOCKED')
            with self.assertRaises(SaveBusy):
                self.s.load()
            with self.assertRaises(SaveBusy):
                self.s.commit({'progress': 3}, 2)
        finally:
            child.kill()
            child.communicate(timeout=5)
        self.assertEqual(self.s.load()['revision'], 2)
        self.assertEqual(self.s.commit({'progress': 3}, 2), 3)
        self.assertTrue(self.s.lock_path.is_file())

    def test_two_processes_same_generation(self):
        module_dir = str(Path(__file__).resolve().parents[1])
        code = ("import sys;sys.path.insert(0,sys.argv[1]);"
                "from save_store import SaveStore,SaveError\n"
                "sys.stdin.read()\n"
                "try:\n"
                " print(SaveStore(sys.argv[2]).commit({'progress':int(sys.argv[3])},2))\n"
                "except SaveError:\n"
                " sys.exit(5)\n")
        children = [subprocess.Popen([sys.executable, '-c', code, module_dir, str(self.root), str(i)],
                                     stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
                    for i in (3, 4)]
        try:
            for p in children:
                p.stdin.close()
                p.stdin = None
            results = [p.communicate(timeout=5) for p in children]
            self.assertEqual(sorted(p.returncode for p in children), [0, 5], results)
            self.assertEqual(self.s.load()['revision'], 3)
            self.assertIn(self.s.load()['state']['progress'], (3, 4))
        finally:
            for p in children:
                if p.poll() is None:
                    p.kill()
                    p.communicate(timeout=5)

    def test_no_directory_created_on_empty_load(self):
        empty = self.root / 'new'
        self.assertIsNone(SaveStore(empty).load())
        self.assertFalse(empty.exists())


if __name__ == '__main__':
    unittest.main()
