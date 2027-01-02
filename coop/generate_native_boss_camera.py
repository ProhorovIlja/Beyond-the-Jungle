#!/usr/bin/env python3
"""Bind only original boss camera functions/fields, from owned overlays.
No game instructions or artwork are emitted; exact 32-byte identity digests
protect the resident source. Gladiator follow is inline; the other two use
the actual source selector and follow calls from their original frame loop.
"""
import argparse,hashlib
from pathlib import Path
from audit_overlay_anchors import exe_words

# GP word/halfword fields (aligned to words), original follow writes and
# original persistent camera target, center, origin, selection and masks.
# The shared world fields (phase, clocks, battle HP) are deliberately absent.
PROFILES=[
 (12,'pitfall_gladlev_boss.exe',0x8005a268,0x80026318,0x8001bf68,0,0,0x8001bfe8,0x8001c2a8,
  0x80051bf0,0x80051c00,0x1dc,0x1d8,0x1ec,0x1f4,0x820,0,0,
  [0x1d8,0x1dc,0x1e0,0x1e8,0x1ec,0x1f0,0x1f4,0x208,0x20c,0x820,0x8c0,0x908],
  [0x80051bf0,0x80051bf4,0x80051bf8,0x80051c00,0x80051c04,0x80051c08,0x8005e08c,0x8005e090,0x8005e094,0x8005ab28,0x8005ab2c]),
 (13,'pitfall_kryllev_boss2.exe',0x800678f0,0x80034fa8,0x8001d274,0x8003508c,0x8001d290,0x80034474,0x8001d880,
  0x8005f580,0x8005f590,0x238,0x234,0x250,0x258,0x6d4,0x800681ac,0x800680bc,
  [0x234,0x238,0x23c,0x244,0x248,0x250,0x254,0x258,0x25c,0x6d4,0x760,0x7a0,0x7b0,0x7d8,0x83c,0x840,0x880,0x890,0x8f8,0x918],
  [0x8005f580,0x8005f584,0x8005f588,0x8005f590,0x8005f594,0x8005f598,0x8005fd90,0x8005fd94,0x8005fd98,0x80068050,0x80068054,0x800681ac,0x800681b0,0x800680bc,0x800680c0]),
 (14,'pitfall_bakulev_boss4.exe',0x8005c728,0x800291ac,0x8001bf84,0x80029290,0x8001bfa0,0x8002892c,0x8001c5d0,
  0x80054500,0x80054510,0x23c,0x238,0x24c,0x254,0x604,0x8005ced0,0x8005cdf0,
  [0x238,0x23c,0x240,0x244,0x24c,0x250,0x254,0x258,0x260,0x264,0x604,0x678,0x6a8,0x6b8,0x728,0x72c,0x770,0x784,0x78c,0x7e4,0x800],
  [0x80054500,0x80054504,0x80054508,0x80054510,0x80054514,0x80054518,0x80054e00,0x80054e04,0x80054e08,0x8005cda0,0x8005cda4,0x8005ced0,0x8005ced4,0x8005cdf0,0x8005cdf4])
]

def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--private-exes',type=Path,required=True);a=p.parse_args()
 print('/* Original boss camera source contracts (owned overlay identity digests only). */\nstatic const NativeBossCamera native_boss_cameras[]={')
 for level,file,gp,sel,scall,sel2,s2call,follow,fcall,origin,center,angles,dist,target_angles,target_dist,target,mask1,mask2,gpo,absolute in PROFILES:
  base,data,w=exe_words(a.private_exes/file)
  def sha(x): assert base<=x<=base+len(data)-32;return hashlib.sha256(data[x-base:x-base+32]).hexdigest()
  def jal(pc,fn): assert w[(pc-base)//4]>>26==3 and ((w[(pc-base)//4]&0x3ffffff)*4|0x80000000)==fn,(file,hex(pc))
  jal(scall,sel)
  if sel2:jal(s2call,sel2);jal(fcall,follow)
  addresses=sorted(set([gp+v for v in gpo]+absolute))
  assert len(addresses)<=48 and not any(x&3 for x in addresses)
  nums=[level,gp,sel,scall+8,sel2,s2call+8 if sel2 else 0,follow,fcall+8 if sel2 else fcall,
        origin,center,angles,dist,target_angles,target_dist,target,mask1,mask2,len(addresses)]
  print('    {'+','.join('0x%xu'%n for n in nums)+','+','.join('"%s"'%sha(x) if x else 'NULL' for x in (sel,scall,sel2,s2call,follow,fcall))+',{'+','.join('0x%xu'%n for n in addresses)+'}},')
 print('};')
if __name__=='__main__':main()
