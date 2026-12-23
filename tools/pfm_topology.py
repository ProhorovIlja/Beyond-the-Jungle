"""Experimental triangle topology, without material or winding conversion."""
import struct

NORMAL_OFFSETS = {0x0304:(8,),0x0406:(8,14,12),0x0507:(8,),0x0609:(8,14,12),0x0606:(8,14,12)}

def triangle(record, vertex_count, normal_count):
    if len(record)<4:
        raise ValueError("short polygon")
    kind=struct.unpack_from("<H",record,2)[0]
    if kind not in NORMAL_OFFSETS or len(record)!=4+4*(kind>>8):
        raise ValueError("unsupported polygon layout")
    vertices=tuple(struct.unpack_from("<H",record,i)[0] for i in (6,4,10))
    normals=tuple(struct.unpack_from("<H",record,i)[0] for i in NORMAL_OFFSETS[kind])
    if any(i>=vertex_count for i in vertices):
        raise ValueError("vertex index out of bounds")
    if any(i>=normal_count for i in normals):
        raise ValueError("normal index out of bounds")
    return vertices,normals
