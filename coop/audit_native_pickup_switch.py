#!/usr/bin/env python3
"""Identify actual original item dispatch tables and active type routes.

Each original type maps to a native handler address in that overlay; repeated
entries in a table are the same actual handler. Cross-overlay equivalence is
not inferred from type numbers, names, model colors or short code shapes.
"""
import argparse,json,struct,sys
from pathlib import Path
from audit_overlay_anchors import CAMPAIGN,exe_words_bytes
from audit_native_pickup_dispatch import audit as contacts
from audit_platform_fall_paths import op,rs,rt,rd,imm,signed

def find_switches(image,low,high):
    base,_,w=image;out=[]
    for i in range(max(0,(low-base)//4),min((high-base)//4,len(w)-9)):
        a,b,n,lui,add,lw,nop,jr,delay=w[i:i+9]
        count=imm(a)
        if op(a)!=11 or not 1<=count<=64 or op(b)!=4 or {rs(b),rt(b)}!={rt(a),0}:continue
        # Original overlays can calculate the scaled switch index in the
        # branch delay slot (instead of a preceding SLL with a NOP delay).
        if n!=0 and not(op(n)==0 and n&63==0 and ((n>>6)&31)==2 and rt(n)==rs(a) and rd(n) in (rs(add),rt(add))):continue
        if op(lui)!=15 or op(add)!=0 or add&63!=33 or rd(add)!=rt(lui) or rt(lui) not in (rs(add),rt(add)):continue
        if op(lw)!=35 or rs(lw)!=rt(lui) or nop!=0 or op(jr)!=0 or jr&63!=8 or rs(jr)!=rt(lw) or delay!=0:continue
        table=((imm(lui)<<16)+signed(imm(lw)))&0xffffffff
        if table<base or (table-base)%4 or table+4*count>base+len(w)*4:continue
        entries=w[(table-base)//4:(table-base)//4+count]
        if not all(base<=t<base+len(w)*4 and not ((t-base)&3) for t in entries):continue
        out.append((base+i*4,table,entries))
    return out

def analyze(image,types):
    base,_,w=image
    candidates=contacts(image)["semantic_connected_candidates"];unique={}
    for c in candidates:
        anchor=int(c["contact_pc"],16)
        grants=[int(x["pc"],16) for x in c["grants"]]
        for pc,table,entries in find_switches(image,anchor,min(grants)):
            if not all(x<len(entries) for x in types):continue
            if not all(pc<t<pc+0x4000 for t in entries):continue
            # At least one dataflow-identified native consumed/timer/stock
            # grant must be inside one of the original dispatch targets.
            if not any(t<=g<t+0x240 for t in entries for g in grants):continue
            unique[pc]=(table,entries)
    rows=[]
    for pc,(table,entries) in sorted(unique.items()):
        groups={}
        for i in sorted(types):
            groups.setdefault(entries[i],[]).append(i)
        rows.append({"dispatch_pc":f"{pc:08x}","table":f"{table:08x}","table_entries":len(entries),
                     "active_type_routes":[{"handler":f"{t:08x}","types":v} for t,v in sorted(groups.items())],
                     "active_distinct_handler_addresses":len(groups)})
    return {"active_types":sorted(types),"dispatch_candidates":rows,
            "status":"unique_candidate" if len(rows)==1 else "unresolved_or_ambiguous"}

def main():
    a=argparse.ArgumentParser(description=__doc__);a.add_argument("--disc",type=Path,required=True);a.add_argument("--framework-tools",type=Path,required=True)
    opt=a.parse_args();sys.path.insert(0,str(opt.framework_tools.resolve()))
    from aot_overlay_pipeline import Disc
    d=Disc(opt.disc);out={}
    for name,p in CAMPAIGN:
        if not name.startswith("level"):continue
        raw=d.read(p.rsplit("/",1)[0]+"/GENERAL/POWERUP.BIN")
        if len(raw)!=36*772:raise ValueError(name)
        types=set()
        for r in range(36):
            b=raw[r*772:(r+1)*772];n=b[768]
            if n>32:raise ValueError(name)
            types.update(v&127 for v in b[64:64+n])
        out[name]=analyze(exe_words_bytes(d.read(p),name),types)
    print(json.dumps({"scope":"Native item jump-table candidates, actual within-overlay same-handler groups; no cross-overlay equivalence or live coverage claim.","overlays":out},indent=2,sort_keys=True))
if __name__=="__main__":main()
