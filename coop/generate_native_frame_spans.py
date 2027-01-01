#!/usr/bin/env python3
"""Bind the original timer and pre/post-collision history spans for the full campaign."""
import argparse,hashlib,json
from pathlib import Path
from audit_overlay_anchors import exe_words_bytes
from audit_platform_fall_paths import op,rs,rt,imm,signed
from generate_native_actor_runtime import generate
from generate_native_actor_bank import find_bank,GP_FIELDS

def derive(raw,name,row,run,actor,collider):
    base,_,w=exe_words_bytes(raw,name);ix=lambda p:(p-base)//4
    bank=find_bank(raw,name,row,run,actor,collider); gp=run['gp'];m={k:bank[i][0]-gp for i,(k,_) in enumerate(GP_FIELDS)}
    h=next(q for q in row['native_frame_root_snapshots'] if q['previous_history_copies']);h2=next(q for q in row['native_frame_root_snapshots'] if q['relative_to_native_collision']=='after' and q['native_collision_corroborated']);
    root=int(h['root_read_pc'],16);i=ix(root);before_end=int(h['xyz_store_pcs'][-1],16)+4
    # Original three previous XYZ loads (first may reserve a pointer, or load directly).
    start=i-7 if op(w[i-7])==15 else i-6
    assert op(w[start])==15 and op(w[i-2])==15 and op(w[i-1])==35 and op(w[i])==35
    starts=[]
    for k in range(i-450,i):
        q=w[k]
        if op(q)!=35 or rs(q)!=28 or signed(imm(q))!=m[0x270]:continue
        hurt_stores=[p for p in range(k+4,k+12) if op(w[p])==43 and rs(w[p])==28 and signed(imm(w[p]))==m[0x270]]
        if not hurt_stores:continue
        hurt_end=max(hurt_stores)+1
        for j in range(k-12,k+25):
            v=w[j]
            if op(v)!=35 or rs(v)!=28 or signed(imm(v))!=m[0x7ec]:continue
            zeros=[p for p in range(j+4,j+12) if op(w[p])==43 and rs(w[p])==28 and rt(w[p])==0 and signed(imm(w[p]))==m[0x7ec]]
            if len(zeros)!=1:continue
            ts,te=min(k,j),max(zeros[0]+1,hurt_end)
            if any(op(x) in (2,3) for x in w[ts:te]):continue
            starts.append((ts,te))
    assert len(starts)==1,(name,starts);a,b=starts[0]
    # L05 puts the actual original decrement before unrelated native calls,
    # then reloads the value to clamp it. Execute both native data spans in
    # order, not the intervening shared engine/device calls.
    pre=(0,0)
    if not any(op(q)==0 and q&63==35 for q in w[a:b]):
        matches=[]
        for k in range(a-24,a):
            v=w[k]
            if op(v)!=35 or rs(v)!=28 or signed(imm(v))!=m[0x270]:continue
            for u in range(k+2,k+9):
                if op(w[u])==0 and w[u]&63==35 and rs(w[u])==rt(v):
                    for end in range(u+1,u+4):
                        q=w[end]
                        if op(q)==43 and rs(q)==28 and signed(imm(q))==m[0x270]:matches.append((base+4*k,base+4*(end+1)))
        assert len(matches)==1,(name,matches);pre=matches[0]
    spans=[pre,(base+4*a,base+4*b),(base+4*start,before_end),(int(h2['root_read_pc'],16),int(h2['xyz_store_pcs'][-1],16)+4)]
    for a,b in spans:
        if a:assert 0<b-a<=128 and not any(op(q) in (2,3) for q in w[ix(a):ix(b)])
    return spans

def main():
    p=argparse.ArgumentParser(description=__doc__)
    for n in ('manifest','effects','private-exes','actors','pipeline'):p.add_argument('--'+n,type=Path,required=True)
    a=p.parse_args();rows=json.loads(a.manifest.read_text())['overlays'];actors=json.loads(a.actors.read_text())['overlays'];pipeline=json.loads(a.pipeline.read_text())['overlays'];runs=generate(a.manifest,a.effects,a.private_exes)
    print('/* Original instruction span boundaries and exact source SHA-256 identities. */');print('static const NativeFrameSpans native_frame_spans[]={')
    for (name,row),run in zip(sorted(rows.items()),runs):
        raw=(a.private_exes/(name+'.exe')).read_bytes();base,_,_=exe_words_bytes(raw,name);s=derive(raw,name,row,run,actors[name],pipeline[name]['collision_candidates'][0]);sha=lambda p:hashlib.sha256(raw[2048+p-base:2048+p-base+32]).hexdigest()
        print('    {'+','.join(('{0x%08xu,0x%08xu,"%s"}'%(x,y,sha(x)) if x else '{0u,0u,NULL}') for x,y in s)+'},')
    print('};')
if __name__=='__main__':main()
