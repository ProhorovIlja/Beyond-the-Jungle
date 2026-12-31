#!/usr/bin/env python3
"""Read-only, one-shot input observation of the original Level 01 native runtime.
Run only against a disposable diagnostic instance on loopback. Nothing is written
to guest memory, and the original disc is read locally, not extracted or uploaded.
"""
import argparse
import hashlib
import json
from pathlib import Path
import socket
import struct
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from raw_disc import RawDisc
from disc_audit import audit_parts

LEVEL = "PITFALL/LEVEL_01/PITFALL.EXE"
ANCHORS = (0x800204D4, 0x8002CC80, 0x8004E9E4)
ANCHOR_SIZE = 32
BASE = 0x80018000

def local_payload(parts):
    inventory = json.loads((ROOT / "aot/executable-inventory.json").read_text())
    target = next(x for x in inventory["images"] if x["file"] == LEVEL)
    audit = audit_parts(parts)
    if audit["sha256"] != inventory["disc_sha256"]:
        raise ValueError("Disc identity mismatch")
    entry = audit["files"][LEVEL]
    if entry["bytes"] != target["size"] + 2048:
        raise ValueError("Level executable size mismatch")
    with RawDisc(parts) as disc:
        data = b"".join(disc.sector_payload(entry["lba"] + i)
                        for i in range((entry["bytes"] + 2047) // 2048))[:entry["bytes"]]
        disc.verify_unchanged()
    if data[:8] != b"PS-X EXE" or struct.unpack_from("<I", data, 24)[0] != BASE:
        raise ValueError("Level executable header mismatch")
    payload = data[2048:]
    if hashlib.sha256(payload).hexdigest() != target["sha256"]:
        raise ValueError("Level executable digest mismatch")
    return payload

def query(port, command, **args):
    with socket.create_connection(("127.0.0.1", port), timeout=3) as sock:
        sock.sendall((json.dumps(dict(cmd=command, id=1, **args)) + "\n").encode())
        data = bytearray()
        while len(data) < 16384:
            chunk = sock.recv(min(4096, 16384-len(data)))
            if not chunk:
                break
            data.extend(chunk)
            try:
                result = json.loads(data)
            except (ValueError, UnicodeError):
                continue
            if result.get("id") != 1 or result.get("ok") is not True:
                raise ValueError(f"{command}: runtime refused request")
            return result
    raise ValueError(f"{command}: incomplete or oversized reply")

def read_ram(port, address, length):
    if not 0x80000000 <= address <= 0x80200000-length or not 1 <= length <= 64:
        raise ValueError("Read outside bounded guest RAM")
    r = query(port, "read_ram", addr=hex(address), len=length)
    result = bytes.fromhex(r["hex"])
    if len(result) != length or int(r["addr"], 16) != address or r["len"] != length:
        raise ValueError("Invalid memory response")
    return result

def sample(port, payload):
    before = query(port, "get_registers")
    pc, gp = int(before["pc"], 16), int(before["gpr"][28], 16)
    if not BASE <= pc < BASE + len(payload) or not 0x80000000 <= gp <= 0x801FF800:
        raise ValueError("Not at an in-level CPU context; pause disposable diagnostic instance in Level 01")
    for addr in ANCHORS:
        expected = payload[addr-BASE:addr-BASE+ANCHOR_SIZE]
        if len(expected) != ANCHOR_SIZE or read_ram(port, addr, ANCHOR_SIZE) != expected:
            raise ValueError("Level 01 code anchors do not match local original")
    p1 = read_ram(port, 0x8010DDE8, 4)
    p2 = read_ram(port, 0x8010DE0C, 4)
    pad = query(port, "pad_status")
    packed = int.from_bytes(read_ram(port, gp+0x7E0, 4), "little")
    held = int.from_bytes(read_ram(port, gp+0x620, 2), "little")
    pressed = int.from_bytes(read_ram(port, gp+0x704, 2), "little")
    after = query(port, "get_registers")
    if any(before[k] != after[k] for k in ("frame", "pc", "gpr")):
        raise ValueError("CPU advanced during observation; pause the diagnostic instance and retry")
    decoded = (~int.from_bytes(bytes([p2[3], p2[2], p1[2], p1[3]]), "big")) & 0xFFFFFFFF
    return {"frame": before["frame"], "pc": hex(pc), "gp": hex(gp),
            "slot0": pad["slot0"], "slot1": pad["slot1"],
            "primary_status": p1[0], "secondary_status": p2[0],
            "decoded_candidate": hex(decoded), "native_packed": hex(packed),
            "matches_packed_at_sample": decoded == packed,
            "held_low16": hex(held), "pressed_low16": hex(pressed),
            "scope": "one paused frame; buffer registration and actor semantics not established"}

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--parts", nargs="+", required=True, type=Path,
                        help="full BIN or ordered raw BIN fragments")
    parser.add_argument("--port", type=int, required=True, help="private diagnostic TCP port")
    args = parser.parse_args()
    if not 1024 <= args.port <= 65535:
        parser.error("port outside 1024..65535")
    try:
        print(json.dumps(sample(args.port, local_payload(args.parts)), indent=2))
    except (OSError, ValueError, KeyError, IndexError) as error:
        parser.exit(2, f"Probe refused: {error}\n")

if __name__ == "__main__":
    main()
