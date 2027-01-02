import pathlib, sys, unittest
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parents[1]))
from btj_checkpoint_ingress import apply
P1=b'psx_mod_counter_add("btj.ingress.shared_checkpoint_p1",1);'
P2=b'psx_mod_counter_add("btj.ingress.shared_checkpoint_p2",1);'
class TestIngress(unittest.TestCase):
    def test_exact(self):
        src=b'/* prefix */\n'+P1+b'\n'+P2
        result=apply(src)
        self.assertEqual(result.count(b'btj_netplay_checkpoint_event();'),2)
        self.assertEqual(result.split(b'\n',1)[1].replace(b' btj_netplay_checkpoint_event();',b''),src)
    def test_missing(self):
        for s in (b'',P1,P2):
            with self.assertRaises(ValueError): apply(s)
    def test_duplicate(self):
        with self.assertRaises(ValueError): apply(P1+P2+P1)
    def test_repeat(self):
        with self.assertRaises(ValueError): apply(apply(P1+P2))
if __name__=='__main__': unittest.main()
