#!/usr/bin/env python3
"""Identify original boss fatal damage and retry edges from the owned overlays.

This is a source contract only, not a claim that two-seat death is integrated.
It avoids treating all three boss HP counters or animation state ids alike.
No original program bytes are exported; only addresses and identity digests.
"""
import argparse,hashlib,json
from pathlib import Path
from audit_overlay_anchors import exe_words

# level, file, gp, debit, hp offset, fatal branch, mode offset/state, retry
# dispatch, completion branch, native retry entry/first mutation, native life debit
PROFILES=(
 (12,'pitfall_gladlev_boss.exe',0x8005a268,0x8002748c,0x294,0x8002749c,0x404,13,0x800188c8,0x8001cee8,0x8001cf28,0x80029e48,0x80029ea0,0x298),
 (13,'pitfall_kryllev_boss2.exe',0x800678f0,0x8003597c,0x2a4,0x8003598c,0x370,19,0x80019dd8,0x8001e0ec,0x8001e16c,0x8001e1c4,0x8001e1f4,0x2a8),
 (14,'pitfall_bakulev_boss4.exe',0x8005c728,0x80029b80,0x2a4,0x80029b90,0x360,19,0x80018cd8,0x8001ceb8,0x8001cee0,0x8001cee8,0x8001cff0,0x2a8),
)

def derive(folder,p):
    level,name,gp,debit,hp,fatal,mode,dead,table,handler,complete,retry,life,life_offset=p
    base,data,w=exe_words(folder/name)
    def word(addr):return w[(addr-base)//4]
    def sha(addr):return hashlib.sha256(data[addr-base:addr-base+32]).hexdigest()
    assert word(debit)==0x8f820000|hp
    assert word(debit+8)==0x00441023 and word(debit+12)==0xaf820000|hp
    survived=word(fatal)
    if level==14:
        assert survived>>26==7 and (survived>>21)&31==2  # BGTZ
    else:
        assert survived>>16==0x0441                     # BGEZ
    assert word(table+4*dead)==handler
    assert word(complete)>>26==5  # actual animation-finished branch
    assert word(life)>>26==43 and (word(life)>>21)&31==28 and word(life)&0xffff==life_offset
    if level==12:
        assert word(0x800274a4)==0xaf820404
        assert word(0x8001cf38)>>26==3 and ((word(0x8001cf38)&0x3ffffff)*4|0x80000000)==retry
    elif level==13:
        assert word(0x80035998)==0xaf830370
        assert word(0x800359ac)==0xaf8202b8 and word(0x800359bc)==0xaf8202b8
    else:
        assert word(0x80029b9c)==0xaf830360 and word(0x80029ba4)==0xaf8302b4
    return dict(level=level,source=name,gp=hex(gp),hp=hex(gp+hp),native_survives='hp>0' if level==14 else 'hp>=0',
        debit=hex(debit),fatal_branch=hex(fatal),fatal_mode=hex(gp+mode),fatal_value=dead,
        original_death_handler=hex(handler),animation_complete_gate=hex(complete),
        original_retry=hex(retry),original_life_debit=hex(life),native_retry_counter=hex(gp+life_offset),
        source_identity={hex(a):sha(a) for a in (debit,fatal,handler,complete,retry,life)})

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--private-exes',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args()
    rows=[derive(a.private_exes,p)for p in PROFILES]
    a.output.write_text(json.dumps({'scope':'Original source-only boss fatal/retry contract. No cooperative lifecycle runtime coverage.','source_passed':len(rows),'profiles':rows},indent=2,sort_keys=True)+'\n')

if __name__=='__main__':main()
