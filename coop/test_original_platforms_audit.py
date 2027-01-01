import unittest
from audit_original_platforms import audit_platforms, audit_campaign, PREFIX, EXTRA, STRIDE

class PlatformAuditTests(unittest.TestCase):
    def test_exact_native_prefix_and_suffix_not_region_stride(self):
        data=bytearray(PREFIX+EXTRA)
        off=35*STRIDE;data[off+960]=1;data[off+64]=3;data[off+928]=5
        data[PREFIX:]=bytes([255])*EXTRA
        r=audit_platforms(data)
        self.assertEqual(r['count'],1)
        self.assertEqual(r['types'],{3:1})
        self.assertEqual(r['motion_modes'],{5:1})
        self.assertEqual(r['type_motion'],[{'type':3,'mode':5,'count':1}])
        self.assertEqual(r['unreviewed_suffix_bytes'],EXTRA)
        self.assertEqual(len(r['suffix_sha256']),64)
    def test_reject_bad_count_and_size(self):
        data=bytearray(PREFIX);data[960]=33
        with self.assertRaises(ValueError):audit_platforms(data)
        with self.assertRaises(ValueError):audit_platforms(bytes(PREFIX-1))
    def test_exact_campaign_paths(self):
        class Disc:
            def __init__(self):self.paths=[]
            def read(self,path):
                self.paths.append(path);data=bytearray(PREFIX);data[960]=1;return data
        d=Disc();r=audit_campaign(d)
        self.assertEqual(r['total'],11)
        self.assertEqual(r['motion_modes'],{0:11})
        self.assertEqual(r['type_motion'],[{'type':0,'mode':0,'count':11}])
        self.assertEqual(d.paths[0],'PITFALL/LEVEL_01/GENERAL/PLATFORM.BIN')
        self.assertEqual(d.paths[-1],'PITFALL/LEVEL_11/GENERAL/PLATFORM.BIN')
