#!/usr/bin/env python3
"""Attach the existing successful checkpoint events to the online save bridge."""
import pathlib
import sys

def apply(data):
    declaration = b'extern void btj_netplay_checkpoint_event(void);\n'
    if declaration in data:
        raise ValueError('checkpoint bridge already inserted')
    for seat in (b'p1', b'p2'):
        event = b'psx_mod_counter_add("btj.ingress.shared_checkpoint_' + seat + b'",1);'
        if data.count(event) != 1:
            raise ValueError('expected one checkpoint commit event: ' + seat.decode())
        data = data.replace(event, event + b' btj_netplay_checkpoint_event();')
    return declaration + data

if __name__ == '__main__':
    if len(sys.argv) != 2:
        raise SystemExit('usage: btj_checkpoint_ingress.py GENERATED_INGRESS_C')
    path = pathlib.Path(sys.argv[1])
    path.write_bytes(apply(path.read_bytes()))
