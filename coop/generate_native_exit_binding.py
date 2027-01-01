#!/usr/bin/env python3
"""Bind only the original static-object end-of-level admission and commit.
Derive every main overlay's original type, native squared-distance threshold,
and actual stage-mode/result write; verify unique original exit placement.
No original world data is emitted beyond identities, native type and slot."""
import argparse,hashlib,json,re,struct
from pathlib import Path
from audit_overlay_anchors import exe_words
from audit_platform_fall_paths import op,rs,rt,rd,imm,signed
from generate_native_pickup_binding import register_rows

def derive(path,obj,render,stage,actor,mechanism):
    base,data,w=exe_words(path);addr=lambda i:base+4*i
    start=(render[34]-base)//4;end=(render[35]-base)//4
    def sha(i):return hashlib.sha256(data[4*i:4*i+32]).hexdigest()
    mode=stage[5];dist=mechanism[23];rows=[]
    for i in range(start,end):
        q=w[i]
        if op(q)!=43 or rs(q)!=28 or imm(q)!=mode:continue
        # Original result commit writes the native mode and original lives
        # into the existing campaign result record.
        if not any(op(x) in (40,41) and imm(x)==0x152 for x in w[i+1:i+5]):continue
        if not any(op(x) in (36,37,33) and rs(x)==28 and imm(x)==actor['lives'] for x in w[i-5:i]):continue
        for j in range(max(start,i-60),i):
            a=w[j];rr=rs(a)
            if op(a)!=0 or a&63!=42 or rt(a)!=dist or rd(a)!=rr:continue
            if not(op(w[j-1])==13 and rs(w[j-1])==rt(w[j-1])==rr):continue
            hi=[k for k in range(j-10,j-1) if op(w[k])==15 and rt(w[k])==rr]
            if not hi:continue
            value=imm(w[hi[-1]])*65536+imm(w[j-1])
            if not 20000<value<2000000:continue
            br=[k for k in range(j+1,min(j+9,i)) if op(w[k])==5 and rs(w[k])==rr and rt(w[k])==0]
            if not br:continue
            tail=br[0]+1+signed(imm(w[br[0]]))
            if not i<tail<end:continue
            # At least three original subsequent native prerequisites use
            # the same rejection path before the shared transition commit.
            if sum(op(w[k]) in (4,5) and k+1+signed(imm(w[k]))==tail for k in range(br[0]+1,i))<3:continue
            rows.append((j,value,i,tail))
    assert len(rows)==1,(actor['level'],'native exit distance/commit',rows)
    j,value,i,tail=rows[0];tables=[]
    for k in range(start,min(j,start+500)):
        if op(w[k])!=11 or not 1<=imm(w[k])<=64:continue
        count=imm(w[k])
        for x in range(k+1,min(k+12,j)):
            if op(w[x])!=15 or rt(w[x])!=1:continue
            for y in range(x+1,min(x+5,j)):
                h=w[y]
                if op(h)!=35 or rs(h)!=1:continue
                table=((imm(w[x])<<16)+signed(imm(h)))&0xffffffff;off=(table-base)//4
                if table%4 or not 0<=off<=len(w)-count:continue
                targets=w[off:off+count]
                if not all(addr(start)<=t<addr(end) and t%4==0 for t in targets):continue
                if not any(op(w[z])==0 and w[z]&63==8 and rs(w[z])==rt(h) for z in range(y+1,y+5)):continue
                case=max((t for t in targets if t<=addr(j)),default=0)
                if not case:continue
                ids=[a for a,t in enumerate(targets)if t==case]
                if len(ids)!=1:continue
                tables.append((table,case,ids[0]))
    assert len(tables)==1,(actor['level'],'native exit case',tables)
    table,case,typ=tables[0]
    # The retail static-object table contains exactly one active instance
    # of this original exit case on each main level.
    raw=obj.read_bytes();slots=[]
    assert len(raw)>=36*868
    for region in range(36):
        row=raw[region*868:(region+1)*868];count=row[864];assert count<=32
        slots.extend(region*32+n for n in range(count) if row[64+n]==typ)
    assert len(slots)==1,(actor['level'],'original exit placements',slots)
    return dict(level=actor['level'],gate=addr(j),gate_word=w[j],gate_sha=sha(j),
        compare_reg=rs(w[j]),distance_reg=dist,threshold=value,commit=addr(i),commit_word=w[i],commit_sha=sha(i),
        mode=mode,type=typ,slot=slots[0],source_case=case,source_switch=table,reject=addr(tail))

def main():
    p=argparse.ArgumentParser(description=__doc__)
    for n in ('private-exes','render-header','actor-header','stage-header','mechanism-header'):p.add_argument('--'+n,type=Path,required=True)
    p.add_argument('--json',type=Path);a=p.parse_args()
    render=register_rows(a.render_header);stage=register_rows(a.stage_header)
    actors=[{k:int(v,16) for k,v in re.findall(r'\.(\w+)=0x([0-9a-f]+)u',l)}for l in a.actor_header.read_text().splitlines()if l.startswith('    {')]
    mechanisms=[[int(x,16) for x in re.findall(r'0x([0-9a-f]+)u',row)] for l in a.mechanism_header.read_text().splitlines() if l.startswith('    {') for row in re.findall(r'\{((?:0x[0-9a-f]+u,){24})"',l)]
    rows=[derive(a.private_exes/f"level{d['level']:02}.exe",a.private_exes/f"level{d['level']:02}.obj",r,s,d,mechanisms[2*k+1])for k,(r,s,d) in enumerate(zip(render,stage,actors))]
    assert len(rows)==11
    print('/* All eleven original level-end admissions and result commits. */\nstatic const NativeExitBinding native_exit_bindings[]={')
    for v in rows:print('    {'+','.join('0x%xu'%v[k] for k in ('level','gate','gate_word','compare_reg','distance_reg','threshold','commit','commit_word','mode','type','slot'))+',"'+v['gate_sha']+'","'+v['commit_sha']+'"},')
    print('};')
    if a.json:a.json.write_text(json.dumps(rows,indent=2)+'\n')
if __name__=='__main__':main()
