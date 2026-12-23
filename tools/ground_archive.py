"""Diagnostic terrain block decoder; preserves unknown fields."""
import struct


def blocks(data):
    if len(data) not in (36*4880, 36*2568):
        raise ValueError('unsupported terrain archive size')
    stride = len(data)//36
    for index in range(36):
        b = memoryview(data)[index*stride:(index+1)*stride]
        vertices = tuple(struct.iter_unpack('<4h', b[:2312]))
        attributes = bytes(b[2312:2568])
        normals = tuple(struct.iter_unpack('<4h', b[2568:])) if stride == 4880 else None
        yield dict(index=index, vertices=vertices, attributes=attributes, normals=normals)
