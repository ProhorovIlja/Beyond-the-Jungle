import hashlib
import struct
import unittest
from audit_overlay_anchors import CAMPAIGN, audit_campaign, classify, reference_anchors, shape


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

    def test_literal_guard_exact_declared_pc_and_deduplication(self):
        words = [0x27BDFFE0, 0xAFBF001C, 0x3C048009, 0x24849000,
                 0x0C013010, 0, 0x8FBF001C, 0x03E00008]
        digest = hashlib.sha256(exe(words)[1]).hexdigest()
        call = f'identity(0x80018020u,"{digest}")'
        anchors, unmatched = reference_anchors(call + "&&" + call, exe(words + words))
        self.assertEqual(len(anchors), 1)
        self.assertEqual(unmatched, [])
        name = f"literal_80018020_{digest[:12]}"
        self.assertEqual(anchors[name][0], 0x80018020)
        self.assertEqual(classify(anchors, exe(words + words))[name]["classification"], "same_pc_exact")
        self.assertEqual(classify(anchors, exe(words))[name]["classification"], "shifted_exact")

    def test_literal_guard_rejects_stale_pc_even_if_hash_exists_elsewhere(self):
        words = list(range(8))
        digest = hashlib.sha256(exe(words)[1]).hexdigest()
        source = f'identity(0x80018004u,"{digest}") && identity(0x80018080u,"{digest}")'
        anchors, unmatched = reference_anchors(source, exe(words + [0]))
        self.assertEqual(anchors, {})
        self.assertEqual(len(unmatched), 2)
        self.assertIn("differs", unmatched[0]["reason"])
        self.assertIn("outside", unmatched[1]["reason"])

    def test_campaign_reads_all_main_and_boss_overlays_without_exports(self):
        words = list(range(8))
        _, payload, _ = exe(words)
        raw = bytearray(2048)
        raw[:8] = b"PS-X EXE"
        struct.pack_into("<II", raw, 0x18, 0x80018000, len(payload))
        class Disc:
            def __init__(self): self.reads=[]
            def read(self, path): self.reads.append(path); return bytes(raw)+payload
        disc = Disc()
        digest = hashlib.sha256(payload).hexdigest()
        report = audit_campaign(f'identity(0x80018000u,"{digest}")', disc)
        self.assertEqual(len(report["overlays"]), 14)
        self.assertEqual(set(disc.reads), {path for _, path in CAMPAIGN})
        self.assertTrue(all(v["counts"] == {"same_pc_exact":1}
                            for v in report["overlays"].values()))

    def test_explicit_named_guard_resolves_multiple_identical_sites(self):
        words = list(range(8))
        digest = hashlib.sha256(exe(words)[1]).hexdigest()
        source = f'static const char test_sha[]="{digest}"; identity(0x80018000u,test_sha); identity(0x80018020u,test_sha);'
        anchors, unmatched = reference_anchors(source, exe(words + words))
        self.assertEqual(len(anchors), 2)
        self.assertEqual(unmatched, [])
        self.assertEqual(anchors["test_sha_80018000"][0], 0x80018000)
        self.assertEqual(anchors["test_sha_80018020"][0], 0x80018020)
        stale = f'static const char test_sha[]="{digest}"; identity(0x80018004u,test_sha);'
        anchors, unmatched = reference_anchors(stale, exe(words + [0]))
        self.assertEqual(anchors, {})
        self.assertIn("differs", unmatched[0]["reason"])

    def test_duplicate_reference_not_accepted(self):
        words = list(range(8))
        digest = hashlib.sha256(exe(words)[1]).hexdigest()
        anchors, unmatched = reference_anchors(f'static const char test_sha[]="{digest}";', exe(words + words))
        self.assertEqual(anchors, {})
        self.assertEqual(unmatched[0]["reference_matches"], 2)


if __name__ == '__main__':
    unittest.main()
