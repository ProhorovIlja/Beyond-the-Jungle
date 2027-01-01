#!/usr/bin/env python3
"""Read only locally owned retail 3DOBJ.BIN files for native view migration.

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
import sys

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


def campaign(disc):
    """Read exact eleven main-level tables using the pinned framework reader.

    This is data layout evidence only. Type IDs and dispatch code are local
    to each overlay; matching record size does not qualify its gameplay.
    """
    out = []
    for i in range(1, 12):
        path = f"PITFALL/LEVEL_{i:02}/GENERAL/3DOBJ.BIN"
        x = audit(disc.read(path))
        out.append({"level": i, "count": x["count"], "distinct_types": len(x["types"]),
                    "max_type": max(x["types"], default=None), "types": x["types"],
                    "active_census_sha256": x["active_census_sha256"]})
    return {"levels": out, "total": sum(x["count"] for x in out)}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("objects", type=Path, nargs="?")
    parser.add_argument("--disc", type=Path, help="locally owned CUE, census all eleven main levels")
    parser.add_argument("--framework-tools", type=Path, help="pinned PSXRecomp tools directory")
    parser.add_argument("--point", type=int, nargs=2, metavar=("X", "Z"))
    args = parser.parse_args()
    if bool(args.objects) == bool(args.disc):
        parser.error("provide exactly one raw table or --disc")
    if args.disc:
        if not args.framework_tools or args.point:
            parser.error("--disc requires --framework-tools and no --point")
        sys.path.insert(0, str(args.framework_tools.resolve()))
        from aot_overlay_pipeline import Disc
        output = campaign(Disc(args.disc))
    else:
        output = audit(args.objects.read_bytes(), args.point)
    print(json.dumps(output, indent=2))


if __name__ == "__main__":
    main()
