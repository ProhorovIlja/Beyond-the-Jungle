#!/usr/bin/env python3
"""Generate one native personal-context bank across the original overlays.
The indices retain the existing Level01 serialized bank layout; native widths
and register-local exceptions are derived from original code rather than
invented movement state. Candidate ownership still needs live overlay gates.
"""
import argparse,json,collections
from pathlib import Path
from audit_overlay_anchors import exe_words_bytes
from audit_platform_fall_paths import op,rs,rt,imm,signed
from native_overlay_manifest import gp_fingerprints
from generate_native_actor_runtime import generate

GP_FIELDS=[(0x1b8,2),(0x1cc,4),(0x1d0,4),(0x23c,4),(0x240,4),(0x27c,1),(0x27d,1),(0x27e,2),(0x280,1),(0x284,4),(0x288,4),(0x290,4),(0x298,4),(0x29c,4),(0x2a4,4),(0x2a8,2),(0x2aa,2),(0x2ac,2),(0x2ae,2),(0x2b0,2),(0x2b2,2),(0x2b4,4),(0x2b8,4),(0x2bc,2),(0x2c4,2),(0x520,4),(0x540,4),(0x70c,4),(0x798,1),(0x824,4),(0x84c,4),(0x850,4),(0x85c,4),(0x380,4),(0x2fc,4),(0x270,4),(0x278,4),(0x7ec,4)]

def find_bank(raw,name,row,run,actor,collider):
    base,_,w=exe_words_bytes(raw,name); gp=run['gp'];ix=lambda p:(p-base)//4
    m={x['level01_gp_offset']:x.get('candidate',x.get('layout_candidate',{}).get('gp_offset')) for x in row['personal_gp_candidates']}
    width={k:v for k,v in GP_FIELDS}
    m.update({0x27c:run['lives'],0x280:run['death'],0x2bc:run['health'],0x2c4:run['health_display'],0x380:run['stock']});width[0x27c]=run['lives_width']
    if run['lives_width']==2: m[0x27d]=None
    elif m[0x27d] is None:
        off=run['lives']+1;assert any(op(q)==40 and rs(q)==28 and signed(imm(q))==off for q in w);m[0x27d]=off
    # The original collision timer's exact value/store/use stays in the
    # same native layout before the original life field.
    m[0x270]=run['lives']-12
    lo,hi=(ix(int(collider[k],16)) for k in ('entry','end'))
    assert any(op(q)==43 and rs(q)==28 and signed(imm(q))==m[0x270] for q in w[lo:hi])
    h=next(x for x in row['native_frame_root_snapshots'] if x['previous_history_copies']);i=ix(int(h['root_read_pc'],16));j=ix(int(h['xyz_store_pcs'][-1],16));
    m[0x278]=run['lives']-4
    assert any(op(q)==43 and rs(q)==28 and rt(q)==0 and signed(imm(q))==m[0x278] for q in w[i:j])
    counters=set()
    for k in range(i-450,i):
        q=w[k]
        if op(q)!=35 or rs(q)!=28:continue
        off=signed(imm(q));reg=rt(q)
        if not 0x650<=off<0x900:continue
        if not any(op(v)==9 and rs(v)==rt(v)==reg and signed(imm(v))==-1 for v in w[k+1:k+5]):continue
        if not any(op(v)==43 and rs(v)==28 and rt(v)==reg and signed(imm(v))==off for v in w[k+2:k+8]):continue
        if any(op(v)==43 and rs(v)==28 and rt(v)==0 and signed(imm(v))==off for v in w[k+4:k+12]):counters.add(off)
    assert len(counters)==1,(name,counters);m[0x7ec]=counters.pop()
    # Native L04/L11 retain the old vertical base in $fp, rather than a
    # GP-backed field; the distance result still has the same native store.
    if m[0x70c] is None:
        vals=[]
        for k in range(lo,lo+64):
            if op(w[k])==3 and op(w[k+2])==35 and rs(w[k+2])==28 and rt(w[k+2])==30 and signed(imm(w[k+2]))==m[0x290] and op(w[k+3])==43 and rs(w[k+3])==28 and rt(w[k+3])==2: vals.append(signed(imm(w[k+3])))
        assert len(vals)==1,(name,vals);m[0x70c]=vals[0]
    # Repeated original jump/contact writes hold the actor's three native
    # initial coordinates; find the unique original absolute triple.
    lo,hi=(ix(int(actor[k],16)) for k in ('entry','exclusive_end'));stores=collections.Counter()
    for k in range(lo,hi-1):
        q,v=w[k:k+2]
        if op(q)==15 and rt(q)==1 and op(v)==43 and rs(v)==1:
            a=((imm(q)<<16)+signed(imm(v)))&0xffffffff
            if 0x80000000<=a<0x80200000:stores[a]+=1
    xyz=[a for a,n in stores.items() if n>=4 and stores[a+4]>=4 and stores[a+8]>=4];assert len(xyz)==1,(name,xyz)
    absent={0x85c,0x520} if name=='level04' else {0x85c} if name=='level11' else {0x27d} if name=='level09' else set()
    assert {k for k,_ in GP_FIELDS if m[k] is None}==absent,(name,{k for k,_ in GP_FIELDS if m[k] is None})
    fields=[(0,0) if m[k] is None else (gp+m[k],width[k]) for k,_ in GP_FIELDS]
    for a in list(run['history'])+xyz:fields.extend((a+4*k,4) for k in range(3))
    cells=set()
    for a,n in fields:
        if not n:continue
        assert a%n==0 and 0x80000000<=a and a+n<=0x80200000 and not cells.intersection(range(a,a+n)),(name,hex(a),n)
        cells.update(range(a,a+n))
    return fields

def main():
    p=argparse.ArgumentParser(description=__doc__)
    for n in ('manifest','effects','private-exes','actors','pipeline'):p.add_argument('--'+n,type=Path,required=True)
    a=p.parse_args();rows=json.loads(a.manifest.read_text())['overlays'];actors=json.loads(a.actors.read_text())['overlays'];pipeline=json.loads(a.pipeline.read_text())['overlays'];runs=generate(a.manifest,a.effects,a.private_exes)
    banks=[]
    for (name,row),run in zip(sorted(rows.items()),runs):banks.append(find_bank((a.private_exes/(name+'.exe')).read_bytes(),name,row,run,actors[name],pipeline[name]['collision_candidates'][0]))
    assert len({len(v) for v in banks})==1
    print('/* Generated original personal context addresses and widths; 0/0 denotes native register-local/absent field. */')
    print('#define NATIVE_ACTOR_BANK_FIELDS %du'%len(banks[0]));print('static const NativeActorBankField native_actor_banks[][NATIVE_ACTOR_BANK_FIELDS]={')
    for fields in banks:print('    {'+','.join('{0x%08xu,%uu}'%(a,w) for a,w in fields)+'},')
    print('};')
if __name__=='__main__':main()
