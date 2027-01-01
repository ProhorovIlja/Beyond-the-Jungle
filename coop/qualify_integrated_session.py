#!/usr/bin/env python3
"""Qualify the continuous native integration using real input only.
No fixture executable, actor teleport, state seed or private game export.
"""
import argparse,os,time,json,socket,subprocess,re,concurrent.futures,hashlib
from pathlib import Path
from qualify_live_evidence import digest_rows
from qualify_live_receipt import NATIVE_PERSIST_PATTERN

PROFILE=b"btj-native-coop-integrated-v49\x00"
FORBIDDEN=(b"BTJ_NATIVE_BATCH_PLACE",b"BTJ_NATIVE_CP_PLACE",b"BTJ_NATIVE_CP_RESPAWN_SEED",b"BTJ_FIXTURE_COMPLETE")
INTEGRATED=re.compile(r"BTJ_NATIVE_INTEGRATED_STEP tick=(\d+) step=(\d+) p1input=([0-9a-f]+) p2input=([0-9a-f]+) p1=(-?\d+)/(-?\d+) x=(-?\d+) z=(-?\d+) hp=(\d+) lives=(\d+) camera=(\d+)")
VIEWS=re.compile(r"BTJ_LOCAL_VIEW_RESULT tick=(\d+) ok=(\d+) digest=([0-9a-f]+)/([0-9a-f]+)")
PICKUPS=re.compile(r"BTJ_NATIVE_PICKUP_COMMIT tick=(\d+) id=(\d+) state=(\d+) timer=(\d+) ledger=(\d+) p1=(\d+) p2=(\d+) shared=(\d+) count=(\d+)")
def summarize(logs,driver,stats=None):
    raw=[NATIVE_PERSIST_PATTERN.findall(t) for t in logs];r=raw[0]
    same=bool(r and r==raw[1]);isolated=bool(r and all(v[13:20]==("0","0","0","1","0","0","0") and v[23]=="1" for v in r))
    continuous=bool(r and all(int(v[1])==i+1 and (i==0 or int(v[0])>int(r[i-1][0])) for i,v in enumerate(r)))
    motion=bool(r and any(int(v[8]) or int(v[9]) for v in r))
    # A same-frame native state change must not silently borrow P1 coordinates.
    # Large movement is only admissible with an actual original respawn event.
    respawn_ticks={int(t) for t in re.findall(r"BTJ_NATIVE_CP_RESPAWN tick=(\d+)",logs[0])}
    jumps=[{"tick":int(v[0]),"state":int(v[2]),"dx":int(v[8]),"dz":int(v[9])}
           for v in r if max(abs(int(v[8])),abs(int(v[9])))>4096 and int(v[0]) not in respawn_ticks]
    continuity=not jumps
    rows=[INTEGRATED.findall(t) for t in logs];i=rows[0]
    p1movement=len({v[4:6] for v in i})>1
    dual=any(int(v[2],16)&0xf0ff and int(v[3],16)&0xf0ff and int(v[2],16)!=int(v[3],16) for v in i)
    original_controls={k:any(int(v[4],16)&m for v in r) for k,m in {"direction":0xf000,"jump":0x40,"attack":0x80,"crouch":0x08}.items()}
    views=[VIEWS.findall(t) for t in logs]
    goodviews=[v for v in views[1] if v[1]=="1" and v[2]==v[3]]
    view_integrity=bool(not views[0] and len(goodviews)>=10 and len(goodviews)==len(views[1]))
    p=[PICKUPS.findall(t) for t in logs]
    pickups=bool(p[0] and p[0]==p[1] and len({v[1] for v in p[0]})==len(p[0]) and all(v[2:5]==("2","100","3") for v in p[0]))
    errors=any("BTJ_NATIVE_INTEGRATED_REJECT" in t or "BTJ_FIXTURE_FAIL" in t or "BTJ_FIXTURE_COMPLETE" in t for t in logs)
    a,b=map(digest_rows,logs)
    lo,hi=max(min(a),min(b)),min(max(a),max(b))
    aa={t for t in a if lo<=t<=hi};bb={t for t in b if lo<=t<=hi}
    canonical=bool(aa and aa==bb and all(a[t]==b[t] for t in aa))
    pause=[re.findall(r"BTJ_SHARED_PAUSE tick=(\d+) p1=(\d+) p2=1 old=(\d+)",t) for t in logs]
    pauseok=bool(pause[0]==pause[1] and len(pause[0])>=2 and {v[2] for v in pause[0]}=={"0","1"})
    return {"actual_native_steps":len(r),"all_native_rows_match":same,"isolated_native_actor":isolated,"continuous_native_step_order":continuous,
        "p2_native_motion":motion,"unexplained_large_native_displacements":jumps,"native_position_continuity":continuity,"p1_native_motion":p1movement,"simultaneous_independent_input":dual,"original_inputs":original_controls,
        "all_integrated_rows_match":bool(i and i==rows[1]),"native_pickup_count":len(p[0]),"distinct_native_pickups_match":pickups,
        "p2_view_attempts":len(views[1]),"p2_verified_views":len(goodviews),"view_integrity":view_integrity,"p1_local_views":len(views[0]),
        "native_shared_pause":pauseok,"canonical_samples":len(aa),"canonical_range":[lo,hi],"canonical_match":canonical,
        "integrated_reject":errors,"driver_clean_peer_exit":"RESULT [0, 0]" in driver,
        "full_gate":bool(same and isolated and continuous and motion and continuity and p1movement and dual and all(original_controls.values()) and
                         pickups and view_integrity and pauseok and canonical and not errors and "RESULT [0, 0]" in driver)}
def main():
    ap=argparse.ArgumentParser(description=__doc__)
    for v in ("kit","exe","disc","bios","output"):ap.add_argument("--"+v,type=Path,required=True)
    opt=ap.parse_args();kit,exe,disc,bios,here=[getattr(opt,k).resolve() for k in ("kit","exe","disc","bios","output")]
    data=exe.read_bytes()
    if PROFILE not in data or any(v in data for v in FORBIDDEN):ap.error("refusing fixture or non-integrated executable")
    here.mkdir(parents=True,exist_ok=False)
    ports=[14580,14581];ps=[];files=[]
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
    log=lambda s:print(s,flush=True)
    try:
        for i in [0,1]:
            d=here/f'data{i}';d.mkdir();mc=d/'solo-cards';mc.mkdir()
            env=dict(os.environ,PSX_BIOS_HLE="1",PSX_NETPLAY="1",PSX_NET_SLOT=str(i),PSX_NET_SLOTS="2",PSX_NET_INPUT_PLAYER=str(i),
                PSX_NET_DELAY="2",PSX_NET_SESSION_ID="949",PSX_NET_BIND=f"127.0.0.1:{29120+i}",PSX_NET_PEER=f"127.0.0.1:{29121-i}",
                PSX_NET_TRANSPORT="lan",PSX_NET_MODE="delay",BTJ_COOP_INPUT_TRACE="1",PSX_NET_DIAG="1",PSX_NET_DIGEST="1",
                PSX_INTERNAL_RESOLUTION="native",SDL_VIDEODRIVER="offscreen",LIBGL_ALWAYS_SOFTWARE="1",PSX_RENDER_PASS_VERIFY="1",
                MESA_SHADER_CACHE_DIR=str(d/"mesa-cache"))
            f=(here/f'peer{i}.log').open("w");files.append(f)
            ps.append(subprocess.Popen([str(exe),"--no-launcher","--netplay","--headless-opengl","--renderer","opengl","--game",str(kit/"game.toml"),
                "--disc",str(disc),"--bios",str(bios),"--data-dir",str(d),"--memcard-dir",str(mc),"--debug-port",str(ports[i])],cwd=kit,env=env,stdout=f,stderr=subprocess.STDOUT))
        boot=[]
        for t,b in [(443,65527),(1880,65527),(1890,49151),(2765,49151),(3260,65527),(3270,49151)]:boot.extend([(t,b),(t+7,65535)])
        # Actual distinct P1/P2 movements, native buttons, pause by P2.
        actions=[(12,0,0xffdf,"P1_RIGHT"),(12,1,0xffef,"P2_UP"),(39,0,0xffff,"P1_NEUTRAL"),
                 (90,1,0xffff,"P2_NEUTRAL"),(102,1,0xbfef,"P2_JUMP"),(111,1,0xffff,"P2_NEUTRAL"),
                 (180,1,0xf7ff,"P2_CROUCH"),(204,1,0xffff,"P2_NEUTRAL"),
                 (228,1,0xf7ef,"P2_ROLL"),(252,1,0xffff,"P2_NEUTRAL"),
                 (288,1,0x7fff,"P2_ATTACK"),(297,1,0xffff,"P2_NEUTRAL"),
                 (348,1,0xfbff,"P2_HEALTH"),(357,1,0xffff,"P2_NEUTRAL"),
                 (390,1,0xfff7,"P2_PAUSE"),(399,1,0xffff,"P2_NEUTRAL"),
                 (438,1,0xfff7,"P2_UNPAUSE"),(447,1,0xffff,"P2_NEUTRAL")]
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
            else:
                while ai<len(actions) and now>=start+actions[ai][0]:
                    t,seat,b,label=actions[ai];inp(seat,b);log(f"ACTUAL_INPUT {label} frame={frames} mask={b:04x}");ai+=1
                if any("BTJ_NATIVE_INTEGRATED_REJECT" in t for t in logs):log("INTEGRATED_REJECT");break
                if now>=start+486:log(f"INTEGRATED_ROUTE_COMPLETE {frames}");break
            if now>8000:raise RuntimeError("frame bound")
            time.sleep(.045)
        else:raise RuntimeError("deadline")
        stats=[]
        for i in [0,1]:
            try:stats.append(q(i,"render_pass_stats"))
            except Exception as e:stats.append({"error":type(e).__name__})
        (here/"render-pass-stats.json").write_text(json.dumps(stats,indent=2))
        with concurrent.futures.ThreadPoolExecutor(2) as pool:
            jobs=[pool.submit(q,i,"quit") for i in [0,1]]
            for i,j in enumerate(jobs):
                try:log(f"QUIT {i} {j.result()}")
                except Exception as e:log(f"QUIT_ERROR {i} {e}")
        for p in ps:
            try:p.wait(timeout=10)
            except subprocess.TimeoutExpired:p.terminate();p.wait(timeout=5)
        log(f"RESULT {[p.returncode for p in ps]}")
        logs=[(here/f"peer{i}.log").read_text(errors="replace") for i in [0,1]]
        # Driver text is recorded by the caller. Actual process result
        # is known here; receipt separately rechecks captured driver bytes.
        report=summarize(logs,f"RESULT {[p.returncode for p in ps]}",stats)
        report["fixture_sha256"]=hashlib.sha256(data).hexdigest()
        (here/"receipt.json").write_text(json.dumps(report,indent=2,sort_keys=True))
        log(json.dumps(report,sort_keys=True))
        if not report["full_gate"]:raise RuntimeError("integrated session not fully qualified")
    finally:
        for p in ps:
            if p.poll() is None:p.terminate()
        for f in files:f.close()
if __name__=="__main__":main()
