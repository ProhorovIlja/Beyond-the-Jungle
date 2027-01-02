"""Bind the original repeatedly called results-panel clear-frame helper.
Only native identity/addresses from each owned overlay; no game code emitted.
"""
import argparse,hashlib,re
from pathlib import Path
from audit_overlay_anchors import exe_words,shape

def generate(folder,results):
 b,d,w=exe_words(folder/'pitfall_level_02_pitfall.exe');sig=list(map(shape,w[(0x8002b404-b)//4:(0x8002b404-b)//4+16]))
 rows=[]
 for line in results.read_text().splitlines():
  if line.startswith('    {'):
   rows.append([int(x,16) for x in re.findall(r'0x([0-9a-f]+)u',line.split(',"')[0])])
 out=['/* Actual original results frame helpers, used only while source result is active. */','typedef struct {uint32_t level,entry;const char *sha;} NativeResultAutosave;','static const NativeResultAutosave native_result_autosaves[]={']
 for row in rows:
  level,bonus,gate=row[0],row[6],row[2];b,d,w=exe_words(folder/f'pitfall_level_{level:02}_pitfall.exe');s=list(map(shape,w));m=[b+4*i for i in range(len(s)-len(sig)+1)if s[i:i+len(sig)]==sig];assert len(m)==1,(level,m);entry=m[0]
  calls=[b+4*i for i in range((bonus-b)//4,(gate-b)//4) if w[i]>>26==3 and ((w[i]&0x3ffffff)*4|0x80000000)==entry];assert len(calls)>=2,(level,calls)
  sha=hashlib.sha256(d[entry-b:entry-b+32]).hexdigest();out.append(f'    {{0x{level:x}u,0x{entry:x}u,"{sha}"}},')
 return '\n'.join(out+['};'])+'\n'
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--private-exes',type=Path,required=True);p.add_argument('--results',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args();a.output.write_text(generate(a.private_exes,a.results))
