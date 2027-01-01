import hashlib
import struct
import unittest
from audit_overlay_anchors import classify, reference_anchors, shape


def exe(words, base=0x80018000):
    return base, struct.pack(f"<{len(words)}I", *words), tuple(words)


class AnchorAuditTest(unittest.TestCase):
    def test_exact_and_relocated_candidates(self):
        words = [0x27BDFFE0, 0xAFBF001C, 0x3C048009, 0x24849000,
                 0x0C013010, 0x00000000, 0x8FBF001C, 0x03E00008]
        digest = hashlib.sha256(exe(words)[1]).hexdigest()
        anchors, unmatched = reference_anchors(f'static const char test_sha[]="{digest}";', exe(words))
        self.assertEqual(len(anchors), 1)
        self.assertEqual(unmatched, [])
        self.assertEqual(classify(anchors, exe(words))["test_sha"]["classification"], "same_pc_exact")
        self.assertEqual(classify(anchors, exe([0xFFFFFFFF] + words))["test_sha"]["classification"], "shifted_exact")
        shifted = words.copy()
        shifted[2] = 0x3C04800A
        shifted[4] = 0x0C014000
        self.assertEqual(classify(anchors, exe(shifted))["test_sha"]["classification"], "shape_candidate")
        self.assertEqual(classify(anchors, exe(shifted + shifted))["test_sha"]["classification"], "ambiguous_shape")
        self.assertNotEqual(shape(words[-1]), shape(0x03E10008))

    def test_duplicate_reference_not_accepted(self):
        words = list(range(8))
        digest = hashlib.sha256(exe(words)[1]).hexdigest()
        anchors, unmatched = reference_anchors(f'static const char test_sha[]="{digest}";', exe(words + words))
        self.assertEqual(anchors, {})
        self.assertEqual(unmatched[0]["reference_matches"], 2)


if __name__ == '__main__':
    unittest.main()
