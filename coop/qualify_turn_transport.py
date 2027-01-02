#!/usr/bin/env python3
"""One-shot GCC/Linux verification against clean, exact upstream checkouts.

Builds static recomp-net and libjuice (server enabled only in this test);
never starts a public lobby, reads retail content, or modifies either checkout.
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import os
import shutil
import subprocess as sp
import sys

NET_PIN = "7a4d330ecf995b881d167234da3c0b01675fd512"
JUICE_PIN = "3c40a3545b6b1b62c7adee7f8f2bd58aa290afd6"
HERE = Path(__file__).resolve().parent


def cmd(args, **kw):
    return sp.run([str(x) for x in args], check=True, **kw)


def validate_checkout(path, pin):
    if cmd(["git", "-C", path, "rev-parse", "HEAD"], capture_output=True, text=True).stdout.strip() != pin:
        raise ValueError(f"{path}: wrong revision")
    if cmd(["git", "-C", path, "status", "--porcelain", "--untracked-files=normal"], capture_output=True, text=True).stdout.strip():
        raise ValueError(f"{path}: checkout is not clean")


def qualify(net, juice, out, jobs):
    # The source list mirrors the pinned libraries' CMake build; no game code.
    flags = ["-std=c11", "-O2", "-D_POSIX_C_SOURCE=200809L", "-D_DEFAULT_SOURCE",
             "-DRNET_ENABLE_ICE=1", "-DJUICE_STATIC", f"-I{net/'include'}", f"-I{net/'src'}", f"-I{juice/'include'}"]
    jflags = ["-std=gnu11", "-O2", "-D_GNU_SOURCE", "-DUSE_NETTLE=0", "-DJUICE_STATIC",
              "-DJUICE_EXPORTS", f"-I{juice/'include/juice'}", f"-I{juice/'src'}"]

    def build_library(name, files, opts):
        folder = out/name
        folder.mkdir()
        objs = [folder/(f.stem+".o") for f in files]
        if len(set(objs)) != len(objs) or not objs:
            raise ValueError("ambiguous or empty object list")
        with ThreadPoolExecutor(max_workers=jobs) as pool:
            list(pool.map(lambda p: cmd(["cc", *opts, "-c", p[0], "-o", p[1]]), zip(files, objs)))
        archive = out/("lib"+name+".a")
        cmd(["ar", "rcs", archive, *objs])
        return archive

    j = build_library("juice", sorted((juice/"src").glob("*.c")), jflags)
    n = build_library("recomp_net", sorted((net/"src").rglob("rnet_*.c")), flags)
    patch_dir = out/"patched"
    (patch_dir/"src/ice").mkdir(parents=True)
    file = patch_dir/"src/ice/rnet_ice_agent.c"
    shutil.copyfile(net/"src/ice/rnet_ice_agent.c", file)
    patch = HERE/"recomp-net-turn-sdp-filter.patch"
    cmd(["git", "apply", "--check", patch], cwd=patch_dir)
    cmd(["git", "apply", patch], cwd=patch_dir)
    for name, folder, want in (("filter-before", net/"src/ice", 1), ("filter-after", file.parent, 0)):
        exe = out/name
        cmd(["cc", *flags, f"-I{folder}", f"-I{net/'src/ice'}", HERE/"tests/btj_turn_sdp_filter.c",
             n, j, "-pthread", "-o", exe])
        result = sp.run([str(exe)], timeout=15)
        if result.returncode != want:
            raise RuntimeError(f"{name}: expected exit {want}, got {result.returncode}")
    # ar replaces the upstream object by exact member name; all other source is unchanged.
    obj = out/"rnet_ice_agent.o"
    cmd(["cc", *flags, f"-I{net/'src/ice'}", "-c", file, "-o", obj])
    fixed = out/"librecomp_net_fixed.a"
    shutil.copyfile(n, fixed)
    cmd(["ar", "rcs", fixed, obj])
    exe = out/"btj_turn_session"
    cmd(["cc", *flags, "-Wall", "-Wextra", "-Werror", HERE/"tests/btj_turn_session.c",
         fixed, j, "-pthread", "-Wl,--wrap=sendto", "-o", exe])
    # Explicit, bounded run. Preserve full local log rather than printing SDP/credentials.
    with (out/"turn-session.log").open("xb") as log:
        cmd([exe], stdout=log, stderr=sp.STDOUT, timeout=160)
    lines = (out/"turn-session.log").read_text().splitlines()
    for line in lines:
        if line.startswith("PASS:"):
            print(line)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("recomp_net", type=Path)
    parser.add_argument("libjuice", type=Path)
    parser.add_argument("new_build_dir", type=Path)
    parser.add_argument("--jobs", type=int, default=4, choices=range(1,17))
    a = parser.parse_args()
    if sys.platform != "linux":
        parser.error("Linux GNU toolchain required (test-only link-time socket filter)")
    net, juice = a.recomp_net.resolve(strict=True), a.libjuice.resolve(strict=True)
    out = a.new_build_dir.resolve()
    if any(out == p or p in out.parents for p in (net, juice)):
        parser.error("build directory must be outside source checkouts")
    validate_checkout(net, NET_PIN)
    validate_checkout(juice, JUICE_PIN)
    os.umask(0o077)
    out.mkdir(parents=True, exist_ok=False)
    qualify(net, juice, out, a.jobs)


if __name__ == "__main__":
    main()
