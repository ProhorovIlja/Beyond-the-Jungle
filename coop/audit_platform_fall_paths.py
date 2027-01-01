#!/usr/bin/env python3
"""Read-only semantic candidates for the original ground-drop entry.

Exact instruction hashes do not relocate across the retail overlays. This
audit matches connected MIPS register/branch contracts for the -128 drop,
the original action-class lookup, and initialization of the two consecutive
fall counters. It reports addresses and classification metadata only.
Candidates are not installed hooks or proof of original runtime behavior.
"""
import argparse
import json
from pathlib import Path
import sys
from audit_overlay_anchors import CAMPAIGN, exe_words_bytes

GP=28

def op(w):return w>>26
def rs(w):return (w>>21)&31
def rt(w):return (w>>16)&31
def rd(w):return (w>>11)&31
def imm(w):return w&65535
def signed(v):return v-65536 if v>=32768 else v

def r_is(w,fn):return op(w)==0 and (w&63)==fn and ((w>>6)&31)==0

def gp_mem(w,opcode):return op(w)==opcode and rs(w)==GP

def branch_zero(w,opcode,reg,j,n):
    return op(w)==opcode and rs(w)==reg and rt(w)==0 and 0<=j+1+signed(imm(w))<n

def const(w,value):return op(w)==13 and rs(w)==0 and imm(w)==value and rt(w)!=0

def audit_drop_entries(image):
    base,data,w=image
    results=[]
    for j in range(1,len(w)-14):
        threshold=w[j]
        if op(threshold)!=10 or imm(threshold)!=0xff80 or not r_is(w[j-1],35) or rd(w[j-1])!=rs(threshold):continue
        if not branch_zero(w[j+1],4,rt(threshold),j+1,len(w)) or w[j+2]!=0:continue
        state,lui,add,load,delay,bne,c3,c1,store1,store2=w[j+3:j+13]
        if not gp_mem(state,35) or op(lui)!=15 or rs(lui)!=0 or rt(lui)==0:continue
        table_reg=rt(lui);state_reg=rt(state)
        if not r_is(add,33) or rd(add)!=table_reg or {rs(add),rt(add)}!={table_reg,state_reg}:continue
        if op(load)!=36 or rs(load)!=table_reg or delay!=0 or not branch_zero(bne,5,rt(load),j+8,len(w)):continue
        if not const(c3,3) or not const(c1,1) or not gp_mem(store1,43) or not gp_mem(store2,43):continue
        if rt(store1)!=rt(c1) or rt(store2)!=rt(c1) or signed(imm(store2))-signed(imm(store1))!=4:continue
        table=((imm(lui)<<16)+signed(imm(load)))&0xffffffff
        off=table-base
        if not 0<=off<=len(data)-34 or data[off]!=0 or data[off+33]!=1:continue
        results.append({"threshold_pc":f"{base+j*4:08x}","state_gp_offset":signed(imm(state)),
                        "fall_counter_gp_offsets":[signed(imm(store1)),signed(imm(store2))],
                        "action_class_table":f"{table:08x}","idle_class":0,"ledge_fall_class":1})
    return results

def audit_walk_drop_entries(image):
    """Match original class2 strict -256 support loss, not idle -128.
    The connected class-table lookup and consecutive counter stores prove
    the candidate's semantics; actual runtime installation is separate.
    """
    base,data,w=image;results=[]
    for j in range(1,len(w)-12):
        threshold=w[j]
        if op(threshold)!=10 or imm(threshold)!=0xff00 or not r_is(w[j-1],35) or rd(w[j-1])!=rs(threshold):continue
        if not branch_zero(w[j+1],4,rt(threshold),j+1,len(w)) or not const(w[j+2],2):continue
        state,lui,add,load,delay,bne,c1,store1,store2=w[j+3:j+12]
        if not gp_mem(state,35) or op(lui)!=15 or rs(lui)!=0 or rt(lui)==0:continue
        table_reg=rt(lui);state_reg=rt(state)
        if not r_is(add,33) or rd(add)!=table_reg or {rs(add),rt(add)}!={table_reg,state_reg}:continue
        if op(load)!=36 or rs(load)!=table_reg or delay!=0 or op(bne)!=5:continue
        if {rs(bne),rt(bne)}!={rt(load),rt(w[j+2])}:continue
        if not const(c1,1) or not gp_mem(store1,43) or not gp_mem(store2,43):continue
        if rt(store1)!=rt(c1) or rt(store2)!=rt(c1) or signed(imm(store2))-signed(imm(store1))!=4:continue
        table=((imm(lui)<<16)+signed(imm(load)))&0xffffffff
        off=table-base
        if not 0<=off<=len(data)-34 or data[off]!=0:continue
        results.append({"threshold_pc":f"{base+j*4:08x}","state_gp_offset":signed(imm(state)),
                        "fall_counter_gp_offsets":[signed(imm(store1)),signed(imm(store2))],
                        "action_class_table":f"{table:08x}","walk_action_class":2,
                        "state8_class":data[off+8],"strict_drop_threshold":256})
    return results


def audit_phase_masks(image):
    """Reviewable native branch-delay mask candidates, not universal mode rules.

    The conditional branch deliberately executes mask63 in its delay
    slot. If mode is not4/5 it falls through to mask127 before the store.
    Accept both the direct byte store and branch-delay byte store variants.
    """
    base,data,w=image
    results=[]
    for j in range(len(w)-6):
        sub,cmp,branch,delay,fallthrough,following,nextword=w[j:j+7]
        if op(sub)!=9 or imm(sub)!=0xfffc or op(cmp)!=11 or imm(cmp)!=2 or rs(cmp)!=rt(sub):continue
        if not branch_zero(branch,5,rt(cmp),j+2,len(w)) or signed(imm(branch))!=2:continue
        if op(delay)!=12 or imm(delay)!=63 or op(fallthrough)!=12 or imm(fallthrough)!=127:continue
        if rs(delay)!=rs(fallthrough) or rt(delay)!=rt(fallthrough):continue
        store=following if op(following)==40 else nextword if op(following) in (4,5) else 0
        if op(store)!=40 or rt(store)!=rt(delay):continue
        results.append({"pc":f"{base+j*4:08x}","mode4_5_period":64,"other_mode_period":128,
                        "storage":"direct" if op(following)==40 else "branch_delay"})
    return results

def audit_campaign(disc):
    out={}
    for name,path in CAMPAIGN:
        image=exe_words_bytes(disc.read(path),path)
        r=audit_drop_entries(image);phases=audit_phase_masks(image);walk=audit_walk_drop_entries(image)
        out[name]={"candidates":len(r),"entries":r,"phase_mask_candidates":len(phases),"phases":phases,
                   "walk_drop_candidates":len(walk),"walk_drop_entries":walk}
    return out

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--disc",type=Path,required=True)
    p.add_argument("--framework-tools",type=Path,required=True)
    a=p.parse_args()
    sys.path.insert(0,str(a.framework_tools.resolve()))
    from aot_overlay_pipeline import Disc
    print(json.dumps(audit_campaign(Disc(a.disc)),indent=2,sort_keys=True))

if __name__=="__main__":main()
