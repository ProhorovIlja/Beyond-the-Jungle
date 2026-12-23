"""Read-only PS1 single-track Mode 2/2352 disc inventory. No extracted assets written."""
import argparse, hashlib, json, re, struct
from pathlib import Path

def audit(path):
    size=path.stat().st_size
    if size % 2352: raise ValueError("Not a whole raw 2352-byte sector image")
    sectors=size//2352
    with path.open("rb") as f:
        digest=hashlib.file_digest(f,"sha256").hexdigest()
        def sector(lba):
            if not 0<=lba<sectors: raise ValueError("Sector outside image")
            f.seek(lba*2352)
            raw=f.read(2352)
            if raw[:12]!=b"\x00"+b"\xff"*10+b"\x00" or raw[15]!=2 or raw[16:20]!=raw[20:24] or raw[18]&32:
                raise ValueError(f"Unsupported data sector {lba}")
            return raw[24:2072]
        def extent(lba,n):
            if n>64*1024*1024 or lba+(n+2047)//2048>sectors: raise ValueError("Invalid extent")
            return b"".join(sector(lba+i) for i in range((n+2047)//2048))[:n]
        pvd=sector(16)
        if pvd[:7]!=b"\x01CD001\x01": raise ValueError("ISO9660 PVD not at sector 16")
        def record(r):
            if len(r)<34 or 33+r[32]>len(r): raise ValueError("Invalid directory record")
            return struct.unpack_from("<I",r,2)[0],struct.unpack_from("<I",r,10)[0],r[25],r[33:33+r[32]]
        root=record(pvd[156:156+pvd[156]])
        entries={}
        visited=set()
        def walk(lba,n,prefix="",depth=0):
            if depth>32 or (lba,n) in visited: raise ValueError("Directory cycle or depth limit")
            visited.add((lba,n))
            data=extent(lba,n)
            i=0
            while i<len(data):
                length=data[i]
                if not length:
                    i=(i//2048+1)*2048
                    continue
                a,b,flags,name=record(data[i:i+length])
                i+=length
                if name in (b"\0",b"\1"): continue
                name=name.decode("ascii").split(";")[0]
                key=prefix+name
                if flags&128: raise ValueError("Multi-extent file unsupported")
                if flags&2: walk(a,b,key+"/",depth+1)
                else: entries[key]={"lba":a,"bytes":b}
        walk(root[0],root[1])
        cnf=entries["SYSTEM.CNF"]
        config=extent(cnf["lba"],cnf["bytes"]).decode("ascii",errors="replace")
        match=re.search(r"(?im)^\s*BOOT\s*=\s*cdrom:\\?([^;\r\n]+)",config)
        if not match: raise ValueError("BOOT entry missing")
        boot=match.group(1).strip().replace("\\","/").upper()
        e=entries[boot]
        header=sector(e["lba"])
        if header[:8]!=b"PS-X EXE": raise ValueError("Invalid PS-X EXE signature")
        pc,gp,addr,length=struct.unpack_from("<4I",header,16)
        if length+2048>e["bytes"]: raise ValueError("Truncated executable")
        return {"sha256":digest,"bytes":size,"sectors":sectors,"boot":boot,"entry_pc":hex(pc),"initial_gp":hex(gp),"load_address":hex(addr),"payload_bytes":length,"files":entries}

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("bin",type=Path)
    args=p.parse_args()
    print(json.dumps(audit(args.bin),indent=2))
