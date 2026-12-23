"""Split combined OBJ into reusable local mesh resources, retaining shared materials."""
from pathlib import Path

def split_meshes(directory):
    p=Path(directory); out=p/'meshes'; out.mkdir(exist_ok=False)
    files={}; nv=nt=0; handle=None
    try:
        for line in (p/'mesh.obj').read_text().splitlines():
            a=line.split()
            if not a: continue
            if a[0]=='o':
                if handle: handle.close()
                ident=int(a[1].removeprefix('mesh_'))
                if ident in files: raise ValueError('duplicate mesh')
                path=out/f'mesh_{ident}.obj'; files[ident]=path.relative_to(p).as_posix()
                handle=path.open('w'); handle.write('mtllib ../mesh.mtl\n'+line+'\n'); vb,tb=nv,nt
            elif a[0]=='mtllib': continue
            elif handle is None: raise ValueError('missing object')
            elif a[0]=='v': nv+=1; handle.write(line+'\n')
            elif a[0]=='vt': nt+=1; handle.write(line+'\n')
            elif a[0]=='usemtl': handle.write(line+'\n')
            elif a[0]=='f':
                refs=[]
                for ref in a[1:]:
                    parts=ref.split('/'); v=int(parts[0])-vb
                    if not 1<=v<=nv-vb: raise ValueError('cross-object vertex')
                    if len(parts)==2:
                        t=int(parts[1])-tb
                        if not 1<=t<=nt-tb: raise ValueError('cross-object UV')
                        refs.append(f'{v}/{t}')
                    elif len(parts)==1: refs.append(str(v))
                    else: raise ValueError('unsupported face reference')
                handle.write('f '+' '.join(refs)+'\n')
            else: raise ValueError('unsupported OBJ directive')
    finally:
        if handle: handle.close()
    return files
