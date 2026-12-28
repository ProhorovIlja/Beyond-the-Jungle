"""Conservative static traversal of PS-X EXE direct control flow."""
import argparse
import json
import struct
from pathlib import Path
from psx_calls import analyze


def trace(data):
    header = analyze(data)
    base = int(header['load'], 16)
    end = base + header['payload_bytes']
    pending = [int(header['entry'], 16)]
    seen, slots, indirect, external, calls = set(), set(), set(), set(), set()
    def inside(pc):
        return base <= pc < end and pc % 4 == 0
    def enqueue(pc):
        if inside(pc):
            pending.append(pc)
        else:
            external.add(pc)
    returns, indirect_calls, indirect_jumps, exceptions = set(), set(), set(), set()
    while pending:
        pc = pending.pop()
        if pc in seen:
            continue
        seen.add(pc)
        word, = struct.unpack_from('<I', data, 2048 + pc - base)
        op, rs, rt, fn = word >> 26, (word >> 21)&31, (word >> 16)&31, word&63
        jump = op in (2, 3)
        branch = op in (4,5,6,7) or (op == 1 and rt in (0,1,16,17)) or (16 <= op <= 19 and rs == 8)
        register = op == 0 and fn in (8,9)
        if jump or branch or register:
            if inside(pc+4):
                slots.add(pc+4)
            if jump:
                target = ((pc+4)&0xf0000000) | ((word&0x3ffffff)<<2)
                enqueue(target)
                if op == 3:
                    calls.add((pc,target))
                    enqueue(pc+8)
            elif branch:
                offset = (word&65535) - (65536 if word&32768 else 0)
                enqueue((pc+4+4*offset)&0xffffffff)
                enqueue(pc+8)
            else:
                indirect.add(pc)
                if fn == 9:
                    indirect_calls.add(pc)
                    enqueue(pc+8)
                elif rs == 31:
                    returns.add(pc)
                else:
                    indirect_jumps.add(pc)
        elif op == 0 and fn in (12,13):
            indirect.add(pc)  # exception transfer unresolved
            exceptions.add(pc)
        else:
            enqueue(pc+4)
    return {'method':'entry-rooted conservative traversal; indirect targets unresolved', 'reachable_instruction_addresses':len(seen|slots), 'delay_slots':len(slots), 'direct_call_sites':len(calls), 'indirect_or_exception_sites':len(indirect), 'outside_payload_targets':len(external), 'return_candidates':len(returns), 'indirect_calls':len(indirect_calls), 'indirect_jumps':len(indirect_jumps), 'exceptions':len(exceptions)}

if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('exe', type=Path)
    print(json.dumps(trace(p.parse_args().exe.read_bytes()), indent=2))
