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

    def test_native_switch_scaled_index_in_delay_slot(self):
        base=0x80010000;w=[0]*100
        # sltiu v0,s0,2; beqz v0; sll v0,s0,2; lui at;
        # addu at,at,v0; lw v0,table(at); nop; jr v0; nop
        w[2:11]=[0x2e020002,0x10400020,0x00101080,0x3c018001,0x00220821,0x8c2200a0,0,0x00400008,0]
        w[40:42]=[base+60*4,base+62*4]
        self.assertEqual(find_switches((base,b"",w),base,base+30*4),[(base+8,base+160,[base+240,base+248])])
        w[4]=0x001010c0 # wrong shift: not four-byte native table indexing
        self.assertEqual(find_switches((base,b"",w),base,base+30*4),[])
