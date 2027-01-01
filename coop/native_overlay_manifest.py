#!/usr/bin/env python3
"""Build a source-derived native actor contract manifest for owned overlays.

This is an address/identity manifest, not a second game implementation or
automatic cross-overlay runtime enablement. All native addresses are obtained
from the actual original code and template identity. No original bytes saved.
"""
import argparse,json,sys,hashlib
from pathlib import Path
from collections import Counter,defaultdict
from audit_overlay_anchors import CAMPAIGN,exe_words_bytes
from audit_actor_pipeline import audit_image as pipeline
from audit_actor_projection import audit_image as actor,LOAD,STORE
from audit_forward_air import find_forward_takeoff,find_forward_landing
from audit_native_pickup_dispatch import related_grants
from audit_native_checkpoint_contract import audit as cp
from audit_platform_fall_paths import op,rs,rt,rd,imm,signed

def constants_before(w,i,reg):
    found=[]
    for j in range(max(0,i-24),i):
        if op(w[j])!=15 or rt(w[j])!=reg:continue
        for k in range(j+1,min(i,j+5)):
            q=w[k]
            if op(q) in (9,13) and rs(q)==rt(q)==reg:
                found.append(((imm(w[j])<<16)+(signed(imm(q)) if op(q)==9 else imm(q)))&0xffffffff);break
    return found

def constructors(image,root,table):
    base,_,w=image;out=[]
    for i,q in enumerate(w[:-1]):
        if op(q)!=3 or op(w[i+1])!=43 or rs(w[i+1])!=29 or imm(w[i+1])!=16:continue
        if root not in constants_before(w,i,4) or table not in constants_before(w,i,6):continue
        target=((base+4*i+4)&0xf0000000)|((q&0x3ffffff)<<2)
        j=(target-base)//4
        if not 0<=j<len(w)-25 or target&3:continue
        first=w[j];stack=-signed(imm(first))
        if op(first)!=9 or rs(first)!=29 or rt(first)!=29 or not 16<=stack<=512:continue
        # fifth stack argument and 0x4c-byte native model allocation
        if not any(op(v)==35 and rs(v)==29 and signed(imm(v))==stack+16 for v in w[j+1:j+9]):continue
        if not any(op(v) in (9,13) and rs(v)==0 and imm(v)==76 for v in w[j+1:j+32]):continue
        out.append({"entry":f"{target:08x}","call":f"{base+i*4:08x}","return":f"{base+i*4+8:08x}","stack":stack})
    return out

def input_fields(image,start,end):
    base,_,w=image;lo=(start-base)//4;hi=(end-base)//4
    pressed=signed(imm(w[lo])) if op(w[lo])==35 and rs(w[lo])==28 else None
    pairs=Counter()
    for i in range(lo,hi-8):
        v=w[i]
        if op(v)!=35 or rs(v)!=28:continue
        for j in range(i+1,min(i+4,hi)):
            a=w[j]
            if op(a)!=35 or rs(a)!=28 or rt(a)==rt(v):continue
            if any(op(x)==0 and x&63==36 and {rs(x),rt(x)}=={rt(v),rt(a)} for x in w[j+1:j+5]):
                x,y=signed(imm(v)),signed(imm(a))
                if x>0x400 and 0x60<=y<0x200:pairs[x]+=1
                elif y>0x400 and 0x60<=x<0x200:pairs[y]+=1
    return {"pressed_gp":pressed,"held_candidates":[{"gp_offset":k,"connected_input_mask_uses":n} for k,n in pairs.most_common() if k!=pressed]}

def identity_window(raw,image,pc):
    base,_,_=image;off=2048+pc-base
    if off<2048 or off+32>len(raw):return None
    return hashlib.sha256(raw[off:off+32]).hexdigest()

PERSONAL_FIELDS=(0x1b8,0x1cc,0x1d0,0x23c,0x240,0x27c,0x27d,0x27e,0x280,0x284,0x288,0x290,0x298,0x29c,0x2a4,
                 0x2a8,0x2aa,0x2ac,0x2ae,0x2b0,0x2b2,0x2b4,0x2b8,0x2bc,0x2c4,0x520,0x540,0x70c,0x798,
                 0x824,0x84c,0x850,0x85c,0x380,0x2fc)
def normalized_instruction(q):
    code=op(q)
    if code in LOAD|STORE and rs(q)==28:return q&0xffff0000
    if code in (2,3):return q&0xfc000000
    if code in (1,4,5,6,7,15):return q&0xffff0000
    # Absolute addresses via LUI/Addiu commonly relocate; keep actual
    # non-GP fields and ordinary state constants as distinguishing evidence.
    return q
def gp_fingerprints(image,entry,end,radius=3):
    base,_,w=image;lo=(entry-base)//4;hi=(end-base)//4
    tokens=[normalized_instruction(q) for q in w[lo:hi]]
    rows=defaultdict(list)
    for i in range(radius,len(tokens)-radius):
        q=w[lo+i]
        if op(q) in LOAD|STORE and rs(q)==28:
            rows[tuple(tokens[i-radius:i+radius+1])].append(signed(imm(q)))
    return rows

def semantic_context_fields(image,a,p,c):
    base,_,w=image
    d={0x1d0:a["state_gp"],0x1cc:a["frame_gp"]}
    take=find_forward_takeoff(image)
    if len(take)==1:
        d[0x290]=take[0]["base_gp"]
        land=find_forward_landing(image,take)
        counters={tuple(v["fall_counter_gp"]) for v in land}
        if len(counters)==1:
            v=counters.pop()
            if len(v)==2:d[0x2b4],d[0x2b8]=v
        floor={v["floor_gp"] for v in land if v["floor_gp"] is not None}
        if len(floor)==1:d[0x520]=floor.pop()
    hp={tuple(v["health_gp_fields"]) for v in c["actor_restore_candidates"]}
    if len(hp)==1:
        pair=hp.pop()
        if len(pair)==2:d[0x2c4],d[0x2bc]=pair
    grants=related_grants(w)
    life={off for _,kind,n,off in grants if kind=="life"}
    if len(life)==1:d[0x27c]=life.pop()
    stock1={off for _,kind,n,off in grants if kind=="stock" and n==1}
    stock5={off for _,kind,n,off in grants if kind=="stock" and n==5}
    common=stock1&stock5
    if len(common)==1:d[0x380]=common.pop()
    # The original pose tail publishes native animation Y, last
    # state/frame and last heading, recover those fields from its dataflow.
    pose=p.get("pose_edge")
    if pose:
        i=(int(pose["call_site"],16)-base)//4
        after=w[i+2:i+16]
        if after and op(after[0])==43 and rs(after[0])==28 and rt(after[0])==2:
            d[0x288]=signed(imm(after[0]))
        loads={}
        for q in after:
            if op(q)==35 and rs(q)==28:loads[rt(q)]=signed(imm(q))
            elif op(q) in (43,41) and rs(q)==28 and rt(q) in loads:
                src,dst=loads[rt(q)],signed(imm(q))
                if src==a["state_gp"] and op(q)==43:d[0x84c]=dst
                elif src==a["frame_gp"] and op(q)==43:d[0x824]=dst
                elif op(q)==41:d[0x284]=src;d[0x1b8]=dst
    wrappers=[r for v in p["collision_candidates"] for r in v["wrappers"]]
    if len(wrappers)==1:
        r=wrappers[0];lo=(int(r["entry"],16)-base)//4;hi=(int(r["native_collision_call"],16)-base)//4
        stores={signed(imm(q)) for q in w[lo:hi] if op(q)==43 and rs(q)==28}
        if len(stores)==1:d[0x298]=stores.pop()
        if len(r["caller_sites"])==1:
            j=(int(r["caller_sites"][0],16)-base)//4
            # no-support branch tests native actor's platform flag before
            # invoking the original terrain collision wrapper.
            for k in range(max(0,j-12),j):
                q=w[k]
                if op(q)==36 and rs(q)==28 and any(op(v) in (4,5) and rt(q) in (rs(v),rt(v)) for v in w[k+1:k+7]):
                    d[0x798]=signed(imm(q))
            normals=[signed(imm(w[k])) for k in range(max(0,j-10),j) if op(w[k])==43 and rs(w[k])==28 and
                k>=2 and op(w[k-1])==0 and w[k-1]&63==3 and op(w[k-2])==0 and w[k-2]&63==0]
            if len(normals)==1:d[0x540]=normals[0]
    return d

def gp_access_profile(image,off):
    counts=Counter()
    for q in image[2]:
        code=op(q)
        if rs(q)==28 and code in LOAD|STORE and signed(imm(q))==off:
            counts[("load" if code in LOAD else "store")+str((LOAD|STORE)[code])]+=1
    return dict(counts)

def layout_candidates(rows,ref,image):
    # The original singleton structs often move together. Do not equate
    # matching relative offsets with a proven semantic field: corroborate
    # with native access width and bracketing independent mappings.
    for i,row in enumerate(rows):
        if "candidate" in row:continue
        f=row["level01_gp_offset"]
        before=next((x for x in reversed(rows[:i]) if "candidate" in x),None)
        after=next((x for x in rows[i+1:] if "candidate" in x),None)
        if not before or not after:continue
        lo,hi=before["level01_gp_offset"],after["level01_gp_offset"]
        if not lo<f<hi or hi-lo>24:continue
        delta=before["candidate"]-lo
        if after["candidate"]-hi!=delta:continue
        src=gp_access_profile(ref,f);dst=gp_access_profile(image,f+delta)
        if not src or not dst or not set(src).intersection(dst):continue
        if any(x.get("candidate")==f+delta for x in rows):continue
        row["layout_candidate"]={"gp_offset":f+delta,"anchors":[lo,hi],"reference_accesses":src,"native_accesses":dst,
                                 "status":"bracketed_layout_only"}
    return rows

def map_context_fields(ref,image,ref_actor,a,p,c):
    ref_entry,ref_end=(int(ref_actor[k],16) for k in ("entry","exclusive_end"))
    entry,end=(int(a[k],16) for k in ("entry","exclusive_end"))
    votes=defaultdict(Counter)
    for radius in (3,5,7):
        x=gp_fingerprints(ref,ref_entry,ref_end,radius);y=gp_fingerprints(image,entry,end,radius)
        for k,r in x.items():
            t=y.get(k,[])
            if len(set(r))==len(set(t))==1:votes[r[0]][t[0]]+=1
    # Semantic matches override only where independently located.
    exact=semantic_context_fields(image,a,p,c)
    out=[]
    for f in PERSONAL_FIELDS:
        if f in exact:
            out.append({"level01_gp_offset":f,"candidate":exact[f],"status":"semantic","votes":dict(votes[f])});continue
        v=votes[f];best=v.most_common()
        if len(best)==1 and best[0][1]>=2:
            out.append({"level01_gp_offset":f,"candidate":best[0][0],"status":"unique_shape","votes":dict(v)})
        else:out.append({"level01_gp_offset":f,"status":"unresolved","votes":dict(v)})
    return layout_candidates(out,ref,image)

def analyze(raw,template,name,ref=None,ref_actor=None):
    image=exe_words_bytes(raw,name);p=pipeline(image);a=actor(image);c=cp(image)
    if a.get("status")!="candidate" or p.get("status")!="candidate":return {"status":"unresolved"}
    roots={r["root_slot_candidate"] for v in p["collision_candidates"] for r in v["wrappers"] if r["root_slot_candidate"]}
    tables=set(p["pose_edge"]["fixed_body_table_candidates"] if p["pose_edge"] else [])
    if len(roots)!=1 or len(tables)!=1 or len(p["global_pointer_candidates"])!=1:return {"status":"ambiguous_root_table"}
    root=int(roots.pop(),16);table=int(tables.pop(),16);ctors=constructors(image,root,table)
    addrs={"actor":p["actor_controller"],"pose":p["pose_edge"]["function_candidate"]}
    if len(ctors)==1:addrs["constructor"]=ctors[0]["entry"]
    wraps=[r for v in p["collision_candidates"] for r in v["wrappers"]]
    if len(wraps)==1:addrs["collision_wrapper"]=wraps[0]["entry"]
    return {"status":"candidate","gp":p["global_pointer_candidates"][0]["gp"],"root_slot":f"{root:08x}","body_table":f"{table:08x}",
            "constructor_candidates":ctors,"controller":p["actor_controller"],"controller_calls":p["actor_call_sites"],
            "collision_wrappers":wraps,"pose":p["pose_edge"],"input":input_fields(image,int(a["entry"],16),int(a["exclusive_end"],16)),
            "checkpoint":c["checkpoint_commit_candidates"],"personal_gp_candidates":map_context_fields(ref,image,ref_actor,a,p,c) if ref is not None else [],"template_size":len(template),"template_sha256":hashlib.sha256(template).hexdigest(),
            "identity_windows_sha256":{k:identity_window(raw,image,int(v,16)) for k,v in addrs.items()}}
def main():
    a=argparse.ArgumentParser(description=__doc__);a.add_argument("--disc",type=Path,required=True);a.add_argument("--framework-tools",type=Path,required=True)
    opt=a.parse_args();sys.path.insert(0,str(opt.framework_tools.resolve()))
    from aot_overlay_pipeline import Disc
    d=Disc(opt.disc);out={}
    ref_name,ref_path=next((n,p) for n,p in CAMPAIGN if n=="level01")
    ref=exe_words_bytes(d.read(ref_path),ref_name);ref_actor=actor(ref)
    for name,p in CAMPAIGN:
        if not name.startswith("level"):continue
        out[name]=analyze(d.read(p),d.read(p.rsplit("/",1)[0]+"/DATA2/HARRY.PFT"),name,ref,ref_actor)
    print(json.dumps({"scope":"Original native source-derived adapter identity manifest; candidates, not activated cross-overlay hooks.","overlays":out},indent=2,sort_keys=True))
if __name__=="__main__":main()
