import struct
import unittest
from psx_flow import trace

class FlowTest(unittest.TestCase):
    def run_words(self, *words):
        h = bytearray(2048)
        h[:8] = b'PS-X EXE'
        struct.pack_into('<4I', h, 16, 0x80010000, 0, 0x80010000, 4*len(words))
        return trace(h + struct.pack('<'+'I'*len(words), *words))
    def test_jump_skips_data(self):
        r = self.run_words(0x08004003, 0, 0x0c004000, 0x03e00008, 0)
        self.assertEqual(r['reachable_instruction_addresses'], 4)
        self.assertEqual(r['direct_call_sites'], 0)
        self.assertEqual(r['delay_slots'], 2)
    def test_call_and_return(self):
        r = self.run_words(0x0c004004, 0, 0x03e00008, 0, 0x03e00008, 0)
        self.assertEqual(r['reachable_instruction_addresses'], 6)
        self.assertEqual(r['direct_call_sites'], 1)
    def test_conditional_branch(self):
        r = self.run_words(0x14200002, 0, 0, 0x03e00008, 0)
        self.assertEqual(r['reachable_instruction_addresses'], 5)
    def test_indirect_classification(self):
        r = self.run_words(0x0120f809, 0, 0x03e00008, 0)
        self.assertEqual(r['indirect_calls'], 1)
        self.assertEqual(r['return_candidates'], 1)
        self.assertEqual(r['indirect_jumps'], 0)
    def test_indirect_jump(self):
        r = self.run_words(0x01200008, 0)
        self.assertEqual(r['indirect_jumps'], 1)
        self.assertEqual(r['return_candidates'], 0)
