"""Bind the original post-motion contact entry, eligibility gates and all
native HP debit calls across the three arenas. Only source identities/addresses
are emitted. No game code or world state is copied into the adapter.
"""
import argparse,hashlib
from pathlib import Path
from audit_overlay_anchors import exe_words
from generate_native_boss_factory import NAMES

# Actual main-loop contact call and gate start, original damage routine.
PROFILES=(
 (12,0x80020548,0x8001b9ac,0x8001b968,0x8002748c,(0x8f8302f0,0x8f82041c,0x8f8201bc,0x8f8201c4),10),
 (13,0x8002c31c,0x8001d3f8,0x8001d3d4,0x8003597c,(0x8f8302f0,0x8f8201b0),6),
 (14,0x8001f9bc,0x8001c284,0x8001c220,0x80029b80,(0x8f8302e8,0x8f830360,0x8f8201a8,0x8f820160,0x8f820324),12),
)

def generate(directory):
 out=['/* Original three-boss post-motion contact and native health debit identities. */',
 'typedef struct {uint32_t level,entry,call,ret,gate,damage,damage_calls;const char *entry_sha,*call_sha,*gate_sha,*damage_sha;} NativeBossContact;',
 'static const NativeBossContact native_boss_contacts[]={']
 for (_,exe),profile in zip(NAMES,PROFILES):
  level,entry,call,gate,damage,gate_loads,n=profile
  b,d,w=exe_words(directory/exe);word=lambda a:w[(a-b)//4];sha=lambda a:hashlib.sha256(d[a-b:a-b+32]).hexdigest()
  assert word(call)>>26==3 and ((word(call)&0x3ffffff)*4|0x80000000)==entry
  assert all(q in w[(gate-b)//4:(call-b)//4] for q in gate_loads)
  assert word(damage)>>26==35 and word(damage+12)>>26==43 and word(damage)&65535==word(damage+12)&65535
  hits=[i for i,q in enumerate(w) if q>>26==3 and ((q&0x3ffffff)*4|0x80000000)==damage]
  assert len(hits)==n,(level,len(hits))
  if level in (13,14):assert all(entry<=b+i*4<entry+0x2000 for i in hits)
  out.append('    {'+','.join('0x%xu'%v for v in (level,entry,call,call+8,gate,damage,n))+',"'+'","'.join(sha(a) for a in (entry,call,gate,damage))+'"},')
 return '\n'.join(out+['};'])+'\n'
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--private-exes',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args();a.output.write_text(generate(a.private_exes))
