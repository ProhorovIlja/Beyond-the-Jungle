"""Conservative OBJ exporter; raw coordinates, no materials or normals."""
import struct

def export(data, out):
    if len(data)<4: raise ValueError('short archive')
    count,=struct.unpack_from('<I',data)
    p=4; base=1; accepted=faces=0; rejected=[]
    for _ in range(count):
        if p+12>len(data): raise ValueError('short mesh header')
        ident,np,u,stride,nv,nn=struct.unpack_from('<6H',data,p)
        end=p+stride*4; q=p+12+8*(nv+nn)
        if not p+12<=q<=end<=len(data): raise ValueError('invalid mesh bounds')
        triangles=[]
        for j in range(np):
            if q+4>end: break
            kind=struct.unpack_from('<H',data,q+2)[0]
            if kind not in (0x304,0x406,0x507,0x609,0x606): break
            size=4+4*(kind>>8)
            if q+size>end: break
            v=tuple(struct.unpack_from('<H',data,q+i)[0] for i in (6,4,10))
            if max(v)>=nv: break
            triangles.append(v); q+=size
        if len(triangles)==np and q==end:
            out.write(f'o mesh_{ident}\n')
            for x,y,z,_ in struct.iter_unpack('<hhhH',data[p+12:p+12+8*nv]):
                out.write(f'v {x} {y} {z}\n')
            for a,b,c in triangles: out.write(f'f {base+a} {base+b} {base+c}\n')
            base+=nv; accepted+=1; faces+=len(triangles)
        else: rejected.append(ident)
        p=end
    if p!=len(data): raise ValueError('trailing archive data')
    return accepted,faces,rejected

if __name__=='__main__':
    import argparse
    from pathlib import Path
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('input',type=Path); parser.add_argument('output',type=Path)
    args=parser.parse_args()
    with args.output.open('x') as out: print(export(args.input.read_bytes(),out))
