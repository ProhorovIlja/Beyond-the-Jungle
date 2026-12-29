import hashlib
from pathlib import Path
import tempfile
import unittest

from disc_preflight import preflight, cue_track

class DiscPreflightTest(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.data = bytes(range(256)) * 18 + bytes(96) # 4704 bytes, two sectors
        self.sha = hashlib.sha256(self.data).hexdigest()
        self.cue = self.root / "fixture.cue"
        self.cue.write_text('FILE "fixture.bin" BINARY\n TRACK 01 MODE2/2352\n INDEX 01 00:00:00\n')
        (self.root / "fixture.bin").write_bytes(self.data)
        self.parts = [self.root / f"fixture.part{i:03}" for i in (1, 2, 3)]
        for p, data in zip(self.parts, [self.data[:1000], self.data[1000:3300], self.data[3300:]]):
            p.write_bytes(data)

    def verify(self, **kw):
        return preflight(self.cue, len(self.data), self.sha, **kw)

    def test_whole_and_split_equal(self):
        full = self.verify()
        split = self.verify(parts=self.parts)
        self.assertEqual(full["disc"], split["disc"])
        self.assertEqual(split["status"], "verified")
        self.assertEqual(split["source_files"], 3)

    def test_reversed(self):
        with self.assertRaises(ValueError):
            self.verify(parts=self.parts[::-1])

    def test_missing_middle(self):
        with self.assertRaises(ValueError):
            self.verify(parts=[self.parts[0], self.parts[2]])

    def test_truncated(self):
        self.parts[2].write_bytes(b"x")
        with self.assertRaises(ValueError):
            self.verify(parts=self.parts)

    def test_changed_byte(self):
        data = bytearray(self.parts[1].read_bytes())
        data[44] ^= 1
        self.parts[1].write_bytes(data)
        self.assertEqual(self.verify(parts=self.parts)["status"], "mismatch")

    def test_traversal(self):
        self.cue.write_text('FILE "../fixture.bin" BINARY\n TRACK 01 MODE2/2352\n INDEX 01 00:00:00\n')
        with self.assertRaises(ValueError):
            cue_track(self.cue)

    def test_extra_track(self):
        with self.cue.open("a") as f:
            f.write("TRACK 02 AUDIO\n")
        with self.assertRaises(ValueError):
            cue_track(self.cue)

    def test_bios(self):
        bios = self.root / "test.bios"
        bios.write_bytes(bytes(524288))
        digest = hashlib.sha256(bios.read_bytes()).hexdigest()
        self.assertEqual(self.verify(bios=bios, bios_sha256=digest)["status"], "verified")
        self.assertEqual(self.verify(bios=bios, bios_sha256="0"*64)["status"], "mismatch")
        bios.write_bytes(b"x")
        self.assertEqual(self.verify(bios=bios, bios_sha256=hashlib.sha256(b"x").hexdigest())["status"], "mismatch")

    def test_bios_pair_required(self):
        with self.assertRaises(ValueError):
            self.verify(bios=self.root / "test.bios")

if __name__ == "__main__":
    unittest.main()
