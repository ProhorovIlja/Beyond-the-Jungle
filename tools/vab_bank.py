"""Validate retail VAB header/body pairs and locate encoded samples."""
import struct

def samples(header, body):
    if len(header)<2592 or header[:4]!=b'pBAV':
        raise ValueError('Invalid VAB header')
    version, _, total = struct.unpack_from('<III',header,4)
    programs, tones, count = struct.unpack_from('<HHH',header,18)
    offset=2080+512*programs
    if version!=7 or programs>128 or count>255 or len(header)!=offset+512 or total!=len(header)+len(body):
        raise ValueError('Invalid retail VAB dimensions')
    sizes=struct.unpack_from('<256H',header,offset)
    if sizes[0] or any(sizes[count+1:]):
        raise ValueError('Unexpected sample table entries')
    result=[]
    pos=0
    for i,size in enumerate(sizes[1:count+1],1):
        length=size*8
        if not length or length%16 or pos+length>len(body):
            raise ValueError('Invalid sample extent')
        result.append(dict(index=i,offset=pos,bytes=length,blocks=length//16))
        pos+=length
    if pos!=len(body):
        raise ValueError('Unconsumed sample bytes')
    return result
