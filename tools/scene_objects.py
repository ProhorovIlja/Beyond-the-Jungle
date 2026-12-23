"""Decode candidate object slots without imposing coordinate conventions."""
import struct

def objects(data):
    if len(data)!=36*868:
        raise ValueError('unexpected object archive size')
    for group in range(36):
        b=group*868
        count=data[b+864]
        if count>32 or data[b+864:b+868]!=bytes([count])*4:
            raise ValueError('invalid group count')
        for slot in range(count):
            flags=struct.unpack_from('<H',data,b+2*slot)[0]
            position=struct.unpack_from('<4i',data,b+96+16*slot)
            rotation=struct.unpack_from('<4H',data,b+608+8*slot)
            yield dict(group=group,slot=slot,mesh=data[b+64+slot],flags_raw=flags,position_raw=position,rotation_raw=rotation)
