#!/usr/bin/env python3
"""Read-only, one-shot input observation of the original main-level native runtime.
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
import time

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from raw_disc import RawDisc
from disc_audit import audit_parts

BASE = 0x80018000
ANCHOR_SIZE = 32

def level_map(level):
    data = json.loads((ROOT / "coop/native-input-map.json").read_text())
    if data["schema"] != 1 or str(level) not in data["levels"]:
        raise ValueError("Unsupported main level")
    entry = data["levels"][str(level)]
    if entry["file"] != f"PITFALL/LEVEL_{level:02d}/PITFALL.EXE":
        raise ValueError("Input map level mismatch")
    return entry

def local_payload(parts, mapping):
    inventory = json.loads((ROOT / "aot/executable-inventory.json").read_text())
    target = next(x for x in inventory["images"] if x["file"] == mapping["file"])
    if target["sha256"] != mapping["payload_sha256"]:
        raise ValueError("Input map digest mismatch")
    audit = audit_parts(parts)
    if audit["sha256"] != inventory["disc_sha256"]:
        raise ValueError("Disc identity mismatch")
    entry = audit["files"][mapping["file"]]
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

def verify_mapping_instructions(payload, mapping):
    """Check actual local MIPS registrations, decoder and full edge stores.
    Only derived addresses/offsets are published, not the original code bytes.
    """
    def words(addr, count):
        start = addr - BASE
        if start < 0 or start + count*4 > len(payload) or start % 4:
            raise ValueError("Mapped instruction outside executable")
        return struct.unpack_from("<" + "I"*count, payload, start)
    def signed16(v):
        v &= 0xffff
        return v-0x10000 if v & 0x8000 else v
    def absolute(hi, lo):
        return ((hi & 0xffff) << 16) + signed16(lo)
    def jal_target(pc, w):
        if w >> 26 != 3:
            raise ValueError("Expected direct call")
        return ((pc + 4) & 0xf0000000) | ((w & 0x3ffffff) << 2)
    def gp_store(w, offset):
        return w >> 26 == 43 and (w >> 21 & 31) == 28 and w & 0xffff == offset
    pri,sec=(int(mapping[k],16) for k in ("primary_buffer","secondary_buffer"))
    gp={k:int(v,16) for k,v in mapping["gp_fields"].items()}
    init,decoder,edge,post=(int(mapping[k],16) for k in
                           ("init_pad_call_setup","decoder","full_edge_call","post_input"))
    reg=words(init,7)
    if (reg[0]&0xffff0000!=0x3c040000 or reg[1]&0xffff0000!=0x24840000 or
        reg[2]!=0x34050022 or reg[3]&0xffff0000!=0x3c060000 or
        reg[4]&0xffff0000!=0x24c60000 or reg[6]!=0x34070022 or
        absolute(reg[0],reg[1])!=pri or absolute(reg[3],reg[4])!=sec):
        raise ValueError("InitPAD argument setup mismatch")
    jal_target(init+20,reg[5])
    d=words(decoder,21)
    # Five LUI/LBU pairs, the packed store after inversion.
    pairs=[(0,1),(2,3),(4,5),(6,7),(11,12)]
    if (any(d[x]>>26!=15 or d[y]>>26!=36 or
            (d[x]>>16&31)!=(d[y]>>21&31) for x,y in pairs) or
        [absolute(d[x],d[y]) for x,y in pairs]!=[sec+2,sec+3,pri+2,pri,pri+3] or
        not gp_store(d[20],gp["packed"])):
        raise ValueError("Decoder or packed-state mapping mismatch")
    w=words(edge,24)
    if (jal_target(edge,w[0])!=decoder or post!=edge+0x60 or
        not all(gp_store(w[i],gp[k]) for i,k in
                [(9,"p1_pressed"),(13,"p2_pressed"),(19,"p1_held"),(20,"p2_held")])):
        raise ValueError("Full edge input mapping mismatch")
    return {"init":hex(init),"decoder":hex(decoder),"post_input":hex(post)}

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

def guard_live_code(port, payload, mapping):
    for addr in (int(mapping[k],16) for k in ("init_pad_call_setup","decoder","full_edge_call","post_input")):
        expected = payload[addr-BASE:addr-BASE+ANCHOR_SIZE]
        if len(expected)!=ANCHOR_SIZE or read_ram(port,addr,ANCHOR_SIZE)!=expected:
            raise ValueError("Selected level code anchors do not match local original")

def sample(port, payload, mapping):
    before = query(port, "get_registers")
    pc, gp = int(before["pc"], 16), int(before["gpr"][28], 16)
    fields = {name:int(value,16) for name,value in mapping["gp_fields"].items()}
    largest = max(fields.values())
    if not BASE <= pc < BASE + len(payload) or not 0x80000000 <= gp <= 0x80200000-largest-4:
        raise ValueError("Not at an in-level CPU context; pause disposable diagnostic instance in the selected level")
    guard_live_code(port,payload,mapping)
    p1 = read_ram(port, int(mapping["primary_buffer"],16), 4)
    p2 = read_ram(port, int(mapping["secondary_buffer"],16), 4)
    pad = query(port, "pad_status")
    observed = {name:int.from_bytes(read_ram(port, gp+offset, 4), "little")
                for name,offset in fields.items()}
    packed = observed["packed"]
    after = query(port, "get_registers")
    if any(before[k] != after[k] for k in ("frame", "pc", "gpr")):
        raise ValueError("CPU advanced during observation; pause the diagnostic instance and retry")
    return format_sample(before["frame"], pc, gp, p1, p2, pad, observed,
                         "one unchanged CPU frame; actor semantics not established")

def format_sample(frame, pc, gp, p1, p2, pad, observed, scope):
    packed = observed["packed"]
    decoded = (~int.from_bytes(bytes([p2[3], p2[2], p1[2], p1[3]]), "big")) & 0xFFFFFFFF
    return {"frame": frame, "pc": None if pc is None else hex(pc), "gp": hex(gp),
            "slot0": pad.get("slot0"), "slot1": pad.get("slot1"),
            "primary_status": p1[0], "secondary_status": p2[0],
            "decoded_candidate": hex(decoded), "native_packed": hex(packed),
            "matches_packed_at_sample": decoded == packed,
            "native_p1_held": hex(observed["p1_held"] & 0xFFFF),
            "native_p1_pressed": hex(observed["p1_pressed"] & 0xFFFF),
            "native_p2_held": hex(observed["p2_held"] & 0xFFFF),
            "native_p2_pressed": hex(observed["p2_pressed"] & 0xFFFF),
            "p2_held_raw_word": hex(observed["p2_held"]),
            "scope": scope}


def sample_history(port, payload, mapping):
    """Use four actual frame-ring regions; restore prior diagnostic config.
    The pinned runtime removed pause/step. This does not write guest memory.
    Code anchors bracket the capture, but are not part of the four regions.
    """
    guard_live_code(port,payload,mapping)
    h=query(port,"history")
    if not h["count"]: raise ValueError("Runtime has no frame history")
    first=query(port,"get_frame",frame=h["newest"])
    gp=int(first["gpr"][28],16)
    fields={k:int(v,16) for k,v in mapping["gp_fields"].items()}
    largest=max(fields.values())
    if not 0x80000000<=gp<=0x80200000-largest-4:
        raise ValueError("Frame history has no usable guest GP")
    pri,sec=(int(mapping[k],16) for k in ("primary_buffer","secondary_buffer"))
    regions=[min(pri,sec),gp+min(fields["p1_held"],fields["p2_held"]),
             gp+min(fields["p1_pressed"],fields["p2_pressed"]),gp+fields["packed"]]
    addresses=[(pri,4),(sec,4)]+[(gp+v,4) for v in fields.values()]
    if any(not 0x80000000<=base<=0x80200000-128 for base in regions) or any(
        not any(base<=addr and addr+n<=base+128 for base in regions) for addr,n in addresses):
        raise ValueError("Input fields exceed four bounded snapshot regions")
    old=query(port,"get_snapshots")["snapshots"]
    if sorted(x["slot"] for x in old)!=list(range(4)): raise ValueError("Unknown snapshot layout")
    touched=[]
    try:
        for slot,base in enumerate(regions):
            touched.append(slot)
            reply=query(port,"set_snapshot",slot=slot,addr=hex(base))
            if reply["slot"]!=slot or int(reply["addr"],16)!=base:
                raise ValueError("Snapshot region not confirmed")
        ready=query(port,"history")["newest"]
        frame=None
        for _ in range(25):
            time.sleep(.04)
            h=query(port,"history")
            if h["newest"]>ready:
                frame=h["newest"];break
        if frame is None: raise ValueError("No complete new frame in bounded capture")
        g=query(port,"get_frame",frame=frame)
        if int(g["gpr"][28],16)!=gp:
            raise ValueError("Captured frame changed guest GP; retry in gameplay")
        def read_at(addr,length):
            z=query(port,"read_frame_ram",frame=frame,addr=hex(addr),len=length)
            data=bytes.fromhex(z["hex"])
            if z["frame"]!=frame or int(z["addr"],16)!=addr or len(data)!=length:
                raise ValueError("Inconsistent historical memory read")
            return data
        p1=read_at(pri,4);p2=read_at(sec,4)
        observed={k:int.from_bytes(read_at(gp+v,4),"little") for k,v in fields.items()}
        guard_live_code(port,payload,mapping)
        return format_sample(frame,None,gp,p1,p2,{},observed,
             "same frame-ring record; code anchors bracket capture; no actor semantics certified")
    finally:
        prior={x["slot"]:x for x in old}
        for slot in touched:
            x=prior[slot]
            query(port,"set_snapshot",slot=slot,addr=x["addr"] if x["active"] else "0x0")

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--parts", nargs="+", required=True, type=Path,
                        help="full BIN or ordered raw BIN fragments")
    parser.add_argument("--port", type=int, help="private diagnostic TCP port")
    parser.add_argument("--verify-map", action="store_true", help="verify all 11 mapped originals without starting runtime")
    parser.add_argument("--level",type=int,choices=range(1,12),default=1,help="main level, default 1")
    parser.add_argument("--history",action="store_true",help="temporarily configure and restore four diagnostic frame snapshot regions")
    args = parser.parse_args()
    if not args.verify_map and (args.port is None or not 1024 <= args.port <= 65535):
        parser.error("provide a private diagnostic port in 1024..65535 or --verify-map")
    try:
        if args.verify_map:
            results = {}
            for level in range(1,12):
                mapping = level_map(level)
                results[level] = verify_mapping_instructions(local_payload(args.parts,mapping),mapping)
            print(json.dumps({"verified_levels":results},indent=2))
        else:
            mapping = level_map(args.level)
            payload = local_payload(args.parts,mapping)
            verify_mapping_instructions(payload,mapping)
            print(json.dumps((sample_history if args.history else sample)(args.port,payload,mapping), indent=2))
    except (OSError, ValueError, KeyError, IndexError, StopIteration) as error:
        parser.exit(2, f"Probe refused: {error}\n")

if __name__ == "__main__":
    main()
