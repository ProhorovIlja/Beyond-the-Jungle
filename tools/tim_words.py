"""Lossless resolved RGB555/STP texels; little-endian 16-bit words."""
import struct
from tim import parse

def decode_words(data, palette=0):
    mode, clut, (_, _, w, h, pixels), _ = parse(data)
    if mode == 2:
        return w, h, bytes(pixels)
    if mode not in (0, 1):
        raise ValueError('not a 16-bit color-word texture')
    count = 16 if mode == 0 else 256
    if clut is None or palette < 0 or (palette+1)*count*2 > len(clut[4]):
        raise ValueError('missing palette')
    colors = [bytes(clut[4][i:i+2]) for i in range(palette*count*2,(palette+1)*count*2,2)]
    if mode == 0:
        return w*4, h, b''.join(colors[b&15]+colors[b>>4] for b in pixels)
    return w*2, h, b''.join(colors[b] for b in pixels)
