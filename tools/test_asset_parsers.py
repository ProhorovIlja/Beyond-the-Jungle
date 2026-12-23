import struct
import unittest
from exp_chunks import chunks
from exp_textures import textures
from tim import parse, decode_rgb
from pfm_stride import records

def chunk(tag, payload):
    return struct.pack('>4sI', tag, len(payload)) + payload + bytes(len(payload)%2)

def block(x,y,w,h,payload):
    return struct.pack('<I4H',12+len(payload),x,y,w,h)+payload

def texture(x=0):
    return struct.pack('<II',16,8)+block(x,0,16,1,struct.pack('<16H',31,*([0]*15)))+block(0,0,1,1,b'\0\0')

class AssetTests(unittest.TestCase):
    def test_nested_alignment(self):
        data=chunk(b'FORM',b'TERR'+chunk(b'HEAD',b'x')+chunk(b'BIN ',b'yz'))
        self.assertEqual([x[1] for x in chunks(data)],[b'FORM',b'HEAD',b'BIN '])
    def test_bad_chunks(self):
        for data in (b'x',chunk(b'FORM',b'x'),chunk(b'HEAD',b'x')[:-1],struct.pack('>4sI',b'BIN ',999)):
            with self.subTest(data=data), self.assertRaises(ValueError): list(chunks(data))
    def test_depth(self):
        data=chunk(b'HEAD',b'')
        for _ in range(66): data=chunk(b'FORM',b'TERR'+data)
        with self.assertRaises(ValueError): list(chunks(data))
    def test_rgb(self):
        self.assertEqual(decode_rgb(texture()),(4,1,bytes([255,0,0])*4))
    def test_tim_truncation(self):
        data=texture()
        for i in range(len(data)):
            with self.subTest(i=i), self.assertRaises(ValueError): parse(data[:i])
    def test_embedded(self):
        data=chunk(b'BIN ',b'x'+texture())
        self.assertEqual(list(textures(data)),[(b'BIN ',9,len(texture()),0)])
    def test_cross_boundary(self):
        self.assertEqual(list(textures(chunk(b'BIN ',texture()[:-2])+chunk(b'HEAD',b'\0\0'))),[])
    def test_vram(self):
        self.assertEqual(list(textures(chunk(b'BIN ',texture(1020)))),[])
    def test_pfm(self):
        data=struct.pack('<I6HhhhH',1,7,0,0,5,1,0,1,2,3,0)
        self.assertEqual(list(records(data))[0]['vertices'],[(1,2,3,0)])
        for bad in (data[:-1],data+b'x',struct.pack('<I',2)+data[4:]*2):
            with self.assertRaises(ValueError): list(records(bad))

if __name__=='__main__': unittest.main()
