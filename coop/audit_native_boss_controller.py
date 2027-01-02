#!/usr/bin/env python3
"""Read-only candidates for the original boss-area player input function.
Boss executables have distinct controllers from main levels; this inventory
records their actual argument-call and GP accesses, not an ownership map.
No source bytes or assets emitted, no runtime hooks registered."""
import argparse,hashlib,json
from pathlib import Path
from collections import Counter
from audit_overlay_anchors import exe_words
from audit_platform_fall_paths import op,rs,rt,imm,signed
from generate_native_boss_factory import NAMES

def inspect(path):
    b,data,w=exe_words(path);addr=lambda i:b+4*i
    def sha(i):return hashlib.sha256(data[4*i:4*i+32]).hexdigest()
    prologues=[]
    for i,q in enumerate(w[:-12]):
        if op(q)!=9 or rs(q)!=29 or rt(q)!=29 or signed(imm(q))>-16:continue
        if not any(op(x)==43 and rs(x)==29 and rt(x)==31 for x in w[i+1:i+13]):continue
        prologues.append(i)
    choices=[]
    for k,i in enumerate(prologues):
        end=prologues[k+1] if k+1<len(prologues)else len(w)
        masks=Counter(imm(x)for x in w[i:end]if op(x)==12)
        direction=sum(masks[x]for x in(0xf000,0x1000,0x2000,0x4000,0x8000))
        writes=Counter(imm(x)for x in w[i:end]if op(x) in (40,41,43)and rs(x)==28)
        if direction<10 or len(writes)<10:continue
        calls=[(j,(q&0x3ffffff)*4|0x80000000)for j,q in enumerate(w)if op(q)==3 and addr(i-4)<=((q&0x3ffffff)*4|0x80000000)<=addr(i)]
        if len(calls)!=1:continue
        choices.append((direction,i,end,calls[0],writes,masks))
    choices.sort(key=lambda x:x[0],reverse=True)
    assert choices,path.name
    rows=[]
    for direction,i,end,(call,entry),writes,masks in choices:
        reads=Counter(imm(x)for x in w[i:end]if op(x) in (32,33,35,36,37)and rs(x)==28)
        rows.append(dict(controller=entry,caller=addr(call),return_pc=addr(call+2),controller_sha=sha((entry-b)//4),caller_sha=sha(call),frame_bytes=-signed(imm(w[i])),
            directional_mask_uses=direction,direct_gp_loads={str(x):n for x,n in sorted(reads.items())},
            direct_gp_stores={str(x):n for x,n in sorted(writes.items())},
            control_mask_uses={str(x):masks[x]for x in(0x4,0x8,0x10,0x20,0x40,0x80,0x800,0xf000,0x1000,0x2000,0x4000,0x8000)}))
    return dict(arena=path.stem,status='source candidates only; ownership and actual player call must be traced',candidates=rows)

def contract(directory,factory_header):
    """Emit the exact original hook identities, not arbitrary source code."""
    from generate_native_boss_factory import derive
    import re
    sha=re.findall(r'"([0-9a-f]{64})"',factory_header.read_text())[0]
    lines=['/* Original source player input candidates. Only experimental observation, no battle simulation. */',
           'typedef struct {unsigned level;uint32_t gp,entry,call,ret,ret_word,root,table;const char *entry_sha,*call_sha;} NativeBossController;',
           'static const NativeBossController native_boss_controllers[]={']
    for i,(name,exe) in enumerate(NAMES):
        f=derive(directory/exe,directory/(name+'.pft'),12+i,sha)
        b,_,words=exe_words(directory/exe)
        for x in inspect(directory/exe)['candidates']:
            vals=[f['level'],f['gp'],x['controller'],x['caller'],x['return_pc'],words[(x['return_pc']-b)//4],f['root'],f['table']]
            lines.append('    {'+','.join(f'0x{v:x}u'for v in vals)+',"'+x['controller_sha']+'","'+x['caller_sha']+'"},')
    lines.append('};')
    return '\n'.join(lines)+'\n'

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--private-exes',type=Path,required=True)
    p.add_argument('--output-contract',type=Path);p.add_argument('--main-factory-header',type=Path)
    a=p.parse_args()
    if a.output_contract:
        if not a.main_factory_header:p.error('--main-factory-header required')
        a.output_contract.write_text(contract(a.private_exes,a.main_factory_header))
    else:print(json.dumps([inspect(a.private_exes/exe)for _,exe in NAMES],indent=2))
