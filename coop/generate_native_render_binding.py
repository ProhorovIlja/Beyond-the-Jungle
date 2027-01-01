#!/usr/bin/env python3
"""Derive guarded original render entry/field bindings from owned overlays.
The original game's terrain, region, body and HUD routines remain the renderer.
Only addresses, field offsets and identity digests are emitted (no game code).
"""
import argparse,hashlib,json,re
from pathlib import Path
from audit_overlay_anchors import exe_words,shape
from audit_platform_fall_paths import op,rs,rt,imm,signed


def derive(path,ref,manifest,stage,camera,level):
    base,data,w=exe_words(path);rb,rd,rw=ref;masked=tuple(map(shape,w))
    def uniq(pc,n):
        k=tuple(map(shape,rw[(pc-rb)//4:(pc-rb)//4+n]));xs=[i for i in range(len(masked)-n+1) if masked[i:i+n]==k]
        if len(xs)!=1:raise ValueError((level,hex(pc),len(xs)))
        return xs[0]
    def addr(i):return base+4*i
    def idx(a):return (a-base)//4
    def jal(i):
        assert op(w[i])==3,(level,hex(addr(i)))
        return ((addr(i)+4)&0xf0000000)|((w[i]&0x3ffffff)*4)
    def abs_pair(i):
        assert op(w[i])==15 and op(w[i+1])==9 and rt(w[i])==rs(w[i+1])==rt(w[i+1]),(level,hex(addr(i)))
        return ((imm(w[i])<<16)+signed(imm(w[i+1])))&0xffffffff
    def gp(i,opcode=None):
        assert rs(w[i])==28 and (opcode is None or op(w[i])==opcode),(level,hex(addr(i)))
        return signed(imm(w[i]))
    def sha(a):return hashlib.sha256(data[a-base:a-base+32]).hexdigest()
    mat=uniq(0x8002075c,12);terr=uniq(0x80020880,8);flip=uniq(0x8002a9a8,20)
    body=uniq(0x80052880,24);mesh=uniq(0x800516ec,24);dma=uniq(0x8005a39c,24)
    assert gp(mat,37)==camera[6] and gp(mat+1,37)==camera[5],(level,'camera fields')
    matcalls=[i for i in range(mat,terr) if op(w[i])==3];assert len(matcalls)>=10
    rot,rot_store,scale_fn,setrot,settrans=[jal(x) for x in matcalls[:5]]
    matrix=abs_pair(mat+5);rotation=abs_pair(mat+3);rot_save=abs_pair(mat+15)
    # The native matrix scale pointer is initialized just before ScaleMatrix.
    si=matcalls[2];scales=[abs_pair(i) for i in range(matcalls[1]+1,si) if op(w[i])==15 and op(w[i+1])==9 and rt(w[i])==rs(w[i+1])==rt(w[i+1])]
    assert len(scales)==1,(level,'scale',scales);scale=scales[0]
    terrain=jal(terr+3);light=jal(terr+1);terrain_count=gp(terr,41);light_current=gp(terr+5,35)
    # Fog/light setup: unique original call with a0=0 and a1=15.
    fog=[i for i in range(matcalls[4]+1,terr) if op(w[i])==3 and any(q in (0x00002021,0x00002025) for q in w[i-9:i]) and 0x3405000f in (w[i-1],w[i+1])]
    assert len(fog)==1,(level,'fog');light_setup=jal(fog[0])
    # Original renderer's per-frame call and all-three-region dispatch loop.
    actor_call=idx(int(manifest['controller_calls'][0],16));flip_calls=[i for i in range(terr+5,actor_call) if op(w[i])==3 and jal(i)==addr(flip)]
    assert len(flip_calls)==1,(level,'flip call',flip_calls);flip_call=flip_calls[0]
    triple=[]
    for i in range(flip_call+1,actor_call-6):
        if not (op(w[i])==op(w[i+3])==op(w[i+6])==3 and all(op(w[j])==36 and rt(w[j])==4 for j in (i-1,i+2,i+5))):continue
        triple.append(i)
    assert len(triple)==1,(level,'region dispatch',triple);region=triple[0];region_draw=[jal(region+j) for j in (0,3,6)]
    region_list=abs_pair(region-3)
    # Terrain visibility list and count are derived from the exact original loop.
    vis=[]
    for i in range(flip_call+1,region-12):
        if not(op(w[i])==15 and rt(w[i])==1 and op(w[i+2])==36 and rs(w[i+2])==1 and rt(w[i+2])==2 and (w[i+1]&0xfc00003f)==0x21):continue
        if not any(op(q)==10 and imm(q)==36 for q in w[i+3:i+22]):continue
        if not any(op(q)==40 and rs(q)==1 and signed(imm(q))==(region_list&0xffff if region_list&0x8000==0 else (region_list&0xffff)-0x10000) for q in w[i+3:i+13]):continue
        vis.append(i)
    assert len(vis)==1,(level,'visibility',vis);vi=vis[0];visibility=((imm(w[vi])<<16)+signed(imm(w[vi+2])))&0xffffffff
    # Count before/native loop and original terrain region insertion count.
    region_count=gp(vi+6,36)
    terrain_region=[i for i in range(idx(terrain),idx(terrain)+85) if op(w[i])==36 and rs(w[i])==28]
    vis_count=gp(terrain_region[0],36) if terrain_region else 0
    # Terrain DMA list is the first native DrawOTag call between flip and region loop.
    dc=[i for i in range(flip_call+1,region) if op(w[i])==3 and jal(i)==addr(dma) and op(w[i-2])==15 and op(w[i-1])==9]
    assert len(dc)==1,(level,'terrain DMA',dc);terrain_ot=abs_pair(dc[0]-2)-0x3ffc
    # Exact original body call from main loop. Its output, matrix, OT and local yaw.
    bc=[i for i in range(actor_call+1,actor_call+0x200) if op(w[i])==3 and jal(i)==addr(body)]
    assert bc,(level,'body call');bc=bc[0]
    # Find unique original 7-instruction output/yaw/matrix/OT argument pattern.
    starts=[i for i in range(bc-30,bc) if op(w[i])==35 and rs(w[i])==28 and rt(w[i])==4 and op(w[i+1])==35 and rs(w[i+1])==28 and rt(w[i+1])==3]
    assert len(starts)==1,(level,'body argument',starts);bs=starts[0];index=gp(bs+1,35)
    def body_pair(reg):
        x=[i for i in range(bs+2,bc) if op(w[i])==15 and rt(w[i])==reg and op(w[i+1])==9 and rs(w[i+1])==rt(w[i+1])==reg];assert len(x)==1,(level,'body pair',reg,x);return abs_pair(x[0])
    output=body_pair(2);assert body_pair(5)==matrix;ot=body_pair(6)
    heads=[gp(i,33) for i in range(bs,bc) if op(w[i])==33 and rs(w[i])==28 and rt(w[i])==2];assert len(heads)==1;heading=heads[0]
    assert any(op(q)==0 and q&63==0 and (q>>6)&31==14 for q in w[bs:bc]);flags=[gp(i,43) for i in range(bs-6,bc) if op(w[i])==43 and rs(w[i])==28 and rt(w[i])!=0]
    assert len(flags)==1,(level,'body flag',flags);body_flag=flags[0]
    # Packet cursor common to the original mesh routines (both native branches).
    pk=[]
    for i in range(mesh,mesh+0x300):
        if op(w[i])==35 and rs(w[i])==28 and rt(w[i])==16 and op(w[i+2])==9 and rs(w[i+2])==16 and rt(w[i+2])==2 and imm(w[i+2]) in (0x28,0x20,0x1c) and op(w[i+3])==43 and rs(w[i+3])==28 and rt(w[i+3])==2 and imm(w[i])==imm(w[i+3]):pk.append(gp(i,35))
    assert len(set(pk))==1,(level,'packet cursor',pk);packet=pk[0]
    # Original HUD routine reads the actual player health at entry; source HUD
    # varies in argument registers, so resolve via the original call chain.
    health=int(stage['health']);huds=[]
    for i in range(actor_call-40,actor_call):
        if op(w[i])!=3:continue
        h=idx(jal(i));first=w[h:h+40]
        if any(op(q)==33 and rs(q)==28 and signed(imm(q))==health for q in first) and any(op(q)==9 and rs(q)==rt(q)==29 for q in first):huds.append(i)
    assert len(huds)==1,(level,'HUD',huds);hud=jal(huds[0]);ef=[i for i in range(huds[0]-5,huds[0]) if op(w[i])==3];assert ef,(level,'native effects draw',ef);effects=jal(ef[-1]);assert any(op(q)==35 and rs(q)==28 and signed(imm(q))==index for q in w[idx(effects):idx(effects)+60]),(level,'effects index')
    # Original region pickup dispatcher immediately after camera target update.
    ca=idx(camera[2]);pick=[]
    for i in range(ca,ca+35):
        if op(w[i])==3 and op(w[i-1])==36 and rt(w[i-1])==4:pick.append(i)
    assert len(pick)==1,(level,'pickup region',pick);pickup=jal(pick[0])
    # Native draw rectangle and background colour function adjacent to flip.
    # Select the actual original referenced rectangle and mode, not a guessed rect.
    rect=[];background=[]
    for i in range(flip+20,flip+100):
        if op(w[i])==35 and rs(w[i])==28 and rt(w[i])==2 and op(w[i+1])==9 and rs(w[i+1])==rt(w[i+1])==29 and op(w[i+2])==15 and rt(w[i+2])==4 and op(w[i+3])==9 and rt(w[i+3])==4:
            if op(w[i+4])==4 and rs(w[i+4])==2:
                rect.append((gp(i,35),abs_pair(i+2)))
                background.append(addr(i))
    assert len(set(rect))==1 and len(background)==2,(level,'rect/background',rect,background);display,rect_base=rect[0]
    # All called source entries remain protected by exact resident identities.
    pcs=[addr(flip),addr(flip_call),rot,rot_store,scale_fn,setrot,settrans,light_setup,light,terrain,addr(body),addr(mesh),addr(dma),*region_draw,pickup,hud,effects,background[1]]
    nums=[level,addr(flip),addr(flip_call)+8,matrix,rotation,rot_save,scale,terrain_ot,ot,output,visibility,region_list,rect_base,display,index,heading,body_flag,packet,vis_count,region_count,terrain_count,light_current,rot,rot_store,scale_fn,setrot,settrans,light_setup,light,terrain,addr(body),addr(mesh),addr(dma),*region_draw,pickup,hud,effects,background[1]]
    return nums,[(p,sha(p)) for p in pcs]


def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--private-exes',type=Path,required=True);p.add_argument('--manifest',type=Path,required=True);p.add_argument('--camera-header',type=Path,required=True);p.add_argument('--actor-header',type=Path,required=True);a=p.parse_args()
    manifest=json.loads(a.manifest.read_text())['overlays'];ref=exe_words(a.private_exes/'level01.exe')
    camera=[tuple(int(x,16) for x in re.findall(r'0x([0-9a-f]+)u',l)) for l in a.camera_header.read_text().splitlines() if l.startswith('    {')]
    actor=[{k:int(v,16) for k,v in re.findall(r'\.(\w+)=0x([0-9a-f]+)u',l)} for l in a.actor_header.read_text().splitlines() if l.startswith('    {')]
    print('/* Original render relocations and exact resident source guards. */\nstatic const NativeRenderBinding native_render_bindings[]={')
    for level in range(1,12):
        nums,ids=derive(a.private_exes/f'level{level:02}.exe',ref,manifest[f'level{level:02}'],actor[level-1],camera[level-1],level)
        print('    {'+','.join('0x%xu'%n for n in nums)+',{'+','.join('{0x%xu,"%s"}'%(pc,sha) for pc,sha in ids)+'}},')
    print('};')
if __name__=='__main__':main()
