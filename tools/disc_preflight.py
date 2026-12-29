"""Read-only preflight for a local single-track raw CD image or ordered parts.

No disc contents, executable code, BIOS, or extracted assets are written.
Only digest and size metadata are emitted.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import sys
import zlib

SECTOR_BYTES = 2352
CHUNK = 4 * 1024 * 1024

def cue_track(cue: Path) -> str:
    if cue.stat().st_size > 65536:
        raise ValueError("CUE exceeds supported size")
    # This intentionally supports the narrow single-track Mode2/2352 layout.
    lines = [line.strip() for line in cue.read_text(encoding="utf-8-sig").splitlines()
             if line.strip() and not line.strip().upper().startswith("REM ")]
    if len(lines) != 3:
        raise ValueError("Expected one FILE, one TRACK and one INDEX")
    match = re.fullmatch(r'FILE\s+"([^"]+)"\s+BINARY', lines[0], re.I)
    if not match or not re.fullmatch(r"TRACK\s+01\s+MODE2/2352", lines[1], re.I):
        raise ValueError("Expected single-track BINARY MODE2/2352 CUE")
    if not re.fullmatch(r"INDEX\s+01\s+00:00:00", lines[2], re.I):
        raise ValueError("Unsupported INDEX offset")
    name = match[1]
    if name in (".", "..") or any(c in name for c in "/\\:"):
        raise ValueError("CUE must reference a local basename")
    return name

def split_paths(parts: list[Path]) -> list[Path]:
    if len(parts) < 2:
        raise ValueError("Provide at least two numbered parts")
    prefix = None
    width = None
    identities = set()
    for i, p in enumerate(parts, 1):
        m = re.fullmatch(r"(.+)\.part([0-9]+)", p.name, re.I)
        if not m or int(m[2]) != i:
            raise ValueError("Parts must be supplied in consecutive numeric order starting at 1")
        if prefix is None:
            prefix, width = m[1], len(m[2])
        if m[1] != prefix or len(m[2]) != width:
            raise ValueError("Part prefixes and numbering width must match")
        st = p.stat()
        if not p.is_file() or st.st_size == 0:
            raise ValueError("Part is missing, empty or not a regular file")
        identity = (st.st_dev, st.st_ino)
        if identity in identities:
            raise ValueError("Duplicate part file")
        identities.add(identity)
    return parts

def hashes(paths: list[Path]) -> dict:
    sha256 = hashlib.sha256()
    md5 = hashlib.md5(usedforsecurity=False)
    sha1 = hashlib.sha1(usedforsecurity=False)
    crc = total = 0
    for path in paths:
        if not path.is_file():
            raise ValueError("Input must be a regular file")
        with path.open("rb") as stream:
            before = os.fstat(stream.fileno())
            count = 0
            while chunk := stream.read(CHUNK):
                sha256.update(chunk)
                sha1.update(chunk)
                md5.update(chunk)
                crc = zlib.crc32(chunk, crc)
                count += len(chunk)
            after = os.fstat(stream.fileno())
            if (count != before.st_size or before.st_size != after.st_size
                    or before.st_mtime_ns != after.st_mtime_ns):
                raise ValueError("Input changed while hashing")
            total += count
    return {"bytes": total, "sha256": sha256.hexdigest(), "md5": md5.hexdigest(),
            "sha1": sha1.hexdigest(), "crc32": f"{crc:08x}"}

def preflight(cue: Path, expected_bytes: int, expected_sha256: str,
              parts: list[Path] | None = None, bios: Path | None = None,
              bios_sha256: str | None = None) -> dict:
    if expected_bytes <= 0 or expected_bytes % SECTOR_BYTES:
        raise ValueError("Expected size must be a positive whole number of raw sectors")
    if not re.fullmatch(r"[a-fA-F0-9]{64}", expected_sha256):
        raise ValueError("Expected SHA-256 must contain 64 hexadecimal digits")
    if (bios is None) != (bios_sha256 is None):
        raise ValueError("BIOS and expected BIOS SHA-256 must be supplied together")
    if bios_sha256 is not None and not re.fullmatch(r"[a-fA-F0-9]{64}", bios_sha256):
        raise ValueError("Invalid expected BIOS SHA-256")
    track = cue_track(cue)
    files = split_paths(parts) if parts is not None else [cue.parent / track]
    if sum(p.stat().st_size for p in files) != expected_bytes:
        raise ValueError("Disc input size does not match expected size")
    disc = hashes(files)
    disc["matches"] = disc["bytes"] == expected_bytes and disc["sha256"] == expected_sha256.lower()
    result = {"layout": "single-track MODE2/2352", "source_files": len(files), "disc": disc}
    if bios is not None:
        firmware = hashes([bios])
        result["bios"] = {"bytes": firmware["bytes"], "sha256": firmware["sha256"],
                          "matches": firmware["bytes"] == 524288 and firmware["sha256"] == bios_sha256.lower()}
    result["status"] = "verified" if disc["matches"] and result.get("bios", {}).get("matches", True) else "mismatch"
    return result

def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cue", type=Path, required=True)
    parser.add_argument("--expected-bytes", type=int, required=True)
    parser.add_argument("--expected-sha256", required=True)
    parser.add_argument("--parts", nargs="+", type=Path)
    parser.add_argument("--bios", type=Path)
    parser.add_argument("--bios-sha256")
    args = parser.parse_args()
    try:
        report = preflight(args.cue, args.expected_bytes, args.expected_sha256,
                           args.parts, args.bios, args.bios_sha256)
    except (OSError, ValueError) as error:
        print(json.dumps({"status": "invalid", "error": str(error)}))
        return 2
    print(json.dumps(report, indent=2))
    return 0 if report["status"] == "verified" else 1

if __name__ == "__main__":
    sys.exit(main())
