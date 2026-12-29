"""Read retail Pitfall SEP sequence records without interpreting events."""
import struct


def records(data):
    if len(data) < 6 or data[:6] != b'pQES\0\0':
        raise ValueError('Invalid SEP header')
    pos = 6
    result = []
    while pos < len(data):
        if len(data)-pos < 13:
            raise ValueError('Truncated sequence header')
        index, resolution, tempo, numerator, denominator, size = struct.unpack_from('>HH3sBBI', data, pos)
        pos += 13
        if index != len(result) or not resolution or not size or size > len(data)-pos:
            raise ValueError('Invalid sequence record')
        result.append(dict(index=index, resolution=resolution, tempo=int.from_bytes(tempo,'big'), numerator=numerator, denominator=denominator, events=data[pos:pos+size]))
        pos += size
    if not result:
        raise ValueError('Empty SEP archive')
    return result
