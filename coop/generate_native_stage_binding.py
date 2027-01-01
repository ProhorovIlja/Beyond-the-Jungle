#!/usr/bin/env python3
"""Generate original stage controller shared bindings from the owned overlays.
The canonical personal bank, constructor and native frame descriptors are
separate. No original executable or asset bytes are emitted.
"""
import argparse,json,hashlib
from collections import Counter,defaultdict
from pathlib import Path
from audit_overlay_anchors import exe_words_bytes
from native_overlay_manifest import gp_fingerprints
from audit_platform_fall_paths import op,rs,rt,imm,signed
from generate_native_actor_runtime import generate
KEYS=(0x804,0x740,0x744,0x150,0x258,0x244)

def main():
 p=argparse.ArgumentParser(description=__doc__)
 for k in ('manifest','effects','private-exes','actors'):p.add_argument('--'+k,type=Path,required=True)
 a=p.parse_args();rows=json.loads(a.manifest.read_text())['overlays'];actors=json.loads(a.actors.read_text())['overlays'];contracts=generate(a.manifest,a.effects,a.private_exes)
 raw={n:(a.private_exes/(n+'.exe')).read_bytes() for n in rows};images={n:exe_words_bytes(v,n) for n,v in raw.items()}
 def bounds(n,zone):
  if zone=='actor':return [int(actors[n][k],16) for k in ('entry','exclusive_end')]
  if zone=='main':return (int(rows[n]['constructor_candidates'][0]['call'],16),int(rows[n]['controller_calls'][0],16)+4000)
  b,_,w=images[n];return b,b+len(w)*4
 refs={(z,r):gp_fingerprints(images['level01'],*bounds('level01',z),r) for z in ('actor','main','all') for r in (3,5,7)}
 print('/* Source-bound original stage controller bindings, generated from original overlays. */');print('static const NativeStageBinding native_stage_bindings[]={')
 for n,d in zip(sorted(rows),contracts):
  votes=defaultdict(Counter)
  for (z,r),x in refs.items():
   y=gp_fingerprints(images[n],*bounds(n,z),r)
   for k,v in x.items():
    t=y.get(k,[])
    if len(set(v))==len(set(t))==1 and v[0] in KEYS:votes[v[0]][t[0]]+=1
  assert all(len(votes[k])==1 and sum(votes[k].values())>=3 for k in KEYS),(n,votes)
  v=[next(iter(votes[k])) for k in KEYS];base,_,w=images[n];i=(d['actor']-base)//4
  # Original controller begins by masking the newly pressed input against the
  # native Start binding, then reads native mode and toggles pause.
  assert op(w[i])==35 and rs(w[i])==28 and signed(imm(w[i]))==d['pressed']
  assert op(w[i+1])==35 and rs(w[i+1])==28
  mask=signed(imm(w[i+1]));assert v[0]==d['root']-d['gp']+16
  assert any(op(q)==35 and rs(q)==28 and signed(imm(q))==v[4] for q in w[i:i+30])
  sha=lambda p:hashlib.sha256(raw[n][2048+p-base:2048+p-base+32]).hexdigest()
  print('    {'+','.join('0x%xu'%x for x in [d['level'],*v,mask])+',"'+sha(d['actor_return']-8)+'"},')
 print('};')
if __name__=='__main__':main()
