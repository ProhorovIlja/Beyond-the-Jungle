#!/usr/bin/env python3
"""Bind all original main-level results-screen confirmation and life award.
Only original source addresses, opcode/identity guards and register contracts
are emitted. The original result calculations and native menu remain intact."""
import argparse,hashlib,json,re
from pathlib import Path
from audit_overlay_anchors import exe_words
from audit_platform_fall_paths import op,rs,rt,rd,imm,signed
from generate_native_pickup_binding import register_rows

def derive(path,d,e):
    base,data,w=exe_words(path);idx=lambda a:(a-base)//4;addr=lambda i:base+4*i
    def sha(i):return hashlib.sha256(data[4*i:4*i+32]).hexdigest()
    commit=idx(e[6]);q=w[commit-1]
    assert op(q)==43 and rs(q)==28
    latch=imm(q);start=idx(d['actor_return']);end=idx(d['actor'])
    ranges=[]
    for j in range(start,end):
        q=w[j]
        if op(q)!=35 or rs(q)!=28 or imm(q)!=latch:continue
        for k in range(j+1,j+5):
            a=w[k]
            if op(a)==5 and rs(a)==rt(q) and rt(a)==0 and k+20<k+1+signed(imm(a))<end:
                ranges.append((k+2,k+1+signed(imm(a)),j))
    assert len(ranges)==1,(d['level'],'original result section',ranges)
    lo,hi,entry=ranges[0];gates=[];bonuses=[]
    for m in range(lo,hi):
        q=w[m]
        if op(q)==35 and rs(q)==28 and imm(q)==d['pressed']:
            for z in range(m+1,min(m+5,hi)):
                a=w[z]
                if op(a)!=12 or rs(a)!=rt(q) or imm(a)!=0x40:continue
                br=[u for u in range(z+1,min(z+4,hi)) if op(w[u])==4 and rs(w[u])==rt(a) and rt(w[u])==0 and lo<=u+1+signed(imm(w[u]))<z]
                if len(br)==1:gates.append((z,rs(a),br[0],m))
        if op(q)!=41 or imm(q)!=0x152:continue
        for k in range(m-6,m):
            a=w[k]
            if op(a)!=0 or a&63!=33 or rd(a)!=rt(q):continue
            oldreg=rs(a) if rd(a)==rs(a) else rt(a) if rd(a)==rt(a) else 0
            if not oldreg:continue
            delta=rt(a) if oldreg==rs(a) else rs(a)
            if not any(op(w[u])==37 and rt(w[u])==oldreg and rs(w[u])==rs(q) and imm(w[u])==0x152 for u in range(k-12,k)):continue
            # The original result record write is the delay slot of BLEZ
            # over the bonus sound. The source delta is already calculated.
            if m!=k+2 or op(w[k+1])!=6 or rs(w[k+1])!=delta:continue
            bonuses.append((k,delta,m))
    assert len(gates)==len(bonuses)==1,(d['level'],'original results confirmation/bonus',gates,bonuses)
    z,reg,branch,load=gates[0];k,delta,store=bonuses[0]
    assert k<z
    # The original menu also has an earlier Cross edge directly to the
    # final loop's cleanup. It must not bypass the two-seat rule.
    early=[]
    for i in range(lo,z):
        q=w[i]
        if op(q)!=12 or imm(q)!=0x40:continue
        if not any(op(w[u])==35 and rs(w[u])==28 and rt(w[u])==rs(q) and imm(w[u])==d['pressed']for u in range(i-4,i)):continue
        for j in range(i+1,i+4):
            a=w[j]
            if op(a)==5 and rs(a)==rt(q) and rt(a)==0 and j+1+signed(imm(a))==branch+2:early.append((i,rs(q)))
    assert len(early)==1,(d['level'],'alternate result exit',early)
    alt,altreg=early[0]
    return dict(level=d['level'],latch=latch,entry=addr(entry),gate=addr(z),gate_word=w[z],gate_sha=sha(z),input_reg=reg,
        original_press_bit=0x40,branch=addr(branch),wait_loop=addr(branch+1+signed(imm(w[branch]))),cleanup=addr(hi),
        bonus=addr(k),bonus_word=w[k],bonus_sha=sha(k),delta_reg=delta,original_life_store=addr(store),alternate_gate=addr(alt),alternate_word=w[alt],alternate_sha=sha(alt),alternate_reg=altreg)

def main():
    p=argparse.ArgumentParser(description=__doc__)
    for n in ('private-exes','actor-header','exit-header'):p.add_argument('--'+n,type=Path,required=True)
    p.add_argument('--json',type=Path);a=p.parse_args()
    actors=[{k:int(v,16) for k,v in re.findall(r'\.(\w+)=0x([0-9a-f]+)u',l)}for l in a.actor_header.read_text().splitlines()if l.startswith('    {')]
    exits=register_rows(a.exit_header)
    rows=[derive(a.private_exes/f"level{d['level']:02}.exe",d,e)for d,e in zip(actors,exits)]
    assert len(rows)==11
    print('/* Original results wait gate and source-computed life award. */\nstatic const NativeResultBinding native_result_bindings[]={')
    for v in rows:print('    {'+','.join('0x%xu'%v[k] for k in ('level','latch','gate','gate_word','input_reg','original_press_bit','bonus','bonus_word','delta_reg','alternate_gate','alternate_word','alternate_reg'))+',"'+v['gate_sha']+'","'+v['bonus_sha']+'","'+v['alternate_sha']+'"},')
    print('};')
    if a.json:a.json.write_text(json.dumps(rows,indent=2)+'\n')
if __name__=='__main__':main()
