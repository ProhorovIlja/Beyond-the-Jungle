"""Strict PS1 TIM structural parser and RGB555 decoder; no dependencies."""
import struct

def parse(data):
    if len(data)<8: raise ValueError('short header')
    magic,flags=struct.unpack_from('<II',data)
    if magic!=16 or flags not in (0,1,2,3,8,9,10,11): raise ValueError('invalid TIM header')
    p=8
    def block():
        nonlocal p
        if p+12>len(data): raise ValueError('short block')
        n,x,y,w,h=struct.unpack_from('<I4H',data,p)
        if not w or not h or n!=12+2*w*h or p+n>len(data): raise ValueError('invalid block length')
        b=(x,y,w,h,memoryview(data)[p+12:p+n]);p+=n
        return b
    clut=block() if flags&8 else None
    image=block()
    return flags&3,clut,image,p

def rgb555(v):
    return tuple(((v>>s)&31)*255//31 for s in (0,5,10))

def decode_rgb(data,palette=0):
    mode,clut,(_,_,w,h,pixels),end=parse(data)
    out=bytearray()
    if mode in (0,1):
        count=16 if mode==0 else 256
        if clut is None or palette<0 or (palette+1)*count*2>len(clut[4]): raise ValueError('missing palette')
        colors=[rgb555(v) for v in struct.unpack_from('<'+'H'*count,clut[4],palette*count*2)]
        for b in pixels:
            if mode==0: out.extend(colors[b&15]);out.extend(colors[b>>4])
            else: out.extend(colors[b])
        width=w*(4 if mode==0 else 2)
    elif mode==2:
        width=w
        for (v,) in struct.iter_unpack('<H',pixels): out.extend(rgb555(v))
    else:
        width=w*2//3
        for y in range(h): out.extend(pixels[y*w*2:y*w*2+width*3])
    return width,h,bytes(out)
