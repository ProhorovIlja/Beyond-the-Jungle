#!/usr/bin/env python3
"""Bind original per-region enemy dispatch, direct native AI calls and return
sites. No enemy AI recreation; source derived from the owned overlays."""
import argparse, hashlib, re
from pathlib import Path
from audit_overlay_anchors import exe_words
from audit_platform_fall_paths import op,rs,rt,rd,imm,signed

def derive(path,actor,world):
    base,data,w=exe_words(path);addr=lambda i:base+i*4;idx=lambda a:(a-base)//4
    def sha(i):return hashlib.sha256(data[4*i:4*i+32]).hexdigest()
    def target(i):return i+1+signed(imm(w[i]))
    def jal(i):return ((addr(i)+4)&0xf0000000)|((w[i]&0x3ffffff)*4)
    def abs_pair(i):return ((imm(w[i])<<16)+signed(imm(w[i+1])))&0xffffffff
    root_off=actor['root']-actor['gp']
    # Original 45M horizontal-distance threshold in the encounter dispatcher;
    # prove loop reads original actor root and count/slot-strided enemy table.
    found=[]
    for i in range(len(w)-32):
        if op(w[i])!=15 or imm(w[i])!=0x2ae or op(w[i+1])!=13 or imm(w[i+1])!=0xa53f:continue
        if not (rt(w[i])==rs(w[i+1])==rt(w[i+1])):continue
        loads=[j for j in range(i-24,i-15) if op(w[j])==35 and rs(w[j])==28 and signed(imm(w[j]))==root_off]
        if len(loads)!=1:continue
        j=loads[0]
        if not (w[j+1]==0x00102100 and w[j+2]==0x00111200 and w[j+3]==0x00822021 and op(w[j+4])==15 and w[j+5]==0x00240821 and op(w[j+6])==35 and rs(w[j+6])==1 and op(w[j+7])==35 and rs(w[j+7])==rt(w[j]) and imm(w[j+7])==24):continue
        found.append((i,j))
    assert len(found)==1,(actor['level'],'threshold/root',found)
    i,j=found[0];position=((imm(w[j+4])<<16)+signed(imm(w[j+6])))&0xffffffff
    assert op(w[j+11])==35 and rs(w[j+11])==rt(w[j]) and imm(w[j+11])==32 or any(op(q)==35 and rs(q)==rt(w[j]) and imm(q)==32 for q in w[j+8:i])
    # Original loop tail reloads count + increments slot, branches back to root
    tails=[k for k in range(i+8,i+160) if op(w[k])==5 and target(k)==j and rs(w[k])==16]
    assert len(tails)==1,(actor['level'],'loop tail',tails)
    candidates=[k for k in range(tails[0]-7,tails[0]-2) if op(w[k])==15 and w[k+1]==0x00310821 and op(w[k+2])==36 and rs(w[k+2])==1 and 0x26100001 in w[k+3:tails[0]]]
    assert len(candidates)==1,(actor['level'],'loop source count',candidates);tail=candidates[0]
    count=((imm(w[tail])<<16)+signed(imm(w[tail+2])))&0xffffffff
    # Original region entry and single original gameplay caller.
    entries=[k for k in range(j-40,j) if op(w[k])==9 and rs(w[k])==29 and rt(w[k])==29 and signed(imm(w[k])) in (-0x20,-0x28)]
    assert len(entries)==1,(actor['level'],'region function entry',entries);entry=entries[0]
    callers=[k for k,q in enumerate(w) if op(q)==3 and jal(k)==addr(entry)]
    assert len(callers)==1,(actor['level'],'region call',callers);caller=callers[0]
    q=w[caller-2];assert op(q)==0 and q&63==33 and rs(q)==rd(q)==1 and op(w[caller-1])==36 and rt(w[caller-1])==4
    assert op(w[caller+1])==9 and rs(w[caller+1])==rt(w[caller+1])==rt(q) and imm(w[caller+1])==1
    assert op(w[caller+2])==36 and rs(w[caller+2])==28 and signed(imm(w[caller+2]))==world[4]
    assert ((imm(w[caller-3])<<16)+signed(imm(w[caller-1])))&0xffffffff==world[5]
    # At the native loop call gate, region list count/entry must be original.
    assert op(w[caller-5])==6 and target(caller-5)==caller+7
    main_gate=caller-5
    # Dispatch call uses the original s1=region and s0=slot in its delay
    # slot. Every direct callee returns to its unique source PC+8. The same
    # rule covers jump-table and branch-based native type switches.
    calls=[]
    for k in range(i+4,tail):
        if op(w[k])==3:
            assert w[k+1]==0x02002821,(actor['level'],'original enemy slot',hex(addr(k)))
            assert op(w[k+2])==2 and ((w[k+2]&0x3ffffff)*4|0x80000000)==addr(tail),(actor['level'],'return reaches tail',hex(addr(k)))
            calls.append((addr(k),w[k],addr(k+2),w[k+2],jal(k),sha(k),sha(k+2),sha(idx(jal(k)))))
    assert calls and len(calls)<=16,(actor['level'],'enemy call count',len(calls))
    # Actual type-table pointer immediately initialized before root loop.
    types=[abs_pair(k) for k in range(entry,j-1) if op(w[k])==15 and op(w[k+1])==9 and rt(w[k])==rt(w[k+1])==rs(w[k+1])]
    assert len(types) in (1,2) and all(0x80000000<=x<0x80200000 for x in types),(actor['level'],'type table')
    return (actor['level'],addr(entry),count,position,types[0],addr(j+7),w[j+7],rt(w[j]),addr(main_gate),w[main_gate],len(calls)),sha(j+7),sha(main_gate),calls

def main():
    p=argparse.ArgumentParser(description=__doc__)
    for x in ('private-exes','actor-header','world-header'):p.add_argument('--'+x,type=Path,required=True)
    a=p.parse_args()
    actor=[{k:int(v,16) for k,v in re.findall(r'\.(\w+)=0x([0-9a-f]+)u',l)} for l in a.actor_header.read_text().splitlines() if l.startswith('    {')]
    world=[tuple(int(x,16) for x in re.findall(r'0x([0-9a-f]+)u',l.split(',"')[0])) for l in a.world_header.read_text().splitlines() if l.startswith('    {')]
    print('/* Original enemy dispatcher call/return guards; only addresses and source identities. */')
    print('static const NativeEnemyBinding native_enemy_bindings[]={')
    for d,v in zip(actor,world):
        n,h,m,c=derive(a.private_exes/f"level{d['level']:02}.exe",d,v)
        print('    {'+','.join('0x%xu'%x for x in n)+',"'+h+'","'+m+'",{'+','.join('{'+','.join('0x%xu'%x for x in row[:5])+',"'+row[5]+'","'+row[6]+'","'+row[7]+'"}' for row in c)+'}},')
    print('};')
if __name__=='__main__':main()
