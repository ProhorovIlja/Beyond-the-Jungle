import argparse, hashlib, json, struct

def inventory(path):
    with open(path,'rb') as f:
        digest=hashlib.file_digest(f,'sha256').hexdigest()
        def read(lba,size):
            out=bytearray()
            for i in range((size+2047)//2048):
                f.seek((lba+i)*2352); s=f.read(2352)
                if len(s)!=2352 or s[15]!=2 or s[18]&32: raise ValueError('invalid Form1 sector')
                out.extend(s[24:2072])
            return out[:size]
        def extent(r): return struct.unpack_from('<I',r,2)[0],struct.unpack_from('<I',r,10)[0]
        def walk(cur,prefix='',ancestors=()):
            if cur in ancestors: raise ValueError('directory cycle')
            d=read(*cur); i=0
            while i<len(d):
                n=d[i]
                if not n: i=(i//2048+1)*2048; continue
                r=d[i:i+n]; i+=n
                name=r[33:33+r[32]].split(b';')[0]
                if name in (b'\0',b'\1'): continue
                p=prefix+name.decode('ascii')
                if r[25]&2: yield from walk(extent(r),p+'/',ancestors+(cur,))
                elif p.endswith('.EXE') or p=='SLUS_002.54': yield p,read(*extent(r))
        pvd=read(16,2048)
        if pvd[:7]!=b'\x01CD001\x01': raise ValueError('invalid PVD')
        images=[]
        for p,d in walk(extent(pvd[156:])):
            if d[:8]!=b'PS-X EXE' or len(d)<2048: raise ValueError(p+' invalid header')
            entry,load,size=struct.unpack_from('<I4xII',d,16)
            if size!=len(d)-2048 or not load<=entry<load+size or entry%4: raise ValueError(p+' invalid boundaries')
            images.append(dict(file=p,entry=hex(entry),load=hex(load),size=size,sha256=hashlib.sha256(d[2048:]).hexdigest()))
        return dict(schema='btj-executable-inventory-v1',disc_sha256=digest,images=sorted(images,key=lambda x:x['file']))

def main():
    p=argparse.ArgumentParser(); p.add_argument('disc'); p.add_argument('--expected'); a=p.parse_args(); actual=inventory(a.disc)
    if a.expected:
        with open(a.expected) as f: expected=json.load(f)
        expected['images'].sort(key=lambda x:x['file'])
        if actual!=expected: raise SystemExit('Inventory mismatch')
    print(json.dumps(actual,indent=2))
if __name__=='__main__': main()
