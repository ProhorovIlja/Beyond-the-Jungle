"""Read the local owned retail raw Mode2 disc's monster table metadata.

Print derived counts only, never extract or distribute any original file.
Type IDs are local to each overlay, NOT a global enemy-name mapping.
"""
import argparse
import collections
import pathlib
import struct

SECTOR = 2352
DATA = 2048
REGIONS = 36
REGION_BYTES = 484
SLOTS = 16


def sector(f, lba):
    f.seek(lba * SECTOR + 24)
    b = f.read(DATA)
    if len(b) != DATA:
        raise ValueError(f"short sector at {lba}")
    return b


def extent(f, lba, size):
    if not 0 <= size <= 16 * 1024 * 1024:
        raise ValueError("unexpected ISO extent size")
    return b"".join(sector(f, lba + i) for i in range((size + DATA - 1) // DATA))[:size]


def record(r):
    if len(r) < 34 or r[0] != len(r) or 33 + r[32] > len(r):
        raise ValueError("invalid ISO directory record")
    return (struct.unpack_from("<I", r, 2)[0],
            struct.unpack_from("<I", r, 10)[0],
            bool(r[25] & 2),
            r[33:33 + r[32]].decode("ascii").split(";")[0])


def children(f, lba, size):
    b = extent(f, lba, size)
    i = 0
    while i < len(b):
        n = b[i]
        if not n:
            i = (i // DATA + 1) * DATA
            continue
        if n > min(DATA - i % DATA, len(b) - i):
            raise ValueError("record crosses sector")
        yield record(b[i:i + n])
        i += n


def child(f, parent, name, directory):
    matches = [r for r in children(f, *parent[:2]) if r[3] == name and r[2] == directory]
    if len(matches) != 1:
        raise ValueError(f"expected exactly one {name}")
    return matches[0]


def catalog(path):
    with path.open("rb") as f:
        p = sector(f, 16)
        if p[:7] != b"\x01CD001\x01":
            raise ValueError("expected retail raw Mode2 ISO9660 disc")
        root = record(p[156:156 + p[156]])
        pitfall = child(f, root, "PITFALL", True)
        for level in range(1, 12):
            ld = child(f, pitfall, f"LEVEL_{level:02d}", True)
            general = child(f, ld, "GENERAL", True)
            mon = child(f, general, "MONSTER.BIN", False)
            mech = child(f, general, "MECHANIC.BIN", False)
            if mon[1] != REGIONS * REGION_BYTES:
                raise ValueError(f"unexpected monster table length level {level}")
            b = extent(f, *mon[:2])
            counts = collections.Counter()
            for r in range(REGIONS):
                region = b[r * REGION_BYTES:(r + 1) * REGION_BYTES]
                n = region[480]
                if n > SLOTS:
                    raise ValueError(f"invalid region {r} slot count level {level}")
                counts.update(region[336:336 + n])
            yield level, dict(sorted(counts.items())), mech[1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("disc_bin", type=pathlib.Path)
    args = parser.parse_args()
    print("level\ttype counts (overlay-local)\tmechanic table bytes")
    for level, counts, mechanic_bytes in catalog(args.disc_bin):
        print(f"{level:02d}\t{counts}\t{mechanic_bytes}")


if __name__ == "__main__":
    main()
