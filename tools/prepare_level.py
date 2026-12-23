"""Direct main-level asset extraction from the USA Mode2/2352 disc."""
import argparse
import struct
from pathlib import Path
from pfm_stride import records
from pfm_textured import export

def load_level(image, level, include_scene=False, include_ground=False):
    if include_ground and not include_scene: raise ValueError('include_ground requires include_scene')
    if not 1 <= level <= 11: raise ValueError("level must be 1..11")
    with Path(image).open('rb') as f:
        def read(lba, size):
            out = bytearray()
            for i in range((size+2047)//2048):
                f.seek((lba+i)*2352)
                s=f.read(2352)
                if len(s)!=2352 or s[15]!=2 or s[18]&32:
                    raise ValueError('expected Mode2 Form1 sector')
                out.extend(s[24:2072])
            return bytes(out[:size])
        def entry(r):
            return struct.unpack_from('<I',r,2)[0],struct.unpack_from('<I',r,10)[0]
        p=read(16,2048)
        if p[:7]!=b'\x01CD001\x01': raise ValueError('missing ISO9660 PVD')
        root=entry(p[156:156+p[156]])
        def locate(path):
            current=root
            for name in path.split('/'):
                d=read(*current); i=0
                while i<len(d):
                    n=d[i]
                    if not n: i=(i//2048+1)*2048; continue
                    r=d[i:i+n]; i+=n
                    if r[33:33+r[32]].split(b';')[0]==name.encode():
                        current=entry(r); break
                else: raise ValueError('missing '+name)
            return read(*current)
        pfm=locate(f'PITFALL/LEVEL_{level:02}/DATA/3DPARTS.PFM')
        tex=locate(f'PITFALL/LEVEL_{level:02}/DATA2/LEVEL{level}.TEX')
        if include_scene:
            scene=locate(f'PITFALL/LEVEL_{level:02}/GENERAL/3DOBJ.BIN')
            if include_ground:
                ground=locate(f'PITFALL/LEVEL_{level:02}/GENERAL/GROUND.BIN')
                return pfm,tex,scene,ground
            return pfm,tex,scene
    return pfm,tex

def prepare(image, destination, mesh=8, level=1):
    pfm,tex=load_level(image,level)
    m=next((m for m in records(pfm) if m['id']==mesh),None)
    if m is None: raise ValueError('mesh not found')
    stats=export(struct.pack('<I',1)+pfm[m['offset']:m['offset']+m['size']],tex,destination)
    if stats.get('mesh')!=1: raise ValueError('unsupported mesh; inspect output directory')
    return stats

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('image'); p.add_argument('destination',nargs='?')
    p.add_argument('--level',type=int,default=1); p.add_argument('--mesh',type=int,default=8)
    p.add_argument('--list',action='store_true')
    a=p.parse_args()
    if a.list:
        pfm,_=load_level(a.image,a.level)
        for m in records(pfm):
            print(m['id'],m['polygon_count_candidate'],len(m['vertices']))
    else:
        if not a.destination: p.error('destination required unless --list')
        print(prepare(a.image,a.destination,a.mesh,a.level))
