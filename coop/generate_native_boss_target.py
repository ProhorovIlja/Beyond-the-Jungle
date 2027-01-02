"""Verify original Gladiator target calculation and its secondary aim source.
The original native squared-distance and angle functions remain authoritative.
Only the singleton target inputs are selected; no boss update is duplicated.
"""
import argparse,hashlib
from pathlib import Path
from audit_overlay_anchors import exe_words
def generate(path):
 b,data,w=exe_words(path);word=lambda a:w[(a-b)//4];sha=lambda a:hashlib.sha256(data[a-b:a-b+32]).hexdigest()
 expected={0x8002b12c:0x8c42e404,0x8002b148:0x8c42e40c,
            0x8002b160:0x8c841d0c,0x8002b168:0x8ca51d04,
            0x8002cc7c:0x8c841d0c,0x8002cc8c:0x8ca51d04}
 assert all(word(a)==v for a,v in expected.items())
 for call in (0x8002b17c,0x8002cc94):
  assert (word(call)>>26)==3 and ((word(call)&0x3ffffff)*4|0x80000000)==0x8003e238
 # Actual final native 3D proximity test and original phase-five personal hit state store.
 assert word(0x8002e614)==0x8c63e474 and word(0x8002e630)==0x8c63e478 and word(0x8002e648)==0x8c63e47c
 assert word(0x8002e684)==0xaf820404 and word(0x8002e698)==0xaf8002f4
 # Separate original chain escape from phase-five attack. Verify the actual
 # native 2D radius comparison, state-16 store and result choice gates.
 assert word(0x80021fc8)==0x34120010 and word(0x800220ac)==0xaf920404
 assert word(0x8002202c)==0x344249ef and word(0x80022038)==0x0053102b
 assert word(0x80030dbc)==0x30a20040
 assert word(0x8001b8f0)==0x8f820290 and word(0x8001b8f8)>>26==5
 assert word(0x8001b968)==0x8f8302f0 and word(0x8001b970)>>26==4 and (word(0x8001b970)>>21)&31==3
 sites=(0x8002b134,0x8002b150,0x8002b16c,0x8002b178,0x8002b194,0x8002cc90,0x8002cc94,0x8002ccac,
        0x8002e61c,0x8002e638,0x8002e658,0x8002e67c,0x8002e684,0x8002e6a0,0x8002203c,0x800220c8,0x80030dc0,0x80030ddc,0x8001b970,0x8001b8f8)
 out=['/* Generated original target input/return sites; no game code body. */',
      'typedef struct {uint32_t pc,word;const char *sha;} NativeBossTargetSite;',
      'static const NativeBossTargetSite native_boss_target_sites[]={']
 for a in sites:out.append(f'    {{0x{a:08x}u,0x{word(a):08x}u,"{sha(a)}"}},')
 out.append('};')
 return '\n'.join(out)+'\n'
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--private-exe',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args();a.output.write_text(generate(a.private_exe))
