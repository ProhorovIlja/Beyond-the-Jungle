"""Read sequential TIM records, with explicit opt-in geometry recovery."""
import struct
from tim import parse

def records(data, recover=False):
    p=0
    while p<len(data):
        if data[p:p+4]==bytes(4):
            p+=4
            continue
        try:
            *_,size=parse(data[p:])
            yield p,data[p:p+size],False
        except ValueError:
            if not recover or p+8>len(data): raise
            magic,flags=struct.unpack_from('<II',data,p)
            if magic!=16 or flags not in (8,9): raise
            q=p+8
            if q+12>len(data): raise
            q+=struct.unpack_from('<I',data,q)[0]
            if q+12>len(data): raise
            declared,x,y,w,h=struct.unpack_from('<I4H',data,q)
            expected=12+2*w*h
            end=q+expected
            if not 12<=declared<expected or end>len(data): raise
            nextpos=end
            while data[nextpos:nextpos+4]==bytes(4): nextpos+=4
            if nextpos!=len(data) and data[nextpos:nextpos+4]!=b'\x10\0\0\0': raise
            fixed=bytearray(data[p:end]);struct.pack_into('<I',fixed,q-p,expected)
            *_,size=parse(fixed)
            yield p,bytes(fixed),True
        p+=size
