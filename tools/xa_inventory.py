"""Inventory XA audio channels from a local raw PS1 disc and ISO inventory."""
import argparse
import json
from collections import Counter
from pathlib import Path


def scan(disc, files):
    result = {}
    with open(disc, 'rb') as f:
        for path, entry in sorted(files.items()):
            if not path.upper().endswith('.XA'):
                continue
            size, lba = entry['bytes'], entry['lba']
            if size < 0 or lba < 0 or size % 2048:
                raise ValueError(f'Unsupported extent: {path}')
            f.seek(lba * 2352)
            counts = Counter()
            for i in range(size // 2048):
                b = f.read(2352)
                if (len(b) != 2352 or b[:12] != b'\0'+b'\xff'*10+b'\0'
                        or b[15] != 2 or b[16:20] != b[20:24]):
                    raise ValueError(f'Invalid sector: {path} + {i}')
                if b[18] & 4:
                    if not b[18] & 32:
                        raise ValueError(f'Audio not Form 2: {path} + {i}')
                    counts[b[16], b[17], b[19]] += 1
            result[path] = [dict(file=k[0], channel=k[1], coding=k[2], sectors=n)
                            for k, n in sorted(counts.items())]
    return result


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('disc', type=Path)
    p.add_argument('inventory', type=Path)
    a = p.parse_args()
    print(json.dumps(scan(a.disc, json.loads(a.inventory.read_text())['files']), indent=2))
