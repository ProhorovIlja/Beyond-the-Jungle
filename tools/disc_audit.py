"""Read-only PS1 single-track Mode 2/2352 disc inventory. No extracted assets written."""
import argparse, json, re, struct
from raw_disc import RawDisc
from disc_preflight import split_paths
from pathlib import Path

def audit(path):
    return audit_parts([path])

def audit_parts(paths):
    with RawDisc(paths) as disc:
        size = disc.size
        sectors = disc.sectors
        digest = disc.sha256()
        sector = disc.sector_payload
        def extent(lba,n):
            if lba<0 or n<0 or n>64*1024*1024 or lba+(n+2047)//2048>sectors: raise ValueError("Invalid extent")
            return b"".join(sector(lba+i) for i in range((n+2047)//2048))[:n]
        pvd=sector(16)
        if pvd[:7]!=b"\x01CD001\x01": raise ValueError("ISO9660 PVD not at sector 16")
        def record(r):
            if len(r)<34 or r[0]!=len(r) or 33+r[32]>len(r): raise ValueError("Invalid directory record")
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
                if i+length>len(data) or i%2048+length>2048: raise ValueError("Directory record crosses sector boundary")
                a,b,flags,name=record(data[i:i+length])
                i+=length
                if name in (b"\0",b"\1"): continue
                name=name.decode("ascii").split(";")[0]
                if not name or name in (".","..") or "/" in name or "\\" in name: raise ValueError("Invalid directory name")
                key=prefix+name
                if flags&128: raise ValueError("Multi-extent file unsupported")
                if flags&2: walk(a,b,key+"/",depth+1)
                else:
                    if key in entries: raise ValueError("Duplicate file path")
                    entries[key]={"lba":a,"bytes":b}
        walk(root[0],root[1])
        if "SYSTEM.CNF" not in entries: raise ValueError("SYSTEM.CNF missing")
        cnf=entries["SYSTEM.CNF"]
        config=extent(cnf["lba"],cnf["bytes"]).decode("ascii",errors="replace")
        match=re.search(r"(?im)^\s*BOOT\s*=\s*cdrom:\\?([^;\r\n]+)",config)
        if not match: raise ValueError("BOOT entry missing")
        boot=match.group(1).strip().replace("\\","/").upper()
        if boot not in entries: raise ValueError("Boot file missing")
        e=entries[boot]
        header=sector(e["lba"])
        if header[:8]!=b"PS-X EXE": raise ValueError("Invalid PS-X EXE signature")
        pc,gp,addr,length=struct.unpack_from("<4I",header,16)
        if length+2048>e["bytes"]: raise ValueError("Truncated executable")
        disc.verify_unchanged()
        return {"sha256":digest,"bytes":size,"sectors":sectors,"boot":boot,"entry_pc":hex(pc),"initial_gp":hex(gp),"load_address":hex(addr),"payload_bytes":length,"files":entries}

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    group = p.add_mutually_exclusive_group(required=True)
    group.add_argument("bin",type=Path,nargs="?")
    group.add_argument("--parts",type=Path,nargs="+")
    args=p.parse_args()
    try:
        result = audit_parts(split_paths(args.parts)) if args.parts is not None else audit(args.bin)
    except (OSError, ValueError) as error:
        p.exit(2, f"Disc audit failed: {error}\n")
    print(json.dumps(result,indent=2))
