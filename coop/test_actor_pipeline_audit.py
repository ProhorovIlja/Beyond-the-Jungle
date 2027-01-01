import unittest
from audit_actor_pipeline import enclosing_large,wrapper_around,calls_to

def i(op,rs,rt,imm):return op<<26|rs<<21|rt<<16|(imm&65535)

class ActorPipelineAuditTest(unittest.TestCase):
    def test_native_collision_and_wrapper_are_distinct(self):
        base=0x80000000;w=[0]*100
        w[2]=i(35,28,2,100)
        w[3]=i(9,29,29,-24);w[4]=i(43,29,31,16)
        target=base+30*4;w[8]=(3<<26)|((target>>2)&0x3ffffff)
        w[11]=i(9,29,29,24);w[12]=0x03e00008
        w[30]=i(9,29,29,-1024);w[32]=i(43,29,31,1000)
        w[80]=0x03e00008;w[81]=i(9,29,29,1024)
        image=(base,b"",w)
        self.assertEqual(calls_to(base,w,target),[8])
        self.assertEqual(wrapper_around(image,8),(2,14))
        self.assertEqual(enclosing_large(image,base+45*4),(30,82,1024))
        w[81]=i(9,29,29,1000)
        self.assertIsNone(enclosing_large(image,base+45*4))
