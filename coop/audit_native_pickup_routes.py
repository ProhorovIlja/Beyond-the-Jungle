#!/usr/bin/env python3
"""Bind active native item type routes to actual consumed/stock/life/checkpoint sites.
Only source addresses, field identities and hashes; no executable data emitted.
Cross-level type numbers are deliberately NOT assumed equivalent.
"""
import argparse,json,re,hashlib
from pathlib import Path
from audit_overlay_anchors import exe_words
from audit_native_pickup_dispatch import related_grants
from audit_platform_fall_paths import op,rs,rt,imm,signed

def main():
 p=argparse.ArgumentParser(description=__doc__)
 for k in ('private-exes','switch-audit','manifest','actor-header'):p.add_argument('--'+k,type=Path,required=True)
 a=p.parse_args();switches=json.loads(a.switch_audit.read_text())['overlays'];manifest=json.loads(a.manifest.read_text())['overlays'];actors=[{k:int(v,16) for k,v in re.findall(r'\.(\w+)=0x([0-9a-f]+)u',l)} for l in a.actor_header.read_text().splitlines() if l.startswith('    {')];result={}
 for i,d in enumerate(actors,1):
  name=f'level{i:02}';b,raw,w=exe_words(a.private_exes/(name+'.exe'));s=switches[name];assert s['status']=='unique_candidate',name;table=s['dispatch_candidates'][0];routes=table['active_type_routes'];base=int(table['table'],16);n=table['table_entries'];targets=w[(base-b)//4:(base-b)//4+n];unique=sorted(set(targets));grants=related_grants(w)
  checkpoints=[int(x['commit_pc'],16) for x in manifest[name]['checkpoint']];out=[]
  for route in routes:
   pc=int(route['handler'],16);pos=unique.index(pc);end=unique[pos+1] if pos+1<len(unique) else pc+0x1000
   g=[]
   for off,kind,amount,gp in grants:
    loc=b+4*off
    if not pc<=loc<end:continue
    # The source grants itself is identified by its actual consumed-state and
    # timer100 write. Only label a life/stock field when the original actor
    # descriptor independently identifies precisely that field.
    semantic='personal_native_stock' if kind=='stock' and gp==d['stock'] else 'native_life' if kind=='life' and gp==d['lives'] else 'other_native_field'
    g.append({'pc':f'{loc:08x}','field_offset':gp,'amount':amount,'source_kind':kind,'semantic':semantic,'sha256':hashlib.sha256(raw[4*off:4*off+32]).hexdigest()})
   check=[f'{x:08x}' for x in checkpoints if pc<=x<end]
   out.append({**route,'handler_sha256':hashlib.sha256(raw[pc-b:pc-b+32]).hexdigest(),'native_grants':g,'checkpoint_commit':check})
  result[name]={'dispatch_pc':table['dispatch_pc'],'table':table['table'],'active_types':s['active_types'],'routes':out}
 print(json.dumps({'scope':'Exact original active item type jump tables and native grant/checkpoint candidates. Source audit only; neither P2 effects nor full game interactions qualified.','overlays':result},indent=2,sort_keys=True))
if __name__=='__main__':main()
