#!/usr/bin/env python3
"""Bind energy-column contacts and the original personal debit/heal spans.
Derive actual mechanic type (which changes between overlays) and source
arithmetic, never reconstruct HP/stock rules or execute world/audio branches.
"""
import argparse,hashlib,json,re
from pathlib import Path
from audit_overlay_anchors import exe_words
from audit_platform_fall_paths import op,rs,rt,rd,imm,signed
from audit_native_pickup_switch import find_switches
from generate_native_pickup_binding import register_rows,trace_initial

def derive(path,render,actor,effect):
 base,data,w=exe_words(path);idx=lambda a:(a-base)//4;addr=lambda i:base+4*i
 level=render[0];entry=idx(render[33]);hp=idx(int(effect['health_store'],16));stock=idx(int(effect['stock_store'],16))
 def sha(i,n=8):return hashlib.sha256(data[4*i:4*(i+n)]).hexdigest()
 def target(i):return addr(i+1+signed(imm(w[i])))
 # Native mechanic position and type are loaded before the original wide
 # region cull. This is the original per-object loop, not an item model.
 root_off=actor['root']-actor['gp'];roots=[]
 for i in range(entry,entry+0x100):
  q=w[i]
  if op(q)!=35 or rs(q)!=28 or signed(imm(q))!=root_off:continue
  rr=rt(q);x=[j for j in range(i+1,i+15) if op(w[j])==35 and rs(w[j])==rr and imm(w[j])==24];z=[j for j in range(i+1,i+28) if op(w[j])==35 and rs(w[j])==rr and imm(w[j])==32]
  if len(x)==len(z)==1 and x[0]<z[0]:roots.append((i,x[0],z[0]))
 assert len(roots)==1,(level,'mechanic root',roots);root,x,z=roots[0]
 pos=[]
 for i in range(root,x+8):
  q,a,v=w[i:i+3]
  if op(q)!=15 or rt(q)!=1 or op(a)!=0 or a&63!=33 or rd(a)!=1 or rs(a)!=1 or op(v)!=35 or rs(v)!=1:continue
  p=((imm(q)<<16)+signed(imm(v)))&0xffffffff;reg=rt(a)
  for j in range(i+3,z+12):
   q2,a2,v2=w[j:j+3]
   if op(q2)==15 and rt(q2)==1 and op(a2)==0 and a2&63==33 and rd(a2)==1 and rs(a2)==1 and rt(a2)==reg and op(v2)==35 and rs(v2)==1 and ((imm(q2)<<16)+signed(imm(v2)))&0xffffffff==p+8:
    pos.append((p,reg))
 assert len(pos)==1,(level,'mechanic positions',pos)
 types=[i for i in range(root-30,x+70) if op(w[i])==36 and (16<=rt(w[i])<=23 or rt(w[i])==30) and imm(w[i])==0];assert types,(level,'mechanic type');ty=types[0];type_reg=rt(w[ty]);gates=[i for i in range(max(ty+2,z+1),max(ty+2,z+1)+32) if op(w[i])==0 and w[i]&63==42 and op(w[i+1]) in (4,5)];assert len(gates)==1,(level,'mechanic distance gate',gates);gate=gates[0]
 counts=[i for i in range(entry,root) if op(w[i])==36 and rs(w[i])==1 and rt(w[i])==2];assert len(counts)==1;cnt=counts[0]
 arr=[]
 for region in (0,1,35):
  access,_=trace_initial(w,entry,ty,region,actor['gp']);row=(access[cnt],access[ty]);assert all(t is not None for t in row),(level,'mechanic arrays',row);arr.append(row)
 count,typebase=arr[0];assert arr[1]==(count+1,typebase+32) and arr[2]==(count+35,typebase+1120),(level,'mechanic strides',arr)
 # The actual original dispatch containing the native linked health effect.
 tables=[]
 for pc,tab,targets in find_switches((base,data,w),addr(gate),addr(hp)):
  if rs(w[idx(pc)])!=type_reg:continue
  near=max((v for v in targets if v<=addr(hp)),default=0)
  if near and addr(hp)-near<0x300:
   ts=[j for j,v in enumerate(targets) if v==near];tables.append((pc,ts,near))
 if level==1:
  # The existing original Level01 source guard binds this direct type1
  # branch; it is not the jump table form used by subsequent overlays.
  types=[1]
  assert (count,typebase,pos[0][0])==(0x800d0c20,0x80088a04,0x800d3084)
 else:
  assert tables,(level,'station table');_,types,_=tables[-1];assert len(types)==1,(level,'station type',types)
 # Original healing proximity test uses 0xffff squared XZ; nearby is not
 # the same as the much larger general mechanism processing radius.
 radius=[]
 for i in range(hp-130,hp-20):
  if op(w[i])==13 and rs(w[i])==0 and imm(w[i])==0xffff and op(w[i+1])==0 and w[i+1]&63==42 and (rs(w[i+1])==rt(w[i]) or rt(w[i+1])==rt(w[i])):radius.append(i)
 assert radius,(level,'original station radius');radius_i=radius[-1];threshold=imm(w[radius_i]);assert threshold==65535
 # Shared native timer gate and exact personal stock/debit/HP/cap tail.
 ls=[i for i in range(stock-20,stock) if op(w[i])==35 and rs(w[i])==28 and signed(imm(w[i]))==actor['stock']];assert len(ls)==1,(level,'stock load',ls);start=ls[0]
 timer=[]
 for i in range(start-35,stock):
  if op(w[i])!=12 or imm(w[i])!=3:continue
  src=rs(w[i]);loads=[j for j in range(i-10,i) if op(w[j])==35 and rs(w[j])==28 and rt(w[j])==src]
  if loads:timer.append((i,signed(imm(w[loads[-1]]))))
 assert len(timer)==1,(level,'native timer gate',timer);timer_off=timer[0][1]
 caps=[i for i in range(hp+1,hp+30) if op(w[i])==41 and rs(w[i])==28 and signed(imm(w[i]))==actor['health']];assert len(caps)==1,(level,'native HP cap',caps);calls=[i for i in range(caps[0]+1,caps[0]+12) if op(w[i]) in (2,3)];assert calls,(level,'effect audio boundary');stop=calls[0]
 # Some source paths jump over the capped-HP sound into normal sound setup.
 exits=[];writes=[]
 for i in range(start,stop):
  q=w[i];o=op(q)
  if o in (1,4,5,6,7):
   t=target(i)
   if not addr(start)<=t<=addr(stop):exits.append(t)
  if o in (40,41,43):writes.append((rs(q),signed(imm(q))))
 assert len(set(exits))<=3,(level,'heal branch exits',exits)
 # Only original personal HP/stock or HUD writes can be replayed.
 assert all(reg==28 or (reg==29 and 0<=off<=28 and off%4==0) for reg,off in writes),(level,'native nonpersonal store',writes)
 assert {actor['health'],actor['stock']}<={off for _,off in writes},(level,'health/stock stores',writes)
 return dict(level=level,gate=addr(gate),gate_word=w[gate],gate_sha=sha(gate),count=count,types=typebase,positions=pos[0][0],index_reg=pos[0][1],type_reg=type_reg,heal_type=types[0],threshold=threshold,timer_offset=timer_off,start=addr(start),stop=addr(stop),exit=sorted(set(exits)),span_sha=sha(start,stop-start),writes=[off for reg,off in writes if reg==28])

def main():
 p=argparse.ArgumentParser(description=__doc__)
 for k in ('private-exes','render-header','actor-header','effect-audit'):p.add_argument('--'+k,type=Path,required=True)
 p.add_argument('--json',type=Path);a=p.parse_args();rows=register_rows(a.render_header);actors=[{k:int(v,16) for k,v in re.findall(r'\.(\w+)=0x([0-9a-f]+)u',l)}for l in a.actor_header.read_text().splitlines()if l.startswith('    {')];efs=json.loads(a.effect_audit.read_text())['overlays'];vs=[]
 for i,(r,d) in enumerate(zip(rows,actors),1):
  n=f'level{i:02}';v=efs[n]['linked_heal_stock'];assert len(v)==1;vs.append(derive(a.private_exes/(n+'.exe'),r,d,v[0]))
 print('/* Original energy column contact and personal heal/debit spans. */\nstatic const NativeHealBinding native_heal_bindings[]={')
 for v in vs:
  keys=['level','gate','gate_word','count','types','positions','index_reg','type_reg','heal_type','threshold','timer_offset','start','stop'];print('    {'+','.join('0x%xu'%v[k] for k in keys)+',{' + ','.join('0x%xu'%x for x in v['exit']+[0]*(3-len(v['exit'])))+'},"'+v['gate_sha']+'","'+v['span_sha']+'"},')
 print('};')
 if a.json:a.json.write_text(json.dumps({'scope':'Exact original native heal contact/stock/health spans, not gameplay or item data','overlays':vs},indent=2)+'\n')
if __name__=='__main__':main()
