#!/usr/bin/env python3
"""Read-only inventory of guarded native PC/identity migration candidates.

Input: legitimately obtained, locally extracted PS-X EXE overlays. This tool
never extracts/distributes executable bytes, patches a hook or removes a
runtime identity guard. Instruction-shape candidates are NOT verified matches:
manually review register/stack/GP/data/call contracts before using them.
"""
import argparse
import hashlib
import json
import re
import struct
import sys
from collections import defaultdict
from pathlib import Path


def exe_words(path):
    return exe_words_bytes(Path(path).read_bytes(), str(path))


def exe_words_bytes(raw, name):
    if len(raw) < 2048 or raw[:8] != b"PS-X EXE":
        raise ValueError(f"{name}: not a PS-X EXE")
    base, size = struct.unpack_from("<II", raw, 0x18)
    if base & 3 or size & 3 or size > len(raw) - 2048:
        raise ValueError(f"{name}: invalid load range")
    payload = raw[2048:2048 + size]
    return base, payload, struct.unpack(f"<{size // 4}I", payload)


def shape(word):
    """Match opcode/register form, not relocated immediates or branch targets."""
    op = word >> 26
    if op in (2, 3):
        return word & 0xFC000000
    if op in (1, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15,
              32, 33, 34, 35, 36, 37, 38, 40, 41, 42, 43, 46, 48, 50, 56, 58):
        return word & 0xFFFF0000
    return word


def reference_anchors(source, exe):
    names = defaultdict(list)
    for name, digest in re.findall(
            r'static const char (\w+)\[\]\s*=\s*"([0-9a-f]{64})"', source):
        names[digest].append(name)
    # Named hashes can protect several sites with identical instruction
    # bytes. Resolve any direct identity(PC, name) call against its declared
    # address before resorting to a unique hash search.
    declared = defaultdict(set)
    for raw_pc, label in re.findall(
            r'identity\(\s*(0x[0-9a-fA-F]+)[uU]?\s*,\s*(\w+)\s*\)', source):
        declared[label].add(int(raw_pc, 16))
    base, data, words = exe
    hits = defaultdict(list)
    for i in range(len(words) - 7):
        digest = hashlib.sha256(data[4*i:4*i+32]).hexdigest()
        if digest in names:
            hits[digest].append(i)
    anchors = {}
    unmatched = []
    for digest, labels in names.items():
        candidates = hits[digest]
        for label in labels:
            if declared[label]:
                for pc in sorted(declared[label]):
                    name = label if len(declared[label]) == 1 else f"{label}_{pc:08x}"
                    off = pc - base
                    if off < 0 or off % 4 or off + 32 > len(data):
                        unmatched.append({"name": name, "reference_pc": f"{pc:08x}",
                                          "reason": "declared address outside reference"})
                    elif hashlib.sha256(data[off:off+32]).hexdigest() != digest:
                        unmatched.append({"name": name, "reference_pc": f"{pc:08x}",
                                          "reason": "declared digest differs at reference address"})
                    else:
                        i = off // 4
                        anchors[name] = (pc, data[off:off+32], tuple(map(shape, words[i:i+8])))
                continue
            if len(candidates) != 1:
                unmatched.append({"name": label, "reference_matches": len(candidates)})
                continue
            i = candidates[0]
            anchors[label] = (base + i*4, data[i*4:i*4+32],
                              tuple(map(shape, words[i:i+8])))
    # Literal identity(address, digest) checks are equally important, and
    # their explicit address disambiguates identical instruction sequences.
    # Require the declared address and exact hash to agree with the reference;
    # never silently relocate a stale guard in its own reference overlay.
    literals = set(re.findall(
        r'identity\(\s*(0x[0-9a-fA-F]+)[uU]?\s*,\s*"([0-9a-f]{64})"\s*\)', source))
    for raw_pc, digest in sorted(literals):
        pc = int(raw_pc, 16)
        name = f"literal_{pc:08x}_{digest[:12]}"
        off = pc - base
        if off < 0 or off % 4 or off + 32 > len(data):
            unmatched.append({"name": name, "reference_pc": f"{pc:08x}",
                              "reason": "declared address outside reference"})
            continue
        chunk = data[off:off+32]
        if hashlib.sha256(chunk).hexdigest() != digest:
            unmatched.append({"name": name, "reference_pc": f"{pc:08x}",
                              "reason": "declared digest differs at reference address"})
            continue
        i = off // 4
        anchors[name] = (pc, chunk, tuple(map(shape, words[i:i+8])))
    return anchors, unmatched


def classify(anchors, exe):
    base, data, words = exe
    shape_targets = {row[2] for row in anchors.values()}
    shapes = defaultdict(list)
    masked = tuple(map(shape, words))
    for i in range(len(masked) - 7):
        key = masked[i:i+8]
        if key in shape_targets:
            shapes[key].append(base + i*4)
    output = {}
    for name, (pc, code, key) in anchors.items():
        exact = []
        start = 0
        while True:
            off = data.find(code, start)
            if off < 0:
                break
            if off % 4 == 0:
                exact.append(base + off)
            start = off + 1
        plausible = shapes[key]
        kind = ("same_pc_exact" if pc in exact else "shifted_exact" if len(exact) == 1
                else "ambiguous_exact" if exact else "shape_candidate" if len(plausible) == 1
                else "ambiguous_shape" if plausible else "not_found")
        # Never output executable bytes, only addresses and counts.
        output[name] = dict(reference_pc=f"{pc:08x}", classification=kind,
                            exact_pcs=[f"{v:08x}" for v in exact],
                            shape_count=len(plausible),
                            unique_shape_pc=f"{plausible[0]:08x}" if len(plausible) == 1 else None)
    return output


# Original campaign consists of eleven main overlays plus three dedicated
# boss programs. Only their code identities/locations are reported.
CAMPAIGN = [(f"level{i:02}", f"PITFALL/LEVEL_{i:02}/PITFALL.EXE") for i in range(1,12)] + [
    ("gladiator", "PITFALL/GLADLEV/BOSS.EXE"),
    ("krill", "PITFALL/KRYLLEV/BOSS2.EXE"),
    ("bakuu", "PITFALL/BAKULEV/BOSS4.EXE"),
]


def audit_images(source, reference, overlays):
    anchors, unmatched = reference_anchors(source, reference)
    report = {"reference_anchors": len(anchors), "unmatched_reference": unmatched, "overlays": {}}
    for name, image in overlays:
        if not name or name in report["overlays"]:
            raise ValueError("overlay names must be unique")
        hits = classify(anchors, image)
        counts = defaultdict(int)
        for value in hits.values():
            counts[value["classification"]] += 1
        report["overlays"][name] = {"counts": dict(counts), "anchors": hits}
    return report


def audit_campaign(source, disc):
    reference = exe_words_bytes(disc.read(CAMPAIGN[0][1]), CAMPAIGN[0][1])
    return audit_images(source, reference,
                        ((name, exe_words_bytes(disc.read(path), path)) for name, path in CAMPAIGN))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--ingress", type=Path, required=True)
    parser.add_argument("--reference", type=Path)
    parser.add_argument("--overlay", action="append", metavar="NAME=EXE")
    parser.add_argument("--disc", type=Path, help="audit all eleven retail levels and three bosses directly from owned CUE")
    parser.add_argument("--framework-tools", type=Path)
    args = parser.parse_args()
    source = args.ingress.read_text()
    if args.disc:
        if args.reference or args.overlay or not args.framework_tools:
            parser.error("--disc needs --framework-tools and cannot be combined with --reference/--overlay")
        sys.path.insert(0,str(args.framework_tools.resolve()))
        from aot_overlay_pipeline import Disc
        report = audit_campaign(source, Disc(args.disc))
    else:
        if not args.reference or not args.overlay:
            parser.error("provide both --reference and --overlay, or --disc")
        overlays=[]
        for arg in args.overlay:
            name, sep, path = arg.partition("=")
            if not sep or not path:
                parser.error("--overlay must be a unique NAME=EXE")
            overlays.append((name, exe_words(path)))
        report = audit_images(source, exe_words(args.reference), overlays)
    print(json.dumps(report, indent=2, sort_keys=True))


if __name__ == "__main__":
    main()
