#!/usr/bin/env python3
"""Find original bounded action-only branches, never synthesize contact.
A supported branch reads the original state class and pickaxe anchors,
and every control-flow exit rejoins the same original dispatcher path."""
import argparse, hashlib, json, re
from pathlib import Path
from audit_overlay_anchors import exe_words
from audit_platform_fall_paths import op,rs,rt,rd,imm,signed
from generate_native_pickup_binding import register_rows

def derive(path,r,d):
    base,data,w=exe_words(path); address=lambda i:base+4*i
    def sha(i,n=32):return hashlib.sha256(data[4*i:4*i+n]).hexdigest()
    rows=[]
    for kind in (0,1):
        start=(r[33 if kind==0 else 34]-base)//4;end=(r[36 if kind==0 else 35]-base)//4
        for i in range(start,end-7):
            q,h,ad,lb,one,br=w[i:i+6]
            if not (op(q)==35 and rs(q)==28 and imm(q)==d['state'] and
                op(h)==15 and rt(h)==1 and op(ad)==0 and ad&63==33 and
                rd(ad)==rs(ad)==1 and rt(ad)==rt(q) and op(lb)==36 and rs(lb)==1 and
                op(one)==13 and rs(one)==0 and imm(one)==1 and op(br)==5 and
                {rs(br),rt(br)}=={rt(lb),rt(one)}):continue
            table=((imm(h)<<16)+signed(imm(lb)))&0xffffffff
            off=table-base;merge=i+6+signed(imm(br))
            if off<0 or off+64>len(data) or off%4 or not (i+7<merge<min(end,i+256)):continue
            if data[off]!=0 or data[off+12]!=1:continue
            # One action-only branch and one native range-reject branch, both
            # reaching the same merge. No other branch/jump/return can escape.
            branches=[j for j in range(i,merge) if op(w[j]) in (1,4,5,6,7)]
            if len(branches)!=2 or any(j+1+signed(imm(w[j]))!=merge for j in branches):continue
            range_branch=branches[1]
            # The contact-test prefix is entirely read-only and has no calls.
            # Use its actual comparison output for arbitration if both attack.
            if op(w[range_branch])!=5 or rt(w[range_branch])!=0:continue
            if (range_branch-i)*4>256 or any(op(x) not in (0,5,9,13,15,35,36) or (op(x)==0 and x&63 not in (0,2,3,4,6,7,16,18,24,25,33,35,42,43)) for x in w[i:range_branch]):continue
            if any(op(x)==2 or (op(x)==0 and x&63 in (8,9)) for x in w[i:merge]):continue
            if sum(op(x)==3 for x in w[i:merge])!=1:continue
            reads=set()
            for j in range(i,merge-1):
                hi,lo=w[j:j+2]
                if op(hi)==15 and op(lo)==35 and rs(lo)==rt(hi):
                    reads.add(((imm(hi)<<16)+signed(imm(lo)))&0xffffffff)
            # Original pickaxe output X/Z are necessary (Y optional).
            if not {r[9]+0xb0,r[9]+0xb8}<=reads:continue
            # Inside this span only original state and a shared byte counter
            # may be addressed GP-relative; no personal HP/position writes.
            gpuses=[x for x in w[i:merge] if rs(x)==28 and op(x) in (32,33,35,36,37,40,41,43)]
            if not all(x==q or op(x) in (36,40) for x in gpuses):continue
            counters={imm(x) for x in gpuses if x!=q}
            if len(counters)!=1:continue
            rows.append(dict(level=d['level'],kind=kind,entry=address(i),merge=address(merge),table=table,
                entry_word=q,merge_word=w[merge],output=r[9],range_end=address(range_branch),reject_reg=rs(w[range_branch]),range_word=w[range_branch],
                range_sha=sha(i,(range_branch-i)*4),entry_sha=sha(i),merge_sha=sha(merge),
                table_sha=sha(off//4),table2_sha=sha(off//4+8),span_words=merge-i,
                uses_y=(r[9]+0xb4 in reads)))
    return rows

def main():
    p=argparse.ArgumentParser(description=__doc__)
    for n in ('private-exes','render-header','actor-header'):p.add_argument('--'+n,type=Path,required=True)
    p.add_argument('--json',type=Path);a=p.parse_args()
    render=register_rows(a.render_header)
    actors=[{k:int(v,16) for k,v in re.findall(r'\.(\w+)=0x([0-9a-f]+)u',l)}for l in a.actor_header.read_text().splitlines()if l.startswith('    {')]
    rows=[v for r,d in zip(render,actors) for v in derive(a.private_exes/f"level{d['level']:02}.exe",r,d)]
    assert rows
    print('/* Original bounded action branches; verified source identities only. */\nstatic const NativeActionBinding native_action_bindings[]={')
    for v in rows:
        print('    {'+','.join('0x%xu'%v[k] for k in ('level','kind','entry','merge','table','entry_word','merge_word','output','range_end','reject_reg','range_word'))+','+
            ','.join('"'+v[k]+'"' for k in ('entry_sha','merge_sha','table_sha','table2_sha','range_sha'))+'},')
    print('};')
    if a.json:a.json.write_text(json.dumps(rows,indent=2)+'\n')
if __name__=='__main__':main()
