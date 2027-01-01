#!/usr/bin/env python3
"""Read-only inventory of original actor controller contexts.

Find the native controller prologue before the separately identified forward
jump transition, the matched stack-frame epilogue, and direct GP accesses.
Direct writes are *candidates*, not an ownership allowlist. Indirect memory,
callee effects, globals and actual dynamic traces must be reviewed separately.
"""
import argparse,json,sys
from pathlib import Path
from audit_overlay_anchors import CAMPAIGN,exe_words_bytes
from audit_forward_air import find_forward_takeoff
from audit_platform_fall_paths import op,rs,rt,rd,imm,signed,gp_mem,r_is

LOAD={32:1,33:2,34:4,35:4,36:1,37:2,38:4,48:4,50:4}
STORE={40:1,41:2,42:4,43:4,46:4,56:4,58:4}

def function_bounds(image,transition):
    base,_,w=image
    anchor=(int(transition["frame_limit_pc"],16)-base)//4
    candidates=[]
    for i in range(max(0,anchor-0x3000),anchor-20):
        if not gp_mem(w[i],35) or not gp_mem(w[i+1],35):continue
        frame=w[i+2]
        if op(frame)!=9 or rs(frame)!=29 or rt(frame)!=29 or signed(imm(frame))>=-16:continue
        depth=-signed(imm(frame))
        if not any(gp_mem(q,35) for q in w[i+3:i+12]):continue
        if not any(op(q)==43 and rs(q)==29 and rt(q)==31 for q in w[i+3:i+12]):continue
        if not any(r_is(q,36) and {rs(q),rt(q)}=={rt(w[i]),rt(w[i+1])} for q in w[i+3:i+15]):continue
        for j in range(anchor+1,min(len(w)-2,i+0x4000)):
            if w[j]==0x03e00008 and (w[j-1]==(9<<26|29<<21|29<<16|depth) or w[j+1]==(9<<26|29<<21|29<<16|depth)):
                candidates.append((i,j+2,depth))
                break
    return candidates

def audit_image(image):
    base,_,w=image;tr=find_forward_takeoff(image)
    if len(tr)!=1:return {"status":"unresolved","transition_candidates":len(tr)}
    bounds=function_bounds(image,tr[0])
    if len(bounds)!=1:return {"status":"ambiguous","bounds_candidates":len(bounds)}
    lo,hi,depth=bounds[0];fields={};calls=set();indirect=0
    for i in range(lo,hi):
        a=w[i];kind=op(a)
        if kind in (LOAD|STORE) and rs(a)==28:
            k=signed(imm(a));row=fields.setdefault(k,{"gp_offset":k,"load_widths":set(),"store_widths":set(),"load_count":0,"store_count":0})
            access="load" if kind in LOAD else "store"
            row[access+"_widths"].add((LOAD if kind in LOAD else STORE)[kind]);row[access+"_count"]+=1
        if kind==3:calls.add(((base+i*4+4)&0xf0000000)|((a&0x3ffffff)<<2))
        if kind==0 and (a&63)==9:indirect+=1
    rows=[]
    for off,row in sorted(fields.items()):
        row["load_widths"]=sorted(row["load_widths"]);row["store_widths"]=sorted(row["store_widths"]);rows.append(row)
    return {"status":"candidate","entry":f"{base+lo*4:08x}","exclusive_end":f"{base+hi*4:08x}","frame_bytes":depth,
            "direct_gp_fields":rows,"direct_gp_store_fields":sum(bool(v["store_count"]) for v in rows),
            "direct_calls":[f"{x:08x}" for x in sorted(calls)],"indirect_calls":indirect,
            "forward_fall_state":tr[0]["forward_fall_state"],"state_gp":tr[0]["state_gp"],"frame_gp":tr[0]["frame_gp"]}

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--disc",type=Path,required=True)
    p.add_argument("--framework-tools",type=Path,required=True)
    a=p.parse_args();sys.path.insert(0,str(a.framework_tools.resolve()))
    from aot_overlay_pipeline import Disc
    d=Disc(a.disc)
    print(json.dumps({"scope":"Static candidate inventory, not runtime ownership or a production hook.",
                      "overlays":{n:audit_image(exe_words_bytes(d.read(p),n)) for n,p in CAMPAIGN}},indent=2,sort_keys=True))
if __name__=="__main__":main()
