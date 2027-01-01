"""Offline regression tests for the coop audit and sampled-evidence checks.

Synthetic records/logs only. Run locally with:
python -m unittest discover -s coop -p test_coop_audit_evidence.py
"""
import struct
import unittest
from audit_original_monsters import LAYOUTS, REGIONS, placements
from qualify_live_evidence import DIGEST_FIELDS, verify_digest_interval, verify_local_view_stats


def one_slot(kind, region, raw, xyz):
    layout = LAYOUTS[kind]
    data = bytearray(REGIONS * layout.stride)
    base = region * layout.stride
    data[base + layout.count_offset] = 1
    data[base + layout.type_offset] = raw
    struct.pack_into("<iii", data, base + layout.position_offset, *xyz)
    return data


def log(*samples):
    return "\n".join(f"psxrecomp: rb live dig local sim={tick} " +
                     " ".join(f"{key}={value:08x}" for key in DIGEST_FIELDS)
                     for tick, value in samples)


class ObjectAuditTests(unittest.TestCase):
    def test_tables_keep_distinct_namespaces(self):
        for kind in LAYOUTS:
            with self.subTest(kind=kind):
                rows = list(placements(one_slot(kind, 25, 0x84, (-9, 0, 17)), LAYOUTS[kind]))
                self.assertEqual(len(rows), 1)
                row = rows[0]
                self.assertEqual((row.region, row.slot, row.raw_type, row.x, row.y, row.z),
                                 (25, 0, 0x84, -9, 0, 17))
                self.assertEqual(row.type_id, 4 if kind == "powerup" else 0x84)

    def test_last_slot_and_invalid_count(self):
        for kind, layout in LAYOUTS.items():
            with self.subTest(kind=kind):
                data = bytearray(REGIONS * layout.stride)
                base = 35 * layout.stride
                data[base + layout.count_offset] = layout.slots
                data[base + layout.type_offset + layout.slots - 1] = 2
                struct.pack_into("<iii", data, base + layout.position_offset + 16*(layout.slots-1),
                                 -32768, 32767, 123)
                row = list(placements(data, layout))[-1]
                self.assertEqual((row.region, row.slot, row.type_id, row.x, row.y, row.z),
                                 (35, layout.slots-1, 2, -32768, 32767, 123))
                data[base + layout.count_offset] = layout.slots + 1
                with self.assertRaises(ValueError):
                    list(placements(data, layout))

    def test_reject_truncation(self):
        for layout in LAYOUTS.values():
            with self.assertRaises(ValueError):
                list(placements(bytes(REGIONS*layout.stride-1), layout))


class EvidenceTests(unittest.TestCase):
    EVENTS = ["BTJ_FIXTURE_PASS stage=8 tick=33 hp=255/231",
              "BTJ_FIXTURE_PASS stage=9 tick=65 kills=1"]
    A = log((0, 1), (32, 2), (64, 3), (96, 4), (128, 5))

    def test_matching_logs_and_allowed_tails(self):
        b = log((32, 2), (64, 3), (96, 4), (128, 5), (160, 6))
        self.assertEqual(verify_digest_interval([self.A, b], self.EVENTS), (4, 32, 128))

    def test_missing_interior_sample(self):
        b = log((0, 1), (32, 2), (96, 4), (128, 5))
        with self.assertRaisesRegex(ValueError, "missing peer"):
            verify_digest_interval([self.A, b], self.EVENTS)

    def test_mismatch_and_conflicting_duplicate(self):
        b = log((0, 1), (32, 2), (64, 9), (96, 4), (128, 5))
        with self.assertRaisesRegex(ValueError, "mismatch"):
            verify_digest_interval([self.A, b], self.EVENTS)
        with self.assertRaisesRegex(ValueError, "conflicting duplicate"):
            verify_digest_interval([self.A, self.A + "\n" + log((64, 9))], self.EVENTS)

    def test_identical_repeat_is_idempotent(self):
        self.assertEqual(verify_digest_interval([self.A, self.A+"\n"+log((64, 3))], self.EVENTS),
                         (5, 0, 128))

    def test_missing_gameplay_tail(self):
        b = log((0, 1), (32, 2), (64, 3))
        with self.assertRaisesRegex(ValueError, "bracket"):
            verify_digest_interval([self.A, b], self.EVENTS)

    def test_completed_local_views_can_have_canonical_gpu_busy_status(self):
        zero={k:0 for k in ("verify_mismatch","vram_leaks","watchdog","aborted","nesting_repairs","local_attempts","local_views","verify_checks")}
        p0=dict(zero,local_status=0);p1=dict(zero,local_status=6,local_attempts=48,local_views=48,verify_checks=48)
        self.assertEqual(verify_local_view_stats([p0,p1],48),48)
        p1["local_views"]=47
        with self.assertRaisesRegex(ValueError,"completion counts"):
            verify_local_view_stats([p0,p1],48)
        p1["local_views"]=48;p1["verify_mismatch"]=1
        with self.assertRaisesRegex(ValueError,"integrity"):
            verify_local_view_stats([p0,p1],48)

    def test_truncated_sample_and_invalid_stage(self):
        with self.assertRaisesRegex(ValueError, "truncated"):
            verify_digest_interval([self.A, self.A+"\npsxrecomp: rb live dig local sim=160 core=001"], self.EVENTS)
        with self.assertRaisesRegex(ValueError, "fixture stage"):
            verify_digest_interval([self.A, self.A], ["BTJ_FIXTURE_PASS stage=8"])
        with self.assertRaisesRegex(ValueError, "non-monotonic"):
            verify_digest_interval([self.A, self.A], list(reversed(self.EVENTS)))


if __name__ == "__main__":
    unittest.main()
