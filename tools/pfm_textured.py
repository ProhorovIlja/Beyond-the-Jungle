"""Experimental static indexed-TIM OBJ export; unresolved faces remain untextured."""
import struct
from pathlib import Path
from collections import defaultdict, Counter
from pfm_stride import records
from tex_archive import records as textures
from tim import parse, decode_rgb

def export(pfm, tex, destination):
    dest=Path(destination); dest.mkdir(parents=True,exist_ok=False)
    pal=defaultdict(list); images=[]
    for idx,(_,raw,_) in enumerate(textures(tex,True)):
        mode,c,im,_=parse(raw); images.append(raw)
        if c and mode in (0,1):
            x,y,w,h,_=c; step=16 if mode==0 else 256
            for yy in range(y,y+h):
                for xx in range(x,x+w-step+1,step):
                    if xx%16==0 and xx<1024 and yy<512 and ((yy-y)*w+xx-x)%step==0:
                        pal[(yy<<6)|(xx>>4)].append((idx,mode,im[:4],((yy-y)*w+xx-x)//step))
    stats=Counter(); used=set(); base=1; uvbase=1
    with (dest/'mesh.obj').open('w') as obj, (dest/'mesh.mtl').open('w') as mtl:
        obj.write('mtllib mesh.mtl\n'); mtl.write('newmtl unresolved\nKd 0.7 0.7 0.7\n')
        for m in records(pfm):
            d=m['polygon_payload']; p=0; rows=[]
            for j in range(m['polygon_count_candidate']):
                if p+4>len(d): break
                k=struct.unpack_from('<H',d,p+2)[0]; n=4+4*(k>>8)
                if k not in (0x304,0x406,0x507,0x609,0x606) or p+n>len(d): break
                v=tuple(struct.unpack_from('<H',d,p+x)[0] for x in (6,4,10))
                if max(v)>=len(m['vertices']): break
                hit=[]
                if k in (0x507,0x609):
                    o=p+(12 if k==0x507 else 16); cl=struct.unpack_from('<H',d,o+4)[0]; t=struct.unpack_from('<H',d,o+10)[0]
                    mode=(t>>7)&3; bx=(t&15)*64; by=((t>>4)&1)*256
                    pairs=[(d[o+a],d[o+b]) for a,b in ((3,2),(1,0),(7,6))]
                    for idx,md,(x,y,w,h),pi in pal[cl]:
                        if md!=mode: continue
                        f=4>>md; coords=[((bx-x)*f+u,by-y+v0) for u,v0 in pairs]
                        if all(0<=u<w*f and 0<=v0<h for u,v0 in coords):
                            hit.append((idx,pi,tuple(((u+.5)/(w*f),1-(v0+.5)/h) for u,v0 in coords)))
                rows.append((v,k,hit)); p+=n
            if len(rows)!=m['polygon_count_candidate'] or p!=len(d): stats['rejected_mesh']+=1; continue
            stats['mesh']+=1; obj.write(f"o mesh_{m['id']}\n")
            for x,y,z,_ in m['vertices']: obj.write(f'v {x} {y} {z}\n')
            for v,k,hit in rows:
                stats['faces']+=1
                if len(hit)==1:
                    idx,pi,uv=hit[0]; name=f'tex_{idx}_{pi}'
                    if name not in used:
                        w,h,rgb=decode_rgb(images[idx],pi)
                        # Portable uncompressed TGA, top-left origin, BGR pixels.
                        bgr=bytearray(rgb); bgr[0::3]=rgb[2::3]; bgr[2::3]=rgb[0::3]
                        (dest/(name+'.tga')).write_bytes(struct.pack('<BBBHHBHHHHBB',0,0,2,0,0,0,0,0,w,h,24,32)+bgr)
                        mtl.write(f'newmtl {name}\nKd 1 1 1\nmap_Kd {name}.tga\n'); used.add(name)
                    obj.write(f'usemtl {name}\n')
                    for u,v0 in uv: obj.write(f'vt {u:.9f} {v0:.9f}\n')
                    obj.write('f '+' '.join(f'{base+a}/{uvbase+b}' for b,a in enumerate(v))+'\n'); uvbase+=3; stats['textured']+=1
                else:
                    obj.write('usemtl unresolved\nf '+' '.join(str(base+a) for a in v)+'\n'); stats['unresolved' if k in (0x507,0x609) else 'other']+=1
            base+=len(m['vertices'])
    stats['materials']=len(used); return dict(stats)

if __name__=='__main__':
    import argparse
    p=argparse.ArgumentParser(description=__doc__); p.add_argument('pfm',type=Path); p.add_argument('tex',type=Path); p.add_argument('destination',type=Path); a=p.parse_args(); print(export(a.pfm.read_bytes(),a.tex.read_bytes(),a.destination))
