#!/usr/bin/env python3
"""On-demand desktop export and verification. No CI or scheduled work."""

import argparse
import hashlib
import os
from pathlib import Path
import platform
import shutil
import struct
import subprocess
import tempfile
import zipfile

PROJECT = Path(__file__).resolve().parents[1]
PRESETS = {
    "windows": ("Windows x86_64", "TraversalLab.exe"),
    "linux": ("Linux x86_64", "TraversalLab.x86_64"),
    "pack": ("Linux x86_64", "TraversalLab.pck"),
    "qa-pack": ("QA Pack", "TraversalLab-QA.pck"),
}
ROUTES = {
    "--self-test": "TRAVERSAL_LAB_TEST_OK",
    "--route-test": "TRAVERSAL_LAB_ROUTE_OK",
    "--mechanics-test": "TRAVERSAL_MECHANICS_TEST_OK",
    "--switchyard-test": "TRAVERSAL_SWITCHYARD_TEST_OK",
    "--switchyard-route-test": "TRAVERSAL_SWITCHYARD_ROUTE_OK",
}
QA_TESTS = {
    "transition_test.gd": ("TRAVERSAL_TRANSITIONS_OK", []),
    "ui_test.gd": ("TRAVERSAL_UI_TEST_OK", ["--ui-test"]),
    "save_test.gd": ("TRAVERSAL_SAVE_TEST_OK", ["--save-test"]),
    "music_test.gd": ("TRAVERSAL_MUSIC_TEST_OK", ["--music-test"]),
}
START_HERE = """Traversal Lab — original native PC gameplay prototype

Open the executable from the extracted folder. No emulator or retail game files
are required. The Windows build is unsigned. Keep the engine notices alongside it.

WASD / arrows or left stick: move. Space / A: jump. E / X: interact.
R / Y: retry. Escape / Back: pause. N / Start following completion: next course.
Alternate key choices are in Settings.

The three original courses can be launched directly from the main menu.
Pause -> Save checkpoint writes a local save. Main menu -> Load checkpoint resumes.
Import your own local audio in Music player. No music tracks are bundled.
The game stores settings, saves and imported audio in Godot's user data folder.
"""


def run(command, *, cwd=None, env=None, marker=None, timeout=180):
    result = subprocess.run([str(x) for x in command], cwd=cwd, env=env,
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                            text=True, errors="replace", timeout=timeout)
    print(result.stdout.strip(), flush=True)
    if result.returncode or "SCRIPT ERROR:" in result.stdout or "ERROR:" in result.stdout:
        raise RuntimeError(f"Command failed ({result.returncode}): {command}")
    if marker and marker not in result.stdout:
        raise RuntimeError(f"Missing test marker {marker}")


def digest(path):
    with path.open("rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()


def verify_structure(path, target):
    size = path.stat().st_size
    with path.open("rb") as f:
        if target == "windows":
            if f.read(2) != b"MZ":
                raise RuntimeError("Missing Windows executable header")
            f.seek(0x3C)
            pe = struct.unpack("<I", f.read(4))[0]
            f.seek(pe)
            if f.read(4) != b"PE\0\0" or struct.unpack("<H", f.read(2))[0] != 0x8664:
                raise RuntimeError("Not a Windows x86-64 executable")
        elif target == "linux":
            header = f.read(20)
            if header[:5] != b"\x7fELF\x02" or header[5] != 1 or struct.unpack("<H", header[18:20])[0] != 62:
                raise RuntimeError("Not a Linux x86-64 executable")
        else:
            if f.read(4) != b"GDPC":
                raise RuntimeError("Missing Godot PCK header")
            return
        f.seek(-12, 2)
        length = struct.unpack("<Q", f.read(8))[0]
        if f.read(4) != b"GDPC" or not 0 < length < size - 12:
            raise RuntimeError("Missing executable PCK footer")
        f.seek(-12 - length, 2)
        if f.read(4) != b"GDPC":
            raise RuntimeError("Missing embedded PCK header")


def extract_embedded_pack(executable, destination):
    with executable.open("rb") as src:
        src.seek(-12, 2)
        length = struct.unpack("<Q", src.read(8))[0]
        if src.read(4) != b"GDPC":
            raise RuntimeError("Missing embedded pack footer")
        src.seek(-12 - length, 2)
        with destination.open("wb") as out:
            remaining = length
            while remaining:
                chunk = src.read(min(remaining, 1024 * 1024))
                if not chunk:
                    raise RuntimeError("Truncated embedded pack")
                out.write(chunk)
                remaining -= len(chunk)
    verify_structure(destination, "pack")


def runtime_checks(runtime, *, cwd, env, qa=False):
    run([*runtime, "--headless", "--quit-after", "20", "--", "--build-smoke"], cwd=cwd, env=env)
    for flag, marker in ROUTES.items():
        run([*runtime, "--headless", "--fixed-fps", "60", "--", flag, "--build-smoke"],
            cwd=cwd, env=env, marker=marker, timeout=60)
    if qa:
        for script, (marker, args) in QA_TESTS.items():
            timing = [] if script == "music_test.gd" else ["--fixed-fps", "60"]
            run([*runtime, "--headless", *timing, "--script", "res://" + script, "--", *args],
                cwd=cwd, env=env, marker=marker, timeout=60)


def build(godot, target, stage, notices, verify):
    preset, filename = PRESETS[target]
    root = stage / target
    root.mkdir()
    artifact = root / filename
    export_arg = "--export-pack" if target.endswith("pack") else "--export-release"
    run([godot, "--headless", "--path", PROJECT, export_arg, preset, artifact])
    verify_structure(artifact, target)
    print(f"STRUCTURE_OK {target} {artifact.stat().st_size} bytes", flush=True)
    if verify:
        host = platform.system()
        env = os.environ.copy()
        env["XDG_DATA_HOME"] = str(stage / "qa-user-data")
        env["APPDATA"] = str(stage / "qa-user-data")
        cwd = stage / "runtime"
        cwd.mkdir(exist_ok=True)
        if target.endswith("pack"):
            runtime_checks([godot, "--main-pack", artifact], cwd=cwd, env=env, qa=target == "qa-pack")
        elif ((target == "linux" and host == "Linux") or
              (target == "windows" and host == "Windows")) and platform.machine().lower() in ("amd64", "x86_64"):
            runtime_checks([artifact], cwd=cwd, env=env)
        else:
            print(f"RUNTIME_NOT_EXECUTED {target} (host {host})", flush=True)
            data = stage / f"{target}-embedded.pck"
            extract_embedded_pack(artifact, data)
            runtime_checks([godot, "--main-pack", data], cwd=cwd, env=env)
            print(f"EMBEDDED_GAME_DATA_OK {target} (host Godot runtime)", flush=True)
    shutil.copyfile(notices, root / "ENGINE_NOTICES.txt")
    (root / "START_HERE.txt").write_text(START_HERE, encoding="utf-8")
    if target.endswith("pack"):
        (root / "START_HERE.txt").write_text(
            START_HERE + f"Pack only: run with Godot 4.8 using godot --main-pack {filename}.\n",
            encoding="utf-8")
    contents = sorted(root.iterdir())
    (root / "SHA256SUMS.txt").write_text("".join(f"{digest(p)}  {p.name}\n" for p in contents), encoding="utf-8")
    archive = stage / f"TraversalLab-{target}.zip"
    with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED, compresslevel=6) as z:
        for p in sorted(root.iterdir()):
            z.write(p, p.name)
    with zipfile.ZipFile(archive) as z:
        if z.testzip() is not None:
            raise RuntimeError("Archive CRC check failed")
    return archive


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--godot", default=os.environ.get("GODOT") or "godot")
    parser.add_argument("--target", choices=["all", *PRESETS], default="all")
    parser.add_argument("--output", type=Path, default=PROJECT / "dist")
    parser.add_argument("--verify", action="store_true", help="Run the packaged game when the host supports it")
    parser.add_argument("--overwrite", action="store_true")
    args = parser.parse_args()
    godot = shutil.which(args.godot)
    if not godot:
        raise SystemExit("Godot editor 4.8 is required; set --godot to its path")
    version = subprocess.check_output([godot, "--version"], text=True).strip()
    if not version.startswith("4.8.stable."):
        raise SystemExit(f"Expected Godot 4.8 stable, got {version}")
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=True)
    targets = ["windows", "linux"] if args.target == "all" else [args.target]
    for target in targets:
        dest = output / f"TraversalLab-{target}.zip"
        if dest.exists() and not args.overwrite:
            raise SystemExit(f"Refusing to overwrite {dest}; use --overwrite")
    run([godot, "--headless", "--path", PROJECT, "--editor", "--import", "--quit"])
    with tempfile.TemporaryDirectory(prefix="traversal-build-", dir=output) as temp:
        stage = Path(temp)
        notices = stage / "ENGINE_NOTICES.txt"
        run([godot, "--headless", "--path", PROJECT, "--script", "res://tools/engine_notices.gd",
             "--", "--build-tool", f"--notice-output={notices}"], marker="TRAVERSAL_ENGINE_NOTICES_OK")
        archives = [build(godot, target, stage, notices, args.verify) for target in targets]
        for archive in archives:
            dest = output / archive.name
            os.replace(archive, dest)
            print(f"BUILD_OK {dest} SHA256={digest(dest)}", flush=True)


if __name__ == "__main__":
    main()
