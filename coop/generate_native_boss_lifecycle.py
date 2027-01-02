#!/usr/bin/env python3
"""Bind the original boss fatal-animation boundary and native damage entry.

Only source addresses, exact instruction identities and verified operand
registers are emitted. No game code is included.
"""
import argparse
from pathlib import Path
from audit_native_boss_death_paths import PROFILES,derive
from audit_overlay_anchors import exe_words

def generate(folder):
    out=['/* Generated from the owned source boss fatal/retry branches. */',
         'typedef struct {uint32_t level,gp,hp,mode,fatal,frame,gate,gate_word,cond_reg,len_reg,damage,retry;const char *gate_sha,*damage_sha,*retry_sha;} NativeBossLifecycle;',
         'static const NativeBossLifecycle native_boss_lifecycle[]={']
    for p in PROFILES:
        row=derive(folder,p);level=row['level'];base,data,w=exe_words(folder/row['source'])
        def at(a):return w[(a-base)//4]
        v=lambda k:int(row[k],16)
        gate=v('animation_complete_gate');condition=(at(gate)>>21)&31
        # All three source branches test the result of original SLT; source
        # animation length is its second operand, preserved until delay slot.
        slt=at(gate-4);assert slt&63==0x2a and ((slt>>11)&31)==condition
        length=(slt>>16)&31
        frame=0x2f4 if level==12 else 0x2bc
        assert at(gate-8)>>26==43 if level!=12 else at(gate-12)>>26==43
        values=[level,v('gp'),v('hp'),v('fatal_mode'),row['fatal_value'],v('gp')+frame,gate,at(gate),condition,length,v('debit'),v('original_retry')]
        sha=row['source_identity'];out.append('    {'+','.join(f'0x{x:x}u' for x in values)+',"'+sha[hex(gate)]+'","'+sha[row['debit']]+'","'+sha[row['original_retry']]+'"},')
    return '\n'.join(out+['};'])+'\n'
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--private-exes',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args();a.output.write_text(generate(a.private_exes))
