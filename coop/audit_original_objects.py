#!/usr/bin/env python3
"""Read only locally owned retail Level01 3DOBJ.BIN for native view migration.

The original 0x80025170--0x800252AC loader separates the exact 868-byte
region records into resident arrays. This reports metadata and a census
hash; never exports or reconstructs the game content.
"""
import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path
import struct

REGIONS = 36
SLOTS = 32
REGION_BYTES = 868
NATIVE_RADIUS_SQUARED = 65000000


def audit(data, point=None):
    if len(data) != REGIONS * REGION_BYTES:
        raise ValueError(f"expected {REGIONS * REGION_BYTES} bytes, got {len(data)}")
    digest = hashlib.sha256()
    counts = []
    types = Counter()
    nearby = []
    for r in range(REGIONS):
        b = data[r * REGION_BYTES:(r + 1) * REGION_BYTES]
        n = b[864]  # native count, not the nonzero unused records
        if n > SLOTS:
            raise ValueError(f"region {r}: invalid active count {n}")
        counts.append(n)
        digest.update(bytes([n]))
        for j in range(n):
            flags = b[2*j:2*j+2]
            kind = b[64+j]
            pos = b[96+16*j:112+16*j]
            rot = b[608+8*j:616+8*j]
            digest.update(flags + bytes([kind]) + pos + rot)
            types[kind] += 1
            if point is not None:
                x, y, z, _ = struct.unpack('<4i', pos)
                d = (x - point[0])**2 + (z - point[1])**2
                if d <= NATIVE_RADIUS_SQUARED:
                    nearby.append({"region": r, "slot": j, "type": kind, "distance_squared": d})
    return {"count": sum(counts), "counts": counts, "types": dict(sorted(types.items())),
            "active_census_sha256": digest.hexdigest(), "nearby": nearby}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("objects", type=Path)
    parser.add_argument("--point", type=int, nargs=2, metavar=("X", "Z"))
    args = parser.parse_args()
    print(json.dumps(audit(args.objects.read_bytes(), args.point), indent=2))


if __name__ == "__main__":
    main()
