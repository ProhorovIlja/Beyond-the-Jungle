"""Diagnostic polygon decoder; preserves unknown attributes and incomplete UVs."""
import struct
# size, vertex offsets, normal offsets, attribute offsets, UV offsets, CLUT/page
LAYOUTS = {
    0x0304: (16,(6,4,10),(8,),(12,),(),None),
    0x0305: (20,(6,4,10,8),(14,),(16,),(),None),
    0x0406: (20,(6,4,10),(8,14,12),(16,),(),None),
    0x0507: (24,(6,4,10),(8,),(),(15,14,13,12,19,18),(16,22)),
    0x0606: (28,(6,4,10),(8,14,12),(16,20,24),(),None),
    0x0609: (28,(6,4,10),(8,14,12),(),(19,18,17,16,23,22),(20,26)),
    0x0709: (28,(6,4,10,8),(14,),(),(17,16,19,18,21,20),(22,24)),
    0x0808: (36,(6,4,10,8),(14,12,18,16),(20,24,28,32),(),None),
    0x080c: (36,(6,4,10,8),(14,12,18,16),(),(23,22,21,20,27,26,25,24),(28,34)),
}
def decode(data, offset=0):
    if offset < 0 or offset+4 > len(data): raise ValueError('truncated header')
    tag = struct.unpack_from('<H',data,offset+2)[0]
    if tag == 0x0607:
        return dict(type=tag,size=4,vertices=(),normals=(),attributes=(),uv=(),clut=None,page=None,unhandled=True,raw_low_halfword=struct.unpack_from('<H',data,offset)[0])
    if tag not in LAYOUTS: raise ValueError(f'unsupported type {tag:04x}')
    size,v,n,c,u,t = LAYOUTS[tag]
    if offset+size > len(data): raise ValueError('truncated polygon')
    def h(i): return struct.unpack_from('<H',data,offset+i)[0]
    def w(i): return struct.unpack_from('<I',data,offset+i)[0]
    return dict(type=tag,size=size,vertices=tuple(map(h,v)),normals=tuple(map(h,n)),attributes=tuple(map(w,c)),uv=tuple((data[offset+a],data[offset+b]) for a,b in zip(u[::2],u[1::2])),clut=h(t[0]) if t else None,page=h(t[1]) if t else None)
