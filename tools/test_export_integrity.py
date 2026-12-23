"""Diagnostic structural validator; run without Python optimization."""
from pathlib import Path

def validate(path):
    p=Path(path); nv=nt=nf=0; materials=set(); used=set()
    for line in (p/'mesh.mtl').read_text().splitlines():
        a=line.split()
        if a[0]=='newmtl': materials.add(a[1])
        if a[0]=='map_Kd':
            b=(p/a[1]).read_bytes(); w=int.from_bytes(b[12:14],'little'); h=int.from_bytes(b[14:16],'little')
            assert b[2]==2 and b[16]==24 and w*h>0 and len(b)==18+w*h*3
    for line in (p/'mesh.obj').read_text().splitlines():
        a=line.split()
        if a[0]=='v': nv+=1
        elif a[0]=='vt':
            nt+=1; assert all(0<=float(x)<=1 for x in a[1:])
        elif a[0]=='usemtl': used.add(a[1])
        elif a[0]=='f':
            nf+=1; assert len(a)==4
            for ref in a[1:]:
                v,*t=ref.split('/'); assert 1<=int(v)<=nv
                if t: assert 1<=int(t[0])<=nt
    assert used<=materials
    return nv,nt,nf

if __name__=='__main__':
    import argparse
    a=argparse.ArgumentParser(); a.add_argument('directory'); print(validate(a.parse_args().directory))
