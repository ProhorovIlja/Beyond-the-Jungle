"""One-shot private Level01 native two-peer fixture qualification.

Supply a disposable fixture executable, original local CUE and BIOS. Never
write or distribute original inputs. Refuses an existing output directory.
"""
import argparse,os,time,json,socket,subprocess,re,concurrent.futures
from collections import Counter
from pathlib import Path
from qualify_live_evidence import verify_digest_interval, verify_local_view_stats
from qualify_live_receipt import compare_native_reference, FALL
from fixture_link import FixtureLink, PROFILES, verify_link_result
ap=argparse.ArgumentParser(description=__doc__)
ap.add_argument("--kit",type=Path,required=True)
ap.add_argument("--exe",type=Path,required=True)
ap.add_argument("--disc",type=Path,required=True)
ap.add_argument("--bios",type=Path,required=True)
ap.add_argument("--output",type=Path,required=True)
ap.add_argument("--opengl",action="store_true",help="use hidden native OpenGL presenter and CPU-authoritative netplay dual raster")
modes=ap.add_mutually_exclusive_group()
modes.add_argument("--checkpoint-only",action="store_true")
modes.add_argument("--combat-only",action="store_true")
modes.add_argument("--p1-respawn",action="store_true")
modes.add_argument("--trap-only",action="store_true")
modes.add_argument("--fatal-only",action="store_true")
modes.add_argument("--remote-only",action="store_true")
modes.add_argument("--remote-mechanic",action="store_true")
modes.add_argument("--remote-moving",action="store_true")
modes.add_argument("--remote-swept",action="store_true")
modes.add_argument("--shared-moving",action="store_true")
modes.add_argument("--dual-moving",action="store_true")
modes.add_argument("--traversal",action="store_true")
modes.add_argument("--air",action="store_true")
modes.add_argument("--ledge",action="store_true")
modes.add_argument("--region",action="store_true")
modes.add_argument("--view",action="store_true")
modes.add_argument("--platform-support",action="store_true",help="test actual native platform polygon support and carry")
modes.add_argument("--native-world",action="store_true",help="batched original actor, pickups, checkpoint region and isolated native respawn")
modes.add_argument("--native-batch",action="store_true",help="batched native actor actions and original item contact")
modes.add_argument("--native-pickup",action="store_true",help="original region pickup contact and grant selected for P2")
modes.add_argument("--native-persistent",action="store_true",help="24 original controller and collider invocations with persistent P2 context")
modes.add_argument("--native-context",action="store_true",help="disposable original native actor context call, no persisted behavior")
modes.add_argument("--platform-walk",action="store_true",help="real independent directional walking off a native moving platform")
modes.add_argument("--platform-depart",action="store_true",help="actual independent directional jumps from moving platform to native terrain")
modes.add_argument("--platform-jump",action="store_true",help="actual controller-driven native P1/P2 standing platform jump")
modes.add_argument("--platform-mode5",action="store_true",help="compare actual native mode5 motion and shared phase-zero effect")
modes.add_argument("--platform-mode3",action="store_true",help="compare actual native P1/P2 mode3 reference and remote cycles")
modes.add_argument("--platform-fall",action="store_true",help="compare actual native P1 and P2 platform support-loss fall")
ap.add_argument("--animated",action="store_true",help="test actual type0/1 native wrapped animated models")
ap.add_argument("--link-profile",choices=tuple(PROFILES),help="opt-in loopback WAN impairment, enabled after gameplay starts")
ap.add_argument("--link-seed",type=int,default=1,help="reproducible per-direction jitter seed")
args=ap.parse_args()
if args.native_world:args.native_batch=True
if args.platform_depart or args.platform_walk:args.platform_jump=True
if args.platform_fall or args.platform_mode3 or args.platform_mode5 or args.platform_jump:args.platform_support=True
if args.platform_support and args.opengl:args.view=True
if args.view and not args.opengl: ap.error("--view requires --opengl")
if args.animated and not args.view:ap.error("--animated requires --view")
kit=args.kit.resolve();exe=args.exe.resolve();disc=args.disc.resolve();bios=args.bios.resolve()
here=args.output.resolve()
if not all(p.is_file() for p in (exe,disc,bios,kit/"game.toml")):
    ap.error("fixture executable, local CUE, BIOS and kit game.toml are required")
identity=(b"btj-native-coop-context-v48-fixture-world\x00" if args.native_world else b"btj-native-coop-context-v47b-fixture-batch\x00" if args.native_batch else b"btj-native-coop-context-v47-fixture-pickup\x00" if args.native_pickup else b"btj-native-coop-context-v46-fixture-persistent\x00" if args.native_persistent else b"btj-native-coop-context-v45-fixture-context\x00" if args.native_context else b"btj-native-coop-context-v45-fixture-platform-walk\x00" if args.platform_walk else b"btj-native-coop-context-v45-fixture-platform-depart\x00" if args.platform_depart else b"btj-native-coop-context-v45-fixture-platform-jump\x00" if args.platform_jump else b"btj-native-coop-context-v45-fixture-platform-mode5\x00" if args.platform_mode5 else b"btj-native-coop-context-v45-fixture-platform-mode3\x00" if args.platform_mode3 else b"btj-native-coop-context-v45-fixture-platform-fall\x00" if args.platform_fall else b"btj-native-coop-context-v45-fixture-platform\x00" if args.platform_support else b"btj-native-coop-context-v45-fixture-animated\x00" if args.animated else b"btj-native-coop-context-v45-fixture-view\x00" if args.view else
          b"btj-native-coop-context-v45-fixture-region\x00" if args.region else
          b"btj-native-coop-context-v45-fixture-ledge\x00" if args.ledge else
          b"btj-native-coop-context-v45-fixture-air\x00" if args.air else
          b"btj-native-coop-context-v45-fixture-traversal\x00" if args.traversal else
          b"btj-native-coop-context-v45-fixture-dual-moving\x00" if args.dual_moving else
          b"btj-native-coop-context-v45-fixture-shared-moving\x00" if args.shared_moving else
          b"btj-native-coop-context-v45-fixture-remote-swept\x00" if args.remote_swept else
          b"btj-native-coop-context-v45-fixture-remote-moving\x00" if args.remote_moving else
          b"btj-native-coop-context-v45-fixture-remote-mech\x00" if args.remote_mechanic else
          b"btj-native-coop-context-v45-fixture-remote\x00" if args.remote_only else
          b"btj-native-coop-context-v45-fixture-fatal\x00" if args.fatal_only else
          b"btj-native-coop-context-v45-fixture-trap\x00" if args.trap_only else
          b"btj-native-coop-context-v45-fixture-death\x00" if args.p1_respawn else
          b"btj-native-coop-context-v45-fixture-enemy\x00" if args.combat_only else
          b"btj-native-coop-context-v45-fixture-v5-cp\x00" if args.checkpoint_only else b"btj-native-coop-context-v45-fixture-v5\x00")
if identity not in exe.read_bytes():
    ap.error("refusing a non-fixture executable")
here.mkdir(parents=True,exist_ok=False)
ports=[14580,14581]
def q(i,cmd,**args):
    with socket.create_connection(('127.0.0.1',ports[i]),timeout=4) as s:
        s.sendall((json.dumps(dict(cmd=cmd,id=1,**args))+'\n').encode())
        data=b''
        while len(data)<65536:
            pkt=s.recv(8192)
            if not pkt:break
            data+=pkt
            try:r=json.loads(data)
            except ValueError:continue
            if not r.get('ok'):raise RuntimeError(str(r))
            return r
    raise RuntimeError(f'incomplete {cmd}')
def inp(i,b):return q(i,'set_input',port=1,buttons=hex(b))
def frame(i):return q(i,'get_registers')['frame']
def log(msg):print(msg,flush=True)
# Declare the requested native profile before boot. Receipt generation can
# no longer silently interpret an incomplete batch log as a pickup run.
native_profile=("world" if args.native_world else "batch" if args.native_batch else
                "pickup" if args.native_pickup else "persistent" if args.native_persistent else
                "context" if args.native_context else None)
if native_profile:log(f"NATIVE_PROFILE {native_profile}")
ps=[]; logs=[]; link=None
try:
    if args.link_profile:
        log(f"NET_FAULT_PROFILE {args.link_profile}")
        link=FixtureLink([29120,29121],args.link_profile,args.link_seed)
        link.start()
    for i in [0,1]:
        d=here/f'data{i}';d.mkdir()
        mc=d/'solo-cards';mc.mkdir()
        env=dict(os.environ,PSX_BIOS_HLE='1',PSX_NETPLAY='1',PSX_NET_SLOT=str(i),PSX_NET_SLOTS='2',PSX_NET_INPUT_PLAYER=str(i),
          PSX_NET_DELAY='2',PSX_NET_SESSION_ID='811',PSX_NET_BIND=f'127.0.0.1:{29120+i}',PSX_NET_PEER=f'127.0.0.1:{29121-i}',
          PSX_NET_TRANSPORT='lan',PSX_NET_MODE='delay',BTJ_COOP_INPUT_TRACE='1',PSX_NET_DIAG='1',PSX_NET_DIGEST='1')
        if link:
            address,port=link.endpoint(i)
            env["PSX_NET_PEER"]=f"{address}:{port}"
        if args.opengl:
            env.setdefault('PSX_INTERNAL_RESOLUTION','native')
            env.setdefault('SDL_VIDEODRIVER','offscreen')
            env.setdefault('LIBGL_ALWAYS_SOFTWARE','1')
            env.setdefault('MESA_SHADER_CACHE_DIR',str(d/'mesa-cache'))
        if args.view: env['PSX_RENDER_PASS_VERIFY']='1'
        headless='--headless-opengl' if args.opengl else '--headless'
        renderer='opengl' if args.opengl else 'software'
        f=open(here/f'peer{i}.log','w');logs.append(f)
        ps.append(subprocess.Popen([str(exe),'--no-launcher','--netplay',headless,'--renderer',renderer,'--game',str(kit/'game.toml'),'--disc',str(disc),'--bios',str(bios),'--data-dir',str(d),'--memcard-dir',str(mc),'--debug-port',str(ports[i])],cwd=kit,env=env,stdout=f,stderr=subprocess.STDOUT))
    schedule=[]
    for f,b in [(443,65527),(1880,65527),(1890,49151),(2765,49151),(3260,65527),(3270,49151)]:schedule.extend([(f,b),(f+7,65535)])
    batch_index=0;batch_plan=[(24,0xf7ff,"CROUCH"),(34,0xffff,"RELEASE"),(42,0xf7ef,"ROLL"),(52,0xffff,"RELEASE"),(65,0x7fff,"ATTACK"),(68,0xffff,"RELEASE"),(81,0x77ff,"CROUCH_ATTACK"),(85,0xffff,"RELEASE"),(101,0xefff,"CYCLE"),(103,0xffff,"RELEASE"),(106,0xdfff,"USE"),(108,0xffff,"RELEASE"),(111,0xfbff,"HEALTH"),(114,0xffff,"RELEASE")]
    start=None; done=None;depart_pad=0;walk_released=set();ix=0;last_status=-1000;last_pass=-1;attack_at=None;attack_held=False;route_phase=0;air_at=None;deadline=time.monotonic()+1200
    while time.monotonic()<deadline:
        if any(p.poll() is not None for p in ps):raise RuntimeError('peer terminated '+str([p.poll() for p in ps]))
        try:f=frame(0);g=frame(1)
        except (OSError,ValueError,RuntimeError):time.sleep(.12);continue
        txt=[(here/f'peer{i}.log').read_text(errors='replace') for i in (0,1)];now=min(f,g)
        if start is None:
            while ix<len(schedule) and now>=schedule[ix][0]:
                a,b=schedule[ix];inp(0,b);log(f'BOOT frame {f}/{g} {b:04x} target {a}');ix+=1
            if f-last_status>=300:log(f'FRAME {f}/{g}');last_status=f
            if 'BTJ_P2_DRAW tick=' in txt[0]:
                inp(0,65535);inp(1,65535);start=max(f,g);log(f'GAMEPLAY {start}')
                if link:link.activate()
                if args.platform_jump:
                    try:
                        category=[int.from_bytes(bytes.fromhex(q(i,"read_ram",addr="0x800727d0",len=4)["hex"]),"little") for i in (0,1)]
                        log(f"NATIVE_MODE5_EFFECT_CATEGORY {category[0]}/{category[1]}")
                    except (OSError,ValueError,RuntimeError,KeyError) as e:
                        log(f"NATIVE_MODE5_EFFECT_CATEGORY_UNAVAILABLE {type(e).__name__}")
        if start is not None:
            if args.native_batch or args.native_pickup or args.native_persistent or args.native_context:
                if route_phase==0 and now>=start+24:
                    inp(1,0xbfef);air_at=now;route_phase=1;log(f"CONTEXT P2 UP_CROSS_PRESS {f}/{g}")
                elif route_phase==1 and ((all("BTJ_NATIVE_PERSIST_STEP " in t for t in txt) if (args.native_batch or args.native_pickup or args.native_persistent) else all("BTJ_NATIVE_CONTEXT_PROBE " in t for t in txt)) or now>=air_at+18):
                    inp(1,0xffff);route_phase=2;log(f"CONTEXT P2 UP_CROSS_RELEASE {f}/{g}")
                elif args.native_batch and route_phase==2 and batch_index<len(batch_plan):
                    rows=[re.findall(r"BTJ_NATIVE_PERSIST_STEP tick=\d+ step=(\d+)",t) for t in txt]
                    step,mask,label=batch_plan[batch_index]
                    if all(v and int(v[-1])>=step for v in rows):
                        inp(1,mask);log(f"BATCH P2 {label} observed_step={min(int(v[-1]) for v in rows)} mask={mask:04x}");batch_index+=1
            elif args.platform_walk:
                if route_phase==0:
                    ready=[re.search(r"BTJ_PLATFORM_WALK_READY tick=\d+ phase=\d+ pad=(\d+)",t) for t in txt]
                    if all(ready) and ready[0].group(1)==ready[1].group(1):
                        depart_pad=int(ready[0].group(1));assert 0<depart_pad<=0xf0
                        with concurrent.futures.ThreadPoolExecutor(2) as pool:
                            pending=[pool.submit(inp,i,(~depart_pad)&0xffff) for i in (0,1)]
                            for a in pending:a.result()
                        route_phase=1
                        log(f"WALK P1 DIRECTION_PRESS {f}/{g} pad={depart_pad}");log(f"WALK P2 DIRECTION_PRESS {f}/{g} pad={depart_pad}")
                elif route_phase==1:
                    pattern=r"BTJ_PLATFORM_WALK_STEP tick=\d+ phase=\d+ state=(\d+)/(\d+) support=(\d+)/(\d+)"
                    rows=[re.findall(pattern,t) for t in txt]
                    for i in (0,1):
                        if i not in walk_released and all(any(v[i]=="33" and v[2+i]=="0" for v in q) for q in rows):
                            inp(i,0xffff);walk_released.add(i);log(f"WALK P{i+1} DIRECTION_RELEASE {f}/{g}")
                    if len(walk_released)==2:route_phase=2
            elif args.platform_depart:
                if route_phase in (0,3):
                    path=1 if route_phase==0 else 2
                    pat=rf"BTJ_PLATFORM_DEPART_READY tick=\d+ path={path} phase=\d+ pad=(\d+)"
                    ready=[re.search(pat,t) for t in txt]
                    if all(ready) and ready[0].group(1)==ready[1].group(1):
                        depart_pad=int(ready[0].group(1));assert 0<depart_pad<=0xf0
                        inp(path-1,(~(depart_pad|0x4000))&0xffff);air_at=now;route_phase+=1
                        log(f"DEPART P{path} CROSS_PRESS {f}/{g} pad={depart_pad}")
                elif route_phase in (1,4) and now>=air_at+9:
                    path=1 if route_phase==1 else 2
                    inp(path-1,(~depart_pad)&0xffff);route_phase+=1;log(f"DEPART P{path} CROSS_RELEASE {f}/{g}")
                elif route_phase in (2,5):
                    path=1 if route_phase==2 else 2
                    if all(re.search(rf"BTJ_PLATFORM_DEPART_STEP tick=\d+ path={path} phase=\d+ state=49 ",t) for t in txt):
                        inp(path-1,0xffff);route_phase+=1;log(f"DEPART P{path} DIRECTION_RELEASE {f}/{g}")
            elif args.platform_jump:
                if route_phase==0 and all(re.search(r"BTJ_PLATFORM_JUMP_READY tick=\d+ path=1 ",t) for t in txt):
                    inp(0,0xbfff);air_at=now;route_phase=1;log(f"ORIGINAL P1 CROSS_PRESS {f}/{g}")
                elif route_phase==1 and now>=air_at+9:
                    inp(0,0xffff);route_phase=2;log(f"ORIGINAL P1 CROSS_RELEASE {f}/{g}")
                elif route_phase==2 and all(re.search(r"BTJ_PLATFORM_JUMP_READY tick=\d+ path=2 ",t) for t in txt):
                    inp(1,0xbfff);air_at=now;route_phase=3;log(f"REMOTE P2 CROSS_PRESS {f}/{g}")
                elif route_phase==3 and now>=air_at+9:
                    inp(1,0xffff);route_phase=4;log(f"REMOTE P2 CROSS_RELEASE {f}/{g}")
            if args.region or (args.view and not args.animated and not args.platform_support):
                if route_phase==0 and all("BTJ_FIXTURE_REGION_READY" in t for t in txt):
                    inp(1,0xffef);route_phase=1;log(f"P2 REGION_UP {f}/{g}")
                elif route_phase==1 and all("BTJ_FIXTURE_PASS stage=31 " in t for t in txt):
                    inp(1,0xffbf);route_phase=2;log(f"P2 REGION_REVERSE {f}/{g}")
                elif route_phase==2 and all(("BTJ_FIXTURE_PASS stage=32 " if args.view else "BTJ_FIXTURE_COMPLETE") in t for t in txt):
                    inp(1,0xffff);route_phase=3;log(f"P2 REGION_RELEASE {f}/{g}")
                elif args.view and route_phase==3:
                    records=re.findall(r"BTJ_LOCAL_PICKUP_ITEM tick=(\d+) id=(\d+) type=(\d+) bytes=(\d+)",txt[1])
                    # Observe the actual native model, not an assumed active slot.
                    if records:
                        latest=max(int(t) for t,_,_,_ in records)
                        votes=Counter(int(i) for t,i,kind,_ in records if kind in ("0","3") and int(t)>=latest-12)
                        choices=sorted((int(kind),int(i)) for t,i,kind,_ in records if int(t)==latest and kind in ("0","3") and votes[int(i)]>=3)
                        if choices:
                            _,target=next((x for x in choices if x[1]==31*32),choices[0]);held=0x8005|(target<<4)
                            inp(1,(~held)&0xffff);route_phase=4;log(f"P2 PICKUP_TARGET {target} FROM NATIVE VIEWS {f}/{g}")
                elif args.view and route_phase==4 and all("BTJ_FIXTURE_VIEW_PICKUP_SELECTED" in t for t in txt):
                    inp(1,0xffff);route_phase=5;log(f"P2 PICKUP_SELECTOR_RELEASE {f}/{g}")
            if args.ledge:
                if route_phase==0 and all("BTJ_FIXTURE_LEDGE_READY" in t for t in txt):
                    inp(1,0xffcf);route_phase=1;log(f"P2 LEDGE_WALK {f}/{g}")
                elif route_phase==1 and all("BTJ_FIXTURE_PASS stage=27 " in t for t in txt):
                    inp(1,0xffff);route_phase=2;log(f"P2 LEDGE_RELEASE {f}/{g}")
            if args.air:
                if route_phase==0 and all("BTJ_FIXTURE_AIR_READY" in t for t in txt):
                    inp(1,0xbfef);air_at=now;route_phase=1;log(f"P2 AIR_JUMP {f}/{g}")
                elif route_phase==1 and now>=air_at+8:
                    inp(1,0xffef);route_phase=2;log(f"P2 AIR_RELEASE_CROSS {f}/{g}")
                elif route_phase==2 and all(re.search(r"BTJ_P2_AIR_SURFACE.*state=49 ",t) for t in txt):
                    inp(1,0xffff);route_phase=3;log(f"P2 AIR_RELEASE_DIRECTION {f}/{g}")
            if args.traversal:
                if route_phase==0 and all("BTJ_FIXTURE_TRAVERSE_READY" in t for t in txt):
                    inp(1,0xffef);route_phase=1;log(f"P2 ROUTE_UP {f}/{g}")
                elif route_phase==1 and all("BTJ_FIXTURE_PASS stage=21 " in t for t in txt):
                    inp(1,0xffbf);route_phase=2;log(f"P2 ROUTE_DOWN {f}/{g}")
                elif route_phase==2 and all("BTJ_FIXTURE_COMPLETE" in t for t in txt):
                    inp(1,0xffff);route_phase=3;log(f"P2 ROUTE_RELEASE {f}/{g}")
            if (args.combat_only or args.p1_respawn or args.remote_only) and all('BTJ_FIXTURE_ATTACK_READY' in s for s in txt):
                if attack_held and now>=attack_at+8:
                    inp(1,65535);attack_held=False;log(f'P2 SQUARE_RELEASE {f}/{g}')
                elif not attack_held and (attack_at is None or now>=attack_at+48) and not any('BTJ_FIXTURE_PASS stage=9 ' in s or 'BTJ_FIXTURE_PASS stage=19 ' in s or 'BTJ_FIXTURE_COMPLETE' in s for s in txt):
                    inp(1,0x7fff);attack_at=now;attack_held=True;log(f'P2 SQUARE_PRESS {f}/{g}')
            if any('BTJ_FIXTURE_FAIL' in s for s in txt):
                log('FIXTURE_FAILURE '+str([re.findall(r'BTJ_FIXTURE_FAIL.*',s) for s in txt]));done=now;break
            entries=[re.findall(r'BTJ_FIXTURE_PASS.*',s) for s in txt]
            if len(entries[0])>last_pass+1:
                last_pass=len(entries[0])-1;log(entries[0][-1])
            if all('BTJ_FIXTURE_COMPLETE' in s for s in txt):
                if done is None:done=now;log(f'FIXTURE_COMPLETE {f}/{g}')
                if now>=done+36 and (not args.view or args.animated or args.platform_support or len(re.findall(r"BTJ_LOCAL_VIEW_RESULT tick=",txt[1]))>=48):break
            if now>start+(1400 if args.native_world else 1400 if args.platform_mode3 or args.platform_mode5 or args.platform_jump else 600 if args.checkpoint_only else 900):log(f'FIXTURE_TIMEOUT {f}/{g}');break
        if f>7000:raise RuntimeError('boot frame bound')
        time.sleep(.045)
    else:raise RuntimeError('deadline')
    if args.view:
        stats=[]
        for i in [0,1]:
            result=None
            for _ in range(10):
                try:
                    result=q(i,'render_pass_stats')
                    break
                except (OSError,ValueError,RuntimeError):time.sleep(.12)
            if result is None:raise RuntimeError("local-view stats unavailable on peer "+str(i))
            stats.append(result)
        (here/'render-pass-stats.json').write_text(json.dumps(stats,indent=2))
        log(f"GL VIEW STATS peer0={stats[0]['local_views']} peer1={stats[1]['local_views']} verified={stats[1]['verify_checks']} mismatches={stats[1]['verify_mismatch']} leaks={stats[1]['vram_leaks']}")
        expected_views=len(re.findall(r"BTJ_LOCAL_VIEW_RESULT tick=",(here/"peer1.log").read_text(errors="replace"))) if args.animated or args.platform_support else 48
        if (args.animated and expected_views<24) or (args.platform_support and expected_views<6):raise RuntimeError("too few animated local views")
        verify_local_view_stats(stats,expected_views)
    with concurrent.futures.ThreadPoolExecutor(2) as pool:
        futures=[pool.submit(q,i,'quit') for i in (0,1)]
        for i,a in enumerate(futures):
            try:log(f'QUIT {i} {a.result()}')
            except Exception as e:log(f'QUIT_ERROR {i} {e}')
    for p in ps:
        try:p.wait(timeout=10)
        except subprocess.TimeoutExpired:pass
    log('RESULT '+str([p.poll() for p in ps]))
    if any(p.poll()!=0 for p in ps):raise RuntimeError('unclean peer process exit')
    if link:
        link.close()
        link_result=link.result()
        if not verify_link_result(link_result,args.link_profile):
            raise RuntimeError("WAN fixture link did not exercise both directions or failed")
    final=[(here/f'peer{i}.log').read_text(errors='replace') for i in (0,1)]
    events=[re.findall(r'BTJ_FIXTURE_PASS.*',t) for t in final]
    expected=[63] if args.native_world else [62] if (args.native_batch or args.native_pickup) else [61] if args.native_persistent else [60] if args.native_context else [45,46,47] if args.platform_mode3 or args.platform_mode5 or args.platform_jump else [45,46] if args.platform_support else [40,41,42,43] if args.animated else [30,31,32,33] if args.view else [30,31,32] if args.region else [27,28] if args.ledge else [24,25] if args.air else [20,21,22] if args.traversal else [18,19] if args.remote_only else [15,16] if (args.fatal_only or args.remote_mechanic) else [13] if (args.trap_only or args.remote_moving or args.remote_swept or args.shared_moving or args.dual_moving) else [8,9,10,11,12] if args.p1_respawn else [8,9] if args.combat_only else [6,7] if args.checkpoint_only else [0,1,2,4,5,6,7]
    stages=[int(re.search(r'stage=(\d+)',r).group(1)) for r in events[0]]
    if any('BTJ_FIXTURE_FAIL' in t or 'BTJ_FIXTURE_COMPLETE' not in t for t in final) or events[0]!=events[1] or stages!=expected:
        raise RuntimeError(f'fixture did not complete expected stages: {stages}')
    if args.region or (args.view and not args.animated and not args.platform_support):
        for marker in ("BTJ_FIXTURE_REGION_ROUTE","BTJ_FIXTURE_REGION_READY","BTJ_P2_CAMERA_TARGET","BTJ_P2_VIEW_POSE"):
            records=[re.findall(marker+r'.*',t) for t in final]
            limit=int(re.search(r'tick=(\d+)',events[0][-1]).group(1))
            records=[[r for r in rows if int(re.search(r'tick=(\d+)',r).group(1))<=limit] for rows in records]
            if not records[0] or records[0]!=records[1]:
                raise RuntimeError(f'missing/mismatched {marker}')
        log("QUALIFIED original independent region crossing and private native camera target")
    if args.ledge:
        for marker in ("BTJ_FIXTURE_LEDGE_ROUTE","BTJ_FIXTURE_LEDGE_READY","BTJ_P2_LEDGE_ENTRY","BTJ_P2_AIR_SURFACE"):
            records=[re.findall(marker+r'.*',t) for t in final]
            limit=int(re.search(r'tick=(\d+)',events[0][-1]).group(1))
            records=[[r for r in rows if int(re.search(r'tick=(\d+)',r).group(1))<=limit] for rows in records]
            if not records[0] or records[0]!=records[1]:
                raise RuntimeError(f'missing/mismatched {marker}')
        if any("BTJ_P2_AIR_ROLLBACK" in t or "BTJ_P2_AIR_REJECT" in t for t in final):
            raise RuntimeError("ledge landing required conservative fallback")
        log("QUALIFIED original independent automatic ledge descent and landing")
    if args.air:
        for marker in ("BTJ_FIXTURE_AIR_ROUTE","BTJ_FIXTURE_AIR_READY","BTJ_P2_AIR_SURFACE"):
            records=[re.findall(marker+r'.*',t) for t in final]
            limit=int(re.search(r'tick=(\d+)',events[0][-1]).group(1))
            records=[[r for r in rows if int(re.search(r'tick=(\d+)',r).group(1))<=limit] for rows in records]
            if not records[0] or records[0]!=records[1]:
                raise RuntimeError(f'missing/mismatched {marker}')
        if any("BTJ_P2_AIR_ROLLBACK" in t or "BTJ_P2_AIR_REJECT" in t for t in final):
            raise RuntimeError("air landing required conservative fallback")
        log("QUALIFIED original independent jump over a non-walkable surface and lower landing")
    if args.traversal:
        for marker in ("BTJ_FIXTURE_TRAVERSE_READY","BTJ_P2_TRAVERSE"):
            records=[re.findall(marker+r'.*',t) for t in final]
            # Termination can occur between native updates. Compare in
            # the strict fixture interval through the final stage.
            limit=int(re.search(r'tick=(\d+)',events[0][-1]).group(1))
            records=[[r for r in rows if int(re.search(r'tick=(\d+)',r).group(1))<=limit] for rows in records]
            if not records[0] or records[0]!=records[1]:
                raise RuntimeError(f'missing/mismatched {marker}')
        log("QUALIFIED actual P2 input traversal beyond spawn, original surface stop, reverse")
    if args.combat_only or args.p1_respawn:
        charges=[re.findall(r'BTJ_P2_ENEMY_CHARGE.*',t) for t in final]
        if not charges[0] or charges[0]!=charges[1]:
            raise RuntimeError(f'missing/mismatched native P2-targeted charges: {[len(c) for c in charges]}')
        log(f'QUALIFIED {len(charges[0])} native P2-targeted charge vectors')
    if args.trap_only or args.remote_moving or args.remote_swept or args.shared_moving or args.dual_moving:
        marker="BTJ_P2_DUAL_SWEPT_DAMAGE" if args.dual_moving else "BTJ_P2_SWEPT_DAMAGE" if args.remote_swept else "BTJ_P2_TRAP_DAMAGE"
        traps=[re.findall(marker+r'.*',t) for t in final]
        if len(traps[0])!=1 or traps[0]!=traps[1] or ("region=25 slot=0" if (args.remote_moving or args.remote_swept) else "region=30 slot=0") not in traps[0][0]:
            raise RuntimeError(f'missing/wrong native trap hit: {[len(c) for c in traps]}')
        log("QUALIFIED one original trap contact, isolated P2 damage")
    if args.dual_moving:
        for marker in ("BTJ_FIXTURE_DUAL_MOVING_BEGIN","BTJ_FIXTURE_DUAL_SWEPT_LINE","BTJ_FIXTURE_REMOTE_SWEPT_PLACEMENT",
                       "BTJ_FIXTURE_SHARED_MOVING_START","BTJ_FIXTURE_REMOTE_MOVING_MOTION"):
            records=[re.findall(marker+r'.*',t) for t in final]
            if not records[0] or records[0]!=records[1]:
                raise RuntimeError(f'missing/mismatched {marker}')
        if "hp=239/239 hits=1" not in events[0][0]:
            raise RuntimeError("both personal HP debits not confirmed")
        log("QUALIFIED simultaneous native P1/P2 moving contact with one isolated debit each")
    if args.shared_moving:
        for marker in ("BTJ_P2_LOCAL_MECH_DISPATCH","BTJ_P2_LOCAL_TRAP_DAMAGE","BTJ_FIXTURE_SHARED_MOVING_START",
                       "BTJ_FIXTURE_SHARED_MOVING_POLYGON","BTJ_FIXTURE_REMOTE_MOVING_MOTION"):
            records=[re.findall(marker+r'.*',t) for t in final]
            if not records[0] or records[0]!=records[1]:
                raise RuntimeError(f'missing/mismatched {marker}')
        if any("BTJ_P2_REMOTE_MECH_DISPATCH" in t and re.search(r'BTJ_P2_REMOTE_MECH_DISPATCH.*region=30 slot=0',t) for t in final):
            raise RuntimeError("shared-region trap incorrectly appended")
        log("QUALIFIED original active-region trap, no P1 damage and no appended target")
    if args.fatal_only or args.remote_mechanic:
        fatalities=[re.findall(r'BTJ_P2_FATAL_TRAP.*',t) for t in final]
        respawns=[re.findall(r'BTJ_P2_RESPAWN.*',t) for t in final]
        if (len(fatalities[0])!=1 or fatalities[0]!=fatalities[1] or "region=19 slot=0" not in fatalities[0][0]
                or len(respawns[0])!=1 or respawns[0]!=respawns[1]):
            raise RuntimeError(f'missing/wrong native fatal contact or personal respawn')
        log("QUALIFIED original fatal region19/slot0 contact and one personal checkpoint respawn")
    if args.remote_only:
        for marker in ("BTJ_P2_REMOTE_BEGIN", "BTJ_P2_REMOTE_DISPATCH", "BTJ_P2_REMOTE_RESTORE"):
            records=[re.findall(marker+r'.*',t) for t in final]
            if not records[0] or records[0]!=records[1]:
                raise RuntimeError(f'missing/mismatched {marker}')
        if any("BTJ_P2_REMOTE_REJECT" in t for t in final):
            raise RuntimeError("native region list restoration rejected")
        log("QUALIFIED remote original enemy contact/kill and native region-list restoration")
    if args.remote_mechanic or args.remote_moving or args.remote_swept:
        for marker in ("BTJ_P2_REMOTE_MECH_BEGIN", "BTJ_P2_REMOTE_MECH_DISPATCH",
                       "BTJ_P2_REMOTE_MECH_RESTORE", "BTJ_P2_REMOTE_MECH_AUX_SKIP",
                       *(("BTJ_FIXTURE_REMOTE_MOVING_POLYGON","BTJ_FIXTURE_REMOTE_MOVING_MOTION","BTJ_FIXTURE_REMOTE_MOVING_START")
                         if args.remote_moving else ("BTJ_FIXTURE_REMOTE_SWEPT_LINE","BTJ_FIXTURE_REMOTE_SWEPT_PLACEMENT","BTJ_FIXTURE_REMOTE_MOVING_MOTION","BTJ_FIXTURE_REMOTE_MOVING_START") if args.remote_swept else ("BTJ_FIXTURE_REMOTE_MECH_POLYGON",))):
            records=[re.findall(marker+r'.*',t) for t in final]
            if not records[0] or records[0]!=records[1]:
                raise RuntimeError(f'missing/mismatched {marker}')
        if any("BTJ_P2_REMOTE_REJECT" in t for t in final):
            raise RuntimeError("native region list restoration rejected")
        appended=sum(int(x) for x in re.findall(r'BTJ_P2_REMOTE_MECH_BEGIN.*added=(\d+)',final[0]))
        for handler in (1,2):
            skipped=len(re.findall(rf'BTJ_P2_REMOTE_MECH_AUX_SKIP.*handler={handler}(?: |$)',final[0],re.M))
            if not appended or skipped!=appended:
                raise RuntimeError(f'aux handler {handler}: expected {appended} skips, got {skipped}')
        log(f"QUALIFIED remote original mechanic, exact list restoration and {appended} skips per auxiliary handler")
    count,first,last=verify_digest_interval(final,events[0])
    log(f'QUALIFIED {count} matching sampled digests over {first}..{last}; {len(events[0])} matching stages')
    if args.native_world:
        from qualify_live_receipt import native_pickup_reference,native_batch_reference,native_checkpoint_reference
        event=native_pickup_reference(final,"");motion=native_batch_reference(final,"",240);cp=native_checkpoint_reference(final)
        if route_phase!=2 or batch_index!=len(batch_plan) or not event["event_pass"] or not motion["batch_geometry_pass"] or not cp["checkpoint_pass"]:raise RuntimeError(f"native world batch not qualified: {event}, {motion}, {cp}")
        log("QUALIFIED original actor, distinct pickups, remote native checkpoint and isolated original respawn")
    elif args.native_batch:
        from qualify_live_receipt import native_pickup_reference,native_batch_reference
        event=native_pickup_reference(final,"");motion=native_batch_reference(final,"")
        if route_phase!=2 or batch_index!=len(batch_plan) or not event["event_pass"] or not motion["batch_geometry_pass"]:raise RuntimeError(f"native batch not qualified: {event}, {motion}")
        log(f"QUALIFIED original actor batch plus {event['original_grant_count']} distinct original pickup grants")
    elif args.native_pickup:
        from qualify_live_receipt import native_pickup_reference,native_persistent_reference
        event=native_pickup_reference(final,"");motion=native_persistent_reference(final,"")
        if route_phase!=2 or not event["event_pass"] or not motion["geometry_pass"]:raise RuntimeError(f"native shared pickup not qualified: {event}, {motion}")
        log("QUALIFIED original pickup grant once, shared consumed state and individual balances; original native motion retained")
    elif args.native_persistent:
        from qualify_live_receipt import native_persistent_reference
        result=native_persistent_reference(final,"")
        if route_phase!=2 or not result["geometry_pass"]:raise RuntimeError(f"persistent original actor not qualified: {result}")
        log("QUALIFIED 24 consecutive original controller+collision steps with isolated durable actor context")
    elif args.native_context:
        from qualify_live_receipt import native_context_reference
        result=native_context_reference(final,"")
        if route_phase!=2 or not result["probe_pass"]:
            raise RuntimeError(f"native actor projection dry-run not qualified: {result}")
        log("QUALIFIED original actor executed with P2 body/input, restored exact guest memory; no persistent actor behavior")
    elif args.platform_walk:
        from qualify_live_receipt import platform_walk_reference
        result=platform_walk_reference(final,"")
        if route_phase!=2 or not result["geometry_pass"]:
            raise RuntimeError(f"native walk-off fall not qualified: {result}")
        commits=re.findall(r"BTJ_LOCAL_VIEW_RESULT tick=(\d+) ok=(\d+) digest=([0-9a-f]+)/([0-9a-f]+) rect=(\d+/\d+/320/240)",final[1])
        if len(commits)!=expected_views or any(ok!="1" or a!=b for _,ok,a,b,_ in commits) or "BTJ_LOCAL_VIEW_RESULT" in final[0]:
            raise RuntimeError("actual walk-off camera transactions not qualified")
        log(f"QUALIFIED actual original P1/P2 walk-off falling recurrence and {len(commits)} private camera restores")
    elif args.platform_depart:
        from qualify_live_receipt import platform_depart_reference
        result=platform_depart_reference(final, (here/"driver.log").read_text(errors="replace") if (here/"driver.log").exists() else "")
        # The driver log may be redirected by the caller; actual driver pad route
        # and peer traces remain separately required.
        if route_phase!=6 or not result["geometry_pass"]:
            raise RuntimeError(f"native directional departure not qualified: {result}")
        commits=re.findall(r"BTJ_LOCAL_VIEW_RESULT tick=(\d+) ok=(\d+) digest=([0-9a-f]+)/([0-9a-f]+) rect=(\d+/\d+/320/240)",final[1])
        remote_air=set(re.findall(r"BTJ_PLATFORM_DEPART_STEP tick=(\d+) path=2 phase=\d+ state=(?:1|49) ",final[1]))
        if len(commits)!=expected_views or any(ok!="1" or a!=b for _,ok,a,b,_ in commits) or "BTJ_LOCAL_VIEW_RESULT" in final[0] or len({v[0] for v in commits}&remote_air)<3:
            raise RuntimeError("actual directional departure camera transactions not qualified")
        log(f"QUALIFIED actual original P1/P2 platform departures to native ground and {len(commits)} private camera restores")
    elif args.platform_jump:
        if route_phase!=4:raise RuntimeError("actual P1 and P2 controller press/release not verified")
        pattern=r"BTJ_PLATFORM_JUMP_STEP tick=(\d+) path=(\d+) phase=(\d+) state=(\d+) base=(-?\d+) steps=(\d+) support=(\d+) x=(-?\d+) z=(-?\d+) other_state=(\d+) other_support=(\d+)"
        rows=[re.findall(pattern,t) for t in final]
        if rows[0]!=rows[1]:raise RuntimeError("native platform jump peer samples differ")
        ref=[v for v in rows[0] if v[1]=="1"];remote=[v for v in rows[0] if v[1]=="2"]
        if not ref or not remote or ref[0][3]!="14" or remote[0][3]!="14" or ref[-1][3:7]!=remote[-1][3:7] or ref[-1][3]!="28" or ref[-1][6]!="1" or not all(any(v[3]=="48" for v in p) for p in (ref,remote)):
            raise RuntimeError("actual native jump/fall/landing sequence not complete")
        if [(v[3],v[4],v[5]) for v in ref]!=[(v[3],v[4],v[5]) for v in remote]:
            raise RuntimeError("native P1/P2 vertical state/counter trajectories differ")
        if [v[6] for v in ref]!=[v[6] for v in remote]:
            raise RuntimeError("original P1/P2 takeoff and falling contact timing differs")
        if [v[2] for v in ref]==[v[2] for v in remote]:
            def offsets(p):return [(int(v[7])-int(p[0][7]),int(v[8])-int(p[0][8])) for v in p]
            if offsets(ref)!=offsets(remote):raise RuntimeError("same-phase relative X/Z jump motion differs")
        log(f"QUALIFIED {len(ref)} exact original P1/P2 jump/fall/land base and support samples")
        if args.view:
            commits=re.findall(r"BTJ_LOCAL_VIEW_RESULT tick=(\d+) ok=(\d+) digest=([0-9a-f]+)/([0-9a-f]+) rect=(\d+/\d+/320/240)",final[1])
            if len(commits)!=expected_views or any(ok!="1" or a!=b for _,ok,a,b,_ in commits) or "BTJ_LOCAL_VIEW_RESULT" in final[0]:
                raise RuntimeError("private jump camera restore mismatch")
            if len({v[0] for v in commits}&{v[0] for v in remote if v[3] in ("14","48")})<3:
                raise RuntimeError("actual airborne P2 not visible in private views")
            log(f"QUALIFIED {len(commits)} original private jump camera transactions")
    elif args.platform_mode5:
        start=int(re.search(r"tick=(\d+)",events[0][-2]).group(1));limit=int(re.search(r"tick=(\d+)",events[0][-1]).group(1))
        refs=[re.findall(r"BTJ_MODE5_REFERENCE tick=(\d+) phase=(\d+) pos=([-\d/]+) hp=(\d+)/(\d+)",t) for t in final]
        remote_pattern=r"BTJ_P2_PLATFORM_REMOTE_UPDATE tick=(\d+) id=770 mode=5 phase=(\d+)/(\d+) old=([-\d/]+) new=([-\d/]+) p1dist=(\d+) p2dist=(\d+)"
        remote=[[v for v in re.findall(remote_pattern,t) if start<int(v[0])<=limit] for t in final]
        if refs[0]!=refs[1] or len(refs[0])!=64 or remote[0]!=remote[1] or len(remote[0])!=64:
            raise RuntimeError("mode5 incomplete matching native reference/remote cycle")
        if any((int(a[1])+1)%64!=int(b[1]) for a,b in zip(refs[0],refs[0][1:])) or any((int(v[1])+1)%64!=int(v[2]) or int(v[5])<=45000000 or int(v[6])>45000000 for v in remote[0]) or any(a[2]!=b[1] or a[4]!=b[3] for a,b in zip(remote[0],remote[0][1:])):
            raise RuntimeError("mode5 native motion continuity or active radius mismatch")
        if {int(v[1]):v[2] for v in refs[0]}!={int(v[2]):v[4] for v in remote[0]}:
            raise RuntimeError("mode5 remote trajectory differs from original native P1")
        effect_pat=r"BTJ_PLATFORM_EFFECT tick=(\d+) path=(\d+) id=770 type=11 duration=(\d+) rotation=(\d+) pos=([-\d/]+) region=(\d+) before=(\d+) after=(\d+) flag=(\d+)"
        consume_pat=r"BTJ_PLATFORM_EFFECT_CONSUMER tick=(\d+) path=(\d+) id=770 duration=(\d+) remaining=(-?\d+) matches=(\d+) count=(\d+)"
        effect=[[v for v in re.findall(effect_pat,t) if int(v[0])<=limit] for t in final]
        consumed=[[v for v in re.findall(consume_pat,t) if int(v[0])<=limit] for t in final]
        if effect[0]!=effect[1] or consumed[0]!=consumed[1] or len(effect[0])!=2 or len(consumed[0])!=2 or [v[1] for v in effect[0]]!=["1","2"] or [v[1] for v in consumed[0]]!=["1","2"]:
            raise RuntimeError("mode5 phase-zero event/consumer not exactly once per path")
        a,b=effect[0];c,d=consumed[0]
        if a[2:6]!=b[2:6] or a[8]!=b[8] or b[8]!="1" or int(b[7])!=int(b[6])+1 or c[2:5]!=d[2:5] or (a[0],b[0])!=(c[0],d[0]):
            raise RuntimeError("mode5 native effect fields or consumer lifetime mismatch")
        log("QUALIFIED 64/64 original mode5 phase positions; one exact shared type11 event and native consumer lifecycle per path")
        supports=[[v for v in re.findall(r"BTJ_P2_PLATFORM_SUPPORT tick=(\d+) id=770 from=([-\d/]+) to=([-\d/]+) delta=([-\d/]+) floor=(-?\d+) state=(\d+) p1_unchanged=1",t) if start<int(v[0])<=limit] for t in final]
        if supports[0]!=supports[1] or len(supports[0])!=64 or [v[0] for v in supports[0]]!=[v[0] for v in remote[0]] or not any(v[3]!="0/0" for v in supports[0]) or any("BTJ_P2_PLATFORM_DROP" in t for t in final):
            raise RuntimeError("actual mode5 standing contact/carry not qualified")
        log(f"QUALIFIED 64 same-tick native mode5 contacts, {sum(v[3]!='0/0' for v in supports[0])} carries")
        if args.view:
            commits=re.findall(r"BTJ_LOCAL_VIEW_RESULT tick=(\d+) ok=(\d+) digest=([0-9a-f]+)/([0-9a-f]+) rect=(\d+/\d+/320/240)",final[1])
            tables=re.findall(r"BTJ_LOCAL_PLATFORM tick=(\d+) candidates=(\d+) visible=(\d+) drawn=(\d+) bytes=(\d+) table=([0-9a-f]+)/([0-9a-f]+)",final[1])
            plat=re.findall(r"BTJ_LOCAL_PLATFORM_ITEM tick=(\d+) id=(\d+) type=(\d+) nodes=(\d+) bytes=(\d+) pos=([-\d/]+) rot=(\d+/\d+/\d+) scale=(\d+)",final[1])
            if len(commits)!=expected_views or len(tables)!=expected_views or any(ok!="1" or a!=b for _,ok,a,b,_ in commits) or any(a!=b for *_,a,b in tables) or "BTJ_LOCAL_VIEW_RESULT" in final[0] or len({v[0] for v in plat if v[1]=="770" and int(v[4])>0})<3:
                raise RuntimeError("mode5 original platform private view not qualified")
            log(f"QUALIFIED {len(commits)} private camera transactions (platform model; not effect rendering)")
    elif args.platform_fall:
        pat=r"BTJ_FIXTURE_PLATFORM_FALL tick=(\d+) phase=(\d+) support=(\d+)/(\d+) state=(\d+)/(\d+) base=(-?\d+)/(-?\d+) steps=(\d+)/(\d+) x=([-\d/]+) z=([-\d/]+) floor=(-?\d+) hp=(\d+)/(\d+)"
        limit=int(re.search(r"tick=(\d+)",events[0][-1]).group(1))
        rows=[[v for v in re.findall(pat,t) if int(v[0])<=limit] for t in final]
        if rows[0]!=rows[1]:raise RuntimeError("native reference and private fall samples differ between peers")
        supported=[v for v in rows[0] if v[2:6]==("1","1","0","0") and v[6]==v[7]]
        falls=[v for v in rows[0] if v[2:6]==("0","0","33","33") and v[6]==v[7] and v[8]==v[9] and int(v[8])>0]
        if len(supported)<3 or len(falls)<6 or any(int(b[8])!=int(a[8])+1 or int(b[6])-int(a[6])!=5*int(b[8])**2 for a,b in zip(falls,falls[1:])):
            raise RuntimeError("original P1 and P2 fall recurrence not completely matched")
        log(f"QUALIFIED {len(supported)} shared native reference support samples and {len(falls)} exact P1/P2 fall steps")
        if args.view:
            commits=re.findall(r"BTJ_LOCAL_VIEW_RESULT tick=(\d+) ok=(\d+) digest=([0-9a-f]+)/([0-9a-f]+) rect=(\d+/\d+/320/240)",final[1])
            if len(commits)!=expected_views or any(ok!="1" or a!=b for _,ok,a,b,_ in commits) or "BTJ_LOCAL_VIEW_RESULT" in final[0]:
                raise RuntimeError("native platform fall local camera restore/slot invariants failed")
            ticks={int(v[0]) for v in commits}
            if len(ticks&{int(v[0]) for v in falls})<3:raise RuntimeError("too few actual falling private frames")
            log(f"QUALIFIED {len(ticks)} native private camera frames including falling Harry")
    elif args.platform_support:
        rows=[re.findall(r"BTJ_P2_PLATFORM_SUPPORT tick=(\d+) id=(\d+) from=([-\d/]+) to=([-\d/]+) delta=([-\d/]+) floor=(-?\d+) state=(\d+) p1_unchanged=1", t) for t in final]
        limit=int(re.search(r"tick=(\d+)",events[0][-1]).group(1))
        start=int(re.search(r"tick=(\d+)",events[0][-2]).group(1))
        rows=[[v for v in group if start<int(v[0])<=limit] for group in rows]
        if rows[0]!=rows[1] or len(rows[0])<128 or sum(v[4]!="0/0" for v in rows[0])<2 or not(any(any(int(q)<0 for q in v[4].split("/")) for v in rows[0]) and any(any(int(q)>0 for q in v[4].split("/")) for v in rows[0])):
            raise RuntimeError("native platform support/carry did not qualify")
        log(f"QUALIFIED {len(rows[0])} matching private platform support events, {sum(v[4]!='0/0' for v in rows[0])} native displacement carries")
        target=int(re.search(r"id=(\d+)",events[0][-1]).group(1))
        remote=[re.findall(r"BTJ_P2_PLATFORM_REMOTE_UPDATE tick=(\d+) id=(\d+) mode=(\d+) phase=(\d+)/(\d+) old=([-\d/]+) new=([-\d/]+) p1dist=(\d+) p2dist=(\d+)",t) for t in final]
        start=int(re.search(r"tick=(\d+)",events[0][-2]).group(1))
        remote=[[v for v in group if start<int(v[0])<=limit and int(v[1])==target] for group in remote]
        if remote[0]!=remote[1] or len(remote[0])<2 or any(int(v[7])<=45000000 or int(v[8])>45000000 for v in remote[0]):
            raise RuntimeError("actual P2-only native platform update not qualified")
        track=remote[0]
        if len(track)<128 or any((int(v[3])+1)%128!=int(v[4]) for v in track) or any(int(a[4])!=int(b[3]) or a[6]!=b[5] for a,b in zip(track,track[1:])):
            raise RuntimeError("native platform phase/XYZ cycle discontinuity")
        wraps=[re.findall(r"BTJ_P2_PLATFORM_NATIVE_WRAP tick=(\d+) id=(\d+) mode=(\d+) exact=1 large=(\d+)",t) for t in final]
        wraps=[[v for v in group if start<int(v[0])<=limit and int(v[1])==target] for group in wraps]
        if wraps[0]!=wraps[1] or not wraps[0] or any(v[3]!="0" for v in wraps[0]):
            raise RuntimeError("exact original smooth 127->0 wrap not qualified")
        if any("BTJ_P2_PLATFORM_DROP" in t for t in final):raise RuntimeError("artificial drop during original smooth platform cycle")
        if any(int(v[1])!=target for v in rows[0]):raise RuntimeError("support changed to another slot")
        if [v[0] for v in track]!=[v[0] for v in rows[0]]:raise RuntimeError("one phase lacked same-tick support")
        if args.platform_mode3:
            if target!=583 or any(v[2]!="3" for v in track):raise RuntimeError("actual mode3 slot not selected")
            refs=[FALL.findall(t) for t in final]
            if refs[0]!=refs[1] or len(refs[0])!=128 or any((int(a[1])+1)%128!=int(b[1]) for a,b in zip(refs[0],refs[0][1:])):
                raise RuntimeError("native mode3 reference incomplete")
            comparison=compare_native_reference(final,final,target,(start,limit))
            if comparison["reference_phases"]!=128 or comparison["common_phases"]!=128 or not comparison["exact_match"]:
                raise RuntimeError("remote mode3 differs from original native P1 reference")
            log("QUALIFIED 128/128 exact original native mode3 reference phases")
        log(f"QUALIFIED {len(track)} matching native remote-only platform updates, {len(wraps[0])} exact smooth full-cycle wraps")

        if args.view:
            commits=re.findall(r"BTJ_LOCAL_VIEW_RESULT tick=(\d+) ok=(\d+) digest=([0-9a-f]+)/([0-9a-f]+) rect=(\d+/\d+/320/240)",final[1])
            tables=re.findall(r"BTJ_LOCAL_PLATFORM tick=(\d+) candidates=(\d+) visible=(\d+) drawn=(\d+) bytes=(\d+) table=([0-9a-f]+)/([0-9a-f]+)",final[1])
            if len(commits)!=expected_views or len(tables)!=expected_views or any(ok!="1" or a!=b for _,ok,a,b,_ in commits) or any(a!=b for *_,a,b in tables) or "BTJ_LOCAL_VIEW_RESULT" in final[0]:
                raise RuntimeError("native platform local camera restore/slot invariants failed")
            target=int(re.search(r"id=(\d+)",events[0][-1]).group(1))
            plat=re.findall(r"BTJ_LOCAL_PLATFORM_ITEM tick=(\d+) id=(\d+) type=(\d+) nodes=(\d+) bytes=(\d+) pos=([-\d/]+) rot=(\d+/\d+/\d+) scale=(\d+)",final[1])
            selected=[v for v in plat if int(v[1])==target and int(v[4])>0]
            if len({v[0] for v in selected})<3:raise RuntimeError("actual platform contact model not visible in private camera")
            log(f"QUALIFIED platform ID{target} with {len(selected)} native private-view draws")

    elif args.animated:
        commits=re.findall(r"BTJ_LOCAL_VIEW_RESULT tick=(\d+) ok=(\d+) digest=([0-9a-f]+)/([0-9a-f]+) rect=(\d+/\d+/320/240)",final[1])
        if len(commits)!=expected_views or any(ok!="1" or a!=b for _,ok,a,b,_ in commits) or "BTJ_LOCAL_VIEW_RESULT" in final[0] or len({x[-1] for x in commits})!=2:
            raise RuntimeError("animated native view transactions failed")
        draws=re.findall(r"BTJ_LOCAL_VIEW_DRAW terrain=(\d+) bodies=(\d+) p2bytes=(\d+) origin=([-\d/]+) hud=(\d+)",final[1])
        if len(draws)!=len(commits) or any(int(a)<=0 or int(b)<=0 or int(c)<=0 or int(h)<=0 for a,b,c,_,h in draws):raise RuntimeError("animated view terrain/body/HUD failed")
        anim=re.findall(r"BTJ_LOCAL_ENEMY_ANIM tick=(\d+) id=(\d+) type=(\d+) nodes=(\d+) pose=([0-9a-f]+)",final[1])
        items=re.findall(r"BTJ_LOCAL_ENEMY_ITEM tick=(\d+) id=(\d+) captured=(\d+) nodes=(\d+) bytes=(\d+)",final[1])
        for kind,target in [(0,25*16),(1,14*16)]:
            rows=[(int(t),int(n),p) for t,i,k,n,p in anim if int(i)==target and int(k)==kind]
            if len(rows)<3 or len({p for _,_,p in rows})<3 or any(n<2 for _,n,_ in rows):raise RuntimeError(f"original animated type{kind} pose not qualified: {rows}")
            if any(not any(int(t)==tick and int(i)==target and int(z)>0 and 0<=int(t)-int(c)<=3 for t,i,c,n,z in items) for tick,_,_ in rows):raise RuntimeError("missing original animated model packet evidence")
            log(f"QUALIFIED animated type{kind} native enemy ID{target} {len(rows)} draws and {len({p for _,_,p in rows})} distinct native poses")
        # The actual placed Level01 platform/obstacle table has 4 slots in
        # region25. Require one real model to produce packets repeatedly;
        # world-table hash must remain exact during every local render.
        plat_summaries=re.findall(r"BTJ_LOCAL_PLATFORM tick=(\d+) candidates=(\d+) visible=(\d+) drawn=(\d+) bytes=(\d+) table=([0-9a-f]+)/([0-9a-f]+)",final[1])
        if len(plat_summaries)!=len(commits) or any(a!=b for *_,a,b in plat_summaries) or "BTJ_LOCAL_PLATFORM " in final[0]:
            raise RuntimeError("native platform table isolation not qualified")
        plat_items=re.findall(r"BTJ_LOCAL_PLATFORM_ITEM tick=(\d+) id=(\d+) type=(\d+) nodes=(\d+) bytes=(\d+) pos=([-\d/]+) rot=(\d+/\d+/\d+) scale=(\d+)",final[1])
        qualified=[(target,[(int(t),pos,rot) for t,i,k,n,z,pos,rot,sc in plat_items if int(i)==target and k=="0" and int(n)>0 and int(z)>0 and int(sc)>0]) for target in range(25*32,25*32+4)]
        qualified=[(i,rows) for i,rows in qualified if len(set(t for t,_,_ in rows))>=3]
        if not qualified:raise RuntimeError("no original platform model produced repeated visible packets")
        for i,rows in qualified:log(f"QUALIFIED original platform ID{i} {len(rows)} native draws; {len({(pos,rot) for _,pos,rot in rows})} distinct resident transforms")
        log(f"QUALIFIED {len(commits)} original independent animated world views")
    elif args.view:
        commits=re.findall(r"BTJ_LOCAL_VIEW_RESULT tick=(\d+) ok=(\d+) digest=([0-9a-f]+)/([0-9a-f]+) rect=(\d+/\d+/320/240)",final[1])
        ticks=[int(t) for t,_,_,_,_ in commits]
        if "BTJ_LOCAL_VIEW_RESULT" in final[0] or len(commits)!=48 or any(ok!="1" or a!=b for _,ok,a,b,_ in commits) or any(m in final[1] for m in ("BTJ_LOCAL_VIEW_STALE","BTJ_LOCAL_VIEW_UNAVAILABLE","BTJ_LOCAL_VIEW_RECT_REJECT")):
            raise RuntimeError("local native view sequence did not commit with unchanged canonical private digest")
        if any(b-a!=3 for a,b in zip(ticks,ticks[1:])) or len({rect for *_,rect in commits})!=2:
            raise RuntimeError("local view sequence skipped a frame or did not alternate both buffers")
        draws=re.findall(r"BTJ_LOCAL_VIEW_DRAW terrain=(\d+) bodies=(\d+) p2bytes=(\d+) origin=([-\d/]+) hud=(\d+)",final[1])
        huds=re.findall(r"BTJ_LOCAL_VIEW_HUD hp=(\d+) lives=(\d+) stock=(\d+) packets=(\d+)",final[1])
        if len(draws)!=len(commits) or len({o for _,_,_,o,_ in draws})<3 or any(int(a)<=0 or int(b)<=0 or int(c)<=0 for a,b,c,_,_ in draws):
            raise RuntimeError("native terrain/body sequence not qualified")
        log(f"QUALIFIED {len(commits)} consecutive seat2-only native terrain/body view transactions, both render buffers, canonical hashes unchanged")
        if len(huds)!=len(commits) or any(int(h)<=0 for *_,h in draws):
            raise RuntimeError("personal native HUD replay not qualified on every local frame")
        log(f"QUALIFIED {len(huds)} original personal HUD packet chains")
        props=re.findall(r"BTJ_LOCAL_STATIC candidates=(\d+) visible=(\d+) drawn=(\d+) bytes=(\d+) special=(\d+)",final[1])
        meshes=re.findall(r"BTJ_LOCAL_VIEW_DRAW .* static=(\d+)/(\d+)",final[1])
        if len(props)!=len(commits) or len(meshes)!=len(commits) or any(int(a)<int(b) or int(b)<int(c) for a,b,c,_,_ in props) or any(int(a)!=int(c) or bool(int(b))!=bool(int(d)) for (a,b),(_,_,c,d,_) in zip(meshes,props)) or sum(int(c)>0 for _,_,c,_,_ in props)<12:
            raise RuntimeError("original static draw-only models not qualified")
        log(f"QUALIFIED static native object meshes on {sum(int(c)>0 for _,_,c,_,_ in props)} views, {sum(int(c) for _,_,c,_,_ in props)} original model instances drawn")
        pickups=re.findall(r"BTJ_LOCAL_PICKUP candidates=(\d+) visible=(\d+) drawn=(\d+) bytes=(\d+) hidden=(\d+) unsupported=(\d+) target=(\d+)/(\d+)/(\d+)",final[1])
        pkmeshes=re.findall(r"BTJ_LOCAL_VIEW_DRAW .* pickup=(\d+)/(\d+)",final[1])
        if len(pickups)!=len(commits) or len(pkmeshes)!=len(commits) or any(int(a)!=int(c) or bool(int(b))!=bool(int(d)) for (a,b),(_,_,c,d,_,_,_,_,_) in zip(pkmeshes,pickups)):
            raise RuntimeError("pickup view packet chain evidence incomplete")
        sel=[re.findall(r"BTJ_FIXTURE_VIEW_PICKUP_SELECTED tick=(\d+) id=(\d+) units=(\d+)",t) for t in final]
        if len(sel[0])!=1 or sel[0]!=sel[1]:raise RuntimeError("canonical selection mismatch")
        selected_tick,selected_id,_=sel[0][0]
        items=re.findall(r"BTJ_LOCAL_PICKUP_ITEM tick=(\d+) id=(\d+) type=(\d+) bytes=(\d+)",final[1])
        active=len({t for t,i,_,_ in items if i==selected_id and int(t)<int(selected_tick)})
        consumed=sum(i==selected_id and state=="2" and draw=="0" for *_,i,state,draw in pickups)
        death_tick=int(re.search(r"stage=33 tick=(\d+)",events[0][-1])[1])
        if active<3 or consumed<3 or any(state!="0" and draw!="0" for *_,i,state,draw in pickups) or any(i==selected_id and int(t)>=death_tick for t,i,_,_ in items):
            raise RuntimeError(f"original target visibility not qualified before/after pickup: {active}/{consumed}")
        log(f"QUALIFIED real shared pickup model visible then consumed and absent: {active}/{consumed} local views")
        remote=[re.findall(r"BTJ_REMOTE_PICKUP_READY tick=\d+ region=31 slot=0 type=0 timer=1/0",t) for t in final]
        if len(remote[0])!=1 or remote[0]!=remote[1]:raise RuntimeError("initial remote item transition not qualified")
        log("QUALIFIED original previously inactive remote region31 item activated once on both peers")
        enemies=re.findall(r"BTJ_LOCAL_ENEMY candidates=(\d+) fresh=(\d+) drawn=(\d+) bytes=(\d+) stale=(\d+)",final[1])
        enmeshes=re.findall(r"BTJ_LOCAL_VIEW_DRAW .* enemy=(\d+)/(\d+)",final[1])
        actual=re.findall(r"BTJ_LOCAL_ENEMY_ITEM tick=(\d+) id=(\d+) captured=(\d+) nodes=(\d+) bytes=(\d+)",final[1])
        if len(enemies)!=len(commits) or len(enmeshes)!=len(commits) or any(int(a)<int(b) or int(b)<int(c) for a,b,c,_,_ in enemies) or any(int(a)!=int(c) or bool(int(b))!=bool(int(d)) for (a,b),(_,_,c,d,_) in zip(enmeshes,enemies)) or any(int(t)-int(k)>3 or int(t)<int(k) or int(n)<1 or int(z)<1 for t,_,k,n,z in actual):
            raise RuntimeError("native enemy pose/view evidence incomplete")
        target=25*16+1
        if len({t for t,i,_,_,_ in actual if int(i)==target})<3:
            raise RuntimeError("actual remote type2 enemy model not qualified")
        log(f"QUALIFIED actual original type2 enemy model capture/replay: {len(actual)} native per-enemy draws")





finally:
    for p in ps:
        if p.poll() is None:p.terminate()
    for p in ps:
        try:p.wait(timeout=5)
        except subprocess.TimeoutExpired:p.kill();p.wait()
    for f in logs:f.close()
    if link:
        link.close()
        log("NET_FAULT_RESULT "+json.dumps(link.result(),sort_keys=True,separators=(",",":")))
