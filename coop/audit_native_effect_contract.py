#!/usr/bin/env python3
"""Locate original personal health/stock arithmetic and native state writes.
Read-only semantic inventory of the owned executable overlays; no game bytes.
A different immediate or address is a different native effect, not new logic.
"""
import argparse,json,struct,hashlib,sys
from collections import Counter,defaultdict
from pathlib import Path
from audit_overlay_anchors import CAMPAIGN,exe_words_bytes
from audit_platform_fall_paths import op,rs,rt,rd,imm,signed

# MIPS direct singleton fields, including compiler's absolute LUI access.
def data_address(w,i,gp):
    q=w[i];reg=rs(q);off=signed(imm(q))
    if reg==28:return gp+off
    for j in range(i-1,max(-1,i-6),-1):
        p=w[j]
        if op(p)==15 and rt(p)==reg:return ((imm(p)<<16)+off)&0xffffffff
        # A nearby write to the address register invalidates the LUI.
        if written_register(p)==reg:return None
    return None

def written_register(q):
    code=op(q)
    if code==0:
        return rd(q) if q&63 not in (8,9,12,13,17,19,24,25,26,27) else None
    if code in (8,9,10,11,12,13,14,15,32,33,34,35,36,37,38):return rt(q)
    return None

def arithmetic_edges(image,gp,load_codes,store_code):
    base,_,w=image;out=[]
    for i,q in enumerate(w):
        if op(q) not in load_codes:continue
        addr=data_address(w,i,gp)
        if addr is None or not 0x80000000<=addr<0x80200000:continue
        values={rt(q):(0,None)}
        for j in range(i+1,min(i+25,len(w))):
            a=w[j];code=op(a);s,t=rs(a),rt(a);new=None
            if code==9 and s in values:
                num=signed(imm(a))
                if -255<=num<=255 and num!=0:
                    old,oldpc=values[s]
                    if oldpc is None:new=(t,(old+num,j))
            if code==0 and a&63 in (33,37) and s*t==0 and (s or t) in values:
                new=(rd(a),values[s or t])
            if code==store_code and t in values and data_address(w,j,gp)==addr:
                delta,change=values[t]
                if change is not None:
                    out.append({"address":addr,"delta":delta,"load_pc":base+4*i,"arithmetic_pc":base+4*change,
                                "store_pc":base+4*j})
                    break
            dest=written_register(a)
            if dest is not None:values.pop(dest,None)
            if new is not None:values[new[0]]=new[1]
            if code in (2,3) or code==0 and a&63 in (8,9):break
            if not values:break
    return out

def state_writes(image,gp,edge,field_map):
    base,_,w=image;lo=max(0,(edge["load_pc"]-base)//4-16);hi=min(len(w),(edge["store_pc"]-base)//4+8)
    states=[]
    state_addr=gp+field_map.get(0x1d0,-0x10000000)
    frame_addr=gp+field_map.get(0x1cc,-0x10000000)
    for i in range(lo,hi):
        q=w[i]
        if op(q)!=43:continue
        addr=data_address(w,i,gp)
        if addr not in (state_addr,frame_addr):continue
        v=rt(q);value=0 if not v else None
        if v:
            for j in range(i-1,max(lo-1,i-12),-1):
                p=w[j]
                if written_register(p)==v:
                    if op(p) in (9,13) and rs(p)==0:value=imm(p)
                    break
        if value is not None:states.append({"field":"state" if addr==state_addr else "frame","value":value,"pc":f"{base+4*i:08x}"})
    return states

def audit(raw,name,row):
    image=exe_words_bytes(raw,name);gp=int(row["gp"],16)
    fmap={r["level01_gp_offset"]:r["candidate"] for r in row["personal_gp_candidates"] if "candidate" in r}
    half=arithmetic_edges(image,gp,{33,37},41)
    words=arithmetic_edges(image,gp,{35},43)
    grouped=defaultdict(list)
    for v in half:grouped[v["address"]].append(v)
    # Original health candidate requires actual +/- small effects and/or
    # multiple debit sites. Prefer independently found checkpoint HP field.
    candidates=[]
    for a,v in grouped.items():
        changes=Counter(x["delta"] for x in v)
        if any(x<0 for x in changes) and (any(x>0 for x in changes) or sum(n for x,n in changes.items() if x<0)>=3):
            candidates.append({"address":f"{a:08x}","gp_offset":a-gp,"deltas":dict(sorted(changes.items()))})
    hp=gp+fmap[0x2bc] if 0x2bc in fmap else None
    # The stock debit+heal co-occurrence is a source contract, not an
    # assumption that every station heals eight units.
    linked=[]
    for e in half:
        if e["delta"]<=0:continue
        for t in words:
            if t["delta"]==-1 and 0<=e["store_pc"]-t["store_pc"]<=48:
                linked.append({"health_address":f"{e['address']:08x}","stock_address":f"{t['address']:08x}",
                               "health_add":e["delta"],"health_store":f"{e['store_pc']:08x}","stock_store":f"{t['store_pc']:08x}"})
    if hp is None:
        candidates_hp={int(x["health_address"],16) for x in linked}
        if len(candidates_hp)==1:hp=next(iter(candidates_hp))
    selected=[e for e in half if e["address"]==hp]
    effects=[]
    base,_,_=image
    for e in selected:
        # Hash exact discovered native span only, never archive bytes.
        a,b=e["load_pc"],e["store_pc"]+4
        effects.append({"load_pc":f"{a:08x}","arithmetic_pc":f"{e['arithmetic_pc']:08x}","store_pc":f"{e['store_pc']:08x}",
                        "delta":e["delta"],"source_span_sha256":hashlib.sha256(raw[2048+a-base:2048+b-base]).hexdigest(),
                        "nearby_native_state_writes":state_writes(image,gp,e,fmap)})
    return {"gp":f"{gp:08x}","identified_health":f"{hp:08x}" if hp else None,
            "health_candidates":candidates,"original_effects":effects,"linked_heal_stock":linked}

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("--private-exes",type=Path,required=True);p.add_argument("--manifest",type=Path,required=True)
    opt=p.parse_args();rows=json.loads(opt.manifest.read_text())["overlays"]
    report={k:audit((opt.private_exes/(k+".exe")).read_bytes(),k,v) for k,v in rows.items()}
    print(json.dumps({"scope":"Original native per-player effects; source candidates, not activated cross-overlay hooks.","overlays":report},indent=2,sort_keys=True))
if __name__=="__main__":main()
