#!/usr/bin/env python3
"""Bind the original native shared region dispatch and pickup contact sites.
The runtime can extend the original region list (once per original pass),
without replaying world state. Contact addresses are audited for subsequent
personal/shared effect integration, not installed by this generator.
"""
import argparse,hashlib,json,re
from pathlib import Path
from audit_overlay_anchors import exe_words
from audit_platform_fall_paths import op,rs,rt,rd,imm,signed
from audit_native_pickup_dispatch import root_contacts

def derive(path,render,actor):
    base,data,w=exe_words(path);idx=lambda a:(a-base)//4;addr=lambda i:base+4*i
    level,flip,flipret=render[:3];visibility,region_list=render[10:12];region_count=render[19];region_special=render[33];pickup=render[36];actor_call=actor['actor_return']-8
    def sha(i):return hashlib.sha256(data[4*i:4*i+32]).hexdigest()
    def jal(i):return ((addr(i)+4)&0xf0000000)|((w[i]&0x3ffffff)*4)
    calls=[i for i in range(idx(flipret),idx(actor_call)) if op(w[i])==3 and jal(i)==region_special]
    assert len(calls)==1,(level,'shared region call',calls);c=calls[0]
    gates=[i for i in range(c-45,c) if op(w[i])==36 and rs(w[i])==28 and signed(imm(w[i]))==region_count]
    assert gates,(level,'shared region count');gate=gates[-1]
    # The count must feed the original positive-count entrance branch, before
    # the first region call, and not be a loop-tail read of a later iteration.
    reg=rt(w[gate]);assert any(op(q) in (4,6,7) and rs(q)==reg for q in w[gate+1:c]),(level,'entry branch')
    # Existing source audit finds original root/X/Z/Y contact shape. Select
    # the candidate inside the actual pickup dispatcher from the native call.
    root_off=actor['root']-actor['gp'];contacts=[(a,b) for a,b in root_contacts(w,root_off) if idx(pickup)<=a<idx(pickup)+0x100]
    assert len(contacts)==1,(level,'pickup root contact',contacts);a,b=contacts[0]
    rootreg=rt(w[a]);
    # Actual source position-table base and slot-byte indexing register.
    pos=[]
    for i in range(a,b+7):
        q,z,x=w[i:i+3]
        if op(q)==15 and rt(q)==1 and op(z)==0 and z&63==33 and rd(z)==1 and rs(z)==1 and op(x)==35 and rs(x)==1 and rt(x)==7:
            pos.append((((imm(q)<<16)+signed(imm(x)))&0xffffffff,rt(z)))
    assert len(pos)==1,(level,'pickup positions',pos)
    yy=[i for i in range(b,b+28) if op(w[i])==35 and rs(w[i])==rootreg and imm(w[i])==28];assert len(yy)==1
    y=yy[0];origin=[]
    for i in range(y+1,y+5):
        if op(w[i])==15 and op(w[i+1])==35 and rt(w[i])==rs(w[i+1])==rootreg:origin.append(((imm(w[i])<<16)+signed(imm(w[i+1])))&0xffffffff)
    assert len(origin)==1,(level,'pickup Y origin',origin)
    return (level,actor['gp'],addr(gate),w[gate],region_count,region_list,visibility,addr(b),w[b],rootreg,*pos[0],origin[0]),sha(gate),sha(b)

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--private-exes',type=Path,required=True);p.add_argument('--render-header',type=Path,required=True);p.add_argument('--actor-header',type=Path,required=True);a=p.parse_args()
    render=[tuple(int(x,16) for x in re.findall(r'0x([0-9a-f]+)u',l.split(',{')[0])) for l in a.render_header.read_text().splitlines() if l.startswith('    {')]
    actor=[{k:int(v,16) for k,v in re.findall(r'\.(\w+)=0x([0-9a-f]+)u',l)} for l in a.actor_header.read_text().splitlines() if l.startswith('    {')]
    print('/* Original region list entrance gate and native pickup contact metadata. */\nstatic const NativeWorldBinding native_world_bindings[]={')
    for i,(r,d) in enumerate(zip(render,actor)):
        v,x,y=derive(a.private_exes/f'level{i+1:02}.exe',r,d)
        print('    {'+','.join('0x%xu'%n for n in v)+',"'+x+'","'+y+'"},')
    print('};')
if __name__=='__main__':main()
