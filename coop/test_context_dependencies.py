import unittest
from audit_context_dependencies import direct_gp_writes,root_loads

def i(op,rs,rt,imm):return op<<26|rs<<21|rt<<16|(imm&65535)
class NativeDependencyTest(unittest.TestCase):
    def test_exact_width_and_root_scope(self):
        base=0x80010000
        image=(base,b"",[i(40,28,2,0x27c),i(41,28,2,0x27e),i(43,28,2,0x290),
                         i(35,28,2,0x7f4),i(35,28,4,0x7f4),i(35,5,4,0x7f4),i(43,28,2,0x7f4)])
        self.assertEqual(direct_gp_writes(image,base,base+12),{0x27c:{1},0x27e:{2},0x290:{4}})
        self.assertEqual(root_loads(image,0x7f4,[(base,base+16)]),[base+16])
        with self.assertRaises(ValueError):direct_gp_writes(image,base-4,base+12)
