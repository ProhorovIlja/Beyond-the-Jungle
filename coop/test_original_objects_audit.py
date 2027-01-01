import struct
import unittest
from audit_original_objects import audit, campaign, REGIONS, REGION_BYTES


class OriginalObjectAuditTests(unittest.TestCase):
    def test_native_count_layout_and_negative_coordinates(self):
        data = bytearray(REGIONS * REGION_BYTES)
        off = 30 * REGION_BYTES
        data[off + 864] = 1
        data[off + 64] = 19
        data[off + 65] = 24  # unused, must not appear
        struct.pack_into("<4i", data, off + 96, -38576, -1008, 37184, 0)
        result = audit(data, (-32220, 33800))
        self.assertEqual(result["count"], 1)
        self.assertEqual(result["types"], {19: 1})
        self.assertEqual(result["nearby"][0]["region"], 30)
        self.assertEqual(result["nearby"][0]["slot"], 0)
        self.assertEqual(len(result["active_census_sha256"]), 64)

    def test_campaign_exact_eleven_levels_and_local_types(self):
        class Disc:
            def __init__(self):
                self.reads = []
            def read(self, path):
                self.reads.append(path)
                data = bytearray(REGIONS * REGION_BYTES)
                data[864] = 1
                data[64] = len(self.reads) + 32
                return data
        d = Disc()
        x = campaign(d)
        self.assertEqual(len(d.reads), 11)
        self.assertEqual(d.reads[0], "PITFALL/LEVEL_01/GENERAL/3DOBJ.BIN")
        self.assertEqual(d.reads[-1], "PITFALL/LEVEL_11/GENERAL/3DOBJ.BIN")
        self.assertEqual(x["total"], 11)
        self.assertEqual(x["levels"][-1]["max_type"], 43)

    def test_invalid_length_and_count(self):
        with self.assertRaises(ValueError):
            audit(b"\0")
        data = bytearray(REGIONS * REGION_BYTES)
        data[864] = 33
        with self.assertRaises(ValueError):
            audit(data)


if __name__ == "__main__":
    unittest.main()
