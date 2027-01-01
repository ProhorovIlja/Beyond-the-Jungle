#!/usr/bin/env python3
"""Bind original per-object region loops from the owned game. The existing
mechanic/static dispatcher stays responsible for world updates and contact.
Only source addresses, source identities and resident table layout emitted."""
import argparse,hashlib,re,json
from pathlib import Path
from audit_overlay_anchors import exe_words
from audit_platform_fall_paths import op,rs,rt,rd,imm,signed
from generate_native_pickup_binding import register_rows,trace_initial

def derive(path,r,d,kind):
 base,data,w=exe_words(path);idx=lambda a:(a-base)//4;addr=lambda i:base+4*i
 entry=idx(r[33 if kind==0 else 34]);end=idx(r[36 if kind==0 else 35]);level=d['level']
 def sha(i):return hashlib.sha256(data[4*i:4*i+32]).hexdigest()
 def branch(i):return i+1+signed(imm(w[i]))
 root_off=d['root']-d['gp'];roots=[]
 for i in range(entry,min(entry+0x100,end)):
  q=w[i]
  if op(q)!=35 or rs(q)!=28 or signed(imm(q))!=root_off:continue
  rr=rt(q);x=[j for j in range(i+1,i+15) if op(w[j])==35 and rs(w[j])==rr and imm(w[j])==24];z=[j for j in range(i+1,i+28) if op(w[j])==35 and rs(w[j])==rr and imm(w[j])==32]
  if len(x)==len(z)==1 and x[0]<z[0]:roots.append((i,x[0],z[0]))
 roots=[v for v in roots if any(op(q)==15 and imm(q)==0x3df for q in w[v[0]:v[0]+65])]
 assert len(roots)==1,(level,kind,'root',roots);root,x,z=roots[0]
 pos=[]
 for i in range(root,x+8):
  q,a,v=w[i:i+3]
  if op(q)!=15 or rt(q)!=1 or op(a)!=0 or a&63!=33 or rd(a)!=1 or rs(a)!=1 or op(v)!=35 or rs(v)!=1:continue
  p=((imm(q)<<16)+signed(imm(v)))&0xffffffff;reg=rt(a)
  for j in range(i+3,z+12):
   q2,a2,v2=w[j:j+3]
   if op(q2)==15 and rt(q2)==1 and op(a2)==0 and a2&63==33 and rd(a2)==1 and rs(a2)==1 and rt(a2)==reg and op(v2)==35 and rs(v2)==1 and ((imm(q2)<<16)+signed(imm(v2)))&0xffffffff==p+8:pos.append((p,reg))
 assert len(pos)==1,(level,kind,'position',pos)
 threshold=[(i,j) for i in range(root,x+65) if op(w[i])==15 and imm(w[i])==0x3df for j in range(i+1,min(i+30,x+70)) if op(w[j])==13 and rs(w[j])==rt(w[j])==rt(w[i]) and imm(w[j])==0xd240]
 assert len(threshold)==1,(level,kind,'original radius',threshold);threshold_reg=rt(w[threshold[0][0]])
 gates=[i for i in range(max(z+1,threshold[0][1]+1),max(z+1,threshold[0][1]+1)+24) if op(w[i])==0 and w[i]&63 in (42,43) and rs(w[i])==threshold_reg and any(op(w[j]) in (4,5) and (rs(w[j])==rd(w[i]) or rt(w[j])==rd(w[i])) for j in range(i+1,i+4))]
 assert len(gates)==1,(level,kind,'gate',gates);gate=gates[0]
 branches=[j for j in range(gate+1,gate+4) if op(w[j])==4 and (rs(w[j])==rd(w[gate]) or rt(w[j])==rd(w[gate]))]
 assert len(branches)==1,(level,kind,'success branch',branches);br=branches[0];success=branch(br)
 assert br+2<success<end
 counts=[i for i in range(entry,root) if op(w[i])==36 and rs(w[i])==1 and rt(w[i])==2]
 assert len(counts)==1,(level,kind,'count',counts);cnt=counts[0]
 # Some overlays load type after the successful wide cull. Trace the
 # original first-slot source path without walking the rejected branch.
 path_words=list(w);path_words[br+2:success]=[0]*(success-br-2)
 for j in range(entry,root):
  if op(w[j])==3:path_words[j],path_words[j+1]=path_words[j+1],path_words[j]
 types=[i for i in list(range(root-30,br))+list(range(success,success+30)) if op(w[i])==36 and rt(w[i])!=0 and imm(w[i])==0]
 candidates=[]
 for ty in types:
  arr=[]
  for region in (0,1,35):
   access,snap=trace_initial(path_words,entry,max(ty,x),region,d['gp']);row=(access.get(cnt),access.get(ty))
   if not all(t is not None for t in row) or snap[x][pos[0][1]]!=region*512:break
   arr.append(row)
  if len(arr)==3:
   count,typebase=arr[0]
   if arr[1]==(count+1,typebase+32) and arr[2]==(count+35,typebase+1120):candidates.append((ty,count,typebase))
 assert len(candidates)==1,(level,kind,'type/count/index stride',candidates);ty,count,typebase=candidates[0]
 tails=[i for i in range(max(gate,end-100),end) if op(w[i])==5 and root-40<=branch(i)<=root]
 assert len(tails)==1,(level,kind,'loop branch',hex(addr(root)),[hex(addr(i)) for i in tails]);tail=tails[0]
 ends=[i for i in range(tail+1,end) if w[i]==0x03e00008]
 assert len(ends)==1,(level,kind,'return',[hex(addr(i)) for i in ends]);ret=ends[0]
 # Verify the original back-edge reloads the same resident count and has
 # a single return; all source paths that reach loop tail are restored there.
 assert any(op(w[i])==36 and rs(w[i])==1 and rt(w[i])==2 for i in range(tail-10,tail))
 # Original screen-coordinate cull is a rendering visibility prerequisite
 # in single-player, but the canonical region list contains both cameras.
 # Verify precisely the original visible branch and its rejected loop edge.
 vis=[]
 for i in range(success,min(success+150,tail)):
  q=w[i]
  if op(q)!=11 or imm(q)!=0x281:continue
  if not any(op(v)==9 and imm(v)==0xa0 for v in w[i-5:i]) or not any(op(v)==12 and imm(v)==0xffff for v in w[i-5:i]):continue
  for j in range(i+1,i+5):
   if op(w[j])==5 and rt(w[j])==0 and rs(w[j])==rt(q) and j+2<branch(j)<tail:
    if any(op(v)==2 and ((v&0x3ffffff)*4|0x80000000)>=addr(tail-16) and ((v&0x3ffffff)*4|0x80000000)<=addr(tail) for v in w[j+2:branch(j)]):vis.append(j)
 assert len(vis)<=2,(level,kind,'original screen cull',[hex(addr(i)) for i in vis]);visible=vis[0] if vis else None;visible2=vis[1] if len(vis)>1 else None
 return dict(level=level,kind=kind,entry=addr(entry),count=count,types=typebase,positions=pos[0][0],index_reg=pos[0][1],root_reg=rt(w[root]),root_site=addr(x),root_word=w[x],root_sha=sha(x),tail=addr(tail),tail_word=w[tail],tail_sha=sha(tail),ret=addr(ret),ret_word=w[ret],ret_sha=sha(ret),gate=addr(gate),type_reg=rt(w[ty]),visible=addr(visible) if visible is not None else 0,visible_word=w[visible] if visible is not None else 0,visible_reg=rs(w[visible]) if visible is not None else 0,visible_sha=sha(visible) if visible is not None else '',visible2=addr(visible2) if visible2 is not None else 0,visible2_word=w[visible2] if visible2 is not None else 0,visible2_reg=rs(w[visible2]) if visible2 is not None else 0,visible2_sha=sha(visible2) if visible2 is not None else '',entry_word=w[entry],entry_sha=sha(entry),gate_word=w[gate],distance_reg=rt(w[gate]),gate_sha=sha(gate))

def main():
 p=argparse.ArgumentParser(description=__doc__)
 for name in ('private-exes','render-header','actor-header'):p.add_argument('--'+name,type=Path,required=True)
 p.add_argument('--json',type=Path);a=p.parse_args()
 render=register_rows(a.render_header)
 actors=[{k:int(v,16) for k,v in re.findall(r'\.(\w+)=0x([0-9a-f]+)u',l)}for l in a.actor_header.read_text().splitlines()if l.startswith('    {')]
 rows=[]
 for r,d in zip(render,actors):
  for kind in (0,1):rows.append(derive(a.private_exes/f"level{d['level']:02}.exe",r,d,kind))
 print('/* Original mechanism and static region per-object bounds. */\nstatic const NativeMechanismBinding native_mechanism_bindings[][2]={')
 fields='level kind entry count types positions index_reg root_reg root_site root_word tail tail_word ret ret_word visible visible_word visible_reg visible2 visible2_word visible2_reg entry_word gate gate_word distance_reg'.split()
 for i in range(0,len(rows),2):
  print('    {'+','.join('{'+','.join('0x%xu'%v[k] for k in fields)+',"'+v['root_sha']+'","'+v['tail_sha']+'","'+v['ret_sha']+'","'+v['visible_sha']+'","'+v['visible2_sha']+'","'+v['entry_sha']+'","'+v['gate_sha']+'"}' for v in rows[i:i+2])+'},')
 print('};')
 if a.json:a.json.write_text(json.dumps(rows,indent=2)+'\n')
if __name__=='__main__':main()
