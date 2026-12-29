"""Regression tests for the standalone C++ sector scanner (synthetic data)."""
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile
import unittest

SOURCE = Path(__file__).with_name("raw_sector_scan.cpp")

def reference_edc(data):
    # Independent bitwise implementation, no lookup table shared with C++.
    value = 0
    for byte in data:
        value ^= byte
        for _ in range(8):
            value = (value >> 1) ^ (0xD8018001 if value & 1 else 0)
    return value

def sector(form2=False, absent=False):
    data = bytearray(2352)
    data[1:11] = b"\xff"*10
    data[15] = 2
    data[18] = 0x20 if form2 else 0x08
    data[20:24] = data[16:20]
    end = 2348 if form2 else 2072
    for i in range(24, end):
        data[i] = i % 251
    if not absent:
        struct.pack_into("<I", data, end, reference_edc(data[16:end]))
    return bytes(data)

@unittest.skipUnless(shutil.which(os.environ.get("CXX", "c++")), "C++ compiler not available")
class SectorScannerTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        temp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(temp.cleanup)
        cls.root = Path(temp.name)
        cls.exe = cls.root / ("scan.exe" if os.name == "nt" else "scan")
        subprocess.run([os.environ.get("CXX", "c++"), "-std=c++17", "-O2",
                        "-Wall", "-Wextra", "-Wpedantic", "-Werror",
                        str(SOURCE), "-o", str(cls.exe)], check=True)

    def scan(self, chunks):
        paths = []
        for i, data in enumerate(chunks):
            name = self.root / f"part{i:03}"
            name.write_bytes(data)
            paths.append(str(name))
        result = subprocess.run([str(self.exe), *paths], capture_output=True, text=True)
        return result.returncode, json.loads(result.stdout) if result.stdout else None

    def test_form1_and_form2_across_parts(self):
        image = sector() + sector(True)
        status, report = self.scan([image[:13], image[13:2370], image[2370:]])
        self.assertEqual(status, 0)
        self.assertEqual(report["status"], "verified")
        self.assertEqual(report["edc_verified"], 2)
        self.assertEqual(report["form1"], 1)
        self.assertEqual(report["form2"], 1)

    def test_form2_missing_edc_is_not_verified(self):
        status, report = self.scan([sector(True, True)])
        self.assertEqual(status, 0)
        self.assertEqual(report["status"], "partial_edc_coverage")
        self.assertEqual(report["form2_edc_absent"], 1)

    def test_form1_missing_edc_is_failure(self):
        status, report = self.scan([sector(False, True)])
        self.assertEqual(status, 1)
        self.assertEqual(report["edc_mismatch"], 1)

    def test_payload_corruption(self):
        data = bytearray(sector(True))
        data[100] ^= 0xAA
        status, report = self.scan([sector() + data])
        self.assertEqual(status, 1)
        self.assertEqual(report["first_bad_sector"], 1)
        self.assertEqual(report["edc_mismatch"], 1)

    def test_wrong_subheader(self):
        data = bytearray(sector())
        data[20] ^= 1
        status, report = self.scan([data])
        self.assertEqual(status, 1)
        self.assertEqual(report["bad_subheader"], 1)

    def test_wrong_sync_and_mode(self):
        bad_sync = bytearray(sector())
        bad_sync[1] = 0
        bad_mode = bytearray(sector())
        bad_mode[15] = 1
        status, report = self.scan([bad_sync + bad_mode])
        self.assertEqual(status, 1)
        self.assertEqual(report["bad_sync"], 1)
        self.assertEqual(report["bad_mode"], 1)

    def test_truncated_input(self):
        status, report = self.scan([sector()[:-1]])
        self.assertEqual(status, 2)
        self.assertIsNone(report)

    def test_duplicate_inputs(self):
        path = self.root / "duplicate"
        path.write_bytes(sector())
        result = subprocess.run([str(self.exe),str(path),str(path)],capture_output=True)
        self.assertEqual(result.returncode, 2)

if __name__ == "__main__":
    unittest.main()
