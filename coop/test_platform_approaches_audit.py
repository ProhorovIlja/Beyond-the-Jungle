import unittest
from audit_platform_approaches import region_at, triangle_estimate, platform_rows
import struct

class PlatformApproachAuditTest(unittest.TestCase):
    def test_region_edges(self):
        self.assertEqual(region_at(-33632,21584),24)
        self.assertEqual(region_at(-32192,20232),25)
        self.assertIsNone(region_at(49152,0))

    def test_flat_and_steep_triangles(self):
        self.assertEqual(triangle_estimate((512,256),[(1024,0,0),(0,0,0),(1024,0,1024)]),(0,-4096))
        self.assertIsNone(triangle_estimate((-1,256),[(1024,0,0),(0,0,0),(1024,0,1024)]))
        self.assertIsNone(triangle_estimate((512,256),[(1024,2000,0),(0,0,0),(1024,2000,1024)]))
        self.assertIsNone(triangle_estimate((0,0),[(0,0,0),(0,0,0),(0,0,0)]))

    def test_platform_mode_and_bounds(self):
        data=bytearray(36*964)
        data[960]=1;data[928]=3
        struct.pack_into('<iii',data,96,-10,20,30)
        self.assertEqual(list(platform_rows(data)),[(0,0,3,-10,20,30)])
        data[960]=33
        with self.assertRaises(ValueError):list(platform_rows(data))

if __name__=='__main__':unittest.main()
