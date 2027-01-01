import unittest
from audit_native_pickup_switch import find_switches
class PickupSwitchTest(unittest.TestCase):
    def test_exact_native_table_addresses(self):
        base=0x80010000;w=[0]*100
        w[2:11]=[0x2e220002,0x10400020,0,0x3c018001,0x00300821,0x8c2200a0,0,0x00400008,0]
        w[40:42]=[base+60*4,base+62*4]
        self.assertEqual(find_switches((base,b"",w),base,base+30*4),[(base+8,base+160,[base+240,base+248])])
        w[41]=base+1000*4
        self.assertEqual(find_switches((base,b"",w),base,base+30*4),[])
