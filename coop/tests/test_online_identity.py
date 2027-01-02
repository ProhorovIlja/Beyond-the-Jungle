import sys, pathlib, unittest
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parents[1]))
from btj_online_identity import apply
class IdentityTest(unittest.TestCase):
    def test_exact(self):
        src=b'.compatibility_id="btj-native-coop-integrated-v68-campaign-probe",\n.compatibility_id="btj-native-coop-integrated-v68-campaign-fixture",'
        out=apply(src)
        self.assertIn(b'v68-campaign-probe-netepoch1"',out)
        self.assertIn(b'v68-campaign-fixture"',out)
        self.assertEqual(out.replace(b'-netepoch1',b''),src)
    def test_duplicate(self):
        with self.assertRaises(ValueError): apply(b'.compatibility_id="btj-native-coop-integrated-v68-campaign-probe" '*2)
    def test_missing(self):
        with self.assertRaises(ValueError): apply(b'other')
    def test_repeat(self):
        with self.assertRaises(ValueError): apply(apply(b'.compatibility_id="btj-native-coop-integrated-v68-campaign-probe"'))
    def test_limit(self):
        with self.assertRaises(ValueError): apply(b'.compatibility_id="btj-native-coop-integrated-v123456789012345678901-campaign-probe"')
if __name__=='__main__': unittest.main()
