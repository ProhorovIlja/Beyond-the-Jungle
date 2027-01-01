#!/usr/bin/env python3
"""Bind the original frame controller, collision, input and life paths by source identity.
Only addresses, widths and hashes are emitted. No game bytes or new mechanics.
"""
import argparse,hashlib,json
from pathlib import Path
from audit_overlay_anchors import exe_words_bytes
from audit_platform_fall_paths import op,rs,rt,rd,imm,signed

def address(base,w,i):return base+4*i

def derive(raw,name,row,effect):
    base,_,w=exe_words_bytes(raw,name);gp=int(row['gp'],16)
    cv=lambda x:int(x,16)
    ix=lambda x:(x-base)//4
    sha=lambda pc:hashlib.sha256(raw[2048+pc-base:2048+pc-base+32]).hexdigest()
    entry=cv(row['controller']);call=cv(row['controller_calls'][0]);coll=cv(row['collision_wrappers'][0]['entry']);cc=cv(row['collision_wrappers'][0]['caller_sites'][0]);
    attrcall=cc-32; j=ix(attrcall); assert op(w[j])==3
    attr=((attrcall+4)&0xf0000000)|((w[j]&0x3ffffff)<<2)
    # The exact native collision caller stores the original surface attribute
    # (sign-extended native return) and tests the platform support byte.
    assert op(w[j+5])==43 and rs(w[j+5])==28 and rt(w[j+5])==2
    attrfield=signed(imm(w[j+5]));assert op(w[j+2])==36 and rs(w[j+2])==28
    support=signed(imm(w[j+2]))
    m={x['level01_gp_offset']:x.get('candidate',x.get('layout_candidate',{}).get('gp_offset')) for x in row['personal_gp_candidates']}
    assert m[0x540]==attrfield and m[0x798]==support
    # Match the actual main-frame original life-debit computation. Most
    # overlays use an 8-bit life slot, L09 uses a 16-bit slot instead.
    matches=[]
    for i in range(ix(call),min(ix(call)+2400,len(w)-8)):
        q=w[i]
        if op(q) not in (36,37) or rs(q)!=28:continue
        off=signed(imm(q)); width=1 if op(q)==36 else 2
        if not (0x200<=off<0x340):continue
        # Native load of global debit, load life, subu, store same life.
        if op(w[i-2])!=15 or op(w[i-1])!=35 or rs(w[i-1])!=rt(w[i-2]):continue
        debitreg=rt(w[i-1]); sub=w[i+2]; store=w[i+3]
        if op(sub)!=0 or sub&63!=35 or rs(sub)!=rt(q) or rt(sub)!=debitreg:continue
        if op(store)!=(40 if width==1 else 41) or rs(store)!=28 or rt(store)!=rd(sub) or signed(imm(store))!=off:continue
        if m[0x27c] is not None and m[0x27c]!=off:continue
        if m[0x27c] is None and not 0<m[0x27e]-off<=4:continue
        end=next((k for k in range(i+4,i+8) if op(w[k]) in (4,5)),None)
        if end is None:continue
        debit=((imm(w[i-2])<<16)+signed(imm(w[i-1])))&0xffffffff
        # Death flag is read in the branch that dominates this debit.
        death=m[0x280] if m[0x280] is not None else m[0x27e]+2
        if not any(op(v)==36 and rs(v)==28 and signed(imm(v))==death for v in w[i-20:i]):continue
        matches.append((off,width,address(base,w,i-2),address(base,w,end),debit,death))
    assert len(matches)==1,(name,matches)
    life,width,life_start,life_stop,debit,death=matches[0]
    hp=cv(effect['identified_health'])-gp
    stock={cv(x['stock_address'])-gp for x in effect['linked_heal_stock']};assert len(stock)==1;stock=stock.pop()
    # Locate the real paired health reset, including independently loaded
    # 255 constants in some compiler variants.
    companions=set()
    for i,q in enumerate(w):
        if op(q) not in (9,13) or rs(q)!=0 or imm(q)!=255:continue
        regs=set(); stores=[]
        for v in w[i:i+15]:
            if op(v) in (9,13) and rs(v)==0:
                regs.discard(rt(v))
                if imm(v)==255:regs.add(rt(v))
            elif op(v)==41 and rs(v)==28 and rt(v) in regs:stores.append(signed(imm(v)))
            elif op(v) in (2,3,4,5,6,7,1):break
        if hp in stores:companions.update(x for x in stores if 2<=x-hp<=12)
    assert len(companions)==1,(name,companions)
    histories=[set(),set(),set()]
    for x in row['native_frame_root_snapshots']:
        if not x['native_collision_corroborated']:continue
        histories[0 if x['relative_to_native_collision']=='before' else 1].add(cv(x['snapshot_xyz']))
        histories[2].update(cv(v['previous_xyz']) for v in x['previous_history_copies'])
    assert all(len(s)==1 for s in histories)
    history=[s.pop() for s in histories]
    assert row["input"]["held_candidates"][0]["connected_input_mask_uses"]>=100 and all(v["connected_input_mask_uses"]<10 for v in row["input"]["held_candidates"][1:])
    assert sha(entry)==row['identity_windows_sha256']['actor'] and sha(coll)==row['identity_windows_sha256']['collision_wrapper']
    return dict(level=int(name[-2:]),gp=gp,root=cv(row['root_slot']),table=cv(row['body_table']),actor=entry,actor_return=call+8,collision=coll,collision_return=cc+8,attribute=attr,attribute_return=attrcall+8,attribute_field=attrfield,support=support,held=row['input']['held_candidates'][0]['gp_offset'],pressed=row['input']['pressed_gp'],health=hp,health_display=companions.pop(),stock=stock,lives=life,lives_width=width,death=death,lock=m[0x27e],life_start=life_start,life_stop=life_stop,debit=debit,checkpoint=cv(row['checkpoint'][0]['snapshot_xyz']),history=history,state=m[0x1d0],frame=m[0x1cc],actor_sha=sha(entry),collision_sha=sha(coll),collision_caller_sha=sha(cc),attribute_sha=sha(attr),life_sha=sha(life_start))

def generate(manifest,effects,private):
    rows=json.loads(manifest.read_text())['overlays'];fx=json.loads(effects.read_text())['overlays']
    return [derive((private/(n+'.exe')).read_bytes(),n,r,fx[n]) for n,r in sorted(rows.items())]

def header(rows):
    out=['/* Generated from original source identities; no original code bytes. */','static const NativeActorRuntimeContract native_actor_runtimes[]={']
    for r in rows:
        vals=[]
        for k,v in r.items():
            if k=='history':val='{'+','.join(f'0x{x:08x}u' for x in v)+'}'
            elif isinstance(v,str):val='"'+v+'"'
            else:val=f'0x{v:x}u'
            vals.append('.'+k+'='+val)
        out.append('    {'+','.join(vals)+'},')
    return '\n'.join(out+['};',''])
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for k in ('manifest','effects','private-exes'):p.add_argument('--'+k,type=Path,required=True)
    p.add_argument('--json',action='store_true');a=p.parse_args();rows=generate(a.manifest,a.effects,a.private_exes)
    print(json.dumps(rows,indent=2) if a.json else header(rows),end='\n' if a.json else '')
