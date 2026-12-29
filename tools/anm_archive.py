"""Structural ANM decoder; transform semantics remain unverified."""
import struct

def clips(data):
    pos = 0
    while pos < len(data):
        if len(data)-pos < 4:
            raise ValueError('truncated clip header')
        count, = struct.unpack_from('<I', data, pos)
        pos += 4
        if not 0 < count <= (len(data)-pos)//12:
            raise ValueError('invalid frame count')
        frames = []
        for i in range(count):
            if len(data)-pos < 4:
                raise ValueError('truncated frame header')
            index, n = struct.unpack_from('<HH', data, pos)
            pos += 4
            if index != i or not n or n > (len(data)-pos)//8:
                raise ValueError('invalid frame')
            end = pos+8*n
            frames.append(list(struct.iter_unpack('<hhhH', data[pos:end])))
            pos = end
        yield frames
