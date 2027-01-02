#!/usr/bin/env python3
"""Identify the original non-camera audio branches inside the source camera/trigger scanner.

The original camera math is retained. The canonical source invocation owns
CD/SPU device commands; an isolated camera-only replay must not execute them.
Only addresses, instruction words, and exact source identities are emitted.
"""
import argparse,hashlib,re
from pathlib import Path
from audit_overlay_anchors import exe_words

def generate(exes,header):
    out=['/* Generated from original camera-trigger audio branch identities. */',
         'typedef struct {uint32_t level,xa,xa_word,volume,volume_word,sound,sound_return;const char *xa_sha,*volume_sha,*sound_sha;} NativeCameraAudio;',
         'static const NativeCameraAudio native_camera_audio[]={']
    rows=[x for x in header.read_text().splitlines()if x.startswith('    {')]
    for level,line in enumerate(rows,1):
        base,data,w=exe_words(exes/f'pitfall_level_{level:02}_pitfall.exe')
        ent=int(re.findall(r'0x([0-9a-f]+)u',line)[1],16);i=(ent-base)//4
        end=next(j for j in range(i,i+1500)if w[j]==0x03e00008)
        addr=lambda j:base+4*j
        sha=lambda a:hashlib.sha256(data[a-base:a-base+32]).hexdigest()
        bnezv0=lambda q:q>>26==5 and (q>>21)&31==2 and (q>>16)&31==0
        branch_target=lambda j:addr(j)+4+4*((w[j]&0xffff)-0x10000 if w[j]&0x8000 else w[j]&0xffff)
        xa=[j+1 for j in range(i,end-4)if w[j]==0x30420040 and bnezv0(w[j+1]) and w[j+2]==0x34040001 and w[j+3]>>26==3 and w[j+5]==0x34030002]
        assert len(xa)==1,(level,xa);x=xa[0];epilogue=branch_target(x)
        # Exact source volume branch sites, including the two layouts
        # without the original 0x80 trigger-marker write.
        volume_sites=(0x8003fc14,0x80037380,0x8003abd4,0x8003a6dc,0x800441c0,0x8003ab34,0x8003a274,0x80039b84,0x8003624c,0x8003851c,0x80035ef8)
        v=(volume_sites[level-1]-base)//4
        assert i<v<end and bnezv0(w[v]) and branch_target(v)==epilogue,(level,'volume gate')
        vol_end=next(j for j in range(v+1,end)if w[j]>>26==2 and (0x80000000|((w[j]&0x3ffffff)*4))==epilogue)
        assert sum(w[j]>>26==3 for j in range(v,vol_end))==1,(level,'volume call')
        # Level04 has a real camera transition plus a one-shot cue. Only
        # that sound call (not the adjacent source region/camera helper) is
        # presentation-only and omitted from the private camera replay.
        sound=ret=0
        if level==4:
            j=(0x8003a818-base)//4
            assert vol_end<j<end and w[j]>>26==3 and w[j-5:j-2]==(0x34040006,0x34050014,0x34060040),(level,'sound cue')
            sound=0x80000000|((w[j]&0x3ffffff)*4);ret=addr(j)+8
        vals=[level,addr(x),w[x],addr(v),w[v],sound,ret]
        out.append('    {'+','.join(f'0x{q:x}u'for q in vals)+',"'+sha(addr(x))+'","'+sha(addr(v))+'",'+('"'+sha(sound)+'"' if sound else 'NULL')+'},')
    return '\n'.join(out+['};'])+'\n'
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--private-exes',type=Path,required=True);p.add_argument('--camera-header',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args();a.output.write_text(generate(a.private_exes,a.camera_header))
