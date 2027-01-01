#!/usr/bin/env python3
"""Identify the original Harry constructor in all three actual boss overlays.
The same native constructor body used by the main campaign is matched by
exact identity. The original Harry caller's stack/template/counter contract
disambiguates the Gladiator's separate boss constructor."""
import argparse,hashlib,re,json
from pathlib import Path
from audit_overlay_anchors import exe_words
from audit_platform_fall_paths import op,rs,rt,rd,imm,signed
from audit_actor_pipeline import audit_image
NAMES=(('gladlev','pitfall_gladlev_boss.exe'),('kryllev','pitfall_kryllev_boss2.exe'),('bakulev','pitfall_bakulev_boss4.exe'))

def derive(exe,template,level,constructor_sha):
    b,data,w=exe_words(exe);addr=lambda i:b+i*4
    def sha(i):return hashlib.sha256(data[4*i:4*i+32]).hexdigest()
    ent=[i for i in range(len(w)-8)if sha(i)==constructor_sha]
    assert len(ent)==1,(exe.name,ent);entry=ent[0]
    gp_candidates=audit_image((b,data,w))['global_pointer_candidates']
    assert len(gp_candidates)==1
    gp=int(gp_candidates[0]['gp'],16)
    def pair(i,reg):
        a,c=w[i:i+2]
        assert op(a)==15 and rt(a)==reg and op(c)==9 and rs(c)==rt(c)==reg
        return ((imm(a)<<16)+signed(imm(c)))&0xffffffff
    candidates=[]
    for i,q in enumerate(w[:-1]):
        if op(q)!=3 or ((q&0x3ffffff)*4|0x80000000)!=addr(entry):continue
        if w[i-14]!=0x27a50018 or op(w[i-13])!=15 or rt(w[i-13])!=2 or w[i-12]!=0xafa20018:continue
        if w[i+1]!=0xafa20010:continue
        try:root=pair(i-16,4);count=pair(i-11,2);table=pair(i-9,6)
        except AssertionError:continue
        assert root>gp and root-gp<0x1000 and count>gp and count-gp<0x1000
        candidates.append((i,root,count,table,imm(w[i-13])<<16))
    assert len(candidates)==1,(exe.name,candidates)
    i,root,count,table,template_address=candidates[0]
    raw=template.read_bytes();assert len(raw) in (1116,1132)
    # The common ctor calls a title-local stock heap allocator. Original
    # boss overlays relocate its GP base/cursor pair; derive that from the
    # actual first native 0x4c allocation call rather than assuming GP+0/4.
    calls=[j for j in range(entry,entry+30)if op(w[j])==3]
    assert calls
    aentry=(((w[calls[0]]&0x3ffffff)*4|0x80000000)-b)//4
    first,second=w[aentry:aentry+2]
    assert op(first)==op(second)==35 and rs(first)==rs(second)==28 and rt(first)==5
    cursor,abase=imm(first),imm(second)
    assert cursor==abase+4 and any(op(x)==43 and rs(x)==28 and imm(x)==cursor and rt(x)==4 for x in w[aentry:aentry+16])
    return dict(level=level,arena=exe.stem,gp=gp,root=root,table=table,entry=addr(entry),call=addr(i),ret=addr(i+2),count=count,
        entry_sha=sha(entry),call_sha=sha(i),template_sha=hashlib.sha256(raw).hexdigest(),template_bytes=len(raw),template_address=template_address,expected_nodes=15,expected_heap_bytes={1116:1408,1132:1424}[len(raw)],allocator_base=abase,allocator_cursor=cursor,allocator_entry=addr(aentry),allocator_sha=sha(aentry))

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--private-exes',type=Path,required=True);p.add_argument('--main-factory-header',type=Path,required=True);p.add_argument('--json',type=Path)
    a=p.parse_args()
    sha=re.findall(r'"([0-9a-f]{64})"',a.main_factory_header.read_text())[0]
    rows=[derive(a.private_exes/exe,a.private_exes/(name+'.pft'),12+i,sha) for i,(name,exe) in enumerate(NAMES)]
    print('/* Original boss-area Harry factory candidates; not enabled for gameplay. */\nstatic const NativeActorFactoryContract native_boss_factories[]={')
    for r in rows:
        print('    {'+','.join('0x%xu'%r[k] for k in ('level','gp','root','table','entry','call','ret','count'))+','+
            ','.join('"'+r[k]+'"' for k in ('entry_sha','call_sha','template_sha'))+','+str(r['template_bytes'])+'u,'+str(r['expected_nodes'])+'u,'+str(r['expected_heap_bytes'])+'u,'+','.join('0x%xu'%r[k]for k in ('allocator_base','allocator_cursor','allocator_entry'))+',"'+r['allocator_sha']+'"},')
    print('};')
    if a.json:a.json.write_text(json.dumps(rows,indent=2)+'\n')
if __name__=='__main__':main()
