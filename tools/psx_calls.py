"""Report candidate direct calls in a locally supplied PS-X EXE."""
import argparse
import collections
import json
import struct
from pathlib import Path


def analyze(data):
    if len(data) < 2048 or data[:8] != b'PS-X EXE':
        raise ValueError('invalid PS-X EXE header')
    entry, _, base, size = struct.unpack_from('<4I', data, 16)
    if size % 4 or base % 4 or size > len(data) - 2048 or base + size > 2**32:
        raise ValueError('invalid payload bounds')
    if not base <= entry < base + size or entry % 4:
        raise ValueError('invalid entry point')
    calls = collections.defaultdict(list)
    external = collections.defaultdict(list)
    for i, (word,) in enumerate(struct.iter_unpack('<I', data[2048:2048+size])):
        if word >> 26 == 3:
            pc = base + 4*i
            target = ((pc+4) & 0xf0000000) | ((word & 0x3ffffff) << 2)
            (calls if base <= target < base+size else external)[target].append(pc)
    def rows(mapping):
        return [{'target': f'0x{k:08x}', 'sites': [f'0x{x:08x}' for x in v]} for k,v in sorted(mapping.items())]
    return {'method': 'raw JAL scan; code/data not distinguished', 'entry': f'0x{entry:08x}', 'load': f'0x{base:08x}', 'payload_bytes': size, 'internal': rows(calls), 'external': rows(external)}


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('exe', type=Path)
    args = parser.parse_args()
    print(json.dumps(analyze(args.exe.read_bytes()), indent=2))
