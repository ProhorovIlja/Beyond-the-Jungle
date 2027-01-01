#!/usr/bin/env python3
"""Read the original locally owned PLATFORM.BIN table metadata, not asset exports.

Level01 native loader 0x800252B4..0x8002552C consumes exactly 36*964
bytes: 32 halfword scales/flags, 32 type bytes, 32 four-word positions,
32 eight-byte rotations, three 32-byte arrays and a count/padding word.
Some retail levels have an additional 8064-byte suffix. Do not divide raw
file length by 36 or assign semantics to that unreviewed suffix.
The raw motion/selector byte at offset928 is counted per type; values
for non-type0 slots are not assumed to describe moving-platform tracks.
"""
import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path
import sys

REGIONS=36
SLOTS=32
STRIDE=964
PREFIX=REGIONS*STRIDE
EXTRA=8064


def audit_platforms(data):
    if len(data) not in (PREFIX,PREFIX+EXTRA):
        raise ValueError(f"unexpected PLATFORM.BIN length {len(data)}")
    counts=[]; types=Counter(); modes=Counter(); type_modes=Counter(); digest=hashlib.sha256()
    for r in range(REGIONS):
        row=data[r*STRIDE:(r+1)*STRIDE]
        n=row[960]
        if n>SLOTS:
            raise ValueError(f"region {r}: invalid active platform count {n}")
        counts.append(n);digest.update(bytes([n]))
        for j in range(n):
            kind=row[64+j];mode=row[928+j];types[kind]+=1;modes[mode]+=1;type_modes[(kind,mode)]+=1
            digest.update(row[2*j:2*j+2]+bytes([kind])+row[96+16*j:112+16*j]+row[608+8*j:616+8*j]+
                          bytes([row[864+j],row[896+j],row[928+j]]))
    suffix=data[PREFIX:]
    return {"count":sum(counts),"counts":counts,"types":dict(sorted(types.items())),
            "motion_modes":dict(sorted(modes.items())),
            "type_motion":[{"type":t,"mode":m,"count":n} for (t,m),n in sorted(type_modes.items())],
            "active_census_sha256":digest.hexdigest(),"unreviewed_suffix_bytes":len(suffix),
            "suffix_sha256":hashlib.sha256(suffix).hexdigest() if suffix else None}


def audit_campaign(disc):
    rows=[]
    for i in range(1,12):
        x=audit_platforms(disc.read(f"PITFALL/LEVEL_{i:02}/GENERAL/PLATFORM.BIN"))
        rows.append(dict(level=i,**x))
    modes=Counter();type_modes=Counter()
    for x in rows:
        modes.update(x["motion_modes"])
        for v in x["type_motion"]:type_modes[(v["type"],v["mode"])]+=v["count"]
    return {"levels":rows,"total":sum(x["count"] for x in rows),
            "motion_modes":dict(sorted(modes.items())),
            "type_motion":[{"type":t,"mode":m,"count":n} for (t,m),n in sorted(type_modes.items())]}


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("table",type=Path,nargs="?")
    p.add_argument("--disc",type=Path)
    p.add_argument("--framework-tools",type=Path)
    a=p.parse_args()
    if bool(a.table)==bool(a.disc):p.error("provide exactly one raw table or --disc")
    if a.disc:
        if not a.framework_tools:p.error("--disc requires --framework-tools")
        sys.path.insert(0,str(a.framework_tools.resolve()))
        from aot_overlay_pipeline import Disc
        report=audit_campaign(Disc(a.disc))
    else:report=audit_platforms(a.table.read_bytes())
    print(json.dumps(report,indent=2))

if __name__=="__main__":main()
