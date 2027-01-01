#!/usr/bin/env python3
"""Locate the original native checkpoint restore path without duplicating level reset."""
import argparse,hashlib,json
from pathlib import Path
from audit_overlay_anchors import exe_words_bytes
from audit_platform_fall_paths import op,rs,rt,imm,signed
from generate_native_actor_runtime import generate

def derive(raw,name,d):
    base,_,w=exe_words_bytes(raw,name);ix=lambda p:(p-base)//4;root=d['root']-d['gp'];hp=d['health'];hp2=d['health_display'];lo=ix(d['life_start']);matches=[]
    for i in range(lo,min(lo+1800,len(w)-80)):
        q=w[i]
        if op(q)!=41 or rs(q)!=28 or signed(imm(q))!=hp:continue
        if not any(op(v)==41 and rs(v)==28 and signed(imm(v))==hp2 for v in w[i-8:i+8]):continue
        if not any(op(v) in (9,13) and rs(v)==0 and imm(v)==255 for v in w[i-8:i]):continue
        for j in range(i-55,i-6):
            v=w[j];r=rs(v)
            if op(v)!=43 or imm(v)!=24:continue
            ys=[k for k in range(j+1,j+15) if op(w[k])==43 and rs(w[k])==r and imm(w[k])==28]
            zs=[k for k in range(j+1,i+15) if op(w[k])==43 and rs(w[k])==r and imm(w[k])==32]
            if len(ys)!=1 or len(zs)!=1:continue
            ro=[k for k in range(j-28,j) if op(w[k])==35 and rs(w[k])==28 and signed(imm(w[k]))==root and rt(w[k])==r]
            if len(ro)!=1:continue
            branches=[k for k in range(ro[0]-10,ro[0]) if op(w[k]) in (1,4,5,6,7)]
            if not branches:continue
            start=branches[-1]+2
            after=max(i,zs[0]);end=next(k for k in range(after+1,after+40) if op(w[k])==3)
            if any(op(x) in (1,2,3,4,5,6,7) for x in w[start:end]):continue
            # Confirm the exact original shared checkpoint XYZ addresses are
            # referenced by the data path (not just some actor teleport).
            addr=d['checkpoint']; high=((addr+0x8000)>>16)&65535; low=addr&65535
            if not any(op(x)==15 and imm(x)==high for x in w[start:end]) or not any(imm(x)==low for x in w[start:end]):continue
            matches.append((start,end));break
    assert len(set(matches))==1,(name,matches);start,end=matches[0]
    # The next original ground-height wrapper is a distinct original
    # routine in the same collision wrapper cluster; recover from JAL.
    candidates=[]
    for k in range(end,end+70):
        if op(w[k])!=3:continue
        pc=base+k*4;target=((pc+4)&0xf0000000)|((w[k]&0x3ffffff)<<2)
        if d['collision']<target<d['attribute'] and target-d['collision']<=0x120:candidates.append((target,pc+8))
    assert len(candidates)<=1,(name,candidates)
    # Original state and animation frame reset (zero) after ground restore.
    states=[]
    for k in range(end,end+200):
        q=w[k]
        if op(q)!=43 or rs(q)!=28 or rt(q)!=0 or signed(imm(q))!=d['state']:continue
        for j in range(k+1,k+7):
            v=w[j]
            if op(v)==43 and rs(v)==28 and rt(v)==0 and signed(imm(v))==d['frame']:
                a=k-1 if op(w[k-1])==35 else k
                z=next((p for p in range(j+1,j+6) if op(w[p]) in (1,2,3,4,5,6,7)),j+1)
                if any(op(x) in (1,2,3,4,5,6,7) for x in w[a:z]):continue
                states.append((a,z));break
    assert len(states)==1,(name,states);a,b=states[0]
    return (base+4*start,base+4*end),(base+4*a,base+4*b),candidates[0] if candidates else (0,0)

def main():
    p=argparse.ArgumentParser(description=__doc__)
    for n in ('manifest','effects','private-exes'):p.add_argument('--'+n,type=Path,required=True)
    a=p.parse_args();rows=generate(a.manifest,a.effects,a.private_exes);print('/* Source-bound original checkpoint restore spans. */');print('static const NativeRespawnSpans native_respawn_spans[]={')
    for d in rows:
        n='level%02d'%d['level'];raw=(a.private_exes/(n+'.exe')).read_bytes();base,_,_=exe_words_bytes(raw,n);co,st,g=derive(raw,n,d);sha=lambda pc:hashlib.sha256(raw[2048+pc-base:2048+pc-base+32]).hexdigest()
        print('    {'+','.join('{0x%08xu,0x%08xu,"%s"}'%(x,y,sha(x)) for x,y in (co,st))+(',0x%08xu,0x%08xu,"%s"},'%(g[0],g[1],sha(g[0])) if g[0] else ',0u,0u,NULL},'))
    print('};')
if __name__=='__main__':main()
