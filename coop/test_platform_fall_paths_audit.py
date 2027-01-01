import struct
import unittest
from audit_platform_fall_paths import audit_drop_entries

def i(op,rs,rt,imm):return op<<26|rs<<21|rt<<16|(imm&65535)
def r(rs,rt,rd,fn):return rs<<21|rt<<16|rd<<11|fn

def image():
    base=0x80010000
    w=[0]*100
    j=4
    w[j-1:j+13]=[r(2,7,2,35),i(10,2,2,-128),i(4,2,0,30),0,
        i(35,28,3,0x1d0),i(15,0,1,0x8001),r(1,3,1,33),i(36,1,4,0x100),0,
        i(5,4,0,25),i(13,0,2,3),i(13,0,2,1),i(43,28,2,0x2b4),i(43,28,2,0x2b8)]
    b=bytearray(struct.pack("<100I",*w));b[0x100+33]=1
    return base,bytes(b),tuple(struct.unpack("<100I",b))

class DropAuditTest(unittest.TestCase):
    def test_connected_entry_and_action_class(self):
        rows=audit_drop_entries(image())
        self.assertEqual(len(rows),1)
        self.assertEqual(rows[0]["threshold_pc"],"80010010")
        self.assertEqual(rows[0]["fall_counter_gp_offsets"],[0x2b4,0x2b8])
    def test_reject_wrong_branch_or_action_class(self):
        base,b,w=image()
        x=list(w);x[5]=i(4,4,0,30)
        self.assertEqual(audit_drop_entries((base,b,x)),[])
        b=bytearray(b);b[0x100+33]=2
        self.assertEqual(audit_drop_entries((base,bytes(b),w)),[])
    def test_reject_wrong_counter_register_or_offset(self):
        base,b,w=image()
        x=list(w);x[16]=i(43,28,3,0x2b8)
        self.assertEqual(audit_drop_entries((base,b,x)),[])
