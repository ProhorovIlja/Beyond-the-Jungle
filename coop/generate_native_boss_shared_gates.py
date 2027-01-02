"""Generate exact native source gates for the single Kryll cannon and boss HUD.
Only identities and original register/read sites are published, not game code.
"""
import argparse,hashlib
from pathlib import Path
from audit_overlay_anchors import exe_words
HUD=[
(12,'pitfall_gladlev_boss.exe',0x294,0x80027060,0x8001b554),
(13,'pitfall_kryllev_boss2.exe',0x2a4,0x8003568c,0x8001cf64),
(14,'pitfall_bakulev_boss4.exe',0x2a4,0x80029890,0x8001bd98)]
def generate(directory):
 out=['/* Verified original source sites. */',
 'typedef struct {unsigned level;uint32_t pc,word,reg;const char *sha;} NativeBossSharedGate;',
 'typedef struct {unsigned level;uint32_t hp,entry,call;const char *entry_sha,*call_sha;} NativeBossHUD;',
 'static const NativeBossHUD native_boss_hud_sites[]={']
 for level,file,offset,entry,call in HUD:
  b,d,w=exe_words(directory/file)
  val=lambda a:w[(a-b)//4]
  sha=lambda a:hashlib.sha256(d[a-b:a-b+32]).hexdigest()
  assert val(call)>>26==3 and ((val(call)&0x3ffffff)*4|0x80000000)==entry
  assert any(val(a)==0x8f840000|offset for a in range(entry,entry+0x200,4))
  out.append(f'    {{{level}u,0x{offset:x}u,0x{entry:08x}u,0x{call:08x}u,"{sha(entry)}","{sha(call)}"}},')
 out+=['};','static const NativeBossSharedGate native_kryll_script_sites[]={']
 b,d,w=exe_words(directory/'pitfall_kryllev_boss2.exe')
 sites=[0x8003ab74,0x8003ac20,0x8003ac28]
 for pc in sites:
  idx=(pc-b)//4
  out.append(f'    {{13u,0x{pc:08x}u,0x{w[idx]:08x}u,0u,"{hashlib.sha256(d[pc-b:pc-b+32]).hexdigest()}"}},')
 b,d,w=exe_words(directory/'pitfall_bakulev_boss4.exe')
 pc=0x8002bfa0
 out+=['};',f'static const NativeBossSharedGate native_scourge_script_site={{14u,0x{pc:08x}u,0x{w[(pc-b)//4]:08x}u,0u,"{hashlib.sha256(d[pc-b:pc-b+32]).hexdigest()}"}};']
 pc=0x8001bda8
 out.append(f'static const NativeBossSharedGate native_scourge_world_site={{14u,0x{pc:08x}u,0x{w[(pc-b)//4]:08x}u,0u,"{hashlib.sha256(d[pc-b:pc-b+32]).hexdigest()}"}};')
 pc=0x8001bc20
 out.append(f'static const NativeBossSharedGate native_scourge_mechanism_world_site={{14u,0x{pc:08x}u,0x{w[(pc-b)//4]:08x}u,0u,"{hashlib.sha256(d[pc-b:pc-b+32]).hexdigest()}"}};')
 out.append('static const NativeBossSharedGate native_scourge_distance_sites[]={')
 for pc,offset in ((0x80023a3c,8),(0x80023a54,0),(0x80023a70,4)):
  out.append(f'    {{14u,0x{pc:08x}u,0x{w[(pc-b)//4]:08x}u,{offset}u,"{hashlib.sha256(d[pc-b:pc-b+32]).hexdigest()}"}},')
 out.append('};')
 return '\n'.join(out)+'\n' 
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--private-exes',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args();a.output.write_text(generate(a.private_exes))
