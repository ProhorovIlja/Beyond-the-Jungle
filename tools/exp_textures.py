"""Locate strictly bounded indexed TIM records inside EXP leaf chunks."""
import re
from exp_chunks import chunks
from tim import parse

SIGNATURE = re.compile(rb'\x10\x00\x00\x00[\x08\x09]\x00\x00\x00')

def textures(data):
    for depth, tag, subtype, start, end in chunks(data):
        if subtype is not None:
            continue
        for match in SIGNATURE.finditer(data, start, end):
            offset = match.start()
            try:
                mode, clut, image, size = parse(memoryview(data)[offset:end])
            except ValueError:
                continue
            if clut is None or any(x+w>1024 or y+h>512 for x,y,w,h,_ in (clut,image)):
                continue
            yield tag, offset, size, mode
