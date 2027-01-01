#!/usr/bin/env python3
"""Bind original camera selection and follow routines for owned main overlays.
The original game, not a rewritten camera algorithm, supplies the result.
"""
import argparse,json,re,hashlib
from pathlib import Path
from audit_overlay_anchors import exe_words_bytes
from audit_platform_fall_paths import op,rs,rt,imm,signed
from generate_native_actor_runtime import generate

def derive(raw,name,d,bind,row):
 base,_,w=exe_words_bytes(raw,name);yaw,pitch,distance=bind[2:5];ix=lambda p:(p-base)//4
 ys=[]
 for i,q in enumerate(w[:-6]):
  if op(q)!=35 or rs(q)!=28 or signed(imm(q))!=yaw or op(w[i+1]) not in (33,37) or rs(w[i+1])!=28:continue
  if any(op(v)==12 and imm(v)==4095 for v in w[i+2:i+6]) and any(op(v)==0 and v&63==35 for v in w[i+2:i+6]):ys.append(i)
 assert len(ys)==1,(name,ys);i=ys[0];cy=signed(imm(w[i+1]));
 starts=[k for k in range(i-45,i) if op(w[k])==35 and rs(w[k])==28 and signed(imm(w[k]))==d['state'] and op(w[k+1])==9 and rs(w[k+1])==rt(w[k+1])==29 and signed(imm(w[k+1]))<0]
 assert len(starts)==1;f=starts[0];entry=base+4*f
 # Actual shared camera mode gates normal original follow branch.
 mm=[signed(imm(q)) for q in w[f+2:i] if op(q)==35 and rs(q)==28];assert len(mm)==1,(name,mm);mode=mm[0]
 # Native desired distance and current distance are consecutive loads.
 dist=[k for k in range(i,i+100) if op(w[k])==35 and rs(w[k])==28 and signed(imm(w[k]))==distance and op(w[k+1])==35 and rs(w[k+1])==28];assert len(dist)==1;cd=signed(imm(w[dist[0]+1]))
 pitches=[k for k in range(i,i+130) if op(w[k])==35 and rs(w[k])==28 and signed(imm(w[k]))==pitch and op(w[k+1]) in (33,37) and rs(w[k+1])==28];assert len(pitches)==1;cp=signed(imm(w[pitches[0]+1]))
 origins=[]
 for k in range(i,i+500):
  q,v,x=w[k:k+3]
  if op(q)!=15 or op(v)!=9 or rt(q)!=rs(v) or rt(v)!=rs(x) or op(x)!=35 or imm(x)!=0:continue
  a=((imm(q)<<16)+signed(imm(v)))&0xffffffff;reads=[]
  for h in range(k+3,k+12):
   y,z=w[h:h+2]
   if op(y)==15 and op(z)==35 and rt(y)==rs(z):reads.append(((imm(y)<<16)+signed(imm(z)))&0xffffffff)
  if a+4 in reads and a+8 in reads and op(w[k-1])==35 and rs(w[k-1])==28 and op(w[k+8])==35 and rs(w[k+8])==28:origins.append((k,a,signed(imm(w[k-1])),signed(imm(w[k+8]))))
 assert len(origins)==1,(name,origins);_,origin,cx,cz=origins[0]
 m={q['level01_gp_offset']:q.get('candidate') for q in row['personal_gp_candidates']};reg=m[0x298];targets=[]
 for t,q in enumerate(w[:-18]):
  if op(q)!=36 or rs(q)!=28 or signed(imm(q))!=d['death']:continue
  if op(w[t+1])!=9 or rs(w[t+1])!=29 or rt(w[t+1])!=29 or signed(imm(w[t+1]))>=0:continue
  if not any(op(v)==35 and rs(v)==28 and signed(imm(v))==reg for v in w[t+5:t+15]):continue
  if any(op(v)==43 and rs(v)==29 and rt(v)==31 for v in w[t+2:t+6]):targets.append(base+4*t)
 assert len(targets)==1;target=targets[0]
 def caller(addr):
  c=[base+4*k for k,q in enumerate(w) if op(q)==3 and ((base+4*k+4)&0xf0000000)|((q&0x3ffffff)<<2)==addr];assert len(c)==1,(name,hex(addr),c);return c[0]+8
 sha=lambda pc:hashlib.sha256(raw[2048+pc-base:2048+pc-base+32]).hexdigest()
 return [d['level'],target,caller(target),entry,caller(entry),cy,cp,cd,cx,cz,mode,origin],sha(target),sha(entry)

def main():
 p=argparse.ArgumentParser(description=__doc__)
 for k in ('manifest','effects','private-exes','stage-header'):p.add_argument('--'+k,type=Path,required=True)
 a=p.parse_args();rows=json.loads(a.manifest.read_text())['overlays'];d=generate(a.manifest,a.effects,a.private_exes);bs=[tuple(int(x,16) for x in re.findall(r'0x([0-9a-f]+)u',l)) for l in a.stage_header.read_text().splitlines() if l.startswith('    {')];print('/* Exact original native camera target/follow entry points and field bindings. */');print('static const NativeCameraBinding native_camera_bindings[]={')
 for q,b in zip(d,bs):
  n='level%02d'%q['level'];v,x,y=derive((a.private_exes/(n+'.exe')).read_bytes(),n,q,b,rows[n]);print('    {'+','.join('0x%xu'%i for i in v)+',"'+x+'","'+y+'"},')
 print('};')
if __name__=='__main__':main()
