"""Experimental structural traversal; polygon payload semantics unknown."""
import struct

SIZES = {b'\x00\x00\x09\x06':28,b'\x00\x00\x07\x05':24,
         b'\x00\x00\x06\x04':20,b'\x00\x00\x04\x03':16}

def records(data):
    p=0
    def take(n):
        nonlocal p
        if n<0 or p+n>len(data): raise ValueError(f'truncated record at {p}')
        v=memoryview(data)[p:p+n];p+=n
        return v
    count,=struct.unpack('<I',take(4))
    if count>(len(data)-4)//12: raise ValueError('invalid mesh count')
    for i in range(count):
        start=p
        ident,np,u,v,nv,nn=struct.unpack('<6H',take(12))
        vertices=list(struct.iter_unpack('<hhhH',take(nv*8)))
        normals=list(struct.iter_unpack('<hhhH',take(nn*8)))
        polygons=[]
        for j in range(np):
            tag=bytes(take(4))
            if tag not in SIZES: raise ValueError(f'unknown tag {tag.hex()} at {p-4}, mesh {i}, polygon {j}')
            polygons.append((tag,take(SIZES[tag]-4)))
        yield dict(offset=start,id=ident,unknown=(u,v),vertices=vertices,normals=normals,polygons=polygons)
    if p!=len(data): raise ValueError(f'trailing bytes at {p}')
