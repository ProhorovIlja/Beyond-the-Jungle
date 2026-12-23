"""Bounded IFF-style EXP chunk traversal; no asset interpretation."""
import struct

def chunks(data, start=0, end=None, depth=0):
    if end is None: end=len(data)
    if not 0 <= start <= end <= len(data) or depth > 64:
        raise ValueError('invalid bounds or nesting')
    while start < end:
        if end-start < 8: raise ValueError('truncated header')
        tag,size=struct.unpack_from('>4sI',data,start)
        a=start+8; b=a+size; nxt=b+(size&1)
        if nxt>end: raise ValueError('chunk exceeds parent')
        subtype=None
        if tag==b'FORM':
            if size<4: raise ValueError('missing FORM subtype')
            subtype=bytes(data[a:a+4])
        yield (depth,tag,subtype,a,b)
        if subtype is not None:
            yield from chunks(data,a+4,b,depth+1)
        start=nxt
