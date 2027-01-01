#!/usr/bin/env python3
"""Read-only semantic candidates for original forward jump and landing order.

The retail main-level programs relocate their code and GP fields. Match
connected original MIPS branch/data contracts, never install a hook or claim
that candidates have been runtime-qualified. Output addresses and metadata.
"""
import argparse,json,sys
from pathlib import Path
from audit_overlay_anchors import CAMPAIGN,exe_words_bytes
from audit_platform_fall_paths import op,rs,rt,rd,imm,signed,gp_mem,r_is

def branch_target(word,index):
    return index+1+signed(imm(word))

def pc(base,index):return f"{base+4*index:08x}"

def find_forward_landing(image,takeoff):
    base,data,w=image;out=[]
    contracts={(v["base_gp"],tuple(v["fall_counter_gp"]),v["forward_fall_state"]) for v in takeoff}
    for dest in range(len(w)-24):
        x=w[dest]
        if not gp_mem(x,35):continue
        for base_gp,counters,state in contracts:
            if signed(imm(x))!=base_gp:continue
            for cmp_i in range(dest+1,dest+6):
                cmp=w[cmp_i];end=w[cmp_i+1]
                if not r_is(cmp,42) or rt(cmp)!=rt(x):continue
                if op(end)!=4 or rs(end)!=rd(cmp) or rt(end)!=0:continue
                # A floor register may be loaded alongside the base or
                # retained by an earlier native ground query. Do not invent
                # a GP offset when it is a saved native register.
                floor_reg=rs(cmp);floor_gp=None
                for q in w[dest+1:cmp_i]:
                    if gp_mem(q,35) and rt(q)==floor_reg:floor_gp=signed(imm(q))
                after=w[cmp_i+2:cmp_i+20]
                for n in range(len(after)-1):
                    a,b=after[n:n+2]
                    if not gp_mem(a,43) or not gp_mem(b,43) or rt(a)!=rt(b):continue
                    if (signed(imm(a)),signed(imm(b)))!=counters:continue
                    reset_reg=rt(a);reset_value=0 if reset_reg==0 else None
                    if reset_reg:
                        for q in reversed(after[:n]):
                            if op(q) in (9,13) and rs(q)==0 and rt(q)==reset_reg:
                                reset_value=signed(imm(q));break
                    if reset_value is None:continue
                    if not any(gp_mem(q,43) and signed(imm(q))==base_gp and rt(q)==floor_reg for q in after):continue
                    skip=[]
                    for i in range(max(0,dest-45),dest-1):
                        tag=w[i]
                        if op(tag)!=13 or rs(tag)!=0 or imm(tag)!=state:continue
                        for j in range(i+1,min(i+5,dest)):
                            q=w[j]
                            if op(q)==4 and rt(tag) in (rs(q),rt(q)) and branch_target(q,j)==dest:
                                skip.append(pc(base,i))
                    out.append({"forward_fall_state":state,"current_floor_compare_pc":pc(base,dest),
                                "base_gp":base_gp,"floor_gp":floor_gp,"floor_register":floor_reg,
                                "fall_counter_gp":list(counters),"landing_counter_reset":reset_value,
                                "direct_forward_skip_candidates":sorted(set(skip))})
    return out

def find_forward_takeoff(image):
    base,data,w=image;out=[]
    for i in range(1,len(w)-40):
        check=w[i];store=w[i-1];branch=w[i+1]
        if op(check)!=10 or imm(check)!=9 or not gp_mem(store,43) or rt(store)!=rs(check):continue
        if op(branch)!=5 or rt(branch)!=0 or rs(branch)!=rt(check):continue
        dest=branch_target(branch,i+1)
        if not i+3<dest<i+50:continue
        # Nine-frame forward takeoff -> state49, two adjacent counters1,
        # and a -410 vertical adjustment in the actual transition.
        hits=[]
        for j in range(i+3,dest-5):
            tag,st,one,c1,c2=w[j:j+5]
            if op(tag)!=13 or rs(tag)!=0 or not 32<=imm(tag)<=96 or not gp_mem(st,43) or rt(st)!=rt(tag):continue
            if op(one)!=13 or rs(one)!=0 or imm(one)!=1 or not gp_mem(c1,43) or not gp_mem(c2,43):continue
            if rt(c1)!=rt(one) or rt(c2)!=rt(one) or signed(imm(c2))-signed(imm(c1))!=4:continue
            if not any(op(q)==9 and signed(imm(q))==-410 for q in w[j+5:min(dest+1,j+15)]):continue
            hits.append((j,st,c1,c2))
        if len(hits)!=1:continue
        j,st,c1,c2=hits[0]
        if not gp_mem(w[j-1],35):continue
        # An original state1 steering branch multiplies the native trig
        # result by 16 then shifts12; count only nearby paired guest calls.
        # This is an instruction-shape candidate census, not proof of each
        # direction or executable identity.
        calls=[]
        for k in range(i+3,j):
            if op(w[k])==3:calls.append(((base+k*4+4)&0xf0000000)|((w[k]&0x3ffffff)<<2))
        pairs=[]
        if len(set(calls))==2:
            for k in range(dest,min(dest+340,len(w)-18)):
                if op(w[k])!=3:continue
                target=((base+k*4+4)&0xf0000000)|((w[k]&0x3ffffff)<<2)
                if target not in calls:continue
                # Read only normal original multiply/shift block.
                if any(op(q)==0 and (q&63)==0 and ((q>>6)&31)==4 for q in w[k+1:k+12]) and any(op(q)==0 and (q&63)==3 and ((q>>6)&31)==12 for q in w[k+1:k+12]):
                    pairs.append(k)
        out.append({"frame_limit_pc":pc(base,i),"continue_pc":pc(base,dest),"forward_fall_state":imm(w[j]),"forward_fall_transition_pc":pc(base,j),
                    "frame_gp":signed(imm(store)),"state_gp":signed(imm(st)),"base_gp":signed(imm(w[j-1])),
                    "fall_counter_gp":[signed(imm(c1)),signed(imm(c2))],
                    "nearby_16unit_trig_call_candidates":[pc(base,k) for k in pairs]})
    return out

def audit(disc):
    out={}
    for name,path in CAMPAIGN:
        image=exe_words_bytes(disc.read(path),name)
        takeoff=find_forward_takeoff(image)
        out[name]={"forward_takeoff":takeoff,"forward_landing":find_forward_landing(image,takeoff)}
    return {"scope":"Static semantic candidates only; not installed hooks or runtime coverage.","overlays":out}

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--disc",type=Path,required=True)
    p.add_argument("--framework-tools",type=Path,required=True)
    a=p.parse_args()
    sys.path.insert(0,str(a.framework_tools.resolve()))
    from aot_overlay_pipeline import Disc
    print(json.dumps(audit(Disc(a.disc)),indent=2,sort_keys=True))

if __name__=="__main__":main()
