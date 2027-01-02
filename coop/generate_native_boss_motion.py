"""Generate exact original boss actor motion call identities from owned overlays.
The three call pairs are verified by source JAL and the original source root/table
references. Field banks are explicit provisional movement fields, not claims of full
ownership (combat, menu, world and rendering are excluded from the fixture).
"""
import argparse,hashlib
from pathlib import Path
from audit_overlay_anchors import exe_words
from audit_platform_fall_paths import op,rs,imm
from generate_native_boss_factory import NAMES
# Source-identified motion entries and callers, main control state/frame, absolute
# original root coordinates, and actor-specific native movement word candidates.
# All offsets are from real per-overlay loads/stores; no game code is included.
PROFILES=[
 (12,0x8005a268,0x80022d20,0x8001b148,0x404,0x2f4,0x80051d04,
  [0x170,0x174,0x184,0x188,0x2e0,0x1d4,0x280,0x41c,0x278,0x27c,0x284,0x28c,0x294,0xf4,0x2a4,0x2a8,0x2ac,0x2b0,0x2b4,0x2b8,0x2bc,0x2c0,0x2c4,0x2c8,0x2cc,0x2d0,0x2d4,0x2dc,0x2ec,0x2f4,0x404,0x5a8,0x790,0x794,0x82c,0x910],
  [0x8005df5c,0x8005df64]+list(range(0x8005f168,0x8005f1a8,4))+[0x8006e404,0x8006e408,0x8006e40c]),
 (13,0x800678f0,0x800307a4,0x8001d214,0x2b8,0x2bc,0x8005fd80,
  [0x294,0x298,0x2a0,0x2a4,0x2a8,0x2ac,0x2b0,0x2b4,0x2b8,0x2bc,0x2c0,0x2c4,0x2c8,0x2cc,0x2d0,0x2d4,0x2e0,0x2e4,0x370,0x3a8,0x528,0x6d8,0x7a4,0x7f8,0x858,0x76c,0x2ec,0x36c,0x198,0x25c,0x13c,0x880],[]),
 (14,0x8005c728,0x80025670,0x8001bf1c,0x2b4,0x2bc,0x80054df0,
  [0x294,0x298,0x2a0,0x2a4,0x2a8,0x2ac,0x2b0,0x2b4,0x2b8,0x2bc,0x2c0,0x2c4,0x2c8,0x2cc,0x2d0,0x2d4,0x2d8,0x2e4,0x360,0x37c,0x470,0x590,0x594,0x608,0x61c,0x620,0x680,0x6ac,0x6c4,0x744,0x804,0x808,0x80c],[]),
]
def generate(directory):
 out=['/* Generated from original source call pairs (development scope only). */',
 'typedef struct {unsigned level;uint32_t gp,motion,call,ret,state,frame,position;const char *entry_sha,*call_sha;unsigned count;uint32_t bank[60];} NativeBossMotion;',
 'static const NativeBossMotion native_boss_motion[]={']
 for (_,exe),profile in zip(NAMES,PROFILES):
  level,gp,motion,call,state,frame,position,offsets,absolute=profile
  b,data,w=exe_words(directory/exe)
  assert w[(call-b)//4]>>26==3 and ((w[(call-b)//4]&0x3ffffff)*4|0x80000000)==motion
  sha=lambda p:hashlib.sha256(data[p-b:p-b+32]).hexdigest()
  # Every listed aligned GP word must actually be accessed by an original
  # load/store in this exact overlay (including native subword accesses).
  accessed={imm(q)&~3 for q in w if op(q) in (32,33,35,36,37,40,41,43) and rs(q)==28}
  assert set(offsets)<=accessed,(exe,set(offsets)-accessed)
  bank=list(dict.fromkeys([gp+x for x in offsets]+[position,position+4,position+8]+absolute))
  assert len(bank)<=60 and all(x%4==0 and 0x80000000<=x<0x80200000 for x in bank)
  vals=[level,gp,motion,call,call+8,gp+state,gp+frame,position]
  out.append('    {'+','.join(f'0x{x:x}u'for x in vals)+',"'+sha(motion)+'","'+sha(call)+'",'+str(len(bank))+'u,{'+','.join(f'0x{x:x}u'for x in bank)+'}},')
 out.append('};')
 return '\n'.join(out)+'\n'
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--private-exes',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args();a.output.write_text(generate(a.private_exes))
