import unittest
from audit_forward_air import find_forward_takeoff,find_forward_landing

def iw(op,rs,rt,imm):return op<<26|rs<<21|rt<<16|(imm&65535)
def reg(rs,rt,rd,fn):return rs<<21|rt<<16|rd<<11|fn

def image(words):return 0x80000000,b"",tuple(words+[0]*80)

def takeoff_image(state=51):
    # Synthetic instruction contracts; no original executable bytes.
    w=[0]*40
    w[2]=iw(43,28,2,100)
    w[3]=iw(10,2,2,9)
    w[4]=iw(5,2,0,20-5)
    w[8]=iw(35,28,4,300)
    w[9]=iw(13,0,3,state)
    w[10]=iw(43,28,3,104)
    w[11]=iw(13,0,3,1)
    w[12]=iw(43,28,3,320)
    w[13]=iw(43,28,3,324)
    w[17]=iw(9,4,4,-410)
    return w

class ForwardAirAuditTest(unittest.TestCase):
    def test_derives_relocated_state_and_counters(self):
        for state in (49,51):
            r=find_forward_takeoff(image(takeoff_image(state)))
            self.assertEqual(len(r),1)
            self.assertEqual(r[0]["forward_fall_state"],state)
            self.assertEqual(r[0]["base_gp"],300)
            self.assertEqual(r[0]["fall_counter_gp"],[320,324])
        w=takeoff_image();w[17]=iw(9,4,4,-409)
        self.assertFalse(find_forward_takeoff(image(w)))
    def test_landing_accepts_current_floor_register_and_actual_reset_value(self):
        takeoff=find_forward_takeoff(image(takeoff_image()))
        for reset in (0,-100):
            w=[0]*40
            w[4]=iw(35,28,2,300)
            # Terrain floor held in native saved register17.
            w[6]=reg(17,2,2,42)
            w[7]=iw(4,2,0,20)
            w[8]=iw(9,0,3,reset) if reset else 0
            w[10]=iw(43,28,3 if reset else 0,320)
            w[11]=iw(43,28,3 if reset else 0,324)
            w[12]=iw(43,28,17,300)
            r=find_forward_landing(image(w),takeoff)
            self.assertEqual(len(r),1)
            self.assertEqual(r[0]["landing_counter_reset"],reset)
            self.assertIsNone(r[0]["floor_gp"])
            self.assertEqual(r[0]["floor_register"],17)
            w[11]=iw(43,28,3 if reset else 0,328)
            self.assertFalse(find_forward_landing(image(w),takeoff))

if __name__=="__main__":unittest.main()
