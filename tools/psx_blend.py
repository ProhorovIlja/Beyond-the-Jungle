"""Scalar RGB555 reference, without modulation, dithering or mask tests."""
def channel(back, front, mode):
    if mode == 0: return (back >> 1) + (front >> 1)
    if mode == 1: return min(31, back + front)
    if mode == 2: return max(0, back - front)
    if mode == 3: return min(31, back + (front >> 2))
    raise ValueError('invalid blend mode')

def textured_pixel(back, texel, semi, mode):
    if not 0 <= mode <= 3: raise ValueError('invalid blend mode')
    if not 0 <= back <= 65535 or not 0 <= texel <= 65535: raise ValueError('invalid color word')
    if texel == 0: return None
    if not semi or not texel & 0x8000: return texel & 0x7fff
    return sum(channel((back>>s)&31,(texel>>s)&31,mode)<<s for s in (0,5,10))
