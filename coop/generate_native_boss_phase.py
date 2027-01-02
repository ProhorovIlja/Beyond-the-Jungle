"""Verify the original four Gladiator crank transition routines and call sites."""
import argparse,hashlib
from pathlib import Path
from audit_overlay_anchors import exe_words
def generate(path):
 b,d,w=exe_words(path);word=lambda a:w[(a-b)//4];sha=lambda a:hashlib.sha256(d[a-b:a-b+32]).hexdigest()
 # Exact original tile comparisons in the four contact branches.
 assert word(0x8002125c)==0x34020001 and word(0x8002126c)==0x34020009
 assert word(0x800213e0)==0x34020009 and word(0x800213e8)==0x34020001
 assert word(0x8002153c)==0x34020009 and word(0x80021698)==0x34020001
 phases=[(1,1,9,0x80021368,0x80027520,0x80027588),(2,9,1,0x800214c0,0x8002759c,0x800275f0),
         (3,9,9,0x8002161c,0x8002760c,0x8002766c),(4,1,1,0x80021780,0x80027680,0x800276b0)]
 out=['/* Actual original native four-crank transition call identities. */',
      'typedef struct {uint32_t phase,tile_x,tile_z,call,entry,ret;const char *entry_sha,*call_sha;} NativeBossPhase;',
      'static const NativeBossPhase native_boss_phases[]={']
 for phase,tx,tz,call,entry,store in phases:
  assert word(call)>>26==3 and ((word(call)&0x3ffffff)*4|0x80000000)==entry
  assert word(store)==0xaf820138
  out.append(f'    {{{phase}u,{tx}u,{tz}u,0x{call:08x}u,0x{entry:08x}u,0x{call+8:08x}u,"{sha(entry)}","{sha(call)}"}},')
 out.append('};')
 return '\n'.join(out)+'\n'
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--private-exe',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args();a.output.write_text(generate(a.private_exe))
