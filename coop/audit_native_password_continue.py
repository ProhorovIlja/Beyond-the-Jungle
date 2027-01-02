"""Find the exact, original controller continuation branch in each level.

The native no-card continuation sets ordinary play mode, enables the actor,
restores the original stage step and clears original button edges. The
adapter only chooses this existing branch while a new co-op stage is waiting
at the old password screen; all source stores remain unmodified.
"""
import argparse,hashlib,json,re,struct
from pathlib import Path
from audit_overlay_anchors import exe_words

def audit(root):
    here=Path(__file__).parent
    runtime=(here/'btj_native_actor_runtime_contract.h').read_text().splitlines()
    stage=(here/'btj_native_stage_binding_contract.h').read_text().splitlines()
    result=[]
    for level in range(1,12):
        line=runtime[level+1]
        f=lambda n:int(re.search(rf'\.{n}=0x([0-9a-f]+)u',line)[1],16)
        gp,actor,pressed,held=map(f,('gp','actor','pressed','held'))
        row=next(x for x in stage if re.match(r'^\s*\{0x'+f'{level:x}'+r'u,',x))
        v=[int(x,16)for x in re.findall(r'0x([0-9a-f]+)u',row)]
        step,mode,pause=v[1],v[5],v[6]
        base,data,words=exe_words(root/f'pitfall_level_{level:02d}_pitfall.exe')
        w=lambda a:words[(a-base)//4]
        op=lambda x:x>>26
        rs=lambda x:(x>>21)&31
        rt=lambda x:(x>>16)&31
        imm=lambda x:x&65535
        valid=[]
        for pc in range(actor+16,actor+0x1600,4):
            candidate=w(pc)
            # Original Cross, then -15 mode comparison. The mode value
            # is v1 on most overlays and v0 on two overlays.
            if op(candidate)!=5:continue
            if op(w(pc-8))!=35 or rs(w(pc-8))!=28 or imm(w(pc-8))!=mode:continue
            mode_reg=rt(w(pc-8))
            minus=w(pc-12)
            if op(minus)!=9 or rs(minus)!=0 or imm(minus)!=0xfff1 or rt(minus) not in (rs(candidate),rt(candidate)):continue
            if mode_reg not in (rs(candidate),rt(candidate)) or mode_reg==rt(minus):continue
            if w(pc-20)!=0x30420040 or op(w(pc-16))!=4:continue
            # Original fall-through must write mode, enable and step, then
            # clear both buttons. Verify the absolute step address.
            stores=[w(x)for x in range(pc+8,pc+36,4)]
            mode_store=next((x for x in stores if op(x)==43 and rs(x)==28 and imm(x)==mode),None)
            pause_store=next((x for x in stores if op(x)==43 and rs(x)==28 and imm(x)==pause),None)
            if not mode_store or not pause_store:continue
            found=False
            for i,x in enumerate(stores[:-1]):
                y=stores[i+1];off=imm(y);off-=65536 if off&32768 else 0
                if op(x)==15 and op(y)==43 and rt(x)==rs(y) and ((imm(x)<<16)+off)&0xffffffff==(gp+step)&0xffffffff:found=True
            if not found or (0xaf800000 | pressed) not in stores or (0xaf800000 | held) not in stores:
                # The last two stores may extend one further instruction.
                all_stores=[w(x)for x in range(pc+8,pc+44,4)]
                if not found or (0xaf800000|pressed) not in all_stores or (0xaf800000|held) not in all_stores:continue
            # On the original branch, a1/s1 already holds -1 and a0/s0
            # holds 1; level 1/2 load those values within the branch.
            restore_mode=rt(mode_store);restore_active=rt(pause_store)
            sha=hashlib.sha256(data[pc-base:pc-base+32]).hexdigest()
            valid.append(dict(level=level,pc=pc,word=candidate,mode_register=mode_reg,minus_register=rt(minus),restore_mode_register=restore_mode,restore_active_register=restore_active,sha256=sha,gp=gp,mode=mode,step=step,pressed=pressed))
        if len(valid)!=1:raise RuntimeError(f'Level {level}: {len(valid)} original continue candidates')
        result.extend(valid)
    return dict(scope='Read-only exact native controller original no-card continuation source proof for every main level; no original game bytes exported.',rows=result)
def header(data):
    lines=['/* Exact original native password continuation binding; generated from owned source. */','static const NativePasswordContinue native_password_continue[]={']
    for r in data['rows']:
        lines.append('    {'+','.join(f'0x{r[k]:x}u'for k in ('level','pc','word','mode_register','minus_register','restore_mode_register','restore_active_register'))+',"'+r['sha256']+'"},')
    return '\n'.join(lines+['};',''])
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--private-source',type=Path,required=True);p.add_argument('--header',type=Path);a=p.parse_args()
    data=audit(a.private_source)
    if a.header:a.header.write_text(header(data))
    print(json.dumps(data,indent=2))
