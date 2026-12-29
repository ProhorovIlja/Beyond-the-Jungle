"""Synthetic raw-disc fixtures; no retail assets or game executable code."""
import hashlib
from pathlib import Path
import struct
import tempfile
import unittest

from disc_audit import audit, audit_parts
from raw_disc import RawDisc, SECTOR_BYTES

def sector(payload=b""):
    raw = bytearray(SECTOR_BYTES)
    raw[:12] = b"\x00" + b"\xff"*10 + b"\x00"
    raw[15] = 2
    raw[24:24+len(payload)] = payload
    return bytes(raw)

def record(lba, length, name, flags=0):
    size = 33+len(name)+(len(name)%2==0)
    data = bytearray(size)
    data[0] = size
    struct.pack_into("<I", data, 2, lba)
    struct.pack_into(">I", data, 6, lba)
    struct.pack_into("<I", data, 10, length)
    struct.pack_into(">I", data, 14, length)
    data[25] = flags
    data[32] = len(name)
    data[33:33+len(name)] = name
    return data

def fixture(duplicate=False, bad_length=False):
    pvd = bytearray(2048)
    pvd[:7] = b"\x01CD001\x01"
    root = record(17, 2048, b"\0", 2)
    pvd[156:156+len(root)] = root
    config = b"BOOT = cdrom:\\TEST.EXE;1\r\n"
    directory = bytearray()
    directory += root
    directory += record(17, 2048, b"\1", 2)
    directory += record(18, len(config), b"SYSTEM.CNF;1")
    directory += record(19, 4096, b"TEST.EXE;1")
    if duplicate:
        directory += record(19, 4096, b"TEST.EXE;2")
    header = bytearray(2048)
    header[:8] = b"PS-X EXE"
    struct.pack_into("<4I",header,16,0x80010000,0,0x80010000,4096 if bad_length else 2048)
    return sector()*16+sector(pvd)+sector(directory)+sector(config)+sector(header)+sector()

class DiscReaderTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.data = fixture()
        self.full = self.root/"fixture.bin"
        self.full.write_bytes(self.data)
        self.parts = [self.root/f"fixture.part{i:03}" for i in range(1,4)]
        # Split within the PVD and the executable header, not at sector edges.
        a = 16*SECTOR_BYTES+13
        b = 19*SECTOR_BYTES+29
        for path, chunk in zip(self.parts, (self.data[:a],self.data[a:b],self.data[b:])):
            path.write_bytes(chunk)

    def test_split_stream_matches_whole(self):
        with RawDisc(self.parts) as disc:
            self.assertEqual(disc.size, len(self.data))
            self.assertEqual(disc.read_at(0, len(self.data)), self.data)
            self.assertEqual(disc.sha256(),hashlib.sha256(self.data).hexdigest())
            self.assertEqual(disc.sector_payload(16), self.data[16*SECTOR_BYTES+24:16*SECTOR_BYTES+2072])
            self.assertEqual(disc.read_at(disc.size,0),b"")

    def test_audit_metadata_matches(self):
        one = audit(self.full)
        split = audit_parts(self.parts)
        self.assertEqual(one, split)
        self.assertEqual(split["boot"], "TEST.EXE")
        self.assertEqual(len(split["files"]),2)

    def test_bounds(self):
        with RawDisc(self.parts) as disc:
            for offset, length in [(-1,1),(0,-1),(disc.size,1),(disc.size+1,0)]:
                with self.assertRaises(ValueError):
                    disc.read_at(offset,length)
            with self.assertRaises(ValueError):
                disc.sector_payload(disc.sectors)

    def test_duplicate_fragment_rejected(self):
        with self.assertRaises(ValueError):
            RawDisc([self.full,self.full])

    def test_nonintegral_sector_rejected(self):
        self.full.write_bytes(self.data[:-1])
        with self.assertRaises(ValueError):
            RawDisc([self.full])

    def test_changed_fragment_detected(self):
        with RawDisc(self.parts) as disc:
            with self.parts[1].open("ab") as stream:
                stream.write(b"x")
            with self.assertRaises(ValueError):
                disc.verify_unchanged()

    def test_invalid_mode_sector(self):
        damaged = bytearray(self.data)
        damaged[16*SECTOR_BYTES+15]=1
        self.full.write_bytes(damaged)
        with self.assertRaisesRegex(ValueError,"Unsupported data sector"):
            audit(self.full)

    def test_duplicate_file_rejected(self):
        self.full.write_bytes(fixture(duplicate=True))
        with self.assertRaisesRegex(ValueError,"Duplicate file path"):
            audit(self.full)

    def test_truncated_boot_extent(self):
        self.full.write_bytes(fixture(bad_length=True))
        with self.assertRaisesRegex(ValueError,"Truncated executable"):
            audit(self.full)

if __name__ == "__main__":
    unittest.main()
