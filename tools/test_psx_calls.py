import struct
import unittest
from psx_calls import analyze

class CallsTest(unittest.TestCase):
    def fixture(self):
        data = bytearray(2048)
        data[:8] = b'PS-X EXE'
        struct.pack_into('<4I', data, 16, 0x80010000, 0, 0x80010000, 16)
        return bytes(data) + struct.pack('<4I', 0x0c004003, 0, 0x0c004100, 0)

    def test_targets(self):
        r = analyze(self.fixture())
        self.assertEqual(r['internal'], [{'target':'0x8001000c','sites':['0x80010000']}])
        self.assertEqual(r['external'], [{'target':'0x80010400','sites':['0x80010008']}])

    def test_truncated(self):
        with self.assertRaises(ValueError):
            analyze(self.fixture()[:-1])

    def test_bad_magic(self):
        with self.assertRaises(ValueError):
            analyze(b'X'*2048)

if __name__ == '__main__':
    unittest.main()
