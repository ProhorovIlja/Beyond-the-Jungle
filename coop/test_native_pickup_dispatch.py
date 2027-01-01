import unittest
from audit_native_pickup_dispatch import audit,CONTACT,STOCK,LIFE
class NativePickupDispatchTest(unittest.TestCase):
    def test_connected_distinct_grants_and_widths(self):
        def pattern(x):return [v for _,v in x]
        c=pattern(CONTACT);c[1]|=0x7f4
        one=pattern(STOCK);one[2]|=0x380;one[5]|=1;one[6]|=0x380
        five=one.copy();five[5]=(five[5]&0xffff0000)|5
        life=pattern(LIFE);life[2]|=0x27c;life[6]|=0x27c
        w=c+[0]*16+one+five+life
        a=audit((0x80010000,b"",w))
        self.assertEqual(a["connected_stock_and_life"],1)
        self.assertEqual(a["connected_candidates"][0]["root_gp_offset"],0x7f4)
        one[6]^=4
        a=audit((0x80010000,b"",c+[0]*16+one+five+life))
        self.assertEqual(a["connected_stock_and_life"],0)
