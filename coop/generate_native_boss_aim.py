"""Exact native heading inputs for the remaining original boss arenas.
The original game's subtraction and angle routine still calculate the result.
Only explicit player world-coordinate loads and original object registers
are replaced for the selected living seat; no generated retail code emitted.
"""
import argparse,hashlib
from pathlib import Path
from audit_overlay_anchors import exe_words
from generate_native_boss_factory import NAMES
# level, first subtract, native second subtract (delay slot), native atan,
# object X/Z registers, player X/Z registers, subtraction orientation.
PROFILES=(
 (13,0x8002e5c8,0x8002e5d0,0x8004ac00,2,3,5,4,0),
 (13,0x8003011c,0x80030124,0x8004ac00,2,3,5,4,0),
 (13,0x80030458,0x80030460,0x8004ac00,2,3,5,4,0),
 (13,0x800360f0,0x800360f8,0x8004ac00,22,21,5,4,1),
 (14,0x800248cc,0x800248d4,0x8003ef24,2,3,5,4,0),
)

def generate(folder):
 out=['/* Source-guarded original boss projectile/actor heading inputs. */',
 'typedef struct {uint32_t level,pc,word,object_x,object_z,player_x,player_z;const char *sha;} NativeBossAim;',
 'static const NativeBossAim native_boss_aim[]={']
 for l,first,second,atan,ox,oz,px,pz,reverse in PROFILES:
  b,d,w=exe_words(folder/NAMES[l-12][1]);i=(first-b)//4
  q=w[i];assert second==first+8 and w[i+1]>>26==3 and ((w[i+1]&0x3ffffff)*4|0x80000000)==atan
  sub=lambda a,c,dest:(a<<21)|(c<<16)|(dest<<11)|0x23
  assert q==sub(pz,oz,4) if reverse else q==sub(oz,pz,4)
  assert w[i+2]==(sub(px,ox,5) if reverse else sub(ox,px,5))
  # The actual preceding code loads the original player coordinates from
  # the overlay's world position; reject accidentally matching other atan calls.
  coords={13:(0xfd80,0xfd88),14:(0x4df0,0x4df8)}[l]
  for addr,reg in zip(coords,(px,pz)):
   assert any(a>>26==35 and (a>>16)&31==reg and a&65535==addr for a in w[i-14:i]),(l,hex(first),hex(addr))
  sha=hashlib.sha256(d[first-b:first-b+32]).hexdigest()
  out.append('    {'+','.join('0x%xu'%v for v in (l,first,q,ox,oz,px,pz))+',"'+sha+'"},')
 return '\n'.join(out+['};'])+'\n'
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--private-exes',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args();a.output.write_text(generate(a.private_exes))
