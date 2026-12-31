"""Inspect original object-table metadata on the user's own raw Mode2 disc.

No asset extraction, names guessed from IDs, or external game data downloads.
By default retains the v15 counts-only report; --kind selects another table,
and --slots emits local fixture coordinates for the selected level/type.
"""
import argparse
import collections
import pathlib
import struct
from dataclasses import dataclass

SECTOR = 2352
DATA = 2048
REGIONS = 36
REGION_BYTES = 484
SLOTS = 16


@dataclass(frozen=True)
class Layout:
    filename: str
    stride: int
    slots: int
    count_offset: int
    type_offset: int
    position_offset: int
    type_mask: int = 0xff


# Derived from the original Level01 harness, not a global ID/name mapping.
LAYOUTS = {
    "monster": Layout("MONSTER.BIN", 484, 16, 480, 336, 32),
    "mechanic": Layout("MECHANIC.BIN", 772, 32, 768, 64, 96),
    "powerup": Layout("POWERUP.BIN", 772, 32, 768, 64, 96, 0x7f),
}


@dataclass(frozen=True)
class Placement:
    region: int
    slot: int
    type_id: int
    raw_type: int
    x: int
    y: int
    z: int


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



def placements(b, layout):
    if len(b) != REGIONS * layout.stride:
        raise ValueError(f"unexpected {layout.filename} table length: {len(b)}")
    for r in range(REGIONS):
        part = b[r * layout.stride:(r + 1) * layout.stride]
        count = part[layout.count_offset]
        if count > layout.slots:
            raise ValueError(f"invalid {layout.filename} region {r} slot count {count}")
        for slot in range(count):
            raw = part[layout.type_offset + slot]
            xyz = struct.unpack_from("<iii", part, layout.position_offset + 16 * slot)
            yield Placement(r, slot, raw & layout.type_mask, raw, *xyz)


def read_tables(path, levels, kinds):
    with path.open("rb") as f:
        p = sector(f, 16)
        if p[:7] != b"\x01CD001\x01":
            raise ValueError("expected retail raw Mode2 ISO9660 disc")
        root = record(p[156:156 + p[156]])
        pitfall = child(f, root, "PITFALL", True)
        for level in levels:
            if not 1 <= level <= 11:
                raise ValueError(f"unexpected level {level}")
            ld = child(f, pitfall, f"LEVEL_{level:02d}", True)
            general = child(f, ld, "GENERAL", True)
            for kind in kinds:
                layout = LAYOUTS[kind]
                entry = child(f, general, layout.filename, False)
                rows = list(placements(extent(f, *entry[:2]), layout))
                yield level, kind, rows


def catalog(path):
    # Compatible with the v15 default report, with mechanic length validation.
    pending = {}
    for level, kind, rows in read_tables(path, range(1, 12), ["monster", "mechanic"]):
        if kind == "monster":
            pending[level] = dict(sorted(collections.Counter(p.type_id for p in rows).items()))
        else:
            yield level, pending.pop(level), REGIONS * LAYOUTS[kind].stride


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("disc_bin", type=pathlib.Path)
    parser.add_argument("--level", type=int, choices=range(1, 12))
    parser.add_argument("--kind", choices=["all", *LAYOUTS])
    parser.add_argument("--type-id", type=lambda x: int(x, 0))
    parser.add_argument("--slots", action="store_true",
                        help="print actual fixture region/slot and original XYZ locally")
    args = parser.parse_args()
    if args.type_id is not None and not 0 <= args.type_id <= 255:
        parser.error("--type-id must be 0..255")
    if args.slots and (args.level is None or args.kind in (None, "all")):
        parser.error("--slots requires one explicit --level and --kind")
    if args.level is None and args.kind is None and args.type_id is None and not args.slots:
        print("level\ttype counts (overlay-local)\tmechanic table bytes")
        for level, counts, mechanic_bytes in catalog(args.disc_bin):
            print(f"{level:02d}\t{counts}\t{mechanic_bytes}")
        return
    levels = [args.level] if args.level is not None else range(1, 12)
    kinds = list(LAYOUTS) if args.kind in (None, "all") else [args.kind]
    if args.slots:
        print("level\tkind\tregion\tslot\ttype\traw\tx\ty\tz")
    else:
        print("level\tkind\ttype counts (overlay-local)")
    for level, kind, rows in read_tables(args.disc_bin, levels, kinds):
        selected = [p for p in rows if args.type_id is None or p.type_id == args.type_id]
        if args.slots:
            for p in selected:
                print(f"{level:02d}\t{kind}\t{p.region}\t{p.slot}\t{p.type_id}\t0x{p.raw_type:02x}\t{p.x}\t{p.y}\t{p.z}")
        else:
            print(f"{level:02d}\t{kind}\t{dict(sorted(collections.Counter(p.type_id for p in selected).items()))}")


if __name__ == "__main__":
    main()
