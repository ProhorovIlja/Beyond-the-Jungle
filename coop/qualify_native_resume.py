#!/usr/bin/env python3
"""Resume the actual previously saved co-op session in fresh matching peers.
Uses stock PSXRecomp netplay LOAD and original snapshot files, not a bypass.
All inputs and save files remain in a private scratch directory.
"""
import argparse,hashlib,json,os,re,shutil,socket,subprocess,time
from pathlib import Path
from qualify_live_receipt import NATIVE_PERSIST_PATTERN
from qualify_live_evidence import digest_rows
from qualify_integrated_session import VIEWS,INTEGRATED

def run(opt):
    kit,exe,disc,bios,here=[getattr(opt,k).resolve() for k in ('kit','exe','disc','bios','output')]
    if opt.previous:
        previous=opt.previous.resolve()
        ori=[list((previous/f'data{i}'/'solo-cards').rglob('*slot09.pst')) for i in (0,1)]
        if any(len(x)!=1 for x in ori):raise RuntimeError('exactly one original private save per seat required')
        saved=[x[0] for x in ori]
        old=[(previous/f'peer{i}.log').read_text() for i in (0,1)];targets=[re.findall(r'save slot=9 — staging @ sim=(\d+) \(target=(\d+)\)',t) for t in old]
        if not all(targets) or targets[0][-1][1]!=targets[1][-1][1]:raise RuntimeError('no authentic shared save target')
        tick=int(targets[0][-1][1]);rr=[NATIVE_PERSIST_PATTERN.findall(t) for t in old];at=[next(v for v in reversed(r) if int(v[0])<tick) for r in rr]
        if at[0]!=at[1]:raise RuntimeError('native actor differed before shared save target')
        expected_step=int(at[0][1]);expected_actor=(int(at[0][6]),int(at[0][7]),int(at[0][12]))
        relative=[saved[i].relative_to(previous/f'data{i}'/'solo-cards') for i in (0,1)]
    else:
        # Private saved bytes can be retained apart from a disposable build.
        # The previously verified receipt binds them to the shared save target.
        if not(opt.save and opt.prior_receipt):raise RuntimeError('supply previous or private save and verified receipt')
        prior=json.loads(opt.prior_receipt.read_text());saved=[opt.save.resolve()]*2
        if not prior.get('identical_save') or prior['save_sha256']!=hashlib.sha256(saved[0].read_bytes()).hexdigest() or prior['save_bytes']!=saved[0].stat().st_size:raise RuntimeError('private save identity differs from verified receipt')
        tick=int(prior['coordinated_stock_save_tick']);expected_step=int(prior['native_actor_saved_step']);expected_actor=tuple(prior['native_actor_saved_xy_hp'])
        relative=[Path('btj-coop-v1/state_8008DB88_slot09.pst')]*2
    hashes=[hashlib.sha256(x.read_bytes()).hexdigest() for x in saved]
    if hashes[0]!=hashes[1]:raise RuntimeError('original coordinated save files differ')
    here.mkdir(parents=True,exist_ok=False);ps=[];files=[];ports=(14580,14581)
    def positions(v):return (int(v[6]),int(v[7]),int(v[12]))
    def logs():return [(here/f'peer{i}.log').read_text(errors='replace') for i in (0,1)]
    def q(i,cmd,**a):
        with socket.create_connection(('127.0.0.1',ports[i]),timeout=4) as s:
            s.sendall((json.dumps(dict(cmd=cmd,id=1,**a))+'\n').encode()); data=b''
            while len(data)<65536:
                x=s.recv(8192)
                if not x:break
                data+=x
                try:v=json.loads(data)
                except ValueError:continue
                if not v.get('ok'):raise RuntimeError(str(v))
                return v
        raise RuntimeError(cmd)
    def wait(fn,timeout):
        until=time.monotonic()+timeout
        while time.monotonic()<until:
            if any(p.poll() is not None for p in ps):raise RuntimeError('peer exited')
            try:
                r=fn()
                if r:return r
            except (OSError,ValueError,RuntimeError):pass
            time.sleep(.2)
        raise RuntimeError('timeout')
    try:
        for i in (0,1):
            d=here/f'data{i}';mc=d/'solo-cards';mc.mkdir(parents=True)
            dst=mc/relative[i];dst.parent.mkdir(parents=True);shutil.copyfile(saved[i],dst)
            env=dict(os.environ,PSX_BIOS_HLE='1',PSX_NETPLAY='1',PSX_NET_SLOT=str(i),PSX_NET_SLOTS='2',PSX_NET_INPUT_PLAYER=str(i),PSX_NET_DELAY='2',PSX_NET_SESSION_ID='949',PSX_NET_BIND=f'127.0.0.1:{29120+i}',PSX_NET_PEER=f'127.0.0.1:{29121-i}',PSX_NET_TRANSPORT='lan',PSX_NET_MODE='delay',BTJ_COOP_INPUT_TRACE='1',PSX_NET_DIAG='1',PSX_NET_DIGEST='1',PSX_INTERNAL_RESOLUTION='native',SDL_VIDEODRIVER='offscreen',LIBGL_ALWAYS_SOFTWARE='1',PSX_RENDER_PASS_VERIFY='1',MESA_SHADER_CACHE_DIR=str(d/'mesa-cache'))
            f=(here/f'peer{i}.log').open('w');files.append(f);ps.append(subprocess.Popen([str(exe),'--no-launcher','--netplay','--headless-opengl','--renderer','opengl','--game',str(kit/'game.toml'),'--disc',str(disc),'--bios',str(bios),'--data-dir',str(d),'--memcard-dir',str(mc),'--debug-port',str(ports[i])],cwd=kit,env=env,stdout=f,stderr=subprocess.STDOUT))
        def ready():
            s=[q(i,'netplay_status') for i in (0,1)]
            return s if all(a['active'] and a['players']==2 and a['tick']>=80 and not a['desync'] for a in s) else None
        st=wait(ready,180);print('FRESH_PEERS_READY',st,flush=True)
        before=[q(i,'savestate_status') for i in (0,1)];print('FRESH_LOAD_REQUEST',q(0,'savestate',op='load',slot=9),flush=True)
        def completed():
            s=[q(i,'savestate_status') for i in (0,1)]
            return s if all(v['generation']>a['generation'] and v['last_op']=='load' and v['last_ok']==1 and v['last_slot']==9 and v['pending']==0 for v,a in zip(s,before)) else None
        loaded=wait(completed,150);print('FRESH_NATIVE_LOAD_COMPLETED',loaded,flush=True)
        def resumed():
            rr=[NATIVE_PERSIST_PATTERN.findall(x) for x in logs()]
            cand=[v for v in rr[0] if v in rr[1] and expected_step<=int(v[1])<=expected_step+6 and positions(v)[2]==expected_actor[2] and max(abs(positions(v)[j]-expected_actor[j]) for j in (0,1))<=180]
            if not cand:return None
            s=[q(i,'netplay_status') for i in (0,1)]
            return (cand[0],s) if all(x['active'] and not x['desync'] for x in s) else None
        state,st=wait(resumed,150);print('FRESH_ACTOR_RESTORED',state[:13],flush=True)
        # Prove normal input advances after restore, not just snapshot ACK.
        q(1,'set_input',port=1,buttons='0xffef')
        def moved():
            rr=[NATIVE_PERSIST_PATTERN.findall(x) for x in logs()];cand=[v for v in rr[0] if v in rr[1] and int(v[1])>int(state[1]) and max(abs(positions(v)[j]-positions(state)[j]) for j in (0,1))>=180]
            return cand[-1] if cand else None
        m=wait(moved,45);q(1,'set_input',port=1,buttons='0xffff');print('FRESH_NATIVE_ACTOR_MOVED',m[:13],flush=True)
        def post_digests():
            post=[x.split('peer ready, resuming lockstep')[-1] for x in logs()]
            a,b=map(digest_rows,post);common=sorted(set(a)&set(b))
            if any(a[t]!=b[t] for t in common):raise RuntimeError('restored canonical digest mismatch')
            return (post,common) if len(common)>=3 else None
        post,common=wait(post_digests,45)
        rr=[NATIVE_PERSIST_PATTERN.findall(t) for t in post];overlap=min(map(len,rr))
        if not overlap or rr[0][:overlap]!=rr[1][:overlap]:raise RuntimeError('restored native actor mismatch')
        views=VIEWS.findall(post[1]);integrated=INTEGRATED.findall(post[1])
        cameras=[]
        if opt.campaign_probe:
            camera=re.compile(r'BTJ_CAMPAIGN_NATIVE_CAMERA level=(\d+) tick=(\d+) valid=(\d+) cycles=(\d+)')
            cc=[camera.findall(t) for t in post];cameras=[v for v in cc[0] if v in cc[1] and int(v[0])==opt.campaign_probe and v[2]=='1' and int(v[3])>0]
            if not cameras or any(int(v[0])==opt.campaign_probe and v[2]!='1' for v in cc[0]+cc[1]):raise RuntimeError('restored original camera calculation not verified')
            if not integrated or not any(v[-1]=='1' for v in integrated):raise RuntimeError('restored camera state not committed')
        elif not views or any(v[1]!='1' or v[2]!=v[3] for v in views) or not integrated:raise RuntimeError('restored separate view not verified')
        report={'postload_canonical_samples':common,'postload_native_overlap':overlap,'postload_separate_views':len(views),'campaign_probe_level':opt.campaign_probe,'postload_original_camera_samples':len(cameras),'postload_lives':int(integrated[-1][9]),'ok':True,'identical_saved_bytes':True,'save_sha256':hashes[0],'save_bytes':saved[0].stat().st_size,'save_target_tick':tick,'saved_step':expected_step,'expected_actor':expected_actor,'restored_step':int(state[1]),'restored_actor':positions(state),'moved_step':int(m[1]),'moved_actor':positions(m),'load_completion':loaded,'netplay_status':st,'scope':'Fresh matching native peers loaded an actual previously saved co-op slot using the stock coordinated PSXRecomp protocol; no replay/teleport.'}
        (here/'receipt.json').write_text(json.dumps(report,indent=2,sort_keys=True));print(json.dumps(report),flush=True)
    finally:
        for i,p in enumerate(ps):
            if p.poll() is None:
                try:q(i,'quit')
                except (OSError,RuntimeError):pass
        for p in ps:
            try:p.wait(timeout=10)
            except subprocess.TimeoutExpired:p.terminate();p.wait(timeout=5)
        for f in files:f.close()
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for k in ('kit','exe','disc','bios','output'):p.add_argument('--'+k,type=Path,required=True)
    p.add_argument('--previous',type=Path,help='Private prior run directory with both original saves and logs')
    p.add_argument('--save',type=Path,help='Private byte-identical coordinated stock save retained from prior run')
    p.add_argument('--prior-receipt',type=Path,help='Verified source receipt for the retained private save')
    p.add_argument('--campaign-probe',type=int,choices=range(2,12),help='Experimental original actor and camera state only; no independent render claim')
    run(p.parse_args())
