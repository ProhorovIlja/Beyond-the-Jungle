#!/usr/bin/env python3
"""Locate original stock/life pickup contact/commit candidates by instruction
shape. Only metadata: no extracted executable bytes or new gameplay logic.
Different overlay layouts may require additional investigation.
"""
import argparse,json,sys
from pathlib import Path
from audit_overlay_anchors import CAMPAIGN,exe_words_bytes
from audit_platform_fall_paths import op,rs,rt,imm,signed
from audit_actor_pipeline import audit_image as pipeline

# The original code's region/slot indexing, actual root load, and original
# position access share these stable instruction forms in Level01. Match
# exact operand forms, but do not assume overlay-specific GP/absolute offsets.
CONTACT=((0xffff0000,0x8fa90000),(0xffff0000,0x8f840000),
         (0xffffffff,0x00091240),(0xffffffff,0x02e28021),
         (0xffffffff,0x8c820018),(0xffff0000,0x3c010000),
         (0xffffffff,0x00300821),(0xffff0000,0x8c270000),
         (0xffffffff,0),(0xffffffff,0x00471023),(0xffffffff,0x00420018))
STOCK=((0xffffffff,0x34020002),(0xffffffff,0xa2a20000),(0xffff0000,0x8f830000),
       (0xffffffff,0x34020064),(0xffffffff,0xa6c20000),
       (0xffff0000,0x24630000),(0xffff0000,0xaf830000),
       (0xfc000000,0x08000000),(0xffffffff,0x26d60002))
LIFE=((0xffffffff,0x34020002),(0xffffffff,0xa2a20000),(0xffff0000,0x93820000),
      (0xffffffff,0x34030064),(0xffffffff,0xa6c30000),(0xffffffff,0x24420001),
      (0xffff0000,0xa3820000),(0xffffffff,0x304200ff),(0xffffffff,0x2c420064))

def matches(w,pattern):
    return [i for i in range(len(w)-len(pattern)+1) if all(w[i+j]&m==v for j,(m,v) in enumerate(pattern))]

def const(q,n):return op(q) in (9,13) and rs(q)==0 and imm(q)==n
def related_grants(w):
    """Reg-agnostic exact dataflow: consumed byte, timer100 half and GP
    increment. Heuristics are conservative candidates, not an installed hook."""
    out=[]
    for i,q in enumerate(w):
        if not const(q,2):continue
        state_reg=rt(q)
        if not any(op(v)==40 and rt(v)==state_reg and imm(v)==0 for v in w[i+1:i+5]):continue
        span=w[i+1:i+19]
        timers=[j for j,v in enumerate(span) if const(v,100)]
        if not any(any(op(v)==41 and rt(v)==rt(span[j]) and imm(v)==0 for v in span[j+1:j+5]) for j in timers):continue
        for j,v in enumerate(span):
            kind=op(v)
            if kind not in (35,36,33,37) or rs(v)!=28:continue
            reg=rt(v);off=imm(v);store=43 if kind==35 else 40 if kind==36 else 41
            for k,t in enumerate(span[j+1:j+8],j+1):
                if op(t)!=9 or rs(t)!=reg or imm(t) not in (1,5):continue
                if kind!=35 and imm(t)!=1:continue
                if any(op(u)==store and rs(u)==28 and rt(u)==rt(t) and imm(u)==off for u in span[k+1:k+5]):
                    out.append((i,"stock" if kind==35 else "life",imm(t),signed(off)));break
    return sorted(set(out))
def root_contacts(w,offset):
    out=[]
    for i,q in enumerate(w):
        if op(q)!=35 or rs(q)!=28 or signed(imm(q))!=offset:continue
        reg=rt(q);span=w[i+1:i+45]
        found=[next((j for j,v in enumerate(span) if op(v)==35 and rs(v)==reg and imm(v)==o),None) for o in (24,32,28)]
        if found[0] is not None and found[0]<8 and all(x is not None for x in found) and found[0]<found[1]<found[2] and sum(op(v)==0 and v&63 in (24,25) for v in span[:found[2]+3])>=2:
            out.append((i, i+1+found[0]))
    return out

def audit(image):
    base,_,w=image
    contacts=matches(w,CONTACT)
    stock=[i for i in matches(w,STOCK) if imm(w[i+2])==imm(w[i+6]) and imm(w[i+5]) in (1,5)]
    life=[i for i in matches(w,LIFE) if imm(w[i+2])==imm(w[i+6])]
    rows=[]
    for i in contacts:
        # Keep candidates within plausible original region function span;
        # nearby stock +1/+5 and capped life tails corroborate the contact.
        grants=[j for j in stock if i<j<i+0x800]
        lives=[j for j in life if i<j<i+0x800]
        rows.append({"root_load_pc":f"{base+(i+1)*4:08x}",
                     "contact_pc":f"{base+(i+4)*4:08x}",
                     "root_gp_offset":signed(imm(w[i+1])),
                     "stock_grants":[{"pc":f"{base+j*4:08x}","amount":imm(w[j+5]),
                                      "gp_offset":signed(imm(w[j+2]))} for j in grants],
                     "life_grants":[{"pc":f"{base+j*4:08x}","gp_offset":signed(imm(w[j+2]))} for j in lives]})
    # Same connected behavior, without Level01's fixed register allocation.
    p=pipeline(image);roots={r["root_gp_offset"] for x in p.get("collision_candidates",[]) for r in x["wrappers"] if r["root_gp_offset"] is not None}
    semantic=[];grants=related_grants(w)
    if len(roots)==1:
        for i,j in root_contacts(w,roots.pop()):
            g=[(a,b,c,d) for a,b,c,d in grants if j<a<j+0x1000]
            if not g:continue
            semantic.append({"root_load_pc":f"{base+i*4:08x}","contact_pc":f"{base+j*4:08x}",
              "grants":[{"pc":f"{base+a*4:08x}","kind":b,"amount":c,"gp_offset":d} for a,b,c,d in g]})
    return {"semantic_connected_candidates":semantic,"semantic_grant_candidates":len(grants),"contact_candidates":len(contacts),"stock_candidates":len(stock),"life_candidates":len(life),"connected_candidates":rows,
            "connected_stock_and_life":sum({v["amount"] for v in x["stock_grants"]}=={1,5} and bool(x["life_grants"]) for x in rows)}
def main():
    a=argparse.ArgumentParser(description=__doc__);a.add_argument("--disc",type=Path,required=True);a.add_argument("--framework-tools",type=Path,required=True)
    opt=a.parse_args();sys.path.insert(0,str(opt.framework_tools.resolve()))
    from aot_overlay_pipeline import Disc
    d=Disc(opt.disc)
    print(json.dumps({"scope":"Static shape candidates from original code, not installed hooks or verified grants.",
                      "overlays":{n:audit(exe_words_bytes(d.read(p),n)) for n,p in CAMPAIGN}},indent=2,sort_keys=True))
if __name__=="__main__":main()
