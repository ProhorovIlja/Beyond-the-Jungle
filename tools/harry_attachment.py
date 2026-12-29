"""Experimental Harry-only PFT parser and raw attachment manifest.

Attachment semantics and coordinate transforms are not runtime verified.
No original asset data is embedded.
"""
import struct
from pfm_stride import records

def parse_harry(data):
    pos = 0
    parts = []
    for ident in range(15):
        if len(data) - pos < 68:
            raise ValueError("truncated component header")
        first, second = struct.unpack_from("<HH", data, pos)
        if (first, second) != (ident, ident):
            raise ValueError("unexpected component identifiers")
        a, b, c, d, e = struct.unpack_from("<5I", data, pos + 48)
        end = pos + 68 + 4 * (a + ((c & 255) if b else 0))
        if end > len(data):
            raise ValueError("truncated component payload")
        links = list(struct.iter_unpack("<HH", data[pos+68:pos+68+4*a]))
        parts.append({"id": ident, "links": links})
        pos = end
    if pos != len(data):
        raise ValueError("trailing template bytes")
    parents = {}
    for part in parts:
        for vertex, child in part["links"]:
            if not 1 <= child < 15 or child in parents:
                raise ValueError("invalid or duplicate child")
            parents[child] = part["id"]
    if set(parents) != set(range(1, 15)):
        raise ValueError("incomplete hierarchy")
    for child in parents:
        seen = set()
        while child != 0:
            if child in seen:
                raise ValueError("cyclic hierarchy")
            seen.add(child)
            child = parents[child]
    return parts

def attachment_manifest(pft, pfm):
    parts = parse_harry(pft)
    meshes = {m["id"]: m for m in records(pfm)}
    if any(p["id"] not in meshes for p in parts):
        raise ValueError("missing component mesh")
    result = [{"id": 0, "parent": None, "attachment_raw": None}]
    for part in parts:
        vertices = meshes[part["id"]]["vertices"]
        for index, child in part["links"]:
            if index >= len(vertices):
                raise ValueError("attachment index out of bounds")
            result.append({"id": child, "parent": part["id"],
                           "attachment_vertex": index,
                           "attachment_raw": list(vertices[index][:3])})
    return {"version": 1, "semantics": "candidate_raw_unverified",
            "parts": sorted(result, key=lambda p: p["id"])}

if __name__ == "__main__":
    import argparse
    import json
    from pathlib import Path
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("pft", type=Path)
    parser.add_argument("pfm", type=Path)
    args = parser.parse_args()
    print(json.dumps(attachment_manifest(args.pft.read_bytes(), args.pfm.read_bytes()), indent=2))
