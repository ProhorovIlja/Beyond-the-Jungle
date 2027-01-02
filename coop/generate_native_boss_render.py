#!/usr/bin/env python3
"""Bind original boss frame replay, flip and character draw boundaries.
Uses PSXRecomp's existing original-code render transaction (not geometry
recreation). Emit source addresses/digests only, not retail code.
"""
import argparse,hashlib
from pathlib import Path
from audit_overlay_anchors import exe_words

# Start after original pad/scene admission, before frame background/OT setup.
# Stop immediately before original display flip (the framework owns it).
PROFILES=(
 (12,'pitfall_gladlev_boss.exe',0x8005a268,0x8001ad40,0x8001bd10,0x8001c36c,0x80033b7c,0x80023180,0x28c,0x788,0x1bc,0x1c4,0x800419cc,0x80058640,0x80058644,0x80037b94,0x80037630,0x8001b154,0x8001b51c,0x8001b900,0x8001bbe8,0x8001bca8,0x1d0,0x8005abd4,4,0x80062fb0,0x2000,0x724),
 (13,'pitfall_kryllev_boss2.exe',0x800678f0,0x8001cb6c,0x8001d70c,0x8001d8c0,0x80040610,0x80030c4c,0x2a0,0x658,0x1b0,0x1a0,0x8004e394,0x80065cc8,0x80065ccc,0x8004474c,0x800441e8,0x8001cf34,0x8001d21c,0x8001d400,0x8001d558,0x8001d658,0x1f8,0x80068110,4,0x80075b3c,0x4000,0x5f0),
 (14,'pitfall_bakulev_boss4.exe',0x8005c728,0x8001ba0c,0x8001c4a4,0x8001c654,0x800342b0,0x800261c8,0x2a0,0x7c0,0x160,0x168,0x800426b8,0x8005ab00,0x8005ab04,0x800389f0,0x8003848c,0x8001bd80,0x8001bf24,0x8001c2fc,0x8001c350,0x8001c450,0x230,0x80070dcc,0x100,0x8006b840,0x4000,0x52c),
)
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--private-exes',type=Path,required=True);a=p.parse_args()
 print('/* Original source draw replay and player-model call guards. */\nstatic const NativeBossRender native_boss_renders[]={')
 for level,file,gp,start,stop,flip,body,bodycall,heading,root,menu,choice,vsync,counter,prior,drawot,drawsync,split,split2,split3,last,tail,index,ot0,stride0,ot1,stride1,packet in PROFILES:
  base,data,w=exe_words(a.private_exes/file)
  def sha(x): assert base<=x<=base+len(data)-32;return hashlib.sha256(data[x-base:x-base+32]).hexdigest()
  def word(x):return w[(x-base)//4]
  for pc,fn in [(stop,flip),(bodycall,body)]: assert word(pc)>>26==3 and ((word(pc)&0x3ffffff)*4|0x80000000)==fn
  vals=[level,gp,start,word(start),stop,flip,body,bodycall+8,heading,root,menu,choice,vsync,counter,prior,drawot,drawsync,split,split2,split3,last,tail,index,ot0,stride0,ot1,stride1,packet]
  print('    {'+','.join('0x%xu'%n for n in vals)+','+','.join('"%s"'%sha(x) for x in (start,stop,flip,body,bodycall,vsync,drawot,drawsync,split,split2,split3,last,tail))+'},')
 print('};')
if __name__=='__main__':main()
