import struct
import unittest
from audit_platform_fall_paths import audit_drop_entries,audit_phase_masks,audit_walk_drop_entries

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

    def test_walk_class2_threshold_and_counters(self):
        base=0x80010000;w=[0]*100;j=4
        w[j-1:j+12]=[r(2,7,2,35),i(10,2,2,-256),i(4,2,0,30),i(13,0,2,2),
            i(35,28,3,0x1d0),i(15,0,1,0x8001),r(1,3,1,33),i(36,1,4,0x100),0,
            i(5,4,2,25),i(13,0,2,1),i(43,28,2,0x2b4),i(43,28,2,0x2b8)]
        b=bytearray(struct.pack("<100I",*w));b[0x108]=2
        a=audit_walk_drop_entries((base,bytes(b),w))
        self.assertEqual(len(a),1)
        self.assertEqual(a[0]["state8_class"],2)
        self.assertEqual(a[0]["strict_drop_threshold"],256)
        w[j]=i(10,2,2,-128)
        self.assertFalse(audit_walk_drop_entries((base,bytes(b),w)))


class PhaseAuditTest(unittest.TestCase):
    def test_delay_slot_masks_are_not_reversed(self):
        w=[i(9,2,2,-4),i(11,2,2,2),i(5,2,0,2),
           i(12,3,2,63),i(12,3,2,127),i(5,16,0,4),i(40,5,2,0)]+[0]*10
        b=struct.pack(f"<{len(w)}I",*w)
        rows=audit_phase_masks((0x80010000,b,w))
        self.assertEqual(len(rows),1)
        self.assertEqual((rows[0]["mode4_5_period"],rows[0]["other_mode_period"]),(64,128))
        w[3],w[4]=w[4],w[3]
        self.assertEqual(audit_phase_masks((0x80010000,b,w)),[])
    def test_direct_store_variant(self):
        w=[i(9,2,2,-4),i(11,2,2,2),i(5,2,0,2),i(12,3,2,63),i(12,3,2,127),i(40,5,2,0)]+[0]*10
        b=struct.pack(f"<{len(w)}I",*w)
        self.assertEqual(audit_phase_masks((0x80010000,b,w))[0]["storage"],"direct")
