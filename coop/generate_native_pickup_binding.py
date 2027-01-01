#!/usr/bin/env python3
"""Bind original pickup loops, native source item routes and actor input sites.
Only original addresses, instruction identities and witnessed grant metadata are
emitted. The native dispatcher still owns every contact, consume and award.
"""
import argparse,hashlib,json,re
from pathlib import Path
from audit_overlay_anchors import exe_words
from audit_platform_fall_paths import op,rs,rt,rd,imm,signed


def register_rows(path):
 return [tuple(int(x,16) for x in re.findall(r'0x([0-9a-f]+)u',l.split(',{')[0])) for l in path.read_text().splitlines() if l.startswith('    {')]


def trace_initial(w,start,end,region,gp):
 """Constant-dataflow only: actual source register/stack arithmetic for first
 active slot. Not execution or a replacement for the original item logic."""
 r=[None]*32;r[0]=0;r[4]=region;r[28]=gp;r[29]=0x801f0000;mem={};access={};snap={}
 def setr(k,value):
  if k:r[k]=None if value is None else value&0xffffffff
 for i in range(start,end+1):
  q=w[i];o=op(q);s=rs(q);t=rt(q);d=rd(q);a=r[s];b=r[t];val=signed(imm(q));snap[i]=tuple(r)
  if o==15:setr(t,imm(q)<<16)
  elif o==9:setr(t,None if a is None else a+val)
  elif o==13:setr(t,None if a is None else a|imm(q))
  elif o==12:setr(t,None if a is None else a&imm(q))
  elif o==0 and q&63 in (0,2,3):
   sh=(q>>6)&31;setr(d,None if b is None else (b<<sh if q&63==0 else b>>sh))
  elif o==0 and q&63 in (33,35,37):
   setr(d,None if a is None or b is None else (a+b if q&63==33 else a-b if q&63==35 else a|b))
  elif o in (35,36,33,37,32):
   ea=None if a is None else (a+val)&0xffffffff;access[i]=ea;setr(t,mem.get(ea) if o==35 else None)
  elif o==43:
   ea=None if a is None else (a+val)&0xffffffff
   if ea is not None and 0x801e0000<=ea<=0x801fffff:mem[ea]=b
  elif o==3:
   # Native callees preserve saved registers and original stack. The prologue
   # explicitly reconstructs its scratch state after these calls.
   for k in (2,3,4,5,6,7,8,9,10,11,12,13,14,15,24,25):setr(k,None)
  elif o in (10,11):setr(t,None if a is None else int(a<val))
  elif o==0 and q&63 not in (8,9,0xc,0xd):setr(d,None)
 return access,snap


def derive(path,world,render,actor,route,checkpoint):
 base,data,w=exe_words(path);idx=lambda a:(a-base)//4;addr=lambda i:base+4*i
 def sha(i):return hashlib.sha256(data[4*i:4*i+32]).hexdigest()
 def jal(i):return ((addr(i)+4)&0xf0000000)|((w[i]&0x3ffffff)*4)
 def site(i,reg=0,kind=0):return (addr(i),w[i],reg,kind,sha(i))
 level=world[0];contact=idx(world[7]);entry=idx(render[36]);dispatch=idx(int(route['dispatch_pc'],16));type_reg=rs(w[dispatch])
 # Native case selector's original type register loaded at the active slot.
 mask=[i for i in range(entry,contact) if op(w[i])==12 and rt(w[i])==type_reg and imm(w[i])==127]
 assert len(mask)==1,(level,'type selector',mask);mask=mask[0];type_src=rs(w[mask]);
 types=[i for i in range(mask-12,mask) if op(w[i])==36 and rt(w[i])==type_src];assert types,(level,'type load');typ=types[-1]
 states=[i for i in range(typ+1,mask) if op(w[i])==36 and imm(w[i])==0 and rt(w[i])!=type_src];assert len(states)==1,(level,'state load',states);st=states[0];state_reg=rs(w[st])
 timers=[i for i in range(mask+1,contact) if op(w[i])==37 and imm(w[i])==0];assert timers,(level,'timer pointer');timer_reg=rs(w[timers[0]])
 counts=[i for i in range(entry,typ) if op(w[i])==36 and rt(w[i])==2 and rs(w[i])==1];assert len(counts)==1,(level,'count table',counts);cnt=counts[0]
 rows=[]
 for region in (0,1,35):
  access,snap=trace_initial(w,entry,timers[0],region,actor['gp']);row=(access[cnt],access[typ],access[st],access[timers[0]]);assert all(x is not None for x in row),(level,'dataflow',region,row);rows.append(row)
 count,types_base,state,timer=rows[0];assert rows[1]==(count+1,types_base+32,state+32,timer+64) and rows[2]==(count+35,types_base+1120,state+1120,timer+2240),(level,'native array strides',rows)
 # Actual original region loop caller and finalizer entry after its loop.
 # The renderer binding points to the exact original native function.
 actor_call=idx(actor['actor_return']-8);calls=[i for i in range(actor_call,actor_call+0x800) if op(w[i])==3 and jal(i)==addr(entry)];assert len(calls)==1,(level,'pickup loop call',calls);call=calls[0]
 ends=[i for i in range(call+1,call+30) if op(w[i])==3];assert ends,(level,'pickup finalizer');endcall=ends[0];end=idx(jal(endcall))
 # Original visibility branch (native screen culling) is separate from
 # physical pickup radius. Selected P2 only may pass this screen gate.
 vis=[i for i in range(contact,dispatch) if op(w[i])==11 and imm(w[i])==0x1e1 and op(w[i+1]) in (4,5) and rs(w[i+1])==rt(w[i]) and rt(w[i+1])==0]
 assert len(vis)==1,(level,'visibility',vis);vi=vis[0]+1;vis_kind=1 if op(w[vi])==5 else 0
 # Only source-identified shared native stock/life/checkpoint routes are
 # installed; every other original item retains untouched original behavior.
 routes=[];hooks=[site(vi,rs(w[vi]),1 if vis_kind else 2)];cp=False
 for row in route['routes']:
  stock=sum(g['amount'] for g in row['native_grants'] if g['semantic']=='personal_native_stock');life=sum(g['amount'] for g in row['native_grants'] if g['semantic']=='native_life');iscp=bool(row['checkpoint_commit']);
  if not (stock or life or iscp):continue
  assert len(row['types'])==1,(level,row);typid=row['types'][0];handler=idx(int(row['handler'],16));routes.append((typid,stock,life,int(iscp)))
  state_load=[i for i in range(handler,handler+25) if op(w[i])==35 and rs(w[i])==28 and signed(imm(w[i]))==actor['state']];assert len(state_load)==1,(level,typid,'state load',state_load);i=state_load[0];hooks.append(site(i+2,rt(w[i]),3))
  if iscp:
   assert not cp;cp=True
   death=[i for i in range(handler,handler+25) if op(w[i])==36 and rs(w[i])==28 and signed(imm(w[i]))==actor['death']];assert len(death)==1,(level,'checkpoint death load');i=death[0];hooks.append(site(i+2,rt(w[i]),4))
   ci=idx(int(checkpoint['coordinate_copy_pc'],16));commit=idx(int(checkpoint['commit_pc'],16));root_idx=idx(int(checkpoint['root_load_pc'],16));rootreg=rt(w[root_idx]);assert op(w[ci])==35 and rs(w[ci])==rootreg and imm(w[ci])==24
   # Source Y is either actual native root-local coordinate or native base-400.
   basereg=0
   if checkpoint['native_y_mode']=='base_minus_400':
    g=[i for i in range(root_idx,ci) if op(w[i])==35 and rs(w[i])==28 and signed(imm(w[i]))==checkpoint['native_base_gp_offset']];assert len(g)==1,(level,'checkpoint base register');basereg=rt(w[g[0]])
   hooks.append(site(ci,rootreg,5));hooks.append(site(commit,0,6))
   cpdata=(addr(ci),rootreg,basereg,int(checkpoint['snapshot_xyz'],16),addr(commit))
 assert cp,(level,'checkpoint type')
 return dict(level=level,entry=addr(entry),entry_return=addr(call)+8,entry_sha=sha(entry),end=addr(end),end_return=addr(endcall)+8,end_sha=sha(end),contact=addr(contact),contact_word=w[contact],contact_sha=sha(contact),type_reg=type_reg,state_reg=state_reg,timer_reg=timer_reg,count=count,types=types_base,state=state,timer=timer,routes=routes,hooks=hooks,cp=cpdata)


def emit(vs):
 print('/* Original pickup loop bindings and source-derived shared item routes. */')
 print('static const NativePickupBinding native_pickup_bindings[]={')
 for v in vs:
  fields=['level','entry','entry_return','end','end_return','contact','contact_word','type_reg','state_reg','timer_reg','count','types','state','timer'];nums=[v[k] for k in fields]+list(v['cp']);print('    {'+','.join(f'0x{n:x}u' for n in nums)+',"'+v['entry_sha']+'","'+v['end_sha']+'","'+v['contact_sha']+'",'+str(len(v['routes']))+'u,{'+','.join('{'+','.join(str(x)+'u' for x in r)+'}' for r in v['routes'])+'},'+str(len(v['hooks']))+'u,{'+','.join('{0x%xu,0x%xu,%uu,%uu,"%s"}'%h for h in v['hooks'])+'}},')
 print('};')

def main():
 p=argparse.ArgumentParser(description=__doc__)
 for k in ('private-exes','world-header','render-header','actor-header','route-audit','manifest'):p.add_argument('--'+k,type=Path,required=True)
 p.add_argument('--json',type=Path);a=p.parse_args();world=register_rows(a.world_header);render=register_rows(a.render_header);actors=[{k:int(v,16) for k,v in re.findall(r'\.(\w+)=0x([0-9a-f]+)u',l)} for l in a.actor_header.read_text().splitlines() if l.startswith('    {')];routes=json.loads(a.route_audit.read_text())['overlays'];man=json.loads(a.manifest.read_text())['overlays'];vs=[]
 for i,(w,r,d) in enumerate(zip(world,render,actors),1):
  n=f'level{i:02}';vs.append(derive(a.private_exes/(n+'.exe'),w,r,d,routes[n],man[n]['checkpoint'][0]))
 emit(vs)
 if a.json:a.json.write_text(json.dumps({'scope':'Original source pickup arrays, native contact and source-known grant routes; no actual game assets','overlays':vs},indent=2)+'\n')
if __name__=='__main__':main()
