import unittest
from audit_actor_projection import function_bounds

def i(op,rs,rt,imm):return op<<26|rs<<21|rt<<16|(imm&65535)
def r(rs,rt,rd,fn):return rs<<21|rt<<16|rd<<11|fn

class ActorProjectionAuditTest(unittest.TestCase):
    def test_requires_matching_actual_prologue_and_epilogue(self):
        base=0x80000000;w=[0]*100
        w[3:9]=[i(35,28,2,100),i(35,28,3,200),i(9,29,29,-80),
                i(35,28,4,300),i(43,29,31,72),r(2,3,2,36)]
        w[60]=0x03e00008;w[61]=i(9,29,29,80)
        t={"frame_limit_pc":f"{base+30*4:08x}"}
        self.assertEqual(function_bounds((base,b"",w),t),[(3,62,80)])
        w[61]=i(9,29,29,76)
        self.assertFalse(function_bounds((base,b"",w),t))
