#!/usr/bin/env python3
"""Qualify the continuous native integration using real input only.
No fixture executable, actor teleport, state seed or private game export.
"""
import argparse,os,time,json,socket,subprocess,re,concurrent.futures,hashlib
from pathlib import Path
from qualify_live_evidence import digest_rows, verify_local_view_stats
from fixture_link import FixtureLink, PROFILES, verify_link_result
from qualify_live_receipt import NATIVE_PERSIST_PATTERN

PROFILE=b"btj-native-coop-integrated-v55\x00"
PREVIOUS_PROFILES=(b"btj-native-coop-integrated-v54\x00",b"btj-native-coop-integrated-v53\x00",b"btj-native-coop-integrated-v52\x00",b"btj-native-coop-integrated-v51\x00",b"btj-native-coop-integrated-v50\x00",b"btj-native-coop-integrated-v50c\x00",b"btj-native-coop-integrated-v50d\x00")
SNAPSHOT_PROFILE=b"btj-native-coop-integrated-v55-snapshot-probe-v3\x00"
PREVIOUS_SNAPSHOT_PROFILE=b"btj-native-coop-integrated-v51-snapshot-probe-v3\x00"
RECOVERY_PROFILE=b"btj-native-coop-integrated-v55-recovery-probe\x00"
FORBIDDEN=(b"BTJ_NATIVE_BATCH_PLACE",b"BTJ_NATIVE_CP_PLACE",b"BTJ_NATIVE_CP_RESPAWN_SEED",b"BTJ_FIXTURE_COMPLETE")
INTEGRATED=re.compile(r"BTJ_NATIVE_INTEGRATED_STEP tick=(\d+) step=(\d+) p1input=([0-9a-f]+) p2input=([0-9a-f]+) p1=(-?\d+)/(-?\d+) x=(-?\d+) z=(-?\d+) hp=(\d+) lives=(\d+) camera=(\d+)")
VIEWS=re.compile(r"BTJ_LOCAL_VIEW_RESULT tick=(\d+) ok=(\d+) digest=([0-9a-f]+)/([0-9a-f]+)")
PICKUPS=re.compile(r"BTJ_NATIVE_PICKUP_COMMIT tick=(\d+) id=(\d+) state=(\d+) timer=(\d+) ledger=(\d+) p1=(\d+) p2=(\d+) shared=(\d+) count=(\d+)")
ACTIONS=[(12,0,0xffdf,"P1_RIGHT"),(12,1,0xffef,"P2_UP"),(39,0,0xffff,"P1_NEUTRAL"),
                 (90,1,0xffff,"P2_NEUTRAL"),(102,1,0xbfef,"P2_JUMP"),(111,1,0xffff,"P2_NEUTRAL"),
                 (180,1,0xf7ff,"P2_CROUCH"),(204,1,0xffff,"P2_NEUTRAL"),
                 (228,1,0xf7ef,"P2_ROLL"),(252,1,0xffff,"P2_NEUTRAL"),
                 (288,1,0x7fff,"P2_ATTACK"),(297,1,0xffff,"P2_NEUTRAL"),
                 (318,1,0x7fff,"P2_ATTACK_IDLE"),(327,1,0xffff,"P2_NEUTRAL"),
                 (348,1,0xfbff,"P2_HEALTH"),(357,1,0xffff,"P2_NEUTRAL"),
                 (390,1,0xfff7,"P2_PAUSE"),(399,1,0xffff,"P2_NEUTRAL"),
                 (438,1,0xfff7,"P2_UNPAUSE"),(447,1,0xffff,"P2_NEUTRAL")]
WORLD_ACTIONS=[(480,1,0xffef,"P2_FORWARD"),(510,1,0xbfef,"P2_FORWARD_JUMP"),
               (519,1,0xffef,"P2_FORWARD"),(600,1,0xffff,"P2_NEUTRAL"),
               (630,1,0x7fff,"P2_ATTACK_WORLD"),(639,1,0xffff,"P2_NEUTRAL"),
               (660,1,0xbfef,"P2_FORWARD_JUMP"),(669,1,0xffef,"P2_FORWARD"),
               (765,1,0xffff,"P2_NEUTRAL"),(810,1,0xbfef,"P2_FORWARD_JUMP"),
               (819,1,0xffef,"P2_FORWARD"),(915,1,0xffff,"P2_NEUTRAL"),
               (945,1,0x7fff,"P2_ATTACK_WORLD"),(954,1,0xffff,"P2_NEUTRAL")]
def executable_profile_valid(data,snapshot_probe=False,recovery_probe=False):
    groups=((PROFILE,)+PREVIOUS_PROFILES,(SNAPSHOT_PROFILE,PREVIOUS_SNAPSHOT_PROFILE,b"btj-native-coop-integrated-v52-snapshot-probe-v3\x00",b"btj-native-coop-integrated-v53-snapshot-probe-v3\x00",b"btj-native-coop-integrated-v54-snapshot-probe-v3\x00"),(RECOVERY_PROFILE,b"btj-native-coop-integrated-v54-recovery-probe\x00",b"btj-native-coop-integrated-v53-recovery-probe\x00",b"btj-native-coop-integrated-v52-recovery-probe\x00"))
    selected=2 if recovery_probe else 1 if snapshot_probe else 0
    return (sum(v in data for v in groups[selected])==1 and not any(v in data for i,g in enumerate(groups) if i!=selected for v in g) and not any(v in data for v in FORBIDDEN))

def verify_snapshot_probe(logs):
    reservation=re.compile(r"BTJ_SNAPSHOT_RESERVATION actor=([0-9a-f]{8}) gpu=([0-9a-f]{8}) actor_bytes=(\d+) gpu_bytes=(\d+)")
    check=re.compile(r"BTJ_SNAPSHOT_VIEW_CHECK tick=(\d+) ok=1")
    rows=[reservation.findall(t) for t in logs]
    if len(rows[0])!=1 or rows[0]!=rows[1]:return False
    actor,gpu,abytes,gbytes=rows[0][0]
    a,g=int(actor,16),int(gpu,16)
    if (int(abytes)!=0x1800 or int(gbytes)!=0x90000 or a&15 or g&15 or
        not 0x9f000000<=a<=0x9f100000-int(abytes) or
        not 0x80800000<=g<=0x81000000-int(gbytes)):return False
    if any("BTJ_LOCAL_VIEW_SNAPSHOT_UNREADY" in t or
           "reason=local view host escape" in t for t in logs):return False
    checks=[check.findall(t) for t in logs]
    accepted=[v[0] for v in VIEWS.findall(logs[1]) if v[1]=="1" and v[2]==v[3]]
    return not checks[0] and len(accepted)>=10 and len(set(accepted))==len(accepted) and checks[1]==accepted

def driver_route_complete(driver,actions=ACTIONS):
    lines=driver.splitlines()
    starts=[i for i,l in enumerate(lines) if re.fullmatch(r"INTEGRATED GAMEPLAY \d+",l)]
    ends=[i for i,l in enumerate(lines) if re.fullmatch(r"INTEGRATED_ROUTE_COMPLETE \[\d+, \d+\]",l)]
    exits=[i for i,l in enumerate(lines) if l.startswith("RESULT ")]
    if not (len(starts)==len(ends)==len(exits)==1 and starts[0]<ends[0]<exits[0]
            and lines[exits[0]]=="RESULT [0, 0]"):
        return False
    actual=[(i,re.fullmatch(r"ACTUAL_INPUT (\w+) frame=\[(\d+), (\d+)\] mask=([0-9a-f]{4})",l))
            for i,l in enumerate(lines) if l.startswith("ACTUAL_INPUT ")]
    if len(actual)!=len(actions):return False
    previous=[-1,-1]
    for (i,m),(_,seat,mask,label) in zip(actual,actions):
        if not m or not starts[0]<i<ends[0] or m[1]!=label or int(m[4],16)!=mask:return False
        frame=int(m[2+seat])
        if frame<=previous[seat]:return False
        previous[seat]=frame
    return not any(l.startswith(("INTEGRATED_REJECT","QUIT_ERROR")) for l in lines)

def summarize(logs,driver,stats=None,view_counts_before=None,link_profile=None,link_result=None,actions=ACTIONS,snapshot_probe=False):
    raw=[NATIVE_PERSIST_PATTERN.findall(t) for t in logs];r=raw[0]
    same=bool(r and r==raw[1]);overlap_n=min(map(len,raw));overlap_match=bool(overlap_n and raw[0][:overlap_n]==raw[1][:overlap_n]);terminal_tail=abs(len(raw[0])-len(raw[1]));isolated=bool(r and all(v[13:20]==("0","0","0","1","0","0","0") and v[23]=="1" and all(int(c)>0 for c in v[20:23]) for v in raw[0]+raw[1]))
    continuous=bool(len(r)>=24 and all(int(v[1])==i+1 and (i==0 or int(v[0])>int(r[i-1][0])) for i,v in enumerate(r)))
    motion=bool(r and any(int(v[8]) or int(v[9]) for v in r))
    # A same-frame native state change must not silently borrow P1 coordinates.
    # Large movement is only admissible with an actual original respawn event.
    respawn_ticks={int(t) for t in re.findall(r"BTJ_NATIVE_CP_RESPAWN tick=(\d+)",logs[0])}
    jumps=[{"tick":int(v[0]),"state":int(v[2]),"dx":int(v[8]),"dz":int(v[9])}
           for v in r if max(abs(int(v[8])),abs(int(v[9])))>4096 and int(v[0]) not in respawn_ticks]
    continuity=not jumps
    rows=[INTEGRATED.findall(t) for t in logs];i=rows[0]
    integrated_match=bool(i and i==rows[1])
    raw_by_key={(v[0],v[1]):v for v in r}
    # Sampled integrated events must refer to the committed native step.
    integrated_crosslink=bool(i and len({(v[0],v[1]) for v in i})==len(i) and
        all((v[0],v[1]) in raw_by_key and
            (v[3],v[6],v[7],v[8])==tuple(raw_by_key[v[0],v[1]][k] for k in (4,6,7,12))
            for v in i))
    p1movement=len({v[4:6] for v in i})>1
    dual=any(int(v[2],16)&0xf0ff and int(v[3],16)&0xf0ff and int(v[2],16)!=int(v[3],16) for v in i)
    original_controls={k:any(int(v[4],16)&m for v in r) for k,m in {"direction":0xf000,"jump":0x40,"attack":0x80,"crouch":0x08}.items()}
    views=[VIEWS.findall(t) for t in logs]
    goodviews=[v for v in views[1] if v[1]=="1" and v[2]==v[3]]
    view_integrity=bool(not views[0] and len(goodviews)>=10 and len(goodviews)==len(views[1]))
    runtime_views=False
    try:
        n=stats[1]["local_views"]
        runtime_views=(type(n)==int and n>=10 and view_counts_before is not None and
            len(view_counts_before)==2 and view_counts_before[0]==0 and
            view_counts_before[1]<=n<=len(goodviews) and verify_local_view_stats(stats,n)==n)
    except (TypeError,KeyError,IndexError,ValueError):
        pass
    p=[PICKUPS.findall(t) for t in logs]
    pickups=bool(p[0] and p[0]==p[1] and len({v[1] for v in p[0]})==len(p[0]) and all(v[2:5]==("2","100","3") for v in p[0]))
    errors=any(any(marker in t for marker in ("BTJ_NATIVE_INTEGRATED_REJECT","BTJ_FIXTURE_FAIL",
        "BTJ_FIXTURE_COMPLETE","BTJ_NATIVE_BATCH_PLACE ","BTJ_NATIVE_CP_PLACE ","BTJ_NATIVE_CP_RESPAWN_SEED "))
        for t in logs)
    aa=set();lo=hi=None;canonical=False
    try:
        a,b=map(digest_rows,logs)
        lo,hi=max(min(a),min(b)),min(max(a),max(b))
        aa={t for t in a if lo<=t<=hi};bb={t for t in b if lo<=t<=hi}
        canonical=bool(len(aa)>=2 and aa==bb and all(a[t]==b[t] for t in aa))
    except ValueError:
        pass
    pause=[re.findall(r"BTJ_SHARED_PAUSE tick=(\d+) p1=(\d+) p2=1 old=(\d+)",t) for t in logs]
    pauseok=bool(pause[0]==pause[1] and len(pause[0])>=2 and {v[2] for v in pause[0]}=={"0","1"})
    # Compare only the shared sampled interval. The debug frame clock is
    # not a sim-tick clock. Bracket native events, not debug frame numbers.
    witnesses=[int(v[0]) for v in p[0]+pause[0]]
    for mask in (0xf000,0x40,0x80,0x08):
        first=next((int(v[0]) for v in r if int(v[4],16)&mask),None)
        if first is not None:witnesses.append(first)
    if i:
        first_dual=next((int(v[0]) for v in i if int(v[2],16)&0xf0ff and
                        int(v[3],16)&0xf0ff and int(v[2],16)!=int(v[3],16)),None)
        if first_dual is not None:witnesses.append(first_dual)
    brackets=bool(canonical and r and witnesses and lo<=int(r[0][0]) and hi>=max(witnesses))
    route=driver_route_complete(driver,actions)
    longer=max(raw,key=len)
    tail_valid=bool(terminal_tail==1 and overlap_n and int(longer[-1][1])==int(longer[-2][1])+1 and int(longer[-1][0])>int(longer[-2][0]) and max(abs(int(longer[-1][8])),abs(int(longer[-1][9])))<=4096)
    clean_terminal_tail=bool(overlap_match and tail_valid and hi is not None and int(longer[-1][0])>hi and route and canonical and brackets)
    link_ok=(link_result is None if link_profile is None else verify_link_result(link_result,link_profile))
    probe_ok=not snapshot_probe or verify_snapshot_probe(logs)
    effects=[re.findall(r"BTJ_NATIVE_(?:PERSONAL|STATION|FATAL)_EFFECT [^\n]+",t) for t in logs]
    action_states=sorted({int(v[2]) for v in r})
    death_rows=[re.findall(r"BTJ_NATIVE_DEATH_WITNESS [^\n]+",t) for t in logs]
    death_witnesses=[int(x) for x in re.findall(r"BTJ_NATIVE_DEATH_WITNESS tick=(\d+)",logs[0])]
    restore_pattern=r"BTJ_NATIVE_CP_RESPAWN tick=(\d+) id=(\d+) xyz=(-?\d+)/(-?\d+)/(-?\d+) hp=(\d+) lives=(\d+)/(\d+) p1lives=(\d+)/(\d+) p1hp=(\d+)/(\d+) native_cycles=(\d+) restored=(\d+)"
    restore_rows=[re.findall(restore_pattern,t) for t in logs]
    valid_restores={int(v[0]) for v in restore_rows[0] if int(v[5])==255 and int(v[6])==int(v[7])+1 and v[8]==v[9] and v[10]==v[11] and int(v[12])>0 and v[13]=="1"}
    restore_integrity=restore_rows[0]==restore_rows[1] and len(valid_restores)==len(restore_rows[0])
    # Old native state39 caps its final frame indefinitely; the original
    # main-frame death flag must have a witnessed personal restore.
    unresolved=[]
    for n,v in enumerate(r):
        if int(v[2])==39 and (n==0 or int(r[n-1][2])!=39):
            t=int(v[0])
            if int(r[-1][0])-t>=72 and not any(q>=t for q in respawn_ticks):unresolved.append(t)
    death_recovered=not unresolved and death_rows[0]==death_rows[1] and restore_integrity and all(any(t<=q<=t+12 for q in valid_restores) or (r and int(r[-1][0])-t<6) for t in death_witnesses)
    return {"actual_native_action_states":action_states,"native_death_witnesses":death_witnesses,"verified_original_respawn_ticks":sorted(valid_restores),"native_respawn_integrity":restore_integrity,
        "unresolved_native_death_state_ticks":unresolved,"native_death_recovered":death_recovered,"native_effect_rows":len(effects[0]),"native_effect_rows_match":effects[0]==effects[1],
        "native_effect_witnesses":effects[0],
        "snapshot_probe":snapshot_probe,"snapshot_probe_evidence":probe_ok if snapshot_probe else None,
        "actual_native_steps":len(r),"all_native_rows_match":same,"native_rows_overlap_match":overlap_match,"native_rows_overlap_count":overlap_n,"native_terminal_tail":terminal_tail,"clean_terminal_tail":clean_terminal_tail,"isolated_native_actor":isolated,"continuous_native_step_order":continuous,
        "p2_native_motion":motion,"unexplained_large_native_displacements":jumps,"native_position_continuity":continuity,"p1_native_motion":p1movement,"simultaneous_independent_input":dual,"original_inputs":original_controls,
        "all_integrated_rows_match":integrated_match,"integrated_native_crosslink":integrated_crosslink,"native_pickup_count":len(p[0]),"distinct_native_pickups_match":pickups,
        "p2_view_attempts":len(views[1]),"p2_verified_views":len(goodviews),"view_integrity":view_integrity,"p1_local_views":len(views[0]),
        "native_shared_pause":pauseok,"runtime_view_integrity":runtime_views,"canonical_samples":len(aa),"canonical_range":[lo,hi],"canonical_match":canonical,
        "integrated_reject":errors,"driver_clean_peer_exit":"RESULT [0, 0]" in driver.splitlines(),
        "driver_complete_route":route,"canonical_brackets_witnesses":brackets,"link_profile":link_profile,"link_result":link_result,"link_evidence":link_ok,
        "full_gate":bool((same or clean_terminal_tail) and isolated and continuous and motion and continuity and p1movement and dual and all(original_controls.values()) and
                         pickups and view_integrity and runtime_views and pauseok and canonical and brackets and
                         integrated_match and integrated_crosslink and route and link_ok and effects[0]==effects[1] and probe_ok and death_recovered and not errors)}
def main():
    ap=argparse.ArgumentParser(description=__doc__)
    for v in ("kit","exe","disc","bios","output"):ap.add_argument("--"+v,type=Path,required=True)
    ap.add_argument("--link-profile",choices=PROFILES)
    ap.add_argument("--link-seed",type=int,default=1)
    ap.add_argument("--exercise-world",action="store_true",help="extend normal controller route; effect witnesses reported separately")
    ap.add_argument("--snapshot-probe",action="store_true",help="require separately built v51 snapshot-probe-v3 and host view evidence; does not enable saves")
    ap.add_argument("--recovery-probe",action="store_true",help="isolated v55 recovery profile, use upstream coordinated SAVE/LOAD API")
    opt=ap.parse_args()
    if opt.recovery_probe:opt.snapshot_probe=True
    kit,exe,disc,bios,here=[getattr(opt,k).resolve() for k in ("kit","exe","disc","bios","output")]
    if not (kit.is_dir() and (kit/"game.toml").is_file() and all(v.is_file() for v in (exe,disc,bios))):
        ap.error("kit, executable, disc and BIOS must exist")
    data=exe.read_bytes()
    if not executable_profile_valid(data,opt.snapshot_probe,opt.recovery_probe):ap.error("refusing fixture or non-integrated executable")
    here.mkdir(parents=True,exist_ok=False)
    ports=[14580,14581];net_ports=[29120,29121];ps=[];files=[];link=None;link_result=None
    def q(i,cmd,**args):
        with socket.create_connection(('127.0.0.1',ports[i]),timeout=4) as s:
            s.sendall((json.dumps(dict(cmd=cmd,id=1,**args))+'\n').encode());data=b''
            while len(data)<65536:
                packet=s.recv(8192)
                if not packet:break
                data+=packet
                try:r=json.loads(data)
                except ValueError:continue
                if not r.get("ok"):raise RuntimeError(str(r))
                return r
        raise RuntimeError(cmd)
    def inp(i,b):return q(i,"set_input",port=1,buttons=hex(b))
    driver_lines=[]
    def log(s):
        driver_lines.append(s)
        print(s,flush=True)
    try:
        if opt.link_profile:
            link=FixtureLink(net_ports,opt.link_profile,opt.link_seed).start()
            log(f"NET_FAULT_PROFILE {opt.link_profile} seed={opt.link_seed}")
        for i in [0,1]:
            d=here/f'data{i}';d.mkdir();mc=d/'solo-cards';mc.mkdir()
            env=dict(os.environ,PSX_BIOS_HLE="1",PSX_NETPLAY="1",PSX_NET_SLOT=str(i),PSX_NET_SLOTS="2",PSX_NET_INPUT_PLAYER=str(i),
                PSX_NET_DELAY="2",PSX_NET_SESSION_ID="949",PSX_NET_BIND=f"127.0.0.1:{29120+i}",PSX_NET_PEER=f"127.0.0.1:{29121-i}",
                PSX_NET_TRANSPORT="lan",PSX_NET_MODE="delay",BTJ_COOP_INPUT_TRACE="1",PSX_NET_DIAG="1",PSX_NET_DIGEST="1",
                PSX_INTERNAL_RESOLUTION="native",SDL_VIDEODRIVER="offscreen",LIBGL_ALWAYS_SOFTWARE="1",PSX_RENDER_PASS_VERIFY="1",
                MESA_SHADER_CACHE_DIR=str(d/"mesa-cache"))
            if link:
                host,port=link.endpoint(i)
                env["PSX_NET_PEER"]=f"{host}:{port}"
            f=(here/f'peer{i}.log').open("w");files.append(f)
            ps.append(subprocess.Popen([str(exe),"--no-launcher","--netplay","--headless-opengl","--renderer","opengl","--game",str(kit/"game.toml"),
                "--disc",str(disc),"--bios",str(bios),"--data-dir",str(d),"--memcard-dir",str(mc),"--debug-port",str(ports[i])],cwd=kit,env=env,stdout=f,stderr=subprocess.STDOUT))
        boot=[]
        for t,b in [(443,65527),(1880,65527),(1890,49151),(2765,49151),(3260,65527),(3270,49151)]:boot.extend([(t,b),(t+7,65535)])
        # Actual distinct P1/P2 movements, native buttons, pause by P2.
        actions=ACTIONS+(WORLD_ACTIONS if opt.exercise_world else [])
        bi=ai=0;last=-1000;start=None;deadline=time.monotonic()+1800
        while time.monotonic()<deadline:
            if any(p.poll() is not None for p in ps):raise RuntimeError("peer exited before completion")
            try:frames=[q(i,"get_registers")["frame"] for i in [0,1]]
            except (OSError,ValueError,RuntimeError):time.sleep(.12);continue
            now=min(frames);logs=[(here/f"peer{i}.log").read_text(errors="replace") for i in [0,1]]
            if start is None:
                while bi<len(boot) and now>=boot[bi][0]:
                    t,b=boot[bi];inp(0,b);log(f"BOOT {frames} {b:04x} target={t}");bi+=1
                if now-last>=300:log(f"FRAME {frames}");last=now
                if all("BTJ_NATIVE_INTEGRATED_STEP " in t for t in logs):
                    inp(0,0xffff);inp(1,0xffff);start=max(frames);log(f"INTEGRATED GAMEPLAY {start}")
                    if link:link.activate()
            else:
                while ai<len(actions) and now>=start+actions[ai][0]:
                    t,seat,b,label=actions[ai];inp(seat,b);log(f"ACTUAL_INPUT {label} frame={frames} mask={b:04x}");ai+=1
                if any("BTJ_NATIVE_INTEGRATED_REJECT" in t for t in logs):log("INTEGRATED_REJECT");break
                if now>=start+(1020 if opt.exercise_world else 486):log(f"INTEGRATED_ROUTE_COMPLETE {frames}");break
            if now>8000:raise RuntimeError("frame bound")
            time.sleep(.045)
        else:raise RuntimeError("deadline")
        view_counts_before=[len(VIEWS.findall((here/f"peer{i}.log").read_text(errors="replace"))) for i in [0,1]]
        stats=[]
        # Query both while both peers are still simulating; a transient
        # debug response timeout is not equivalent to a failed view.
        def view_stats(i):
            for _ in range(3):
                try:return q(i,"render_pass_stats")
                except (OSError,ValueError,RuntimeError):time.sleep(.12)
            return {"error":"debug stats unavailable"}
        with concurrent.futures.ThreadPoolExecutor(2) as pool:
            stats=list(pool.map(view_stats,[0,1]))
        (here/"render-pass-stats.json").write_text(json.dumps(stats,indent=2))
        route_logs=[(here/f"peer{i}.log").read_text(errors="replace") for i in [0,1]]
        recovery=None
        if opt.recovery_probe:
            from qualify_native_recovery import exercise_recovery
            try:recovery=exercise_recovery(q,inp,here,log)
            except Exception as e:recovery={"ok":False,"error":str(e)};log("RECOVERY_FAILED "+str(e))
            (here/"recovery-receipt.json").write_text(json.dumps(recovery,indent=2,sort_keys=True))
        lost=[]
        with concurrent.futures.ThreadPoolExecutor(2) as pool:
            jobs=[pool.submit(q,i,"quit") for i in [0,1]]
            for i,j in enumerate(jobs):
                try:log(f"QUIT {i} {j.result()}")
                except Exception as e:lost.append((i,str(e)))
        forced=set()
        for i,p in enumerate(ps):
            try:p.wait(timeout=10)
            except subprocess.TimeoutExpired:
                forced.add(i);p.terminate();p.wait(timeout=5)
        for i,err in lost:
            # The stock debug server can close its socket on successful
            # quit before transmitting its JSON reply. Only natural exit0
            # is accepted; a forced termination never passes.
            log(f"QUIT_ACK_LOST {i} {err}" if ps[i].returncode==0 and i not in forced else f"QUIT_ERROR {i} {err}")
        for i in forced:log(f"QUIT_ERROR {i} forced termination")
        log(f"RESULT {[p.returncode for p in ps]}")
        logs=[(here/f"peer{i}.log").read_text(errors="replace") for i in [0,1]]
        if link:
            link.close();link_result=link.result()
            log("NET_FAULT_RESULT "+json.dumps(link_result,sort_keys=True))
        report=summarize(route_logs if opt.recovery_probe else logs,"\n".join(driver_lines),stats,view_counts_before,opt.link_profile,link_result,actions,opt.snapshot_probe)
        if opt.recovery_probe:
            report["recovery"]=recovery;report["full_gate"]=bool(report["full_gate"] and recovery and recovery["ok"])
        report["view_counts_before_stats"]=view_counts_before
        report["executable_sha256"]=hashlib.sha256(data).hexdigest()
        (here/"receipt.json").write_text(json.dumps(report,indent=2,sort_keys=True))
        log(json.dumps(report,sort_keys=True))
        if not report["full_gate"]:raise RuntimeError("integrated session not fully qualified")
    finally:
        for p in ps:
            if p.poll() is None:
                p.terminate()
                try:p.wait(timeout=5)
                except subprocess.TimeoutExpired:p.kill();p.wait()
        if link:link.close()
        for f in files:f.close()
        (here/"driver.log").write_text("\n".join(driver_lines)+"\n")
if __name__=="__main__":main()
