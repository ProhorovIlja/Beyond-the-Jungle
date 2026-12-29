import unittest
from setup_smoke import result_from_log

class SetupSmokeTests(unittest.TestCase):
    def setUp(self):
        self.ok = "launcher-disc-check expected=TEST-00000 serial=TEST-00000 verdict=1 iso=1 handoff=0 crc_required=0 config=/private/example\n"
    def test_positive(self):
        result = result_from_log(self.ok, "TEST-00000", 0)
        self.assertTrue(result["recognized"])
        self.assertNotIn("/private/example", str(result))
    def test_wrong_expected(self):
        self.assertFalse(result_from_log(self.ok, "OTHER", 0)["recognized"])
    def test_wrong_serial(self):
        self.assertFalse(result_from_log(self.ok.replace("serial=TEST-00000","serial=OTHER"), "TEST-00000", 0)["recognized"])
    def test_nonzero_exit(self):
        self.assertFalse(result_from_log(self.ok, "TEST-00000", 1)["recognized"])
    def test_negative_verdict(self):
        self.assertFalse(result_from_log(self.ok.replace("verdict=1","verdict=0"), "TEST-00000", 0)["recognized"])
    def test_not_iso(self):
        self.assertFalse(result_from_log(self.ok.replace("iso=1","iso=0"), "TEST-00000", 0)["recognized"])
    def test_handoff(self):
        self.assertFalse(result_from_log(self.ok.replace("handoff=0","handoff=1"), "TEST-00000", 0)["recognized"])
    def test_ambiguous_or_missing(self):
        for log in ("", self.ok + self.ok):
            self.assertFalse(result_from_log(log, "TEST-00000", 0)["recognized"])
