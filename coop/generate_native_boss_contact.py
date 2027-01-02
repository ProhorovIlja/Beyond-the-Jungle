"""Pin the original Gladiator movement/contact call and native damage debit.
Original contact is replayed only in the existing isolated player scope;
world/boss effects from that replay are not yet accepted.
"""
import argparse,hashlib
from pathlib import Path
from audit_overlay_anchors import exe_words
def generate(path):
 b,d,w=exe_words(path);word=lambda a:w[(a-b)//4];sha=lambda a,n:hashlib.sha256(d[a-b:a-b+n]).hexdigest()
 assert word(0x8001b9ac)>>26==3 and ((word(0x8001b9ac)&0x3ffffff)*4|0x80000000)==0x80020548
 # Original main-loop contact eligibility gates and personal damage store.
 assert word(0x8001b968)==0x8f8302f0 and word(0x8001b978)==0x8f82041c
 assert word(0x8001b988)==0x8f8201bc and word(0x8001b998)==0x8f8201c4
 assert word(0x8002748c)==0x8f820294 and word(0x80027498)==0xaf820294
 return ('/* Original Gladiator contact and native health debit identities. */\n'
         '#define BOSS_CONTACT_ENTRY 0x80020548u\n#define BOSS_CONTACT_CALL 0x8001b9acu\n#define BOSS_CONTACT_RET 0x8001b9b4u\n'
         '#define BOSS_CONTACT_GATE 0x8001b968u\n#define BOSS_DAMAGE_ENTRY 0x8002748cu\n'
         f'static const char boss_contact_entry_sha[]="{sha(0x80020548,32)}";\n'
         f'static const char boss_contact_call_sha[]="{sha(0x8001b9ac,32)}";\n'
         f'static const char boss_contact_gate_sha[]="{sha(0x8001b968,32)}";\n'
         f'static const char boss_damage_entry_sha[]="{sha(0x8002748c,32)}";\n')
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--private-exe',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args();a.output.write_text(generate(a.private_exe))
