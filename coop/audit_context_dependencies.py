#!/usr/bin/env python3
"""Read-only native dependency inventory, not semantic ownership.

For each actual original main overlay, combine the separately identified
native controller/collision contracts. Collect exact-width direct GP writes
in both, and root-slot direct loads outside these ranges. A singleton root
load is a review candidate, not evidence that an object targets the player.
"""
import argparse,json,sys
from pathlib import Path
from audit_overlay_anchors import CAMPAIGN,exe_words_bytes
from audit_actor_pipeline import audit_image as pipeline
from audit_actor_projection import audit_image as controller,LOAD,STORE
from audit_platform_fall_paths import op,rs,imm,signed

def direct_gp_writes(image,lo,hi):
    base,_,w=image
    if not base<=lo<hi<=base+len(w)*4 or (lo-base)%4 or (hi-base)%4:
        raise ValueError("invalid native code range")
    fields={}
    for q in w[(lo-base)//4:(hi-base)//4]:
        if rs(q)==28 and op(q) in STORE:
            fields.setdefault(signed(imm(q)),set()).add(STORE[op(q)])
    return fields

def root_loads(image,root_offset,excluded):
    base,_,w=image
    return [base+4*i for i,q in enumerate(w)
            if op(q)==35 and rs(q)==28 and signed(imm(q))==root_offset
            and not any(a<=base+4*i<b for a,b in excluded)]

def audit(image):
    p=pipeline(image);c=controller(image)
    if p["status"]!="candidate" or c["status"]!="candidate":
        return {"status":"unresolved"}
    actor=(int(c["entry"],16),int(c["exclusive_end"],16))
    collisions=[(int(x["entry"],16),int(x["end"],16)) for x in p["collision_candidates"]]
    roots={r["root_gp_offset"] for x in p["collision_candidates"] for r in x["wrappers"] if r["root_gp_offset"] is not None}
    if not collisions or len(roots)!=1:return {"status":"ambiguous_native_collision_or_root"}
    af=direct_gp_writes(image,*actor);cf={}
    for lo,hi in collisions:
        for k,v in direct_gp_writes(image,lo,hi).items():cf.setdefault(k,set()).update(v)
    offset=roots.pop()
    refs=root_loads(image,offset,[actor,*collisions])
    return {"status":"candidate","root_gp_offset":offset,
            "controller_writes":len(af),"collision_writes":len(cf),
            "fields":[{"gp_offset":k,"actor_widths":sorted(af.get(k,[])),"collision_widths":sorted(cf.get(k,[]))}
                      for k in sorted(af.keys()|cf.keys())],
            "outside_root_load_candidates":len(refs),"outside_root_load_pcs":[f"{x:08x}" for x in refs]}

def main():
    a=argparse.ArgumentParser(description=__doc__);a.add_argument("--disc",type=Path,required=True);a.add_argument("--framework-tools",type=Path,required=True)
    opt=a.parse_args();sys.path.insert(0,str(opt.framework_tools.resolve()))
    from aot_overlay_pipeline import Disc
    d=Disc(opt.disc)
    print(json.dumps({"scope":"Static direct GP access and root-load candidates only; not ownership, AI labels, or runtime hooks.",
                      "overlays":{n:audit(exe_words_bytes(d.read(p),n)) for n,p in CAMPAIGN}},indent=2,sort_keys=True))
if __name__=="__main__":main()
