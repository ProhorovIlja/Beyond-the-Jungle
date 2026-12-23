"""Stride-based PFM mesh inventory; polygon payload remains opaque."""
import struct

def records(data):
    data = memoryview(data)
    if len(data)<4: raise ValueError('missing archive header')
    count, = struct.unpack_from('<I',data)
    if count>(len(data)-4)//12: raise ValueError('invalid count')
    p=4
    seen=set()
    for _ in range(count):
        if p+12>len(data): raise ValueError('truncated mesh header')
        ident,np,unknown,stride,nv,nn=struct.unpack_from('<6H',data,p)
        end=p+stride*4
        mid=p+12+nv*8
        tail=mid+nn*8
        if not p+12<=mid<=tail<=end<=len(data): raise ValueError('invalid mesh bounds')
        if ident in seen: raise ValueError('duplicate mesh identifier')
        seen.add(ident)
        yield dict(id=ident,offset=p,size=end-p,polygon_count_candidate=np,unknown=unknown,vertices=list(struct.iter_unpack('<hhhH',data[p+12:mid])),normals=list(struct.iter_unpack('<hhhH',data[mid:tail])),polygon_payload=data[tail:end])
        p=end
    if p!=len(data): raise ValueError('trailing bytes')
