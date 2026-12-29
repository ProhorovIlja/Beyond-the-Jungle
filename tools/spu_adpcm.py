"""Decode standard PS1 SPU ADPCM blocks; preserve raw loop flags."""
COEFFICIENTS = ((0,0),(60,0),(115,-52),(98,-55),(122,-60))


def decode(data):
    if not data or len(data) % 16:
        raise ValueError('Invalid SPU sample length')
    pcm = []
    flags = []
    prev = older = 0
    for offset in range(0, len(data), 16):
        block = data[offset:offset+16]
        predictor, shift = block[0] >> 4, block[0] & 15
        if predictor >= len(COEFFICIENTS) or shift > 12 or block[1] > 7:
            raise ValueError(f'Unsupported SPU header at {offset}')
        flags.append(block[1])
        a,b = COEFFICIENTS[predictor]
        for byte in block[2:]:
            for nibble in (byte & 15, byte >> 4):
                signed = nibble if nibble < 8 else nibble - 16
                value = ((signed << 12) >> shift) + ((prev*a + older*b + 32) >> 6)
                value = max(-32768,min(32767,value))
                older,prev = prev,value
                pcm.append(value)
    return pcm, flags
