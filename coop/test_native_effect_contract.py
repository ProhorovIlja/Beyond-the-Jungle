"""Source-data regression, no original assets needed."""
import json,unittest
from pathlib import Path
from audit_native_effect_contract import arithmetic_edges

def word(op,s,t,n):return op<<26|s<<21|t<<16|(n&65535)
class NativeEffectContractTests(unittest.TestCase):
    def test_gp_and_absolute_equivalent(self):
        gp=0x80078000
        # Original-style halfword load -> exact arithmetic -> same location.
        w=[word(37,28,2,0x100),0,word(9,2,2,-16),word(41,28,2,0x100)]
        r=arithmetic_edges((0x80010000,None,w),gp,{33,37},41)
        self.assertEqual([(x['address'],x['delta']) for x in r],[(gp+0x100,-16)])
        w[-1]=word(41,28,2,0x104)
        self.assertEqual(arithmetic_edges((0x80010000,None,w),gp,{33,37},41),[])
    def test_clobbered_value_does_not_match(self):
        w=[word(37,28,2,0x100),word(9,2,2,-16),word(9,0,2,4),word(41,28,2,0x100)]
        self.assertEqual(arithmetic_edges((0x80010000,None,w),0x80078000,{33,37},41),[])
    def test_all_levels_original_linked_heal_stock(self):
        rows=json.loads((Path(__file__).parent/'evidence/v50-native-effect-contract.json').read_text())['overlays']
        self.assertEqual(len(rows),11)
        for k,r in rows.items():
            self.assertTrue(r['identified_health'],k)
            self.assertGreaterEqual(len(r['original_effects']),5,k)
            self.assertEqual(len(r['linked_heal_stock']),1,k)
            self.assertEqual(r['linked_heal_stock'][0]['health_address'],r['identified_health'])
            self.assertTrue(any(x['delta']>0 for x in r['original_effects']))
            self.assertTrue(any(x['delta']<0 for x in r['original_effects']))
            self.assertTrue(all(len(x['source_span_sha256'])==64 for x in r['original_effects']))
if __name__=='__main__':unittest.main()
