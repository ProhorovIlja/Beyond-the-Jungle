#!/usr/bin/env python3
"""Identify original checkpoint commit and actor restore candidates.

Use the actual native root GP field, state1/timer128 and connected root
XYZ copies, not a level's display model/type number. Report addresses only.
"""
import argparse,json,sys
from pathlib import Path
from audit_overlay_anchors import CAMPAIGN,exe_words_bytes
from audit_actor_pipeline import audit_image as pipeline
from audit_platform_fall_paths import op,rs,rt,rd,imm,signed
from audit_native_pickup_dispatch import const

def absolute_store(w,start,end,value):
    for j in range(start,min(end,len(w))):
        q=w[j]
        if op(q)!=43 or rt(q)!=value:continue
        for k in range(j-1,max(start-1,j-4),-1):
            p=w[k]
            if op(p)==15 and rt(p)==rs(q):
                return ((imm(p)<<16)+signed(imm(q)))&0xffffffff
    return None

def checkpoint_commits(image,root_gp):
    base,_,w=image;out=[]
    for i,q in enumerate(w):
        if not const(q,1) or i+30>=len(w):continue
        if not any(op(n)==40 and rt(n)==rt(q) and imm(n)==0 for n in w[i+1:i+4]):continue
        roots=[j for j in range(i+1,i+15) if op(w[j])==35 and rs(w[j])==28 and signed(imm(w[j]))==root_gp]
        for j in roots:
            root=rt(w[j])
            timers=[k for k in range(i+1,j+15) if const(w[k],128)]
            if not any(any(op(v)==41 and rt(v)==rt(w[k]) and imm(v)==0 for v in w[k+1:k+5]) for k in timers):continue
            coordinates=[]
            for off in (24,28,32):
                loads=[k for k in range(j+1,j+28) if op(w[k])==35 and rs(w[k])==root and imm(w[k])==off]
                addresses=[(k,absolute_store(w,k+1,k+14,rt(w[k]))) for k in loads]
                addresses=[(k,addr) for k,addr in addresses if addr is not None]
                if not addresses:break
                coordinates.append(addresses[0])
            if len(coordinates)!=3:continue
            a=[v[1] for v in coordinates]
            if a[1]!=a[0]+4 or a[2]!=a[0]+8:continue
            out.append({"commit_pc":f"{base+i*4:08x}","root_load_pc":f"{base+j*4:08x}",
                        "coordinate_copy_pc":f"{base+coordinates[0][0]*4:08x}","snapshot_xyz":f"{a[0]:08x}"})
    return out

def restore_candidates(image):
    base,_,w=image;rows=[]
    for i,q in enumerate(w):
        if op(q)!=43 or imm(q)!=24:continue
        root=rs(q)
        y=[j for j in range(i+1,min(i+12,len(w))) if op(w[j])==43 and rs(w[j])==root and imm(w[j])==28]
        z=[j for j in range(i+1,min(i+18,len(w))) if op(w[j])==43 and rs(w[j])==root and imm(w[j])==32]
        if not y or not z or y[0]>=z[0]:continue
        h=[]
        for j in range(z[0]+1,min(z[0]+40,len(w))):
            if const(w[j],255):
                gp=[signed(imm(v)) for v in w[j+1:j+5] if op(v)==41 and rs(v)==28 and rt(v)==rt(w[j])]
                if len(set(gp))>=2:h.append((j,gp))
        if h:rows.append({"xyz_copy_pc":f"{base+i*4:08x}","health_reset_pc":f"{base+h[0][0]*4:08x}","health_gp_fields":h[0][1]})
    return rows

def audit(image):
    p=pipeline(image);roots={r["root_gp_offset"] for x in p.get("collision_candidates",[]) for r in x["wrappers"] if r["root_gp_offset"] is not None}
    c=checkpoint_commits(image,roots.pop()) if len(roots)==1 else []
    return {"checkpoint_commit_candidates":c,"actor_restore_candidates":restore_candidates(image)}

def main():
    a=argparse.ArgumentParser(description=__doc__);a.add_argument("--disc",type=Path,required=True);a.add_argument("--framework-tools",type=Path,required=True)
    opt=a.parse_args();sys.path.insert(0,str(opt.framework_tools.resolve()))
    from aot_overlay_pipeline import Disc
    d=Disc(opt.disc)
    print(json.dumps({"scope":"Static native checkpoint commit/snapshot and XYZ/HP restore candidates, not installed cross-overlay hooks.",
                      "overlays":{n:audit(exe_words_bytes(d.read(p),n)) for n,p in CAMPAIGN}},indent=2,sort_keys=True))
if __name__=="__main__":main()
