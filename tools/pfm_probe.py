"""Experimental first-record PFM probe, not a complete mesh parser."""
import struct, math

def probe(data):
    if len(data)<16: raise ValueError('truncated header')
    count,*fields=struct.unpack_from('<I6H',data)
    nv,nn=fields[-2:]
    end=16+8*(nv+nn)
    if not count or not nv or not nn or end>len(data): raise ValueError('invalid candidate vector extent')
    vectors=[v[:3] for v in struct.iter_unpack('<hhhH',data[16:end])]
    normals=vectors[nv:]
    lengths=[math.sqrt(sum(c*c for c in v)) for v in normals]
    return {'archive_count_candidate':count,'vertex_count_candidate':nv,'normal_count_candidate':nn,'normal_length_range':(min(lengths),max(lengths)),'next_offset':end,'vertices':vectors[:nv],'normals':normals}
