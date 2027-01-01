#!/usr/bin/env python3
"""Read-only native control/collision entrypoint inventory for actor projection."""
import argparse,json,sys
from pathlib import Path
from audit_overlay_anchors import CAMPAIGN,exe_words_bytes
from audit_forward_air import find_forward_takeoff,find_forward_landing
from audit_actor_projection import function_bounds
from audit_platform_fall_paths import op,rs,rt,imm,signed

def calls_to(base,w,target):
    return [i for i,q in enumerate(w) if op(q)==3 and
            (((base+i*4+4)&0xf0000000)|((q&0x3ffffff)<<2))==target]

def stack_depth(q):
    return -signed(imm(q)) if op(q)==9 and rs(q)==rt(q)==29 and signed(imm(q))<0 else 0

def enclosing_large(image,pc):
    base,_,w=image;k=(pc-base)//4
    for i in range(k,max(-1,k-0x3000),-1):
        depth=stack_depth(w[i])
        if depth<512 or not any(op(q)==43 and rs(q)==29 and rt(q)==31 for q in w[i+1:i+14]):continue
        for j in range(k+1,min(len(w)-1,i+0x4000)):
            restore=(9<<26|29<<21|29<<16|depth)
            if w[j]==0x03e00008 and restore in (w[j-1],w[j+1]):
                return i,j+2,depth
    return None

def wrapper_around(image,call):
    base,_,w=image
    for i in range(call,max(-1,call-40),-1):
        depth=stack_depth(w[i])
        if not 16<=depth<=256:continue
        if not any(op(q)==43 and rs(q)==29 and rt(q)==31 for q in w[i+1:i+7]):continue
        restore=9<<26|29<<21|29<<16|depth
        for j in range(call+1,min(len(w)-1,call+18)):
            if w[j]==0x03e00008 and restore in (w[j-1],w[j+1]):
                # Original wrappers commonly read root through GP before
                # stack allocation. Keep that real first instruction.
                start=i-1 if i and op(w[i-1])==35 and rs(w[i-1])==28 else i
                return start,j+2
    return None

def global_pointer_candidates(image):
    base,_,w=image;out=[]
    for j in range(len(w)-4):
        if op(w[j])!=15 or rt(w[j])!=28:continue
        for q in w[j+1:j+5]:
            if op(q) in (9,13) and rs(q)==rt(q)==28:
                v=((imm(w[j])<<16)+(signed(imm(q)) if op(q)==9 else imm(q)))&0xffffffff
                out.append({"init_pc":f"{base+j*4:08x}","gp":f"{v:08x}"});break
    return out

def pose_edge(image,bounds):
    base,_,w=image;lo,hi,_=bounds
    call=next((i for i in range(hi-1,max(lo,hi-120),-1) if op(w[i])==3),None)
    if call is None:return None
    target=((base+call*4+4)&0xf0000000)|((w[call]&0x3ffffff)<<2)
    tables=set()
    for j in range(max(lo,call-40),call):
        if op(w[j])!=15 or rt(w[j])!=4:continue
        for q in w[j+1:min(call,j+6)]:
            if op(q) in (9,13) and rs(q)==rt(q)==4:
                tables.add(((imm(w[j])<<16)+(signed(imm(q)) if op(q)==9 else imm(q)))&0xffffffff);break
    return {"call_site":f"{base+4*call:08x}","function_candidate":f"{target:08x}",
            "fixed_body_table_candidates":[f"{v:08x}" for v in sorted(tables)]}

def audit_image(image):
    base,_,w=image;tr=find_forward_takeoff(image)
    if len(tr)!=1:return {"status":"unresolved","global_pointer_candidates":global_pointer_candidates(image)}
    b=function_bounds(image,tr[0])
    if len(b)!=1:return {"status":"ambiguous_controller"}
    actor=base+b[0][0]*4
    out={"status":"candidate","actor_controller":f"{actor:08x}",
         "actor_call_sites":[f"{base+4*i:08x}" for i in calls_to(base,w,actor)],"collision_candidates":[],
         "global_pointer_candidates":global_pointer_candidates(image),"pose_edge":pose_edge(image,b[0])}
    seen=set()
    for land in find_forward_landing(image,tr):
        e=enclosing_large(image,int(land["current_floor_compare_pc"],16))
        if not e or e[0] in seen:continue
        seen.add(e[0]);entry=base+e[0]*4
        calls=calls_to(base,w,entry);wrap=[]
        for call in calls:
            r=wrapper_around(image,call)
            if r:
                a=base+r[0]*4
                root_offset=signed(imm(w[r[0]])) if op(w[r[0]])==35 and rs(w[r[0]])==28 else None
                gp=out["global_pointer_candidates"]
                root_slot=f"{int(gp[0]['gp'],16)+root_offset:08x}" if root_offset is not None and len(gp)==1 else None
                wrap.append({"entry":f"{a:08x}","native_collision_call":f"{base+call*4:08x}",
                             "caller_sites":[f"{base+4*i:08x}" for i in calls_to(base,w,a)],
                             "root_gp_offset":root_offset,"root_slot_candidate":root_slot})
        out["collision_candidates"].append({"entry":f"{entry:08x}","end":f"{base+e[1]*4:08x}",
            "stack_bytes":e[2],"direct_calls":[f"{base+i*4:08x}" for i in calls],"wrappers":wrap})
    return out

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--disc",type=Path,required=True)
    p.add_argument("--framework-tools",type=Path,required=True)
    a=p.parse_args();sys.path.insert(0,str(a.framework_tools.resolve()))
    from aot_overlay_pipeline import Disc
    d=Disc(a.disc)
    print(json.dumps({"scope":"Static candidates; actual native caller/projection ownership still requires live verification.",
        "overlays":{n:audit_image(exe_words_bytes(d.read(p),n)) for n,p in CAMPAIGN}},indent=2,sort_keys=True))
if __name__=="__main__":main()
