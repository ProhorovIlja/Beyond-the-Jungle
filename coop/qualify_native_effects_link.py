#!/usr/bin/env python3
"""Build a private effect batch against an already-built pinned native kit.
Preserves the real runtime, replacing only its entry point for diagnostics.
Requires Linux Ninja build plus locally owned original Level01 EXE, BIOS and
MECHANIC.BIN. No original data is exported. Do not distribute the binary.
"""
import argparse,shlex,subprocess
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
p.add_argument("--build",type=Path,required=True)
p.add_argument("--output",type=Path,required=True)
p.add_argument("--level-exe",type=Path)
p.add_argument("--factory-dir",type=Path,help="private level01..11 .exe/.pft/.mon/.mek/.obj; original constructor and world-source batch")
p.add_argument("--boss-factory-dir",type=Path,help="private three boss EXE and Harry template pairs")
p.add_argument("--bios",type=Path,required=True)
p.add_argument("--mechanic",type=Path)
opt=p.parse_args()
build=opt.build.resolve();out=opt.output.resolve()
if opt.boss_factory_dir:
    if opt.factory_dir or opt.level_exe or opt.mechanic or not all((opt.boss_factory_dir/n).is_file()for n in ("pitfall_gladlev_boss.exe","pitfall_kryllev_boss2.exe","pitfall_bakulev_boss4.exe","gladlev.pft","kryllev.pft","bakulev.pft")):p.error("private three boss EXE and Harry templates required")
    source=Path(__file__).resolve().with_name("qualify_native_boss_factory.c")
elif opt.factory_dir:
    if opt.level_exe or opt.mechanic or not opt.factory_dir.is_dir() or not all((opt.factory_dir/f"level{i:02}.{ext}").is_file() for i in range(1,12) for ext in ("exe","pft","mon","mek","obj")):
        p.error("factory batch needs private eleven EXE/PFT/MON/MEK/OBJ sets, not effect inputs")
    source=Path(__file__).resolve().with_name("qualify_native_actor_factory.c")
else:
    if not opt.level_exe or not opt.mechanic or not all(v.is_file() for v in (opt.level_exe,opt.mechanic)):
        p.error("effects batch needs original Level01 EXE and MECHANIC.BIN")
    source=Path(__file__).resolve().with_name("qualify_native_effects.c")
if not (build/"build.ninja").is_file() or not opt.bios.is_file():
    p.error("private built kit and locally owned BIOS required")
out.mkdir(parents=True,exist_ok=False)
commands=subprocess.check_output(["ninja","-C",str(build),"-t","commands","pitfall_3d_beyond_the_jungle"],text=True)
compile_line=next(x for x in commands.splitlines() if "btj_native_ingress.c.o" in x and " -c " in x)
args=shlex.split(compile_line);assert args[-1].endswith("/btj_native_ingress.c")
obj=out/"effects-batch.o";args[args.index("-o")+1]=str(obj);args[-1]=str(source)
subprocess.run(args,cwd=build,check=True)
link=shlex.split(commands.splitlines()[-1].split("&&")[1].strip())
main=next(x for x in link if x.endswith("/main.cpp.o"));ingress=next(x for x in link if x.endswith("/btj_native_ingress.c.o"))
original=out/"original-main-noentry.o";exe=out/"qualify-native-effects"
subprocess.run(["objcopy","--redefine-sym","main=btj_unused_original_main",str(build/main),str(original)],check=True)
link[link.index(main)]=str(original);link[link.index(ingress)]=str(obj)
link[link.index("-o")+1]=str(exe)
subprocess.run(link,cwd=build,check=True)
if opt.boss_factory_dir:
    passed=0
    for arena in range(3):
        try:passed+=subprocess.run([str(exe),str(opt.boss_factory_dir.resolve()),str(opt.bios.resolve()),str(arena)],timeout=10).returncode==0
        except subprocess.TimeoutExpired:print(f"BOSS_FACTORY_TIMEOUT arena={arena}",flush=True)
    print(f"BOSS_FACTORY_BATCH {passed}/3")
    if passed!=3:raise SystemExit(1)
elif opt.factory_dir:
    passed=0
    for level in range(1,12):
        # One process per overlay, same interpreter and factory. No whole
        # game boot or cross-overlay cached host state during this batch.
        try:
            r=subprocess.run([str(exe),str(opt.factory_dir.resolve()),str(opt.bios.resolve()),str(level)],timeout=10)
            passed+=r.returncode==0
        except subprocess.TimeoutExpired:print(f"FACTORY_TIMEOUT level={level}",flush=True)
    print(f"FACTORY_BATCH {passed}/11")
    if passed!=11:raise SystemExit(1)
else:
    subprocess.run([str(exe),str(opt.level_exe.resolve()),str(opt.bios.resolve()),str(opt.mechanic.resolve())],check=True)
