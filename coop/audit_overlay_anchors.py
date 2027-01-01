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
from collections import defaultdict
from pathlib import Path


def exe_words(path):
    raw = Path(path).read_bytes()
    if len(raw) < 2048 or raw[:8] != b"PS-X EXE":
        raise ValueError(f"{path}: not a PS-X EXE")
    base, size = struct.unpack_from("<II", raw, 0x18)
    if base & 3 or size & 3 or size > len(raw) - 2048:
        raise ValueError(f"{path}: invalid load range")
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
            if len(candidates) != 1:
                unmatched.append({"name": label, "reference_matches": len(candidates)})
                continue
            i = candidates[0]
            anchors[label] = (base + i*4, data[i*4:i*4+32],
                              tuple(map(shape, words[i:i+8])))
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


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--ingress", type=Path, required=True)
    parser.add_argument("--reference", type=Path, required=True)
    parser.add_argument("--overlay", action="append", required=True, metavar="NAME=EXE")
    args = parser.parse_args()
    anchors, unmatched = reference_anchors(args.ingress.read_text(), exe_words(args.reference))
    report = {"reference_anchors": len(anchors), "unmatched_reference": unmatched, "overlays": {}}
    for arg in args.overlay:
        name, sep, path = arg.partition("=")
        if not sep or not name or not path or name in report["overlays"]:
            parser.error("--overlay must be a unique NAME=EXE")
        hits = classify(anchors, exe_words(path))
        counts = defaultdict(int)
        for value in hits.values():
            counts[value["classification"]] += 1
        report["overlays"][name] = {"counts": dict(counts), "anchors": hits}
    print(json.dumps(report, indent=2, sort_keys=True))


if __name__ == "__main__":
    main()
