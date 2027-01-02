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
        tick=int(prior['coordinated_stock_save_tick'])
        if opt.boss_resume:
            if prior.get('level') not in (12,13,14) or not (prior.get('first_source_controller') or prior.get('next_constructor')):raise RuntimeError('not a verified native boss checkpoint')
            expected_step=0;expected_actor=(0,0,0)
        elif opt.stage_constructor_resume:
            if prior.get('level') not in range(2,12) or not prior.get('next_constructor'):raise RuntimeError('not verified native main-level constructor checkpoint')
            expected_step=0;expected_actor=(0,0,0)
        else:
            expected_step=int(prior['native_actor_saved_step']);expected_actor=tuple(prior['native_actor_saved_xy_hp'])
        relative=[Path(prior.get('native_save_relative_path','btj-coop-v1/state_8008DB88_slot09.pst'))]*2
    hashes=[hashlib.sha256(x.read_bytes()).hexdigest() for x in saved]
    if hashes[0]!=hashes[1]:raise RuntimeError('original coordinated save files differ')
    here.mkdir(parents=True,exist_ok=False);ps=[];files=[];ports=(14580+opt.port_offset,14581+opt.port_offset)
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
            env=dict(os.environ,PSX_BIOS_HLE=str(opt.bios_hle),PSX_NETPLAY='1',PSX_NET_SLOT=str(i),PSX_NET_SLOTS='2',PSX_NET_INPUT_PLAYER=str(i),PSX_NET_DELAY=str(opt.rollback_input_delay if opt.rollback_qualification else 2),PSX_NET_SESSION_ID='949',PSX_NET_BIND=f'127.0.0.1:{29120+i+opt.port_offset}',PSX_NET_PEER=f'127.0.0.1:{29121-i+opt.port_offset}',PSX_NET_TRANSPORT='lan',PSX_NET_MODE='rollback' if opt.rollback_qualification else 'delay',BTJ_COOP_INPUT_TRACE='0' if opt.boss_untraced else '1',BTJ_COOP_TEST_EXIT_LEVEL=str(opt.campaign_probe or 2),PSX_NET_DIAG='1',PSX_NET_DIGEST='1',PSX_INTERNAL_RESOLUTION='native',SDL_VIDEODRIVER='offscreen',LIBGL_ALWAYS_SOFTWARE='1',PSX_RENDER_PASS_VERIFY='1',MESA_SHADER_CACHE_DIR=str(d/'mesa-cache'))
            if opt.qualify_autosave:env['BTJ_COOP_TEST_CHECKPOINT_SEAT']=str(opt.checkpoint_seat)
            if opt.rollback_qualification:
                env.update(RNET_SIM_LATENCY_MS=str(opt.rollback_latency),RNET_SIM_JITTER_MS=str(opt.rollback_jitter),RNET_SIM_LOSS_PCT=str(opt.rollback_loss),RNET_SIM_SEED=str(0x5eed1234+i))
                if opt.rollback_input_delay==0:env.update(RBE_RB_ZERO_DELAY='1',PSX_RB_HC_SILENT='0')
            f=(here/f'peer{i}.log').open('w');files.append(f);render_args=['--headless','--renderer','software'] if opt.boss_software else ['--headless-opengl','--renderer','opengl'];ps.append(subprocess.Popen([str(exe),'--no-launcher','--netplay',*render_args,'--game',str(kit/'game.toml'),'--disc',str(disc),'--bios',str(bios),'--data-dir',str(d),'--memcard-dir',str(mc),'--debug-port',str(ports[i])],cwd=kit,env=env,stdout=f,stderr=subprocess.STDOUT))
        def ready():
            s=[q(i,'netplay_status') for i in (0,1)]
            return s if all(a['active'] and a['players']==2 and a['tick']>=80 and not a['desync'] for a in s) else None
        st=wait(ready,180);print('FRESH_PEERS_READY',st,flush=True)
        if opt.rollback_qualification:assert all(x.get('rollback')==1 for x in st),'stock runtime refused rollback; no rollback qualification'
        before=[q(i,'savestate_status') for i in (0,1)];print('FRESH_LOAD_REQUEST',q(0,'savestate',op='load',slot=opt.load_slot),flush=True)
        def completed():
            s=[q(i,'savestate_status') for i in (0,1)]
            return s if all(v['generation']>a['generation'] and v['last_op']=='load' and v['last_ok']==1 and v['last_slot']==opt.load_slot and v['pending']==0 for v,a in zip(s,before)) else None
        loaded=wait(completed,150);print('FRESH_NATIVE_LOAD_COMPLETED',loaded,flush=True)
        if opt.kryll_natural_mount:
            # Authentic opening save has a dangerous initial source attack;
            # controlled placement is allowed before any source contact.
            q(1,'set_input',port=1,buttons='0xfff6')
            t=q(1,'netplay_status')['tick'];wait(lambda:q(1,'netplay_status')['tick']>=t+9,60)
            q(1,'set_input',port=1,buttons='0xffff')
        if opt.qualify_rollback_replay:
            # Native two-client stock rollback, no debug guest writes. The
            # transport's existing test-only latency/loss simulator is used;
            # all changing player input goes through normal physical pads.
            assert opt.rollback_qualification and not opt.boss_resume
            def post():return [t.split('peer ready, resuming lockstep')[-1] for t in logs()]
            def status():return [q(i,'netplay_status') for i in (0,1)]
            def advance(n):
                start=min(v['tick'] for v in status())
                return wait(lambda:min(v['tick'] for v in status())>=start+n,120)
            wait(lambda:all(NATIVE_PERSIST_PATTERN.search(t) for t in post()),90)
            initial=status();actions=[]
            for k in range(12):
                seat=k%2;wire=('0xffef','0xffdf','0xffbf','0xff7f')[k%4]
                start=status();q(seat,'set_input',port=1,buttons=wire)
                advance(9);q(seat,'set_input',port=1,buttons='0xffff');advance(6)
                actions.append(dict(seat=seat,wire=wire,start=[v['tick']for v in start],end=[v['tick']for v in status()]))
            # Require ample post-action confirmed frontier, not a local-only
            # display tick. The default engine may lag after a real episode.
            advance(160)
            last_action=max(max(a['end']) for a in actions)
            wait(lambda:min(v['resolved_through'] for v in status())>=last_action+96,150)
            end=status();postlog=post()
            restores=[re.findall(r'BTJ_ROLLBACK_SNAPSHOT_RESTORED tick=(\d+) level=(\d+) generation=(\d+) bytes=(\d+)',t)for t in postlog]
            # Rollback replays can emit repeated historical samples. Only
            # judge resolved samples after the changing inputs and last
            # restore, not discarded speculations (retain actual raw logs).
            after=max([max(a['end']) for a in actions]+[int(r[0]) for rr in restores for r in rr])
            from qualify_live_evidence import DIGEST,DIGEST_PAYLOAD
            final=[]
            for t in postlog:
                rows={}
                for n,payload in DIGEST.findall(t):
                    if int(n)>after and DIGEST_PAYLOAD.fullmatch(payload.strip()):rows[int(n)]=payload.strip()
                final.append(rows)
            common=sorted(set(final[0])&set(final[1]));confirmed=[x for x in common if x<=min(v['resolved_through']for v in end)]
            match=bool(len(confirmed)>=2 and all(final[0][x]==final[1][x]for x in confirmed))
            actor_rows=[NATIVE_PERSIST_PATTERN.findall(t)for t in postlog]
            moves=[len([v for v in rr if int(v[4],16)&0xf000 and v[-1]=='1' and (v[8]!='0' or v[9]!='0')]) for rr in actor_rows]
            replays=[re.findall(r'rb replay (\d+)\.\.(\d+)',t)for t in postlog]
            commits=[re.findall(r'rb episode commit through=(\d+)',t)for t in postlog]
            posts=[re.findall(r'rb post sent tip=(\d+) dig_m=([0-9a-f]+)',t)for t in postlog]
            replay_match=sorted(set(replays[0])&set(replays[1]));commit_match=sorted(set(commits[0])&set(commits[1]));post_match=sorted(set(posts[0])&set(posts[1]))
            recorded=bool(all(restores) and replay_match and commit_match and post_match)
            result=dict(scope='Actual unified native campaign runtime; two real peers, native input under stock transport simulation. No WAN claim.',level=prior['level'],network=dict(one_way_latency_ms=opt.rollback_latency,jitter_ms=opt.rollback_jitter,loss_percent=opt.rollback_loss,requested_delay=opt.rollback_input_delay),initial=initial,end=end,actions=actions,restores=restores,matching_replays=replay_match,matching_episode_commits=commit_match,matching_post_digests=post_match,confirmed_ticks=confirmed,confirmed_match=match,native_directional_samples=moves,ok=match and all(moves) and all(v['rollback']==1 and not v['desync']for v in end),actual_resimulation_observed=recorded)
            (here/'rollback-replay.json').write_text(json.dumps(result,indent=2,sort_keys=True));print('NATIVE_ROLLBACK_REPLAY',result,flush=True);return
        if opt.stage_ready_diagnostic:
            # Authentic stock state after the original gameplay controller
            # became ready. Diagnose whether the original frame advances
            # without a P2 movement vs with it; no guest RAM writes.
            assert prior.get('level')==9 and prior.get('native_actor_saved_step') is not None
            def post():return [t.split('peer ready, resuming lockstep')[-1]for t in logs()]
            def common_rows(p):
                a,b=[p.findall(t)for t in post()];return [x for x in a if x in b]
            def word(i,a,n=4):
                return int.from_bytes(bytes.fromhex(q(i,'read_ram',addr=hex(a),len=n)['hex']),'little')
            first=wait(lambda:common_rows(NATIVE_PERSIST_PATTERN),45)[0]
            print('DIAG_AUTHENTIC_READY',first,flush=True)
            q(opt.stage_movement_seat,'set_input',port=1,buttons=opt.stage_movement_wire)
            start=q(1,'netplay_status')['tick'];end=time.monotonic()+70;observations=[]
            while time.monotonic()<end:
                try:
                    status=[q(i,'netplay_status')for i in (0,1)]
                    regs=[q(i,'get_registers')for i in (0,1)]
                    # The exact original source Level09 frame-effect loop
                    # reads these two terrain extents and its counters.
                    fields=[dict(frame=r['frame'],pc=r['pc'],gp=r['gpr'][28],s6=r['gpr'][22],s7=r['gpr'][23],
                                 sp=r['gpr'][29],ra=r['gpr'][31],epc=r['cop0_epc'],sr=r['cop0_sr'],cause=r['cop0_cause'],
                                 dim_x=word(i,0x8010fc2c,2),dim_z=word(i,0x8010fc30,2),
                                 mode=word(i,0x8007dac0+0x26c),step=word(i,0x8007dac0+0x7e8))
                            for i,r in enumerate(regs)]
                    obs=dict(status=status,fields=fields)
                    if len(observations)>=2 and all(status[i]['tick']==observations[-1]['status'][i]['tick']==observations[-2]['status'][i]['tick'] for i in (0,1)) and 'runtime' not in observations[-1]:
                        obs['runtime']=[{name:q(i,name) for name in ('irq_state','timers_state','cycles_to_next_event','irq_exc_stats','gpu_state')} for i in (0,1)]
                        obs['irqctx']=[q(i,'irqctx_ring',count=8) for i in (0,1)]
                        obs['restore_trace']=[q(i,'restore_trace',count=12)for i in (0,1)]
                        obs['guest_stack']=[q(i,'read_ram',addr=fields[i]['sp'],len=128)for i in (0,1)]
                    observations.append(obs);print('DIAG_NATIVE_LEVEL09',obs,flush=True)
                    (here/'stage-ready-diagnostic-progress.json').write_text(json.dumps(observations,indent=2))
                    if min(v['tick']for v in status)>=start+opt.stage_movement_ticks:break
                except (OSError,ValueError,RuntimeError) as err:
                    print('DIAG_RPC_RETRY',str(err),flush=True)
                time.sleep(2)
            q(opt.stage_movement_seat,'set_input',port=1,buttons='0xffff')
            rows=common_rows(NATIVE_PERSIST_PATTERN)
            h0,h1=map(digest_rows,post());common=sorted(set(h0)&set(h1))
            report=dict(scope='Actual Level09 cold ready state diagnostic, no source RAM writes.',renderer='software'if opt.boss_software else 'opengl',bios_hle=opt.bios_hle,wire=opt.stage_movement_wire,movement_seat=opt.stage_movement_seat,start=start,progress=observations,actor_samples=rows,common_digests=common,digest_match=all(h0[t]==h1[t]for t in common),ok=bool(observations and min(x['tick']for x in observations[-1]['status'])>=start+opt.stage_movement_ticks))
            if opt.retain_stage_ready and report['ok'] and report['digest_match']:
                baseline=[q(i,'savestate_status')for i in(0,1)];q(0,'savestate',op='save',slot=9)
                def saved_now():
                    st=[q(i,'savestate_status')for i in(0,1)]
                    return st if all(x['generation']>y['generation'] and x['last_ok']==1 and x['last_op']=='save' and x['last_slot']==9 and x['pending']==0 for x,y in zip(st,baseline))else None
                wait(saved_now,120)
                paths=[list((here/f'data{i}'/'solo-cards').rglob('*slot09.pst'))for i in(0,1)];assert all(len(p)==1 for p in paths)
                hashes=[hashlib.sha256(p[0].read_bytes()).hexdigest()for p in paths];assert hashes[0]==hashes[1]
                targets=[re.findall(r'save slot=9 — staging @ sim=(\d+) \(target=(\d+)\)',t)for t in logs()];assert all(targets)and targets[0][-1][1]==targets[1][-1][1]
                target=int(targets[0][-1][1]);rr=[NATIVE_PERSIST_PATTERN.findall(t)for t in post()]
                last=[next(v for v in reversed(r) if int(v[0])<target)for r in rr];assert last[0]==last[1]
                receipt=dict(scope='Actual original Level09 playable state after long real P2 motion, stock coordinated save.',level=9,coordinated_stock_save_tick=target,identical_save=True,save_sha256=hashes[0],save_bytes=paths[0][0].stat().st_size,native_save_relative_path=str(paths[0][0].relative_to(here/'data0'/'solo-cards')),native_actor_saved_step=int(last[0][1]),native_actor_saved_xy_hp=list(positions(last[0])),ok=True)
                shutil.copyfile(paths[0][0],here/'retained-playable.pst');(here/'retained-playable.json').write_text(json.dumps(receipt,indent=2,sort_keys=True));report['playable_save']=receipt
            (here/'stage-ready-diagnostic.json').write_text(json.dumps(report,indent=2,sort_keys=True));print('DIAG_NATIVE_RESULT',report,flush=True)
            return
        if opt.stage_constructor_resume:
            # Authentic stock stage transition may show PASSWORD/CONTINUE
            # (mode -30) before its ordinary actor loop. Use original input.
            def word(i,a,n=4):
                return int.from_bytes(bytes.fromhex(q(i,'read_ram',addr=hex(a),len=n)['hex']),'little')
            def post():return [t.split('peer ready, resuming lockstep')[-1]for t in logs()]
            def common_rows(p):
                a,b=[p.findall(t)for t in post()];return [x for x in a if x in b]
            level=int(prior['level']);base=Path(__file__).parent
            runtime=next(v for v in (base/'btj_native_actor_runtime_contract.h').read_text().splitlines() if v.startswith('    {.level=0x'+f'{level:x}'+'u,'))
            field=lambda n:int(re.search(rf'\.{n}=0x([0-9a-f]+)u',runtime)[1],16)
            gp,pressed=field('gp'),field('pressed')
            stage=next(v for v in (base/'btj_native_stage_binding_contract.h').read_text().splitlines() if v.startswith('    {0x'+f'{level:x}'+'u,'))
            fields=[int(v,16)for v in re.findall(r'0x([0-9a-f]+)u',stage)];step,mode=fields[1],fields[5]
            boot=re.compile(rf'BTJ_CAMPAIGN_BOOTSTRAP level={level} tick=(\d+) p2=(-?\d+)/(-?\d+)/(-?\d+) hp=(\d+) lives=(\d+)')
            observed=[];last_poll=0.0;last_press=-999;press_tick=None;presses=[]
            def run_intro():
                nonlocal last_poll,last_press,press_tick
                rows=common_rows(boot)
                if rows:return rows
                now=time.monotonic()
                if now-last_poll<1.5:return None
                last_poll=now
                status=[q(i,'netplay_status')for i in(0,1)]
                fields=[{k:word(i,gp+a)for k,a in [('mode',mode),('step',step),('input',pressed)]}for i in(0,1)]
                tick=status[0]['tick'];observed.append(dict(tick=tick,fields=fields,desync=[x['desync']for x in status]))
                print(f'STOCK_LEVEL{level:02d}_INTRO',observed[-1],flush=True)
                if press_tick is not None and tick>=press_tick+8:
                    q(0,'set_input',port=1,buttons='0xffff');press_tick=None
                if press_tick is None and tick>=last_press+45 and all(v['mode']==0xffffffe2 and v['step']==0 for v in fields):
                    q(0,'set_input',port=1,buttons='0xbfff');last_press=press_tick=tick;presses.append(tick)
                return None
            initial=wait(run_intro,220)[0]
            q(0,'set_input',port=1,buttons='0xffff')
            def retain_stage(label):
                baseline=[q(i,'savestate_status')for i in (0,1)]
                q(0,'savestate',op='save',slot=9)
                def saved_now():
                    st=[q(i,'savestate_status')for i in (0,1)]
                    return st if all(x['generation']>y['generation'] and x['last_ok']==1 and x['last_op']=='save' and x['last_slot']==9 and x['pending']==0 for x,y in zip(st,baseline))else None
                wait(saved_now,120)
                paths=[list((here/f'data{i}'/'solo-cards').rglob('*slot09.pst'))for i in (0,1)]
                assert all(len(p)==1 for p in paths)
                hashes=[hashlib.sha256(p[0].read_bytes()).hexdigest()for p in paths];assert hashes[0]==hashes[1]
                targets=[re.findall(r'save slot=9 — staging @ sim=(\d+) \(target=(\d+)\)',t)for t in logs()]
                assert all(targets)and targets[0][-1][1]==targets[1][-1][1]
                target=int(targets[0][-1][1])
                rr=[NATIVE_PERSIST_PATTERN.findall(t)for t in logs()]
                last=[next(v for v in reversed(r) if int(v[0])<target)for r in rr];assert last[0]==last[1]
                receipt={'scope':f'Actual stock Level{level:02d} playable native state after original source continuation.','coordinated_stock_save_tick':target,'identical_save':True,'save_sha256':hashes[0],'save_bytes':paths[0][0].stat().st_size,'native_save_relative_path':str(paths[0][0].relative_to(here/'data0'/'solo-cards')),'native_actor_saved_step':int(last[0][1]),'native_actor_saved_xy_hp':list(positions(last[0])),'level':level,'ok':True}
                shutil.copyfile(paths[0][0],here/f'{label}.pst')
                (here/f'{label}.json').write_text(json.dumps(receipt,indent=2,sort_keys=True));print('STOCK_RETAINED',receipt,flush=True)
                return receipt
            ready_save=None
            if opt.retain_stage_ready:
                wait(lambda:common_rows(NATIVE_PERSIST_PATTERN),45)
                ready_save=retain_stage('retained-ready-stage')
            q(1,'set_input',port=1,buttons=opt.stage_movement_wire)
            start=q(1,'netplay_status')['tick'];last_move_poll=0.0;move_progress=[]
            def real_motion():
                nonlocal last_move_poll
                now=time.monotonic()
                if now-last_move_poll>=5:
                    last_move_poll=now
                    status=[q(i,'netplay_status')for i in (0,1)]
                    regs=[q(i,'get_registers')for i in (0,1)]
                    obs=dict(status=status,pc=[r['pc']for r in regs],gp=[r['gpr'][28]for r in regs])
                    move_progress.append(obs);print('NATIVE_MOVE_PROGRESS',obs,flush=True)
                    (here/'stage-move-progress.json').write_text(json.dumps(move_progress,indent=2))
                return q(1,'netplay_status')['tick']>=start+opt.stage_movement_ticks
            try:wait(real_motion,120)
            except RuntimeError as err:
                q(1,'set_input',port=1,buttons='0xffff')
                post_logs=post();actor=common_rows(NATIVE_PERSIST_PATTERN)
                h0,h1=map(digest_rows,post_logs);common=sorted(set(h0)&set(h1))
                report=dict(scope='Actual stock original controller bootstrap and partial native motion; qualification timed out.',level=level,initial=initial,actor_samples=actor,canonical_matches=common,canonical_digests_match=all(h0[t]==h1[t]for t in common),ready_save=ready_save,movement_progress=move_progress,error=str(err),ok=False)
                (here/'stage-constructor-resume.json').write_text(json.dumps(report,indent=2,sort_keys=True));print('NATIVE_STAGE_MOTION_TIMEOUT',report,flush=True);return
            q(1,'set_input',port=1,buttons='0xffff')
            paired=[v for v in common_rows(NATIVE_PERSIST_PATTERN)if int(v[0])>=int(initial[0])]
            moved=[v for v in paired if v[-1]=='1' and max(abs(int(v[6])-int(initial[1])),abs(int(v[7])-int(initial[3])))>=180]
            views=[re.findall(rf'BTJ_CAMPAIGN_RENDER level={level} seat=(\d+) tick=(\d+) ok=(\d+) phase=(\d+) terrain=(\d+) regions=(\d+) world=(\d+) bodies=(\d+) hud=(\d+) state=([0-9a-f]+)/([0-9a-f]+) host=(\d+)',t)for t in post()]
            h0,h1=map(digest_rows,post());common=sorted(set(h0)&set(h1));assert common and all(h0[t]==h1[t] for t in common)
            report={'scope':f'Authentic original Level{level:02d} constructor stock checkpoint; actual original continuation and real P2 input.','initial':initial,'password_continue_input_ticks':presses,'original_mode_observations':observed,'actor_paired_rows':len(paired),'actor_moved':moved[-1]if moved else None,'render_frames_per_seat':[len(v)for v in views],'canonical_matched_samples':common,'ok':bool(moved and all(len(v)>=3 and all(x[2:4]==('1','7') and x[9]==x[10] and x[11]=='1' for x in v)for v in views))}
            if ready_save:report['ready_save']=ready_save
            if opt.save_next_stage and report['ok']:report['next_stage_save']=retain_stage('retained-playable-stage')
            (here/'stage-constructor-resume.json').write_text(json.dumps(report,indent=2,sort_keys=True));print(f'STOCK_LEVEL{level:02d}_RESUMED',report,flush=True)
            assert report['ok']
            return
        if opt.boss_resume:
            level=prior['level']
            def readword(addr,n=4,seat=0):
                v=q(seat,'read_ram',addr=hex(addr),len=n)
                return int.from_bytes(bytes.fromhex(v['hex']),'little')
            if opt.boss_untraced:
                # The candidate is the authentic canonical mod arena in the
                # retained stock checkpoint, not a trace or injected state.
                root=int(prior.get('constructor',['','','','','9f000080'])[-1],16)
                def snapshot():
                    return [[readword(root+24,4,i),readword(root+32,4,i),readword(0x9f0011f0,4,i)]for i in(0,1)]
                before_move=snapshot()
                q(1,'set_input',port=1,buttons='0xffef')
                start=q(1,'netplay_status')['tick'];wait(lambda:q(1,'netplay_status')['tick']>=start+144,140)
                q(1,'set_input',port=1,buttons='0xffff')
                start=q(1,'netplay_status')['tick'];wait(lambda:q(1,'netplay_status')['tick']>=start+24,100)
                after_move=snapshot()
                h0,h1=map(digest_rows,[t.split('peer ready, resuming lockstep')[-1]for t in logs()]);common=sorted(set(h0)&set(h1));assert common and all(h0[t]==h1[t]for t in common)
                report={'scope':'No input trace; actual stock native boss checkpoint, real P2 input and direct canonical actor memory read.','before':before_move,'after':after_move,'canonical_matched_samples':common,
                        'ok':before_move[0]==before_move[1] and after_move[0][:2]==after_move[1][:2] and before_move[0][:2]!=after_move[0][:2] and min(x[2]for x in after_move)>0}
                (here/'boss-untraced-receipt.json').write_text(json.dumps(report,indent=2,sort_keys=True));print('BOSS_UNTRACED',report,flush=True);return
            entry=re.compile(rf'BTJ_BOSS_NATIVE_ENTRY level={level} tick=(\d+) entry=([0-9a-f]+) args=([0-9a-f]+)/([0-9a-f]+)/([0-9a-f]+)/([0-9a-f]+) root=([0-9a-f]+) xyz=(-?\d+)/(-?\d+)/(-?\d+)')
            motion=re.compile(r'BTJ_BOSS_MOTION_PROBE level=(\d+) tick=(\d+) step=(\d+) input=([0-9a-f]+)/([0-9a-f]+) state=(\d+) frame=(\d+) position=(-?\d+)/(-?\d+) delta=(-?\d+)/(-?\d+) restored=(\d+) p1body=(\d+) dirty=(\d+) blocked=(\d+)/(\d+) charged=(\d+)/(\d+) cycles=(\d+)/(\d+) valid=(\d+)')
            def post():return [t.split('peer ready, resuming lockstep')[-1] for t in logs()]
            def shared(pattern):
                a,b=[pattern.findall(t)for t in post()];return [x for x in a if x in b]
            first=wait(lambda:shared(entry),120)[0]
            print('BOSS_NATIVE_RESTORED',first,flush=True)
            # Original arena introduction uses native state 8. Wait for the
            # canonical original player's idle state, not an injected state.
            if level==12:
                def idle():
                    v=q(0,'read_ram',addr=hex(0x8005a268+0x404),len=4)
                    return int.from_bytes(bytes.fromhex(v['hex']),'little') in (0,1,9)
                try:wait(idle,100)
                except RuntimeError:print('BOSS_NATIVE_IDLE_NOT_OBSERVED',flush=True)
            start=q(1,'netplay_status')['tick']
            if opt.boss_result_resume:
                assert level in (12,13,14)
                vote=re.compile(r'BTJ_BOSS_RESULT_READY tick=(\d+) choice=(\d+) mask=(\d+) admit=(\d+) p1edge=(\d+) p2held=(\d+)')
                fields={12:(0x8005a428,0x8005a42c),13:(0x80067aa0,0x80067a90),14:(0x8005c888,0x8005c890)}[level]
                def source_result():return [[readword(a,4,i) for a in fields] for i in(0,1)]
                before=source_result();print('BOSS_RESULT_RESTORED',before,flush=True)
                def accepted(mask,admit):return any(v[2:4]==(str(mask),str(admit))for v in shared(vote))
                # Hold the physical confirm until the ORIGINAL result
                # handler actually observes it. A transition can sample
                # the pad infrequently while a movie/fade is executing.
                q(1,'set_input',port=1,buttons='0xffff')
                start=q(1,'netplay_status')['tick'];wait(lambda:q(1,'netplay_status')['tick']>=start+9,120)
                q(1,'set_input',port=1,buttons='0xbfff')
                wait(lambda:accepted(2,0),120)
                q(1,'set_input',port=1,buttons='0xffff')
                still=source_result();assert still==before
                q(0,'set_input',port=1,buttons='0xbfff')
                wait(lambda:accepted(3,1),120)
                q(0,'set_input',port=1,buttons='0xffff')
                ctor=re.compile(r'BTJ_CAMPAIGN_CONSTRUCTOR level=(\d+) previous=(\d+) generation=(\d+) carry=(-?\d+) root=([0-9a-f]+)')
                next_ctor=None;progress=[];last_poll=[-100]
                def source_transition():
                    tick=q(0,'netplay_status')['tick']
                    if tick-last_poll[0]>=96:
                        last_poll[0]=tick
                        regs=[q(i,'get_registers') for i in(0,1)]
                        row={'tick':tick,'pc':[x['pc'] for x in regs],'gp':[x['gpr'][28] for x in regs],'level':readword(0x9f0017fc)}
                        progress.append(row);print('BOSS_RESULT_TRANSITION_PROGRESS',row,flush=True)
                        (here/'boss-result-transition-progress.json').write_text(json.dumps(progress,indent=2))
                    rows=[x for x in shared(ctor) if int(x[0])!=level]
                    return rows[-1] if rows else None
                try:next_ctor=wait(source_transition,520)
                except RuntimeError:pass
                h0,h1=map(digest_rows,post());common=sorted(set(h0)&set(h1));match=bool(common and all(h0[t]==h1[t] for t in common))
                report=dict(scope='Fresh restored original victory autosave; P2 alone holds vote, then real P1 confirm admits the original transition. Completion of following native scene is a distinct check.',level=level,before=before,after_p2=still,votes=shared(vote),next_level=readword(0x9f0017fc),next_constructor=next_ctor,transition_progress=progress,transition_pass=bool(next_ctor),canonical_matches=common,canonical_match=match,ok=match and accepted(2,0) and accepted(3,1))
                (here/'boss-result-resume.json').write_text(json.dumps(report,indent=2));print('BOSS_RESULT_RESUME',report,flush=True);return
            if opt.scourge_route2_inspect:
                assert level==14 and readword(0x80065dd4)==6
                ptr=readword(0x8005ccfc);rows=[];active=[]
                for z in range(65,147):
                    raw=bytes.fromhex(q(0,'read_ram',addr=hex(ptr+192*z),len=192)['hex'])
                    records=[]
                    for x in range(5,11):
                        t=raw[x*12:(x+1)*12]
                        records.append([x,t[0],t[2],t[3],t[4],t[5]])
                        if t[2]&1:active.append([x,z,t[0],t[2],t[4],t[5]])
                    rows.append([z,records])
                report=dict(scope='Derived original stage-7 conveyor tile facts from authenticated source after sixth contact.',level=14,phase=readword(0x80063dcc),hits=readword(0x80065dd4),actor=[readword(a)for a in (0x9f001184,0x9f001188,0x9f00118c)],active=active,rows=rows)
                (here/'scourge-route2-inspect.json').write_text(json.dumps(report,indent=2));print('SCOURGE_ROUTE2_MAP',report,flush=True);return
            if opt.scourge_transition_observe:
                assert level==14 and readword(0x80065dd4)==3
                start=q(1,'netplay_status')['tick'];samples=[];last=[-99];seen=[False]
                def finish():
                    tick=q(1,'netplay_status')['tick'];phase=readword(0x80063dcc)
                    if phase>=4:seen[0]=True
                    if tick-last[0]>=6:
                        last[0]=tick;row=[tick,phase,readword(0x9f001148),readword(0x9f001124),readword(0x80065f3c),readword(0x80065f64),readword(0x80066194),readword(0x9f001260),[readword(a) for a in (0x9f001184,0x9f001188,0x9f00118c)],readword(0x80065e4c),readword(0x8006625c),dict(boss_anim=readword(0x80073063,1),boss_frame=readword(0x80073062,1),boss_type=readword(0x80073060,1),group3=readword(0x800608d8),boss_frame_counter=readword(0x80065f14),region=readword(0x9f0012f0),source_primary_hp=readword(0x8005c9cc),source_p2_hp=readword(0x9f000920))]
                        samples.append(row);print('SCOURGE_NATIVE_TRANSITION',row,flush=True)
                    return phase>=6 or (seen[0] and phase<4) or tick-start>=360
                wait(finish,260)
                final=[readword(a)for a in (0x80063dcc,0x80065dd4,0x9f001260,0x80065e4c)]
                d0,d1=map(digest_rows,post());common=sorted(set(d0)&set(d1));match=bool(common and all(d0[t]==d1[t] for t in common))
                report=dict(scope='Normal original source transition from authentic pre-exit chute save; no fixture teleports or writes.',samples=samples,final=final,sequence=shared(re.compile(r'BTJ_SCOURGE_SCRIPT_SEQUENCE tick=(\d+) phase=(\d+) command=(-?\d+) anim=(-?\d+) mode=(\d+)/(\d+)/(\d+)/(\d+) state=(\d+)/(\d+)/(\d+) frame=(\d+) input=(\d+) contact=(\d+)')),native_distance=shared(re.compile(r'BTJ_SCOURGE_DISTANCE_NATIVE tick=(\d+) axis=(\d+) value=(-?\d+)')),canonical_matches=common,canonical_match=match,ok=match and final[0]>=6 and final[1]==3)
                if report['ok'] or (final[0]==5 and readword(0x9f001148)==0 and readword(0x9f000920)>0 and final[2]==1):
                    baseline=[q(i,'savestate_status') for i in(0,1)];q(0,'savestate',op='save',slot=9)
                    def complete():
                        st=[q(i,'savestate_status')for i in(0,1)]
                        return st if all(x['generation']>y['generation'] and x['last_ok']==1 and x['last_op']=='save' and x['last_slot']==9 and x['pending']==0 for x,y in zip(st,baseline)) else None
                    wait(complete,120);paths=[next((here/f'data{i}'/'solo-cards').rglob('*slot09.pst'))for i in(0,1)]
                    hashes=[hashlib.sha256(x.read_bytes()).hexdigest()for x in paths];assert hashes[0]==hashes[1]
                    targets=[re.findall(r'save slot=9 — staging @ sim=(\d+) \(target=(\d+)\)',t)for t in logs()]
                    receipt=dict(scope=f'Private genuine source phase {final[0]} after first chute, no player mid-boss save.',level=14,first_source_controller='8001c85c',coordinated_stock_save_tick=int(targets[0][-1][1]),identical_save=True,save_sha256=hashes[0],save_bytes=paths[0].stat().st_size,native_save_relative_path=str(paths[0].relative_to(here/'data0'/'solo-cards')),hits=3,ok=True)
                    label='scourge-second-combat' if final[0]>=6 else 'scourge-second-landing'
                    shutil.copyfile(paths[0],here/f'{label}.pst');(here/f'{label}.json').write_text(json.dumps(receipt,indent=2));report['retained']=receipt
                (here/'scourge-transition-observe.json').write_text(json.dumps(report,indent=2));print('SCOURGE_TRANSITION_RESULT',report,flush=True);return
            if opt.scourge_section_route:
                assert level==14 and readword(0x80065dd4)==3
                place=re.compile(r'BTJ_SCOURGE_SECTION_PLACE tick=(\d+) region=(\d+) xz=(-?\d+)/(-?\d+)')
                region=re.compile(r'BTJ_SCOURGE_SOURCE_REGION tick=(\d+) p1=(-?\d+) p2=(-?\d+)')
                before=[readword(a)for a in (0x80063dcc,0x80065dd4,0x80065dfc,0x9f001260)]
                print('SCOURGE_SECTION_PRE',before,flush=True)
                def source_ready():
                    return readword(0x80063dcc)>=4 or (readword(0x80063dcc)==3 and readword(0x80065dfc)==1 and readword(0x9f001148) in (25,26))
                try:wait(source_ready,220)
                except RuntimeError:
                    print('SCOURGE_SECTION_READY_TIMEOUT',[readword(a)for a in (0x80063dcc,0x80065dd4,0x80065dfc,0x80063fd4,0x80064004,0x9f001148,0x9f0012f0)],flush=True);return
                # The stock chute controller in mode 25 accepts left/right
                # and the original configured jump button. Use its actual
                # authored region 21 extent to steer, not a phase write.
                actions=[];obj=0x8006fea4+21*28
                target=[readword(obj),readword(obj+8),readword(obj+16,2),readword(obj+18,2)]
                pos=lambda:[readword(a)for a in (0x9f001184,0x9f001188,0x9f00118c)]
                print('SCOURGE_CHUTE_NATIVE_READY',target,pos(),readword(0x9f001148),flush=True)
                if opt.scourge_conveyor_inspect:
                    import struct
                    ptr=readword(0x8005ccfc); rows=[]; active=[]
                    for z in range(64):
                        b=bytes.fromhex(q(0,'read_ram',addr=hex(ptr+192*z),len=192)['hex'])
                        row=[]
                        for x in range(16):
                            t=b[x*12:(x+1)*12]
                            if t[2]&1:active.append([x,z,t.hex(),t[4],t[5]])
                            if 5<=x<=10 and z in range(7,15):row.append([x,t.hex()])
                        if row:rows.append([z,row])
                    report=dict(scope='Actual authored source conveyor tile records from loaded native map, no edits.',ptr=hex(ptr),active=active,nearby=rows,actor=pos(),source_actor=[readword(a) for a in (0x80054df0,0x80054df4,0x80054df8)],phase=readword(0x80063dcc))
                    (here/'scourge-conveyor-inspect.json').write_text(json.dumps(report,indent=2));print('SCOURGE_CONVEYOR_MAP',report,flush=True);return

                def advance(n):
                    t=q(1,'netplay_status')['tick'];wait(lambda:q(1,'netplay_status')['tick']>=t+n or readword(0x80063dcc)>=4,120)
                # The chute uses the original moving floor plates. Riding
                # them is the ordinary path; jumping at the very beginning
                # dismounts the source support and strands the actor.
                # Observe original world coordinates/stock support rather than
                # inventing a forward velocity or manufacturing a phase.
                travel=[];start=q(1,'netplay_status')['tick'];last=[-96]
                steering=[];last_steer=[-99];last_wire=['0xffff']
                end_checkpoint=[False]
                def retain_end():
                    if not opt.scourge_native_only or end_checkpoint[0] or not (58000<=pos()[2]<60000):return
                    end_checkpoint[0]=True
                    baseline=[q(i,'savestate_status') for i in(0,1)];q(0,'savestate',op='save',slot=8)
                    def complete():
                        st=[q(i,'savestate_status')for i in(0,1)]
                        return st if all(x['generation']>y['generation'] and x['last_ok']==1 and x['last_op']=='save' and x['last_slot']==8 and x['pending']==0 for x,y in zip(st,baseline)) else None
                    wait(complete,120);paths=[next((here/f'data{i}'/'solo-cards').rglob('*slot08.pst'))for i in(0,1)]
                    hashes=[hashlib.sha256(x.read_bytes()).hexdigest()for x in paths];assert hashes[0]==hashes[1]
                    targets=[re.findall(r'save slot=8 — staging @ sim=(\d+) \(target=(\d+)\)',t)for t in logs()]
                    assert all(targets) and targets[0][-1][1]==targets[1][-1][1]
                    receipt=dict(scope='Private genuine source chute travel before exit, no user mid-boss save.',level=14,first_source_controller='8001c85c',coordinated_stock_save_tick=int(targets[0][-1][1]),identical_save=True,save_sha256=hashes[0],save_bytes=paths[0].stat().st_size,native_save_relative_path=str(paths[0].relative_to(here/'data0'/'solo-cards')),hits=3,ok=True)
                    shutil.copyfile(paths[0],here/'scourge-chute-end.pst');(here/'scourge-chute-end.json').write_text(json.dumps(receipt,indent=2));print('SCOURGE_NATIVE_CHUTE_END_SAVE',receipt,flush=True)

                def native_steer(tick):
                    # Observe the real original tile table ahead of Harry;
                    # type 46 is the broken floor encountered in the
                    # prior authentic neutral ride. Only ordinary pad
                    # left/right/jump is used, never a state/position write.
                    if not opt.scourge_native_only or tick-last_steer[0]<3:return
                    last_steer[0]=tick
                    if readword(0x9f001148) not in (25,26):
                        wire='0xffff'
                    else:
                        x,_,z=pos();row=z>>10;col=x>>10
                        if row<12 or row>61:return
                        ptr=readword(0x8005ccfc);count=min(9,63-row)
                        raw=bytes.fromhex(q(0,'read_ram',addr=hex(ptr+192*row),len=192*count)['hex'])
                        def safe(c,r):
                            t=raw[192*r+12*c:192*r+12*c+12]
                            # Source 0x80026574 explicitly rejects tile flag
                            # 2 for safe ground; it is not one arbitrary ID.
                            return len(t)==12 and bool(t[2]&1) and not(t[2]&2)
                        def lane(c):
                            v=0
                            for r in range(count):
                                if not safe(c,r):break
                                v+=1
                            return v
                        goal=max((6,7,8),key=lambda c:(lane(c),-abs(c*1024+512-x),-abs(c-7)))
                        gx=goal*1024+512;wire='0xffff'
                        cur=max(6,min(8,col));distance=lane(cur)*1024-(z&1023)
                        # Stay on safe current lane unless a safer one is
                        # reachable before the hole. Otherwise use stock
                        # jump (native animation 43) over the broken floor.
                        if goal!=cur and lane(goal)>lane(cur) and distance>max(1000,abs(gx-x)*3):
                            wire='0xffdf' if gx-x>100 else '0xff7f' if x-gx>100 else '0xffff'
                        elif 0<=distance<=1000 or lane(cur)==0:
                            jump=readword(readword(0x8005c7e0)+0x1a8,2)
                            wire=hex(0xffff^(((jump&255)<<8)|(jump>>8)))
                        steering.append([tick,x,z,goal,[lane(c)for c in (6,7,8)],wire])
                    if wire!=last_wire[0]:
                        q(1,'set_input',port=1,buttons=wire);last_wire[0]=wire
                        print('SCOURGE_NATIVE_PAD',tick,wire,steering[-1] if steering else [],flush=True)

                def riding():
                    tick=q(1,'netplay_status')['tick']
                    if tick-last[0]>=72:
                        last[0]=tick;support=readword(0x9f001140)
                        x,_,z=pos();tile_ptr=readword(0x8005ccfc);tile=tile_ptr+12*((z>>10)*16+(x>>10))
                        data=[tick,pos(),support,readword(0x8005ca00),readword(0x80065f14),readword(0x9f0012f0),readword(0x80063dcc),dict(source_tile=hex(tile),tile_words=[readword(tile+k*4) for k in range(3)] if 0x80000000<=tile<=0x801fff00 else [],source_conveyor_enabled=readword(0x8005ca64),personal_object_contact=readword(0x9f001138),primary_object_contact=readword(0x8005c9f8),source_position=[readword(a) for a in (0x80054df0,0x80054df4,0x80054df8)],source_global210=readword(0x80065dfc))]
                        travel.append(data);print('SCOURGE_CHUTE_NATIVE_RIDE',data,flush=True)
                    native_steer(tick)
                    retain_end()
                    return readword(0x80063dcc)>=4 or tick>=start+(960 if opt.scourge_native_only else 520) or (pos()[2]>=target[1]-1200 and readword(0x9f001148) in(25,26))
                try:wait(riding,420 if opt.scourge_native_only else 180)
                except RuntimeError:pass
                q(1,'set_input',port=1,buttons='0xffff')
                for attempt in range(3):
                    if readword(0x80063dcc)>=4:break
                    if opt.scourge_native_only and pos()[2]<target[1]-2000:break
                    x=pos()[0];goal=target[0]+target[2]//2
                    if abs(x-goal)>60:
                        wire='0xffdf' if x<goal else '0xff7f'
                        q(1,'set_input',port=1,buttons=wire)
                        t=q(1,'netplay_status')['tick']
                        wait(lambda:abs(pos()[0]-goal)<=100 or q(1,'netplay_status')['tick']>=t+60 or readword(0x80063dcc)>=4,120)
                        q(1,'set_input',port=1,buttons='0xffff');advance(9)
                    options=readword(0x8005c7e0);jump=readword(options+0x1a8,2)
                    wire=hex(0xffff^(((jump&255)<<8)|(jump>>8)))
                    q(1,'set_input',port=1,buttons=wire);advance(12);q(1,'set_input',port=1,buttons='0xffff');advance(36)
                    actions.append([attempt,pos(),readword(0x9f0012f0),readword(0x80063dcc)])
                    print('SCOURGE_CHUTE_NATIVE_INPUT',actions[-1],flush=True)
                if readword(0x80063dcc)<4 and not opt.scourge_native_only:
                    # Representative controlled geometry fallback; the
                    # actual source region lookup and authored rule remain.
                    t=q(1,'netplay_status')['tick'];q(1,'set_input',port=1,buttons='0xfff6')
                    wait(lambda:readword(0x80063dcc)>=4 or q(1,'netplay_status')['tick']>=t+24,80);q(1,'set_input',port=1,buttons='0xffff')
                    try:wait(lambda:readword(0x80063dcc)>=4,120)
                    except RuntimeError:pass
                after=[readword(a)for a in (0x80063dcc,0x80065dd4,0x80065dfc,0x9f001260,0x9f0012f0)]
                h0,h1=map(digest_rows,post());common=sorted(set(h0)&set(h1));match=bool(common and all(h0[t]==h1[t] for t in common))
                report=dict(scope=('Original post-hit-3 native chute movement, runtime scripted-entry alignment to original conveyor, normal build, no fixture placement or phase writes.' if opt.scourge_native_only else 'Original post-hit-3 native authored chute trigger; actual survivor region lookup, controlled position in original authored region box, no phase writes.'),before=before,after=after,native_input_actions=actions,native_ride=travel,native_steering=steering,source_region_box=target,placement=shared(place),regions=shared(region),canonical_matches=common,canonical_match=match,ok=match and after[0]>=4 and after[1]==3)
                if report['ok']:
                    baseline=[q(i,'savestate_status') for i in(0,1)];q(0,'savestate',op='save',slot=9)
                    def complete():
                        st=[q(i,'savestate_status')for i in(0,1)]
                        return st if all(x['generation']>y['generation'] and x['last_ok']==1 and x['last_op']=='save' and x['last_slot']==9 and x['pending']==0 for x,y in zip(st,baseline)) else None
                    wait(complete,120);paths=[next((here/f'data{i}'/'solo-cards').rglob('*slot09.pst'))for i in(0,1)]
                    hashes=[hashlib.sha256(x.read_bytes()).hexdigest()for x in paths];assert hashes[0]==hashes[1]
                    targets=[re.findall(r'save slot=9 — staging @ sim=(\d+) \(target=(\d+)\)',t)for t in logs()]
                    assert all(targets) and targets[0][-1][1]==targets[1][-1][1]
                    receipt=dict(scope='Private actual original source Scourge second-section start after genuine source region transition; no user boss save.',level=14,first_source_controller='8001c85c',coordinated_stock_save_tick=int(targets[0][-1][1]),identical_save=True,save_sha256=hashes[0],save_bytes=paths[0].stat().st_size,native_save_relative_path=str(paths[0].relative_to(here/'data0'/'solo-cards')),hits=3,ok=True)
                    shutil.copyfile(paths[0],here/'scourge-section2.pst');(here/'scourge-section2.json').write_text(json.dumps(receipt,indent=2));report['retained']=receipt
                (here/'scourge-section-route.json').write_text(json.dumps(report,indent=2));print('SCOURGE_SECTION_ROUTE_RESULT',report,flush=True);return
            if opt.scourge_survivor:
                assert level==14
                initial=[readword(0x80065dd4,4,i) for i in(0,1)]
                assert initial[0]==initial[1] and initial[0]>0
                death=re.compile(r'BTJ_BOSS_NATIVE_DEAD level=14 tick=(\d+) seat=0 hp=(-?\d+) mode=19 mask=1')
                held=re.compile(r'BTJ_BOSS_SCRIPT_SURVIVOR level=14 tick=(\d+) source_mode=(\d+) survivor_mode=(\d+) hits=(\d+)')
                q(0,'set_input',port=1,buttons='0xfffa')
                wait(lambda:shared(death),100)
                q(0,'set_input',port=1,buttons='0xffff')
                start=q(0,'netplay_status')['tick'];samples=[]
                def advance_survivor():
                    tick=q(0,'netplay_status')['tick']
                    if not samples or tick-samples[-1][0]>=24:
                        vals=[[readword(a,4,i)for a in (0x80065dd4,0x9f001260,0x8005ca88,0x9f000920)] for i in(0,1)]
                        samples.append([tick,vals]);print('SCOURGE_SURVIVOR_SAMPLE',tick,vals,flush=True)
                    return tick>=start+240 and shared(held)
                wait(advance_survivor,180)
                h0,h1=map(digest_rows,post());common=sorted(set(h0)&set(h1));match=bool(common and all(h0[t]==h1[t] for t in common))
                kept=all(all(v[0]==initial[0] and v[1]==1 and v[3]>0 for v in sample[1]) for sample in samples)
                report=dict(scope='Actual coordinated source Scourge hit save; controlled fatal damage through original source routine to seat 0. No hit/phase writes. Verify original script does not reset while P2 lives.',initial_hits=initial,death=shared(death),script_rows=shared(held)[:16],samples=samples,canonical_matches=common,canonical_match=match,ok=match and kept and bool(shared(held)))
                (here/'scourge-survivor.json').write_text(json.dumps(report,indent=2));print('SCOURGE_SURVIVOR_RESULT',report,flush=True);return
            if opt.scourge_hit_fixture:
                assert level==14
                wait(lambda:readword(0x9f0011f0)>4,100)
                pat=re.compile(r'BTJ_SCOURGE_HIT_COMMIT tick=(\d+) hits=(\d+)/(\d+) recovery=(\d+) impact=(\d+) slot=(\d+) ok=(\d+)')
                place=re.compile(r'BTJ_SCOURGE_HIT_PLACE tick=(\d+) mode=(\d+) anim=(\d+) joints=(\d+) target=(-?\d+)/(-?\d+)/(-?\d+)')
                def success():return [x for x in shared(pat) if x[-1]=='1' and int(x[2])==int(x[1])+1]
                goal=opt.scourge_goal if opt.scourge_phase_fixture else 2
                initial_hits=readword(0x80065dd4)
                retained_hits=initial_hits
                def retain_scourge_contact(hits):
                    baseline=[q(i,'savestate_status') for i in(0,1)]
                    q(0,'savestate',op='save',slot=9)
                    def complete():
                        st=[q(i,'savestate_status')for i in(0,1)]
                        return st if all(x['generation']>y['generation'] and x['last_ok']==1 and x['last_op']=='save' and x['last_slot']==9 and x['pending']==0 for x,y in zip(st,baseline)) else None
                    wait(complete,120)
                    paths=[next((here/f'data{i}'/'solo-cards').rglob('*slot09.pst')) for i in (0,1)]
                    hashes=[hashlib.sha256(x.read_bytes()).hexdigest()for x in paths];assert hashes[0]==hashes[1]
                    targets=[re.findall(r'save slot=9 — staging @ sim=(\d+) \(target=(\d+)\)',t)for t in logs()]
                    assert all(targets) and targets[0][-1][1]==targets[1][-1][1]
                    receipt=dict(scope='Private development-only coordinated source Scourge contact checkpoint; actual original encounter progressed normally. Not a player mid-boss save.',level=14,first_source_controller='8001c85c',coordinated_stock_save_tick=int(targets[0][-1][1]),identical_save=True,save_sha256=hashes[0],save_bytes=paths[0].stat().st_size,native_save_relative_path=str(paths[0].relative_to(here/'data0'/'solo-cards')),hits=hits,ok=True)
                    label=f'scourge-source-hit{hits}'
                    shutil.copyfile(paths[0],here/f'{label}.pst');(here/f'{label}.json').write_text(json.dumps(receipt,indent=2))
                    print('SCOURGE_PRIVATE_CHECKPOINT',receipt,flush=True)
                for attempt in range(32 if opt.scourge_phase_fixture else 6):
                    if opt.scourge_phase_fixture:
                        if readword(0x80065dd4)>=goal:break
                        try:
                            last_diag=[-100]
                            def vulnerable():
                                tick=q(1,'netplay_status')['tick']
                                if tick-last_diag[0]>=96:
                                    last_diag[0]=tick
                                    base=0x80063d2c
                                    g=[1,4,5,11,20,21,50,51,53,69,209,229,230,233,238]
                                    print('SCOURGE_AUTHORED_STATE',tick,{i:readword(base+40*i) for i in g},
                                          'p1mode',readword(0x8005ca88),'p2mode',readword(0x9f001148),flush=True)
                                hits=readword(0x80065dd4); phase=readword(0x80063dcc)
                                return phase==(2 if hits<3 else 6 if hits<6 else 8) and readword(0x8006625c)==0 and readword(0x8005c928)==0 and readword(0x80065e4c)!=0 and readword(0x9f001148) in (0,1,2)
                            wait(vulnerable,650)
                        except RuntimeError as err:
                            print('SCOURGE_SOURCE_WINDOW_NOT_READY',str(err),[readword(a) for a in (0x80065dd4,0x8006625c,0x8005c928,0x80065e4c,0x9f001148,0x80063dcc,0x80065eec,0x80065f14)],flush=True);break
                        print('SCOURGE_SOURCE_WINDOW',attempt,[readword(a) for a in (0x80065dd4,0x8006625c,0x8005c928,0x80065e4c,0x9f001148,0x80063dcc,0x80065eec,0x80065f14)],flush=True)
                    q(1,'set_input',port=1,buttons='0x7ffc')
                    start=q(1,'netplay_status')['tick'];wait(lambda:q(1,'netplay_status')['tick']>=start+24 or readword(0x80065dd4)>=goal,100)
                    q(1,'set_input',port=1,buttons='0xffff')
                    current=readword(0x80065dd4)
                    if opt.scourge_retain and current>retained_hits:
                        retain_scourge_contact(current);retained_hits=current
                    if current>=goal:break
                    start=q(1,'netplay_status')['tick'];wait(lambda:q(1,'netplay_status')['tick']>=start+(18 if opt.scourge_phase_fixture else 48),120)
                start=q(1,'netplay_status')['tick'];wait(lambda:q(1,'netplay_status')['tick']>=start+32,100)
                hits=[readword(0x80065dd4,4,i) for i in(0,1)]
                h0,h1=map(digest_rows,post());common=sorted(set(h0)&set(h1));match=bool(common and all(h0[t]==h1[t] for t in common))
                report=dict(scope='Controlled positional contact at the exact original hit-test boundary; actual P2 physical attack, original collision, authored hit counter, recovery and impact factory. No phase or hit-count writes by fixture.',level=14,phase=[readword(a) for a in (0x80063dcc,0x80065eec,0x80065f14,0x8006625c,0x8005c928)],goal=goal,initial_hits=initial_hits,placements=shared(place),hits=hits,hit_rows=success(),all_hit_rows=shared(pat),canonical_matches=common,canonical_match=match,ok=match and hits[0]==hits[1] and hits[0]>=goal and len(success())>=goal-initial_hits)
                (here/'scourge-hit-fixture.json').write_text(json.dumps(report,indent=2));print('SCOURGE_HIT_FIXTURE_RESULT',report,flush=True);return
            if opt.scourge_source_inspect:
                assert level==14
                wait(lambda:readword(0x9f0011f0)>4,100)
                import struct
                def block(addr,n):
                    return bytes.fromhex(q(0,'read_ram',addr=hex(addr),len=n)['hex'])
                def signed(addr,n=4):
                    return int.from_bytes(block(addr,n),'little',signed=True)
                def point(addr):
                    return list(struct.unpack('<3i',block(addr,12)))
                rows=[]
                start=q(0,'netplay_status')['tick']
                for i in range(4):
                    frame=q(0,'netplay_status')['tick']
                    form=readword(0x800730ac);ptr=readword(0x80053578 if form==0 else 0x800534e8)
                    tab=0x800534aa if form==0 else 0x80053488
                    idx=signed(tab,2)
                    joint=readword(ptr+4*idx) if 0x80000000<=ptr<=0x801fff00 and 0<=idx<128 else 0
                    xyz=point(joint+0x28) if 0x80000000<=joint<=0x801fff00 else []
                    origin=point(0x80054500)
                    row=dict(tick=frame,form=form,ptr=hex(ptr),joint=hex(joint),joint_index=idx,local_joint=xyz,origin=origin,
                      world_joint=[x+y for x,y in zip(xyz,origin)],actor=point(0x80054df0),hp=readword(0x8005c9cc),mode=readword(0x8005ca88),state=readword(0x8005c9dc),
                      hits=readword(0x80065dd4),invulnerable=readword(0x8006625c),cooldown=readword(0x8005c928),
                      contact=readword(0x8005c728+0x2e8),enable=readword(0x80065e4c),native_attack=readword(readword(0x8005c728+0xb8)+0x1aa,2))
                    count=readword(0x8005c924+form,1)
                    row['count']=count;row['joints']=[]
                    for k in range(min(count,24)):
                        ix=signed(tab+2*k,2)
                        jp=readword(ptr+4*ix) if 0x80000000<=ptr<=0x801fff00 and 0<=ix<128 else 0
                        if 0x80000000<=jp<=0x801fff00: row['joints'].append([ix,hex(jp),point(jp+0x28)])
                    row['boss_position']=point(0x80073074)
                    row['model_ptrs']=[hex(readword(0x800534e8+i*16)) for i in range(10)]
                    rows.append(row);print('SCOURGE_SOURCE',row,flush=True)
                    wait(lambda:q(0,'netplay_status')['tick']>=frame+36,80)
                (here/'scourge-source-inspect.json').write_text(json.dumps(rows,indent=2));return
            if opt.kryll_source_inspect:
                assert level==13
                wait(lambda:readword(0x9f0011f0)>4,100)
                def block(addr,n):
                    return bytes.fromhex(q(0,'read_ram',addr=hex(addr),len=n)['hex'])
                import struct
                gp=0x800678f0
                n=readword(gp+0x178)
                report={'count':n,'mode':readword(gp+0x370),'ammo':readword(0x800708a8),'cooldown':readword(gp+0x2e8),'threshold':readword(0x80070a10),'gun_model':hex(readword(0x8006d63c)),'gun_yaw':readword(0x8006d5f0),'native_action':readword(readword(gp+0xb0)+0x1aa,2),'pos':list(struct.unpack('<3i',block(0x8005fd80,12))),'mechanics':[]}
                for idx in range(min(n,50)):
                    v=block(0x8006d1b4+120*idx,120)
                    report['mechanics'].append({'idx':idx,'type':v[0],'data':list(struct.unpack('<30I',v))})
                (here/'kryll-source-inspect.json').write_text(json.dumps(report,indent=2));print('KRYLL_SOURCE',report,flush=True);return
            if opt.kryll_pickup_fixture:
                assert level==13
                wait(lambda:readword(0x9f0011f0)>4,100)
                pat=re.compile(r'BTJ_KRYLL_PICKUP_COMMIT tick=(\d+) seat=1 p1=(\d+) p2=(\d+)')
                q(1,'set_input',port=1,buttons='0xfff9')
                pickup=wait(lambda:shared(pat),80)
                q(1,'set_input',port=1,buttons='0xffff')
                start=q(1,'netplay_status')['tick'];wait(lambda:q(1,'netplay_status')['tick']>=start+32,100)
                h0,h1=map(digest_rows,post());common=sorted(set(h0)&set(h1));match=bool(common and all(h0[t]==h1[t] for t in common))
                stock=[[readword(0x800708a8,4,i),readword(0x9f001340,4,i)]for i in(0,1)]
                report=dict(scope='Controlled availability and actual positional contact with original type-4 ammo mechanism; original authored script grants ammo, no injected stock.',pickup=pickup,stock=stock,canonical_match=match,canonical_matches=common,ok=match and stock==[[0,5],[0,5]])
                (here/'kryll-pickup-fixture.json').write_text(json.dumps(report,indent=2));print('KRYLL_PICKUP_FIXTURE_RESULT',report,flush=True);return
            if opt.kryll_platform_inspect:
                assert level==13
                n=readword(0x80067a3c)
                def signed(addr):
                    x=readword(addr);return x-0x100000000 if x>=0x80000000 else x
                records=[]
                for idx in (0,1,63,64):
                    a=0x800852c0+76*idx
                    records.append(dict(index=idx,active=readword(a+2,2),type=readword(a,1),xyz=[signed(a+4+4*k)for k in range(3)],native_geometry=hex(readword(a+0x34))))
                info=dict(count=n,records=records,player=[readword(0x9f000920),readword(0x9f001260),readword(0x9f001148)],source=[readword(0x8006e968),readword(0x80070dd0),readword(0x80070c40)])
                (here/'kryll-platform-inspect.json').write_text(json.dumps(info,indent=2));print('KRYLL_PLATFORM_INSPECT',info,flush=True);return
            if opt.kryll_natural_mount:
                assert level==13 and readword(0x8006e968)>=2
                def advance(n):
                    t=q(1,'netplay_status')['tick'];wait(lambda:q(1,'netplay_status')['tick']>=t+n,150)
                def state():return [readword(a) for a in (0x80070c40,0x80070dd0,0x9f001148,0x9f001138,0x9f00113c,0x9f001340)]
                pickup=re.compile(r'BTJ_KRYLL_PICKUP_COMMIT tick=(\d+) seat=1 p1=(\d+) p2=(\d+)')
                place=re.compile(r'BTJ_KRYLL_MOUNT_PLACE tick=(\d+) platform=(\d+) xyz=(-?\d+)/(-?\d+)/(-?\d+)')
                print('KRYLL_NATURAL_PRE',state(),flush=True)
                if not state()[-1]:
                    q(1,'set_input',port=1,buttons='0xfff9');wait(lambda:shared(pickup),100);q(1,'set_input',port=1,buttons='0xffff');advance(36)
                print('KRYLL_NATURAL_PICKUP',state(),flush=True)
                records=[]
                for idx in (0,1,63,64):
                    a=0x800852c0+76*idx;records.append([idx,readword(a),*[readword(a+4+4*k) for k in range(3)]])
                print('KRYLL_NATIVE_PLATFORM_RECORDS',records,flush=True)
                trials=[];mounted=False
                for i in range(4):
                    q(1,'set_input',port=1,buttons=hex(0xffff^(9+i)));advance(12);q(1,'set_input',port=1,buttons='0xffff');advance(36)
                    st=state();print('KRYLL_NATURAL_TILE',i,st,flush=True)
                    trials.append([i,st])
                    if st[2] not in(0,1) or st[4] not in(0,1,63,64):continue
                    options=readword(0x800679a0);jump=readword(options+0x1a8,2)
                    direction=0x2000 if st[4] in(0,63) else 0x8000
                    held=jump|direction;wire=0xffff^(((held&255)<<8)|(held>>8))
                    q(1,'set_input',port=1,buttons=hex(wire));advance(12);q(1,'set_input',port=1,buttons='0xffff')
                    try:wait(lambda:state()[2] in(7,8),60)
                    except RuntimeError:continue
                    print('KRYLL_NATIVE_MOUNT_ENTER',state(),flush=True)
                    try:wait(lambda:state()[2]==8,100);mounted=True;break
                    except RuntimeError:pass
                h0,h1=map(digest_rows,post());common=sorted(set(h0)&set(h1));match=bool(common and all(h0[t]==h1[t] for t in common))
                report=dict(scope='Actual original ammo grant and source platform contact. Fixture positions only at authored platform; no mode/stock/index writes. Native jump/direction must enter mode 7 then 8.',records=records,trials=trials,placements=shared(place),pickup=shared(pickup),final=state(),canonical_matches=common,canonical_match=match,ok=match and mounted)
                (here/'kryll-natural-mount.json').write_text(json.dumps(report,indent=2));print('KRYLL_NATURAL_MOUNT_RESULT',report,flush=True);return
            if opt.kryll_victory_fixture:
                assert level==13
                wait(lambda:readword(0x9f0011f0)>4,100)
                init=re.compile(r'BTJ_KRYLL_GUN_FIXTURE tick=(\d+) index=(\d+) ammo=5')
                dual=re.compile(r'BTJ_KRYLL_DUAL_FIXTURE tick=(\d+) index=(\d+) p1=(\d+) p2=(\d+)')
                collision=re.compile(r'BTJ_KRYLL_HIT_FIXTURE tick=(\d+) projectile=(\d+) joint=(\d+) target=(-?\d+)/(-?\d+)/(-?\d+) pre_hits=(\d+)')
                vote=re.compile(r'BTJ_BOSS_RESULT_READY tick=(\d+) choice=(\d+) mask=(\d+) admit=(\d+) p1edge=(\d+) p2held=(\d+)')
                def advance(n):
                    t=q(1,'netplay_status')['tick'];wait(lambda:q(1,'netplay_status')['tick']>=t+n,160)
                def source_state():
                    return [readword(0x80070b78),readword(0x8006e968),readword(0x80070e70),readword(0x80070c40),readword(0x80067c60),readword(0x9f001148),readword(0x800708a8),readword(0x9f001340)]
                # Complete the source Fire Djinn opener using P2's original
                # physical melee input; do not write encounter stage or enemy HP.
                djinn=re.compile(r'BTJ_KRYLL_DJINN_HIT tick=(\d+) index=(\d+) hits=(\d+)/(\d+)')
                opening=[];opening_placed=False
                for attempt in range(16):
                    st=[readword(a) for a in (0x8006e968,0x8007d81c,0x8007d828,0x8007d82c,0x9f001148)]
                    print('KRYLL_DJINN_BEFORE',attempt,st,flush=True)
                    if st[0]>0:break
                    if st[1]==0:
                        if opt.kryll_opening_save and not opening_placed:
                            # Positional placement on the original cannon
                            # approach ONLY, while ordinary source actor and
                            # collision remain active. Avoid retaining an
                            # actor in the already verified fatal fall path.
                            p=re.compile(r'BTJ_KRYLL_MOUNT_PLACE tick=(\d+) platform=(\d+) xyz=(-?\d+)/(-?\d+)/(-?\d+)')
                            q(1,'set_input',port=1,buttons='0xfff6')
                            try:wait(lambda:shared(p),60);opening_placed=True
                            except RuntimeError:pass
                            q(1,'set_input',port=1,buttons='0xffff')
                        advance(30);opening.append([st,[readword(a) for a in (0x8006e968,0x8007d81c,0x8007d828,0x8007d82c,0x9f001148)]]);continue
                    q(1,'set_input',port=1,buttons='0x7ffc');advance(16)
                    q(1,'set_input',port=1,buttons='0xffff');advance(18)
                    end=[readword(a) for a in (0x8006e968,0x8007d81c,0x8007d828,0x8007d82c,0x9f001148)]
                    opening.append([st,end]);print('KRYLL_DJINN_AFTER',attempt,end,flush=True)
                opening_pass=readword(0x8006e968)>0
                if not opening_pass:
                    h0,h1=map(digest_rows,post());common=sorted(set(h0)&set(h1));match=bool(common and all(h0[t]==h1[t] for t in common))
                    report=dict(scope='Original Fire Djinn contact, controlled P2 position and native pickaxe point, actual pad attack. Original tally and encounter stage not injected.',opening=opening,djinn=shared(djinn),canonical_matches=common,canonical_match=match,ok=False)
                    (here/'kryll-victory-fixture.json').write_text(json.dumps(report,indent=2));print('KRYLL_OPENING_RESULT',report,flush=True);return
                wait(lambda:readword(0x80070c40)!=0,150)
                if opt.kryll_opening_save:
                    if opening_placed:
                        wait(lambda:readword(0x9f001260)==0 and readword(0x9f001148) in (0,1,2),100)
                    # Stock coordinated save at actual authored phase 2,
                    # before any controlled cannon mode / reserve setup.
                    baseline=[q(i,'savestate_status') for i in(0,1)]
                    q(0,'savestate',op='save',slot=9)
                    def complete():
                        st=[q(i,'savestate_status')for i in(0,1)]
                        return st if all(x['generation']>y['generation'] and x['last_ok']==1 and x['last_op']=='save' and x['last_slot']==9 and x['pending']==0 for x,y in zip(st,baseline)) else None
                    wait(complete,120)
                    paths=[next((here/f'data{i}'/'solo-cards').rglob('*slot09.pst')) for i in (0,1)]
                    hashes=[hashlib.sha256(x.read_bytes()).hexdigest()for x in paths];assert hashes[0]==hashes[1]
                    targets=[re.findall(r'save slot=9 — staging @ sim=(\d+) \(target=(\d+)\)',t)for t in logs()]
                    assert all(targets) and targets[0][-1][1]==targets[1][-1][1]
                    receipt=dict(scope='Private actual original encounter phase 2, following three native Fire Djinn hits by P2. No cannon or stage writes.',level=13,first_source_controller='8001da5c',coordinated_stock_save_tick=int(targets[0][-1][1]),identical_save=True,save_sha256=hashes[0],save_bytes=paths[0].stat().st_size,native_save_relative_path=str(paths[0].relative_to(here/'data0'/'solo-cards')),state=source_state(),opening=opening,djinn=shared(djinn),approach_placed=opening_placed,ok=True)
                    shutil.copyfile(paths[0],here/'kryll-opening.pst');(here/'kryll-opening.json').write_text(json.dumps(receipt,indent=2))
                    print('KRYLL_OPENING_SAVED',receipt,flush=True);return
                q(1,'set_input',port=1,buttons='0xfffc');wait(lambda:shared(init),80);q(1,'set_input',port=1,buttons='0xffff');advance(6)
                q(0,'set_input',port=1,buttons='0xfffc');wait(lambda:shared(dual),80);q(0,'set_input',port=1,buttons='0xffff');advance(54)
                rows=[]
                for attempt in range(10):
                    st=source_state();print('KRYLL_VICTORY_BEFORE',attempt,st,flush=True)
                    if st[0]>=7:break
                    try:wait(lambda:readword(0x80070c40)!=0 and readword(0x80067c60)==8 and readword(0x9f001148)==8,120)
                    except RuntimeError:
                        print('KRYLL_NATIVE_OPERATORS_NOT_READY',source_state(),flush=True);break
                    # The stock boss has one common hit-recovery gate.
                    # Alternate seats so two otherwise valid projectiles
                    # do not spend a charge on the same recovery window.
                    seat=attempt%2
                    if not st[6+seat]:seat=1-seat
                    if not st[6+seat]:break
                    try:wait(lambda:readword(0x80070c18)!=0,100)
                    except RuntimeError:print('KRYLL_SOURCE_VULNERABILITY_NOT_READY',source_state(),flush=True);break
                    q(seat,'set_input',port=1,buttons='0x7ffc');advance(24)
                    q(seat,'set_input',port=1,buttons='0xffff');advance(18)
                    end=source_state();rows.append([st,end]);print('KRYLL_VICTORY_AFTER',attempt,end,flush=True)
                final=source_state();result=False;votes=[];next_state=None
                if final[0]>=7:
                    try:
                        wait(lambda:readword(0x80070e70)==2 and readword(0x80067aa0)==2 and readword(0x80067a90)==2,180)
                        result=True;print('KRYLL_NATIVE_RESULT',source_state(),flush=True)
                        q(1,'set_input',port=1,buttons='0xbfff');advance(12);q(1,'set_input',port=1,buttons='0xffff')
                        wait(lambda:any(x[1:4]==('2','2','0')for x in shared(vote)),80)
                        q(0,'set_input',port=1,buttons='0xbfff');advance(8);q(0,'set_input',port=1,buttons='0xffff')
                        votes=shared(vote)
                        try:wait(lambda:readword(0x9f0017fc)!=13,180)
                        except RuntimeError:pass
                        next_state=readword(0x9f0017fc)
                    except RuntimeError as err:print('KRYLL_RESULT_WAIT',str(err),flush=True)
                h0,h1=map(digest_rows,post());common=sorted(set(h0)&set(h1));match=bool(common and all(h0[t]==h1[t] for t in common))
                report=dict(scope='Controlled source cannon modes and stock, actual ordinary two-seat firing; only already allocated original projectiles placed at original live mesh collision points. Source hit counter, phase and result remain original; no direct hit/phase/outcome writes.',level=13,opening=opening,opening_pass=opening_pass,djinn=shared(djinn),raw_rows=rows,final=final,collision=shared(collision),result=result,votes=votes,next_level=next_state,canonical_matches=common,canonical_match=match,ok=match and final[0]>=7 and result and any(x[2:4]==('3','1')for x in votes))
                (here/'kryll-victory-fixture.json').write_text(json.dumps(report,indent=2));print('KRYLL_VICTORY_FIXTURE_RESULT',report,flush=True);return
            if opt.kryll_gun_fixture:
                assert level==13
                wait(lambda:readword(0x9f0011f0)>4,100)
                fixture=re.compile(r'BTJ_KRYLL_GUN_FIXTURE tick=(\d+) index=(\d+) ammo=5')
                gun=re.compile(r'BTJ_KRYLL_GUN_COMMIT tick=(\d+) ammo=(\d+)/(\d+) axis=(-?\d+)/(-?\d+) shot=(\d+) slot=(\d+) ok=(\d+)')
                q(1,'set_input',port=1,buttons='0xfffc')
                init=wait(lambda:shared(fixture),80)
                q(1,'set_input',port=1,buttons='0xffff')
                start=q(1,'netplay_status')['tick'];wait(lambda:q(1,'netplay_status')['tick']>=start+6,30)
                if opt.kryll_dual_fixture:
                    q(0,'set_input',port=1,buttons='0xfffc')
                    wait(lambda:shared(re.compile(r'BTJ_KRYLL_DUAL_FIXTURE tick=(\d+) index=(\d+) p1=(\d+) p2=(\d+)')),80)
                    q(0,'set_input',port=1,buttons='0xffff')
                    # The stock authored encounter temporarily disables controls
                    # when the cannon's source mounting sequence advances.
                    # Only press fire after BOTH source operators are live.
                    start=q(1,'netplay_status')['tick'];wait(lambda:q(1,'netplay_status')['tick']>=start+54,100)
                    wait(lambda:readword(0x80070c40)!=0 and readword(0x80067c60)==8 and readword(0x9f001148)==8,100)
                    for _ in range(2):
                        q(0,'set_input',port=1,buttons='0x7fff');q(1,'set_input',port=1,buttons='0x7fff')
                        start=q(1,'netplay_status')['tick'];wait(lambda:q(1,'netplay_status')['tick']>=start+8,40)
                        q(0,'set_input',port=1,buttons='0xffff');q(1,'set_input',port=1,buttons='0xffff')
                        start=q(1,'netplay_status')['tick'];wait(lambda:q(1,'netplay_status')['tick']>=start+12,40)
                    shots=[v for v in shared(gun) if v[5]=='1' and v[7]=='1']
                    h0,h1=map(digest_rows,post());common=sorted(set(h0)&set(h1));match=bool(common and all(h0[t]==h1[t] for t in common))
                    stock=[[readword(0x800708a8,4,i),readword(0x9f001340,4,i)]for i in(0,1)]
                    report=dict(scope='Controlled original cannon starting modes for both seats and distinct stock; two ordinary source fire presses each, shared factory, no natural mount or full fight claim.',shots=shots,stock=stock,canonical_match=match,canonical_matches=common,ok=match and stock==[[2,3],[2,3]] and len(shots)==2)
                    (here/'kryll-dual-fixture.json').write_text(json.dumps(report,indent=2));print('KRYLL_DUAL_FIXTURE_RESULT',report,flush=True);return
                for _ in range(3):
                    q(1,'set_input',port=1,buttons='0x7fff')
                    start=q(1,'netplay_status')['tick'];wait(lambda:q(1,'netplay_status')['tick']>=start+8,40)
                    q(1,'set_input',port=1,buttons='0xffff')
                    start=q(1,'netplay_status')['tick'];wait(lambda:q(1,'netplay_status')['tick']>=start+12,40)
                shots=[v for v in shared(gun) if v[5]=='1' and v[7]=='1']
                h0,h1=map(digest_rows,post());common=sorted(set(h0)&set(h1));match=bool(common and all(h0[t]==h1[t] for t in common))
                report=dict(scope='Controlled private starting state: original type-5 cannon, P2 gun operator mode, P1 four and P2 five ammo; all shots use ordinary P2 pad and original factory. No natural mounting, ammo pickup, boss hit or victory claim.',level=13,fixture=init,shot_rows=shots,all_gun_rows=shared(gun),canonical_matches=common,canonical_match=match,ammo_final=[[readword(0x800708a8,4,i),readword(0x9f001340,4,i)] for i in(0,1)],ok=len(shots)>=2 and match and all(readword(0x800708a8,4,i)==4 and readword(0x9f001340,4,i)==2 for i in(0,1)))
                (here/'kryll-gun-fixture.json').write_text(json.dumps(report,indent=2));print('KRYLL_GUN_FIXTURE_RESULT',report,flush=True);return
            if opt.boss_render_smoke:
                camera=re.compile(rf'BTJ_BOSS_CAMERA_NATIVE level={level} tick=(\d+) p1=(-?\d+)/(-?\d+)/(-?\d+) p2=(-?\d+)/(-?\d+)/(-?\d+) distance=(\d+) cycles=(\d+) restored=(\d+)')
                render=re.compile(rf'BTJ_BOSS_RENDER level={level} seat=(\d+) tick=(\d+) ok=(\d+) phase=(\d+) bodies=(\d+) body_delta=(\d+) submits=(\d+) packets=(\d+) rejected=(\d+) state=([0-9a-f]+)/([0-9a-f]+) host=(\d+)')
                wait(lambda:shared(camera),80)
                start=q(1,'netplay_status')['tick'];q(1,'set_input',port=1,buttons='0xffbf')
                wait(lambda:q(1,'netplay_status')['tick']>=start+80,120)
                q(1,'set_input',port=1,buttons='0xffff')
                post_logs=post();views=[render.findall(t)for t in post_logs]
                cams=shared(camera)
                good=[[v for v in rows if v[2:4]==('1','3') and int(v[4]) and int(v[5]) and int(v[6])==2 and int(v[7]) and v[8]=='0' and v[9]==v[10] and v[11]=='1']for rows in views]
                d0,d1=map(digest_rows,post_logs);samples=sorted(set(d0)&set(d1));matching=all(d0[t]==d1[t] for t in samples)
                stat=[];captures=[]
                for seat in (0,1):
                    stat.append(q(seat,'render_pass_stats'))
                    ring=q(seat,'present_image_ring_stats')
                    if ring.get('count',0):
                        path=here/f'boss-seat{seat}-present.png'
                        data=q(seat,'present_image_ring_get',sequence=ring['newest_sequence'],path=str(path))
                        captures.append(dict(seat=seat,capture=data,sha256=hashlib.sha256(path.read_bytes()).hexdigest()))
                report=dict(scope='Actual original native boss camera and current native ordering-table scene image, including source P2 model packets; no independent HUD or full fight claim.',level=level,camera_matched=len(cams),camera_independent_rows=sum(x[1:4]!=x[4:7] for x in cams),camera_examples=cams[:4]+cams[-4:],render_frames=[len(v)for v in views],render_valid=[len(v)for v in good],render_examples=[v[:2]+v[-2:]for v in good],canonical_samples=samples,canonical_match=matching,render_stats=stat,presented=captures,ok=len(samples)>=3 and matching and len(cams)>=8 and all(len(v)>=6 for v in good) and all(t.get('verify_mismatch',0)==0 for t in stat))
                (here/'boss-render-smoke.json').write_text(json.dumps(report,indent=2,sort_keys=True));print('BOSS_RENDER_SMOKE',report,flush=True);return
            if opt.boss_natural_wait:
                # Normal unified build, original retained source death state;
                # no fixture chord or health write. Living P1 continues.
                mask=0x9f001260;step=0x9f0011f0
                wait(lambda:[readword(mask,4,i)for i in(0,1)]==[2,2],90)
                before=[readword(step,4,i)for i in(0,1)];start=q(0,'netplay_status')['tick']
                q(0,'set_input',port=1,buttons='0xffef');wait(lambda:q(0,'netplay_status')['tick']>=start+60,120);q(0,'set_input',port=1,buttons='0xffff')
                after=[readword(step,4,i)for i in(0,1)];masks=[readword(mask,4,i)for i in(0,1)]
                h0,h1=map(digest_rows,post());common=sorted(set(h0)&set(h1));match=bool(common and all(h0[t]==h1[t]for t in common))
                report=dict(scope='Normal unified profile, authentic prior native-dead P2 state, original living P1 pad input; no fixture.',level=level,first_tick=start,last_tick=q(0,'netplay_status')['tick'],before_steps=before,after_steps=after,death_mask=masks,canonical_matches=common,ok=before==after and masks==[2,2] and match)
                (here/'boss-natural-wait.json').write_text(json.dumps(report,indent=2,sort_keys=True));print('BOSS_NATURAL_WAIT_RESULT',report,flush=True);return
            if opt.qualify_boss_lifecycle:
                # Separate fixture build drives actual source damage routine
                # through each player's pad. No debug writes to game state.
                hp_addr={12:0x8005a4fc,13:0x80067b94,14:0x8005c9cc}[level];mode_addr={12:0x8005a66c,13:0x80067c60,14:0x8005ca88}[level];fatal={12:13,13:19,14:19}[level]
                base=0x9f000000;mask=base+0x1260;steps=base+0x11f0;gen=base+0x1268
                dead=re.compile(rf'BTJ_BOSS_NATIVE_DEAD level={level} tick=(\d+) seat=(\d+) hp=(-?\d+) mode=(\d+) mask=(\d+)')
                hold=re.compile(rf'BTJ_BOSS_NATIVE_WAIT level={level} tick=(\d+) seat=0 mask=1 frame=(\d+)')
                admit=re.compile(rf'BTJ_BOSS_NATIVE_RETRY_ADMIT level={level} tick=(\d+) mask=3')
                retry=re.compile(rf'BTJ_BOSS_NATIVE_RETRY_DONE level={level} tick=(\d+) native_hp=(-?\d+) mode=(\d+) generation=(\d+)')
                qa=re.compile(rf'BTJ_BOSS_QA_DAMAGE level={level} tick=(\d+) seat=(\d+) source=([0-9a-f]+) hp=(-?\d+)/(-?\d+) mode=(\d+) cycles=(\d+)')
                def val(a):return [readword(a,4,i) for i in(0,1)]
                def tick():return q(0,'netplay_status')['tick']
                def setpad(seat,wire):q(seat,'set_input',port=1,buttons=wire)
                wait(lambda:min(val(steps))>=2,90);wait(lambda:min(val(hp_addr))>0,90)
                before=dict(tick=tick(),hp=val(hp_addr),mode=val(mode_addr),step=val(steps),mask=val(mask),generation=val(gen))
                initial_gen=max(before['generation']);fail=None;out={'before':before}
                try:
                    initial_mask=val(mask)
                    if initial_mask==[0,0]:
                        setpad(opt.boss_lifecycle_first_seat,'0xfffa')
                        wait(lambda:val(mask) in ([1,1],[2,2]),90)
                        setpad(opt.boss_lifecycle_first_seat,'0xffff')
                    first_mask=val(mask)[0];assert first_mask in (1,2)
                    first_seat=0 if first_mask==1 else 1;survivor=1-first_seat
                    if first_seat==0:wait(lambda:shared(hold) or max(val(gen))>initial_gen,120)
                    held_step=val(steps);held_tick=tick()
                    setpad(survivor,'0xffef')
                    wait(lambda:tick()>=held_tick+60 or max(val(gen))>initial_gen or val(mask)==[3,3],120)
                    setpad(survivor,'0xffff')
                    native_motion=[v for v in shared(motion) if held_tick<=int(v[1]) and v[3]!='0000' and v[-1]=='1' and (v[9]!='0'or v[10]!='0')]
                    alive=dict(tick=tick(),hp=val(hp_addr),mode=val(mode_addr),step=val(steps),mask=val(mask),wait_count=len(shared(hold)),survivor=survivor,native_motion=native_motion)
                    out['survivor']=alive
                    if first_seat==0:
                        assert shared(hold) and native_motion,'no original death-pose wait and live P2 movement'
                    else:
                        assert not [v for v in shared(motion) if int(v[1])>held_tick and (not shared(retry) or int(v[1])<int(shared(retry)[-1][0]))],'dead P2 advanced before original retry'
                    if max(val(gen))==initial_gen:
                        if val(mask)!=[3,3]:setpad(survivor,'0xfffa')
                        wait(lambda:val(mask)==[3,3] or max(val(gen))>initial_gen,120);setpad(survivor,'0xffff')
                    wait(lambda:max(val(gen))>initial_gen and val(mask)==[0,0] and min(val(steps))>0,160)
                    out['after_retry']=dict(tick=tick(),hp=val(hp_addr),mode=val(mode_addr),step=val(steps),mask=val(mask),generation=val(gen))
                except (RuntimeError,AssertionError,ValueError,OSError)as err:fail=str(err)
                finally:setpad(0,'0xffff');setpad(1,'0xffff')
                h0,h1=map(digest_rows,post());common=sorted(set(h0)&set(h1));match=bool(common and all(h0[t]==h1[t] for t in common))
                out.update(scope='Controlled native boss damage-call fixture; original source fatal/retry gate, ordinary input, no real combat-hit qualification.',level=level,dead=shared(dead),waits=shared(hold),admit=shared(admit),retry=shared(retry),damage=shared(qa),canonical_matched_samples=common,ok=fail is None and match,error=fail)
                (here/'boss-lifecycle.json').write_text(json.dumps(out,indent=2,sort_keys=True));print('BOSS_LIFECYCLE_RESULT',out,flush=True);return
            if opt.qualify_boss_movement:
                # The actual original controller's first invocation can
                # precede intro completion. Wait for the scoped native
                # controller+motion to execute successfully, not mere load.
                assert level in (13,14)
                last_poll=0.0;observations=[]
                gp=0x800678f0 if level==13 else 0x8005c728
                state=gp+(0x2b8 if level==13 else 0x2b4)
                mode=gp+(0x370 if level==13 else 0x360)
                enabled=0x80070c40 if level==13 else 0x80065e4c
                def ready_motion():
                    nonlocal last_poll
                    rows=[x for x in shared(motion)if x[0]==str(level) and x[-1]=='1']
                    if rows:return rows
                    if time.monotonic()-last_poll>=4:
                        last_poll=time.monotonic()
                        obs=dict(ticks=[q(i,'netplay_status')['tick']for i in (0,1)],state=[readword(state,4,i)for i in (0,1)],mode=[readword(mode,4,i)for i in (0,1)],hp=[readword(gp+0x2a4,4,i)for i in (0,1)],input_enabled=[readword(enabled,4,i)for i in (0,1)],retry=[readword(gp+0x2a8,4,i)for i in (0,1)])
                        observations.append(obs);print('BOSS_ACTUAL_WAIT',level,obs,flush=True)
                        (here/'boss-movement-observations.json').write_text(json.dumps(observations,indent=2))
                    return None
                try:initial=wait(ready_motion,220)[0]
                except RuntimeError as err:
                    r=dict(level=level,scope='Actual source boss loaded; isolated original controller/motion not qualified',source_controller=first,observations=observations,rows=shared(motion),ok=False,error=str(err))
                    (here/'boss-all-motion.json').write_text(json.dumps(r,indent=2));print('BOSS_ALL_MOTION_TIMEOUT',r,flush=True);return
                actions=[]
                route=[('back','0xffbf',60),('left','0xff7f',42),('neutral','0xffff',24)] if opt.boss_reverse_route else [('forward','0xffef',60),('right','0xffdf',42),('neutral','0xffff',24)]
                for name,mask,n in route:
                    tick=q(1,'netplay_status')['tick'];q(1,'set_input',port=1,buttons=mask)
                    wait(lambda:q(1,'netplay_status')['tick']>=tick+n,120)
                    actions.append((name,tick,q(1,'netplay_status')['tick']))
                aa=shared(motion);passed=[v for v in aa if v[0]==str(level) and v[-1]=='1']
                moved=[v for v in passed if v[3]!='0000' and (v[9]!='0'or v[10]!='0')]
                h0,h1=map(digest_rows,post());common=sorted(set(h0)&set(h1));assert common and all(h0[t]==h1[t] for t in common)
                world=re.compile(rf'BTJ_BOSS_NATIVE_WORLD level={level} tick=(\d+) step=(\d+) input=([0-9a-f]+) before=(-?\d+)/(-?\d+)/(-?\d+) after=(-?\d+)/(-?\d+)/(-?\d+) p1_unchanged=(\d+) valid=(\d+)')
                world_rows=shared(world);world_moves=[v for v in world_rows if v[2]!='0000' and (v[3]!=v[6] or v[5]!=v[8]) and v[9:11]==('1','1')]
                r=dict(scope='Actual original stock boss constructor and native independent P2 controller/motion; no battle, shared effects or independent view qualification.',level=level,source_controller=first,initial=initial,actions=actions,valid_count=len(passed),move_count=len(moved),motion_rows=aa,world_rows=world_rows,world_move_count=len(world_moves),canonical_matched_samples=common,ok=len(passed)>=8 and len(moved)>=3 and len(world_moves)>=3 and all(abs(int(v[i]))<32768 for v in world_rows for i in (4,7)))
                (here/'boss-all-motion.json').write_text(json.dumps(r,indent=2,sort_keys=True));print('BOSS_ALL_MOTION_RESULT',r,flush=True)
                if opt.retain_boss and r['ok']:
                    baseline=[q(i,'savestate_status')for i in (0,1)]
                    q(0,'savestate',op='save',slot=9)
                    def both_saved():
                        status=[q(i,'savestate_status')for i in (0,1)]
                        return status if all(x['generation']>y['generation'] and x['last_ok']==1 and x['last_op']=='save' and x['last_slot']==9 and x['pending']==0 for x,y in zip(status,baseline))else None
                    wait(both_saved,120)
                    paths=[list((here/f'data{i}'/'solo-cards').rglob('*slot09.pst'))for i in (0,1)]
                    assert all(len(p)==1 for p in paths)
                    hashes=[hashlib.sha256(p[0].read_bytes()).hexdigest()for p in paths];assert hashes[0]==hashes[1]
                    targets=[re.findall(r'save slot=9 — staging @ sim=(\d+) \(target=(\d+)\)',t)for t in logs()]
                    assert all(targets)and targets[0][-1][1]==targets[1][-1][1]
                    receipt=dict(scope='Authentic stock isolated native boss motion state; no full battle qualification.',level=level,first_source_controller=first,constructor=prior.get('next_constructor'),coordinated_stock_save_tick=int(targets[0][-1][1]),identical_save=True,save_sha256=hashes[0],save_bytes=paths[0][0].stat().st_size,native_save_relative_path=str(paths[0][0].relative_to(here/'data0'/'solo-cards')),ok=True)
                    shutil.copyfile(paths[0][0],here/'retained-boss-motion.pst')
                    (here/'retained-boss-motion.json').write_text(json.dumps(receipt,indent=2,sort_keys=True));print('BOSS_NATIVE_MOTION_SAVE',receipt,flush=True)
                return
            if opt.require_boss_victory:
                assert level==12 and prior.get('phase')==5 and prior.get('count')==4
                gate=re.compile(r'BTJ_BOSS_CHAIN_GATE tick=(\d+) mask=(\d+) admit=(\d+) radius_dist=(\d+)')
                ready_chain=re.compile(r'BTJ_BOSS_CHAIN_READY tick=(\d+) seat=1 native_state=16')
                chain_commit=re.compile(r'BTJ_BOSS_CHAIN_COMMIT tick=(\d+) native_state=16')
                if prior.get('chain_commit')==1 and prior.get('result_open')==1:
                    # Cold restore the genuine native results checkpoint,
                    # not a reconstructed phase/animation/state.
                    assert [readword(0x9f001224,4,i)for i in(0,1)]==[1,1]
                    assert [readword(0x8005a268+0x1c0,4,i)for i in(0,1)]==[1,1]
                    commit='retained'
                else:
                    # Two independent native contacts with the original chain,
                    # using controlled coordinates only in the QA build.
                    wait(lambda:shared(motion),120)
                    if opt.boss_survivor_first_dead is not None:
                        deadseat=opt.boss_survivor_first_dead;survivor=1-deadseat
                        # Existing source exact damage-call fixture; distinct
                        # chord from native source chain placement.
                        q(deadseat,'set_input',port=1,buttons='0xfff6')
                        wait(lambda:[readword(0x9f001260,4,i)for i in(0,1)]==[1<<deadseat]*2,90)
                        q(deadseat,'set_input',port=1,buttons='0xffff')
                        q(survivor,'set_input',port=1,buttons='0xfff9')
                        print('ORIGINAL_BOSS_SURVIVOR',survivor,'dead',deadseat,flush=True)
                        if survivor==1:wait(lambda:shared(ready_chain),120)
                        blocked='dead-seat-no-contact-required'
                    elif opt.boss_p2_first:
                        q(1,'set_input',port=1,buttons='0xfff9')
                        wait(lambda:shared(ready_chain),120)
                        q(1,'set_input',port=1,buttons='0xffff')
                        blocked=wait(lambda:[v for v in shared(gate)if v[1:3]==('2','0')],120)[0]
                        q(0,'set_input',port=1,buttons='0xfff9')
                    else:
                        q(0,'set_input',port=1,buttons='0xfff9')
                        blocked=wait(lambda:[v for v in shared(gate)if v[1:3]==('1','0')],120)[0]
                        q(1,'set_input',port=1,buttons='0xfff9')
                        wait(lambda:shared(ready_chain),120)
                    print('ORIGINAL_CHAIN_ONE_BLOCKED',blocked,flush=True)
                    commit=wait(lambda:shared(chain_commit),120)[0]
                    q(0,'set_input',port=1,buttons='0xffff');q(1,'set_input',port=1,buttons='0xffff')
                    print('ORIGINAL_CHAIN_BOTH_ADMITTED',commit,flush=True)
                result=re.compile(r'BTJ_BOSS_RESULT_READY tick=(\d+) choice=(\d+) mask=(\d+) admit=(\d+) p1edge=(\d+) p2held=(\d+)')
                if commit!='retained':wait(lambda:shared(result),180)
                if opt.boss_retain_result:
                    baseline=[q(i,'savestate_status')for i in(0,1)]
                    q(0,'savestate',op='save',slot=9)
                    def both_saved_at_result():
                        status=[q(i,'savestate_status')for i in(0,1)]
                        return status if all(x['generation']>y['generation'] and x['last_ok']==1 and x['last_op']=='save' and x['last_slot']==9 and x['pending']==0 for x,y in zip(status,baseline))else None
                    wait(both_saved_at_result,120)
                    paths=[list((here/f'data{i}'/'solo-cards').rglob('*slot09.pst'))for i in(0,1)]
                    assert all(len(p)==1 for p in paths)
                    hashes=[hashlib.sha256(p[0].read_bytes()).hexdigest()for p in paths];assert hashes[0]==hashes[1]
                    targets=[re.findall(r'save slot=9 — staging @ sim=(\d+) \(target=(\d+)\)',t)for t in logs()]
                    assert all(targets)and targets[0][-1][1]==targets[1][-1][1]
                    save_receipt={'scope':'Actual stock Gladiator checkpoint at original victory results, before either confirmation.','level':level,'first_source_controller':prior['first_source_controller'],'coordinated_stock_save_tick':int(targets[0][-1][1]),'identical_save':True,'save_sha256':hashes[0],'save_bytes':paths[0][0].stat().st_size,'native_save_relative_path':str(paths[0][0].relative_to(here/'data0'/'solo-cards')),'phase':readword(0x8005a268+0x138),'count':readword(0x8005a268+0x168),'chain_commit':readword(0x9f001224),'result_open':readword(0x8005a268+0x1c0),'ok':True}
                    shutil.copyfile(paths[0][0],here/'retained-boss-result.pst')
                    (here/'retained-boss-result.json').write_text(json.dumps(save_receipt,indent=2,sort_keys=True));print('ORIGINAL_BOSS_RESULT_SAVE',save_receipt,flush=True)
                q(0,'set_input',port=1,buttons='0xbfff')
                one=wait(lambda:[v for v in shared(result)if v[2:4]==('1','0')],120)[0]
                q(0,'set_input',port=1,buttons='0xffff')
                wait(lambda:q(0,'netplay_status')['tick']>=int(one[0])+24,120)
                assert [readword(0x8005a268+0x1c0,4,i)for i in(0,1)]==[1,1]
                q(1,'set_input',port=1,buttons='0xbfff')
                both=wait(lambda:[v for v in shared(result)if v[2:4]==('3','1')],120)[0]
                q(1,'set_input',port=1,buttons='0xffff')
                print('ORIGINAL_BOSS_RESULT_BOTH',one,both,flush=True)
                if opt.boss_result_only:
                    t=int(both[0]);wait(lambda:q(0,'netplay_status')['tick']>=t+9,90)
                    h0,h1=map(digest_rows,post());common=sorted(set(h0)&set(h1));assert common and all(h0[t]==h1[t] for t in common)
                    statuses=[q(i,'netplay_status')for i in(0,1)]
                    assert all(v['active']and not v['desync']for v in statuses)
                    report={'scope':'Cold stock victory result restore; no placement fixture required. Actual original two-seat confirmation gate, no following-stage claim.','chain_commit':commit,'death_mask':[readword(0x9f001260,4,i)for i in(0,1)],'p1_result':one,'p2_result':both,'canonical_matched_samples':common,'netplay_status':statuses,'ok':True}
                    (here/'boss-result-only-receipt.json').write_text(json.dumps(report,indent=2,sort_keys=True));return
                ctor=re.compile(r'BTJ_CAMPAIGN_CONSTRUCTOR level=(\d+) previous=(\d+) generation=(\d+) carry=(\d+) root=([0-9a-f]+)')
                if opt.boss_skip_movie:
                    # Optional genuine original skip input after the result
                    # has already been accepted by both seats. No scene write.
                    for _ in range(3):
                        if any(v[0]=='5' and v[1]=='12' for v in shared(ctor)):break
                        q(0,'set_input',port=1,buttons='0xfff7')
                        t=q(0,'netplay_status')['tick']
                        wait(lambda:q(0,'netplay_status')['tick']>=t+18,90)
                        q(0,'set_input',port=1,buttons='0xffff')
                        t=q(0,'netplay_status')['tick']
                        wait(lambda:q(0,'netplay_status')['tick']>=t+18,90)
                progress=[];last_poll=0.0
                def next_or_observe():
                    nonlocal last_poll
                    found=[v for v in shared(ctor)if v[0]=='5' and v[1]=='12']
                    if found:return found
                    if time.monotonic()-last_poll>=10:
                        last_poll=time.monotonic()
                        statuses=[q(i,'netplay_status')for i in(0,1)]
                        media=[q(i,'fmv_state')for i in(0,1)]
                        observation={'ticks':[v['tick']for v in statuses],'stalls':[v['stall']for v in statuses],
                            'desync':[v['desync']for v in statuses],'mdec_decodes':[v['mdec_decode_count']for v in media],
                            'xa':[v['xa_stream_active']for v in media],'cd_irqs':[v['cd_irq_delivered']for v in media]}
                        progress.append(observation)
                        print('ORIGINAL_MOVIE_PROGRESS',observation,flush=True)
                        (here/'boss-movie-progress.json').write_text(json.dumps(progress,indent=2))
                    return None
                try:next_actor=wait(next_or_observe,600)[0]
                except RuntimeError:
                    st=[q(i,'netplay_status')for i in(0,1)]
                    regs=[q(i,'get_registers')for i in(0,1)]
                    report={'scope':'Original two-seat Gladiator chain and result confirmed; next constructor not observed.','chain_gate_rows':shared(gate),'chain_commit':commit,'death_mask':[readword(0x9f001260,4,i)for i in(0,1)],'p1_result':one,'p2_result':both,'netplay_status':st,'pc_gp':[(r['pc'],r['gpr'][28])for r in regs],'movie_progress':progress,'ok':False}
                    (here/'boss-victory-receipt.json').write_text(json.dumps(report,indent=2,sort_keys=True));print('BOSS_HANDOFF_NOT_OBSERVED',report,flush=True);return
                boot=re.compile(r'BTJ_CAMPAIGN_BOOTSTRAP level=5 tick=(\d+) p2=(-?\d+)/(-?\d+)/(-?\d+) hp=(\d+) lives=(\d+)')
                assert next_actor[3]=='1',next_actor
                # Preserve the real next source overlay before trying any
                # later control/renderer checks, so a failed assertion does
                # not force another whole movie playback.
                if opt.save_next_stage:
                    gp=0x8008ba70
                    stage_source=wait(lambda:all(q(i,'get_registers')['gpr'][28].lower()==hex(gp)for i in(0,1)),90)
                    baseline=[q(i,'savestate_status')for i in(0,1)]
                    q(0,'savestate',op='save',slot=9)
                    def both_constructor_saved():
                        status=[q(i,'savestate_status')for i in(0,1)]
                        return status if all(x['generation']>y['generation'] and x['last_ok']==1 and x['last_op']=='save' and x['last_slot']==9 and x['pending']==0 for x,y in zip(status,baseline))else None
                    wait(both_constructor_saved,120)
                    paths=[list((here/f'data{i}'/'solo-cards').rglob('*slot09.pst'))for i in(0,1)]
                    assert all(len(p)==1 for p in paths)
                    hashes=[hashlib.sha256(p[0].read_bytes()).hexdigest()for p in paths];assert hashes[0]==hashes[1]
                    targets=[re.findall(r'save slot=9 — staging @ sim=(\d+) \(target=(\d+)\)',t)for t in logs()]
                    assert all(targets)and targets[0][-1][1]==targets[1][-1][1]
                    receipt={'scope':'Actual stock next stage constructor checkpoint, before gameplay qualification.','level':5,'next_constructor':next_actor,'coordinated_stock_save_tick':int(targets[0][-1][1]),'identical_save':True,'save_sha256':hashes[0],'save_bytes':paths[0][0].stat().st_size,'native_save_relative_path':str(paths[0][0].relative_to(here/'data0'/'solo-cards')),'ok':True}
                    shutil.copyfile(paths[0][0],here/'retained-next-constructor.pst')
                    (here/'retained-next-constructor.json').write_text(json.dumps(receipt,indent=2,sort_keys=True));print('ORIGINAL_NEXT_CONSTRUCTOR_SAVE',receipt,flush=True)
                def stage_observe():
                    rows=shared(boot)
                    if rows:return rows
                    return None
                try:booted=wait(stage_observe,180)[0]
                except RuntimeError:
                    gp=0x8008ba70
                    fields=[gp+x for x in (0x7b8,0x250,0x2b4,0x274)]+[0x9f00007c]
                    obs={'scope':'Real next stage constructor observed, original gameplay bootstrap not qualified.','next_original_actor':next_actor,'stage_fields':[[readword(x,4,i)for x in fields]for i in(0,1)],'registers':[(q(i,'get_registers')['pc'],q(i,'get_registers')['gpr'][28])for i in(0,1)],'ok':False}
                    (here/'boss-victory-receipt.json').write_text(json.dumps(obs,indent=2,sort_keys=True));print('ORIGINAL_NEXT_STAGE_BOOTSTRAP_NOT_OBSERVED',obs,flush=True);return
                q(1,'set_input',port=1,buttons='0xffef')
                start=q(1,'netplay_status')['tick'];wait(lambda:q(1,'netplay_status')['tick']>=start+60,120)
                q(1,'set_input',port=1,buttons='0xffff')
                rows=[NATIVE_PERSIST_PATTERN.findall(t)for t in post()]
                paired=[v for v in rows[0]if v in rows[1] and int(v[0])>=int(booted[0])]
                moved=[v for v in paired if v[-1]=='1' and max(abs(int(v[6])-int(booted[1])),abs(int(v[7])-int(booted[3])))>=180]
                assert moved,'P2 original movement not observed on Level05'
                render=re.compile(r'BTJ_CAMPAIGN_RENDER level=5 seat=(\d+) tick=(\d+) ok=(\d+) phase=(\d+) terrain=(\d+) regions=(\d+) world=(\d+) bodies=(\d+) hud=(\d+) state=([0-9a-f]+)/([0-9a-f]+) host=(\d+)')
                views=[render.findall(t)for t in post()]
                if not opt.boss_software:assert all(len(v)>=3 and all(x[2:4]==('1','7') and x[9]==x[10] and x[11]=='1' for x in v)for v in views)
                h0,h1=map(digest_rows,post());common=sorted(set(h0)&set(h1));assert common and all(h0[t]==h1[t] for t in common)
                report={'scope':'Actual stock Gladiator checkpoint, original chain contacts, original victory animation/result branch and original next-stage loader; controlled chain coordinates only.','level':level,'chain_gate_rows':shared(gate),'chain_ready':shared(ready_chain),'chain_commit':commit,'death_mask':[readword(0x9f001260,4,i)for i in(0,1)],'p1_result':one,'p2_result':both,'next_original_actor':next_actor,'next_bootstrap':booted,'canonical_matched_samples':common,'movie_progress':progress,'next_actor_paired_rows':len(paired),'next_actor_moved':moved[-1],'next_render_frames_per_seat':[len(v)for v in views],'ok':True}
                if opt.save_next_stage:
                    baseline=[q(i,'savestate_status')for i in(0,1)]
                    q(0,'savestate',op='save',slot=9)
                    def both_saved():
                        status=[q(i,'savestate_status')for i in(0,1)]
                        return status if all(x['generation']>y['generation'] and x['last_ok']==1 and x['last_op']=='save' and x['last_slot']==9 and x['pending']==0 for x,y in zip(status,baseline))else None
                    wait(both_saved,120)
                    paths=[list((here/f'data{i}'/'solo-cards').rglob('*slot09.pst'))for i in(0,1)]
                    assert all(len(p)==1 for p in paths)
                    hashes=[hashlib.sha256(p[0].read_bytes()).hexdigest()for p in paths];assert hashes[0]==hashes[1]
                    targets=[re.findall(r'save slot=9 — staging @ sim=(\d+) \(target=(\d+)\)',t)for t in logs()]
                    assert all(targets)and targets[0][-1][1]==targets[1][-1][1]
                    target=int(targets[0][-1][1])
                    rr=[NATIVE_PERSIST_PATTERN.findall(t)for t in logs()];last=[next(v for v in reversed(r) if int(v[0])<target)for r in rr];assert last[0]==last[1]
                    save_receipt={'scope':'Actual stock coordinated Level05 checkpoint after original Gladiator victory and both result confirmations.','coordinated_stock_save_tick':target,'identical_save':True,'save_sha256':hashes[0],'save_bytes':paths[0][0].stat().st_size,'native_save_relative_path':str(paths[0][0].relative_to(here/'data0'/'solo-cards')),'native_actor_saved_step':int(last[0][1]),'native_actor_saved_xy_hp':list(positions(last[0])),'level':5,'ok':True}
                    (here/'next-stage-save-receipt.json').write_text(json.dumps(save_receipt,indent=2,sort_keys=True));report['next_stage_save']=save_receipt
                (here/'boss-victory-receipt.json').write_text(json.dumps(report,indent=2,sort_keys=True));print('BOSS_ORIGINAL_VICTORY',report,flush=True)
                return
            elif opt.require_boss_final:
                assert prior.get('phase')==5 and prior.get('count')==4
                # The native final check uses actual animated geometry,
                # not an idle-state gate. Keep the authentic own animation.
                wait(lambda:shared(motion),120)
                q(1,'set_input',port=1,buttons='0xfffa')
                place_final=re.compile(r'BTJ_BOSS_FINAL_PLACE tick=(\d+) reference=(-?\d+)/(-?\d+)/(-?\d+) dy=(-?\d+)')
                wait(lambda:shared(place_final),120)
                final_commit=re.compile(r'BTJ_BOSS_FINAL_COMMIT tick=(\d+) seat=(\d+) state=(\d+) frame=(\d+) bossstate=7 p1state=(\d+) p1frame=(\d+)')
                witness=wait(lambda:shared(final_commit),180)
                q(1,'set_input',port=1,buttons='0xffff')
                print('ORIGINAL_BOSS_FINAL_COMMIT',witness,flush=True)
                start=q(0,'netplay_status')['tick'];wait(lambda:q(0,'netplay_status')['tick']>=start+180,150)
            elif opt.require_boss_valve:
                optptr=readword(0x8005a268+0xc);action_mask=readword(optptr+0x1aa,2)
                wire=((action_mask&0xff)<<8)|((action_mask>>8)&0xff)
                print('BOSS_ORIGINAL_ACTION_MASK',hex(action_mask),hex(wire),flush=True)
                def drive(mask,duration):
                    begin=q(1,'netplay_status')['tick'];q(1,'set_input',port=1,buttons=hex(mask))
                    wait(lambda:q(1,'netplay_status')['tick']>=begin+duration,120)
                q(1,'set_input',port=1,buttons='0xffef')
                wait(lambda:shared(motion),120)
                for phase in range(1,5 if opt.all_boss_valves else 2):
                    if phase>1:
                        # Wait for the acting character's actual source animation
                        # to release its action state; never inject idle/state.
                        def ready_actor():
                            rows=shared(motion)
                            return rows and int(rows[-1][5]) in (0,1,9)
                        wait(ready_actor,120)
                    q(1,'set_input',port=1,buttons='0xfffa')
                    placement=re.compile(rf'BTJ_BOSS_VALVE_PLACE tick=(\d+) phase={phase} slot=(\d+) xyz=(-?\d+)/(-?\d+)/(-?\d+)')
                    wait(lambda:shared(placement),120)
                    drive(0xffff,12);q(1,'set_input',port=1,buttons=hex(0xffff^wire))
                    commit_gate=re.compile(rf'BTJ_BOSS_VALVE_COMMIT tick=(\d+) phase={phase}/{phase+1}.* ok=1')
                    wait(lambda:shared(commit_gate),120)
                    q(1,'set_input',port=1,buttons='0xffff')
                    drive(0xffff,24)
                if opt.retain_boss_after_valves:
                    # Stock coordinated save, after four actual native world
                    # transitions, while original boss overlay is resident.
                    assert opt.all_boss_valves
                    baseline=[q(i,'savestate_status')for i in(0,1)]
                    q(0,'savestate',op='save',slot=9)
                    def both_saved():
                        status=[q(i,'savestate_status')for i in(0,1)]
                        return status if all(x['generation']>y['generation'] and x['last_ok']==1 and x['last_op']=='save' and x['last_slot']==9 and x['pending']==0 for x,y in zip(status,baseline))else None
                    wait(both_saved,120)
                    paths=[list((here/f'data{i}'/'solo-cards').rglob('*slot09.pst'))for i in(0,1)]
                    assert all(len(p)==1 for p in paths)
                    hashes=[hashlib.sha256(p[0].read_bytes()).hexdigest()for p in paths];assert hashes[0]==hashes[1]
                    targets=[re.findall(r'save slot=9 — staging @ sim=(\d+) \(target=(\d+)\)',t)for t in logs()]
                    assert all(targets)and targets[0][-1][1]==targets[1][-1][1]
                    save_receipt={'scope':'Actual stock coordinated boss checkpoint after all four native shared valve transitions; development only.','level':level,'first_source_controller':prior['first_source_controller'],'coordinated_stock_save_tick':int(targets[0][-1][1]),'identical_save':True,'save_sha256':hashes[0],'save_bytes':paths[0][0].stat().st_size,'native_save_relative_path':str(paths[0][0].relative_to(here/'data0'/'solo-cards')),'phase':readword(0x8005a268+0x138),'count':readword(0x8005a268+0x168),'ok':True}
                    (here/'boss-finish-save-receipt.json').write_text(json.dumps(save_receipt,indent=2,sort_keys=True));print('ORIGINAL_BOSS_FINISH_SAVE',save_receipt,flush=True)
                drive(0xffff,30)
            elif opt.require_boss_contact:
                # Genuine source directions only: move away first to retain P1
                # as the closer target, then advance across the arena.
                for mask,duration in [('0xffbf',42),('0xffef',120),('0xffdf',75),('0xffef',45),('0xffff',30)]:
                    begin=q(1,'netplay_status')['tick'];q(1,'set_input',port=1,buttons=mask)
                    wait(lambda:q(1,'netplay_status')['tick']>=begin+duration,180)
            else:
                q(1,'set_input',port=1,buttons='0xffef')
                wait(lambda:q(1,'netplay_status')['tick']>=start+144,140)
                q(1,'set_input',port=1,buttons='0xffff')
                wait(lambda:q(1,'netplay_status')['tick']>=start+165,100)
            ee=shared(entry);aa=shared(motion)
            h0,h1=map(digest_rows,post());common=sorted(set(h0)&set(h1));assert common and all(h0[t]==h1[t] for t in common)
            passed=[x for x in aa if x[-1]=='1'];moved=[x for x in passed if x[3]!='0000' and (x[9]!='0'or x[10]!='0')]
            report={'scope':'Cold stock coordinated boss checkpoint restore followed by independent actual P2 input in original motion diagnostic scope; no shared fight or independent view claim.','level':level,'source_controller_restored':first,'source_entries_matched':len(ee),'boss_motion_rows':aa,'valid_count':len(passed),'move_count':len(moved),'canonical_matched_samples':common,'ok':True,'motion_passed':len(passed)>=8 and len(moved)>=3}
            if opt.require_boss_target:
                target=re.compile(r'BTJ_BOSS_TARGET tick=(\d+) seat=(\d+) boss=(-?\d+)/(-?\d+) p1=(-?\d+)/(-?\d+) p2=(-?\d+)/(-?\d+) distance=(\d+) angle=(\d+) expected=(\d+)')
                secondary=re.compile(r'BTJ_BOSS_SECONDARY_TARGET tick=(\d+) seat=(\d+) angle=(\d+)')
                rows=shared(target);sec=shared(secondary)
                okrows=[x for x in rows if x[8]==x[10] and 0<=int(x[9])<=4095]
                seats=sorted({int(x[1])for x in okrows})
                report.update(boss_target_rows=rows,boss_target_matching_native_distance=len(okrows),boss_target_seats=seats,boss_secondary_target_rows=sec,
                              boss_target_passed=bool(rows)and len(okrows)==len(rows)and 1 in seats)
                print('BOSS_TARGET_RESULT',len(rows),len(okrows),seats,'secondary',len(sec),flush=True)
            if opt.require_boss_contact or opt.require_boss_final:
                contact=re.compile(r'BTJ_BOSS_CONTACT tick=(\d+) step=(\d+) called=(\d+) hp=(-?\d+)/(-?\d+)/(-?\d+) p1hp=(-?\d+) cycles=(\d+) charged=(\d+) restored=(\d+) valid=(\d+)')
                cr=shared(contact);actual=[x for x in cr if x[2]=='1' and x[-1]=='1']
                hits=[x for x in actual if int(x[5])<int(x[4]) or int(x[4])<int(x[3])]
                report.update(boss_contact_rows=cr,boss_contact_valid=len(actual),boss_contact_damage_rows=hits,
                              boss_contact_passed=bool(actual),boss_contact_damage_observed=bool(hits))
                print('BOSS_CONTACT_RESULT',len(cr),len(actual),'damage',len(hits),flush=True)
            if opt.require_boss_final:
                final_gate=re.compile(r'BTJ_BOSS_FINAL_GATE tick=(\d+) seat=(\d+) native=(\d+) expected=(\d+) threshold=(\d+) p1=(-?\d+)/(-?\d+)/(-?\d+) p2=(-?\d+)/(-?\d+)/(-?\d+) reference=(-?\d+)/(-?\d+)/(-?\d+)')
                gates=shared(final_gate);commits=shared(final_commit)
                report.update(boss_final_gates=gates,boss_final_commits=commits,
                    boss_final_passed=bool(commits)and any(x[1]=='1' and x[2]==x[3] and int(x[2])<=int(x[4])for x in gates) and any(x[1]=='1' and x[2]=='14' and x[4]!='14'for x in commits))
            if opt.require_boss_valve:
                place=re.compile(r'BTJ_BOSS_VALVE_PLACE tick=(\d+) phase=(\d+) slot=(\d+) xyz=(-?\d+)/(-?\d+)/(-?\d+)')
                valve=re.compile(r'BTJ_BOSS_VALVE_PROBE tick=(\d+) phase=(\d+)/(\d+) action=(\d+) tile=(\d+)/(\d+) phasecode=(\d+) last=(\d+) valid=(\d+)')
                vr=shared(valve);pp=shared(place)
                advancement=[x for x in vr if int(x[2])==int(x[1])+1 and x[-1]=='1']
                commit=re.compile(r'BTJ_BOSS_VALVE_COMMIT tick=(\d+) phase=(\d+)/(\d+) valve_count=(\d+) p1hp=(\d+)/(\d+) p1=(-?\d+)/(-?\d+)/(-?\d+)/(-?\d+) body=(\d+) blocked=(\d+)/(\d+) charged=(\d+) cycles=(\d+) ok=(\d+)')
                commits=shared(commit)
                passed_commit=[x for x in commits if x[-1]=='1' and int(x[2])==int(x[1])+1 and x[3]==x[1] and x[4]==x[5] and x[6:8]==x[8:10]]
                phase_live=[int.from_bytes(bytes.fromhex(q(i,'read_ram',addr=hex(0x8005a268+0x138),len=4)['hex']),'little') for i in(0,1)]
                report.update(boss_valve_placements=pp,boss_valve_rows=vr,boss_valve_preview_advances=advancement,boss_valve_commits=commits,boss_valve_passed=bool(passed_commit)and phase_live==[int(passed_commit[-1][2])]*2,boss_valve_live_phase=phase_live)
                print('BOSS_VALVE_RESULT',len(pp),len(vr),'native phase preview',len(advancement),'shared commits',len(passed_commit),'live',phase_live,flush=True)
            (here/'boss-resume-receipt.json').write_text(json.dumps(report,indent=2,sort_keys=True));print('BOSS_NATIVE_RESUME_RESULT',len(passed),len(moved),len(common),flush=True)
            if opt.observe_boss_finish:
                observations=[];ctor=re.compile(r'BTJ_CAMPAIGN_CONSTRUCTOR level=(\d+) previous=(\d+) generation=(\d+) carry=(\d+) root=([0-9a-f]+)')
                for _ in range(12):
                    start=q(0,'netplay_status')['tick'];wait(lambda:q(0,'netplay_status')['tick']>=start+60,120)
                    new=[x for x in shared(ctor)if x[1]==str(level)and x[0]!=str(level)]
                    if new:
                        observations.append({'next_original_actor':new[0]});break
                    regs=q(0,'get_registers')
                    vals=[readword(0x8005a268+x)for x in(0x138,0x168,0x1bc,0x1c0,0x1c4,0x404,0x34c)]
                    observations.append({'tick':q(0,'netplay_status')['tick'],'gp':regs['gpr'][28],'phase_count_mode_status_choice_playerstate_bossstate':vals})
                    print('ORIGINAL_BOSS_FINISH_OBSERVATION',observations[-1],flush=True)
                report['boss_finish_observations']=observations
                (here/'boss-resume-receipt.json').write_text(json.dumps(report,indent=2,sort_keys=True))
            return
        def resumed():
            rr=[NATIVE_PERSIST_PATTERN.findall(x) for x in logs()]
            cand=[v for v in rr[0] if v in rr[1] and expected_step<=int(v[1])<=expected_step+6 and positions(v)[2]==expected_actor[2] and max(abs(positions(v)[j]-expected_actor[j]) for j in (0,1))<=180]
            if not cand:return None
            s=[q(i,'netplay_status') for i in (0,1)]
            return (cand[0],s) if all(x['active'] and not x['desync'] for x in s) else None
        state,st=wait(resumed,150);print('FRESH_ACTOR_RESTORED',state[:13],flush=True)
        if opt.require_campaign_exit or opt.require_campaign_result:
            if not opt.campaign_probe:raise RuntimeError('controlled source exit fixture requires a main-level selector')
            level=str(opt.campaign_probe)
            original_exits=json.loads(Path(__file__).with_name('evidence').joinpath('v66-original-shared-exits.json').read_text())['original_source_exits']
            slot=str(next(x['slot'] for x in original_exits if x['level']==opt.campaign_probe))
            place=re.compile(r'BTJ_CAMPAIGN_EXIT_PLACE tick=(\d+) slot=(\d+) phase=(\d+) xyz=(-?\d+)/(-?\d+)/(-?\d+)')
            gate=re.compile(rf'BTJ_CAMPAIGN_EXIT_GATE level={level} tick=(\d+) slot=(\d+) mask=(\d+) admit=(\d+) distance=(\d+) threshold=(\d+)')
            commit=re.compile(rf'BTJ_CAMPAIGN_EXIT_COMMIT level={level} tick=(\d+) slot=(\d+)')
            # Canonical test-only chord is consumed only by exit fixture
            # builds. This starts the route after the coordinated LOAD barrier.
            q(1,'set_input',port=1,buttons='0xfffa')
            def fixture_armed():
                rows=[place.findall(t.split('peer ready, resuming lockstep')[-1])for t in logs()]
                return all(any(x[1:3]==(slot,'1')for x in r)for r in rows)
            wait(fixture_armed,90);q(1,'set_input',port=1,buttons='0xffff')
            def complete():
                post=[t.split('peer ready, resuming lockstep')[-1] for t in logs()]
                pa=[place.findall(t) for t in post];gg=[gate.findall(t) for t in post];cc=[commit.findall(t) for t in post]
                if not all(len(x)>=2 for x in pa):return None
                assert pa[0][:2]==pa[1][:2]
                shared=[x for x in gg[0] if x in gg[1]]
                alone=[x for x in shared if x[1:4]==(slot,'1','0') and int(x[0])<int(pa[0][1][0]) and int(x[4])<=int(x[5])]
                both=[x for x in shared if x[1:4]==(slot,'3','1') and int(x[0])>=int(pa[0][1][0])]
                if not alone or not both:return None
                assert not any(int(x[0])<int(pa[0][1][0]) for group in cc for x in group)
                if not all(cc):return None
                assert len(cc[0])==len(cc[1])==1 and cc[0]==cc[1] and cc[0][0][:2]==both[0][:2],cc
                a,b=map(digest_rows,post);common=sorted(set(a)&set(b));assert all(a[t]==b[t] for t in common)
                if len(common)<3 or max(common)<int(both[0][0]):return None
                return pa[0],alone,both,[x for x in cc[0] if x in cc[1]],common
            pa,alone,both,commits,common=wait(complete,240)
            if opt.require_campaign_result:
                ready=re.compile(rf'BTJ_CAMPAIGN_RESULT_READY level={level} tick=(\d+) mask=(\d+) admit=(\d+) p1edge=(\d+) p2held=(\d+)')
                bonus=re.compile(rf'BTJ_CAMPAIGN_RESULT_BONUS level={level} tick=(\d+) delta=(-?\d+) p2lives=(\d+)/(\d+)')
                ctor=re.compile(r'BTJ_CAMPAIGN_CONSTRUCTOR level=(\d+) previous=(\d+) generation=(\d+) carry=(\d+) root=([0-9a-f]+)')
                boot=re.compile(r'BTJ_CAMPAIGN_BOOTSTRAP level=(\d+) tick=(\d+) p2=(-?\d+)/(-?\d+)/(-?\d+) hp=(\d+) lives=(\d+)')
                def shared(pattern):
                    a,b=[pattern.findall(t.split('peer ready, resuming lockstep')[-1]) for t in logs()]
                    return [x for x in a if x in b]
                reward=wait(lambda:shared(bonus),120)
                assert len(reward)==1 and int(reward[0][3])==min(99,int(reward[0][2])+max(0,int(reward[0][1])))
                wait(lambda:q(0,'netplay_status')['tick']>=160,120)
                print('ORIGINAL_RESULT_NATIVE_BONUS',reward,flush=True)
                if opt.qualify_result_autosave:
                    def saved_result():
                        st=[q(i,'savestate_status')for i in(0,1)]
                        return st if all(x['generation']>y['generation'] and x['last_ok']==1 and x['last_op']=='save' and x['last_slot']==0 and x['pending']==0 for x,y in zip(st,loaded))else None
                    auto=wait(saved_result,150)
                    paths=[list((here/f'data{i}'/'solo-cards').rglob('*slot00.pst'))for i in(0,1)]
                    assert all(len(p)==1 for p in paths)
                    hh=[hashlib.sha256(p[0].read_bytes()).hexdigest()for p in paths];assert hh[0]==hh[1]
                    receipt=dict(scope='Actual original native results, before either confirmation; stock automatic coordinated save, no manual save RPC.',level=int(level),reward=reward,autosave_status=auto,save_sha256=hh[0],save_bytes=paths[0][0].stat().st_size,ok=True)
                    (here/'result-autosave.json').write_text(json.dumps(receipt,indent=2,sort_keys=True));shutil.copyfile(paths[0][0],here/'retained-result-autosave.pst');print('NATIVE_RESULT_AUTOSAVE',receipt,flush=True)

                for i in (0,1):
                    ring=q(i,'present_image_ring_stats')
                    q(i,'present_image_ring_get',sequence=ring['newest_sequence'],path=str(here/f'result-seat{i}.png'))
                # Some original panels require a native Cross to skip their
                # score animation before the final confirmation. Use real
                # input, never write original menu or result state.
                one=None
                for attempt in range(16):
                    q(0,'set_input',port=1,buttons='0xffff')
                    start=q(0,'netplay_status')['tick'];wait(lambda:q(0,'netplay_status')['tick']>=start+6,60)
                    q(0,'set_input',port=1,buttons='0xbfff')
                    start=q(0,'netplay_status')['tick']
                    def pulse_done():
                        nonlocal one
                        one=next((x for x in shared(ready) if x[1:3]==('1','0')),None)
                        return one or q(0,'netplay_status')['tick']>=start+18
                    wait(pulse_done,90)
                    q(0,'set_input',port=1,buttons='0xffff')
                    if one:break
                    regs=q(0,'get_registers');print('NATIVE_RESULT_PULSE',attempt,regs['pc'],regs['gpr'][31],flush=True)
                assert one,'original results confirmation not reached through native controller'
                opened=shared(ready)[0]
                until=int(one[0])+24
                wait(lambda:q(0,'netplay_status')['tick']>=until,120)
                assert not any(x[2]=='1' for x in shared(ready)) and not any(x[1]==level for x in shared(ctor))
                print('ORIGINAL_RESULT_ONE_WAITED',one,'until',until,flush=True)
                q(1,'set_input',port=1,buttons='0xbfff')
                admitted=wait(lambda:next((x for x in shared(ready) if x[1:3]==('3','1')),None),90)
                q(1,'set_input',port=1,buttons='0xffff')
                print('ORIGINAL_RESULT_BOTH_CONFIRMED',admitted,flush=True)
                report={'scope':'Original two-seat results panel: native bonus and independent confirmation through the original Cross gate; actual next-stage loading tracked separately.','exit_commit':commits,'result_open':opened,'original_bonus':reward,'one_confirmed':one,'alone_wait_through':until,'both_confirmed':admitted,'native_handoff':False,'ok':True}
                (here/'results-receipt.json').write_text(json.dumps(report,indent=2,sort_keys=True))
                def next_actor():
                    new=[x for x in shared(ctor) if x[1]==level and x[0]!=level]
                    return new[0] if new else None
                limit=int(admitted[0])+1400
                def next_or_timeout():
                    new=next_actor()
                    if new:return ('next',new)
                    st=q(0,'netplay_status')
                    return ('no_actor',st['tick']) if st['tick']>=limit else None
                outcome=wait(next_or_timeout,300)
                if outcome[0]!='next':
                    r=q(0,'get_registers');ring=q(0,'present_image_ring_stats')
                    q(0,'present_image_ring_get',sequence=ring['newest_sequence'],path=str(here/'handoff-stopped.png'))
                    report['handoff_observation']={'tick':outcome[1],'pc':r['pc'],'gp':r['gpr'][28]}
                    (here/'results-receipt.json').write_text(json.dumps(report,indent=2,sort_keys=True));print('ORIGINAL_HANDOFF_NO_ACTOR',report['handoff_observation'],flush=True);return
                new=outcome[1];assert new[3]=='1',new
                print('ORIGINAL_HANDOFF_CONSTRUCTOR',new,flush=True)
                if opt.require_boss_handoff:
                    assert int(new[0]) in (12,13,14)
                    entry=re.compile(r'BTJ_BOSS_NATIVE_ENTRY level=(\d+) tick=(\d+) entry=([0-9a-f]+) args=([0-9a-f]+)/([0-9a-f]+)/([0-9a-f]+)/([0-9a-f]+) root=([0-9a-f]+) xyz=(-?\d+)/(-?\d+)/(-?\d+)')
                    ret=re.compile(r'BTJ_BOSS_NATIVE_RETURN level=(\d+) tick=(\d+) entry=([0-9a-f]+) xyz=(-?\d+)/(-?\d+)/(-?\d+)')
                    first=wait(lambda:shared(entry),180)[0]
                    start=int(first[1])
                    if opt.require_boss_motion:
                        # Wait for the original actor's controllable state, not an
                        # injected state. The original controller's native state-8
                        # introduction does not accept ordinary direction input.
                        wait(lambda:q(0,'netplay_status')['tick']>=start+40,120)
                        def original_controllable():
                            field=q(0,'read_ram',addr=hex(0x8005a268+0x404),len=4)
                            return int.from_bytes(bytes.fromhex(field['hex']),'little') in(0,1,9)
                        wait(original_controllable,180)
                        print('ORIGINAL_BOSS_CONTROLLABLE',q(0,'netplay_status')['tick'],flush=True)
                        if opt.retain_boss:
                            baseline=[q(i,'savestate_status')for i in(0,1)]
                            q(0,'savestate',op='save',slot=9)
                            def both_saved_boss():
                                vv=[q(i,'savestate_status')for i in(0,1)]
                                return vv if all(x['generation']>y['generation'] and x['last_ok']==1 and x['last_op']=='save' and x['pending']==0 for x,y in zip(vv,baseline))else None
                            wait(both_saved_boss,120)
                            paths=[list((here/f'data{i}'/'solo-cards').rglob('*slot09.pst'))for i in(0,1)]
                            assert all(len(p)==1 for p in paths)
                            hashes=[hashlib.sha256(p[0].read_bytes()).hexdigest()for p in paths];assert hashes[0]==hashes[1]
                            targets=[re.findall(r'save slot=9 — staging @ sim=(\d+) \(target=(\d+)\)',t)for t in logs()]
                            assert all(targets)and targets[0][-1][1]==targets[1][-1][1]
                            save_receipt={'scope':'Actual stock coordinated boss checkpoint at controllable state after original Level04 handoff, development only.','level':int(new[0]),'constructor':new,'first_source_controller':first,'coordinated_stock_save_tick':int(targets[0][-1][1]),'identical_save':True,'save_sha256':hashes[0],'save_bytes':paths[0][0].stat().st_size,'native_save_relative_path':str(paths[0][0].relative_to(here/'data0'/'solo-cards')),'ok':True}
                            (here/'boss-save-receipt.json').write_text(json.dumps(save_receipt,indent=2,sort_keys=True));print('ORIGINAL_BOSS_SAVE',save_receipt,flush=True)
                        q(1,'set_input',port=1,buttons='0xffef')
                        move_start=q(1,'netplay_status')['tick']
                        wait(lambda:q(1,'netplay_status')['tick']>=move_start+96,150)
                        q(1,'set_input',port=1,buttons='0xffff')
                        wait(lambda:q(1,'netplay_status')['tick']>=move_start+108,150)
                    else:
                        q(0,'set_input',port=1,buttons='0xffef')
                        wait(lambda:q(0,'netplay_status')['tick']>=start+30,120)
                        q(0,'set_input',port=1,buttons='0xffff')
                        wait(lambda:q(0,'netplay_status')['tick']>=start+64,120)
                    ee,rr=shared(entry),shared(ret)
                    assert ee and rr and all(x[0]==new[0] for x in ee)
                    post=[t.split('peer ready, resuming lockstep')[-1] for t in logs()]
                    a,b=map(digest_rows,post);common=sorted(set(a)&set(b));assert common and all(a[t]==b[t] for t in common)
                    report.update({'next_constructor':new,'boss_source_entries':ee,'boss_source_returns':rr,'canonical_matched_samples':common,'boss_handoff_observed':True,'native_handoff':False})
                    if opt.require_boss_motion:
                        motion=re.compile(r'BTJ_BOSS_MOTION_PROBE level=(\d+) tick=(\d+) step=(\d+) input=([0-9a-f]+)/([0-9a-f]+) state=(\d+) frame=(\d+) position=(-?\d+)/(-?\d+) delta=(-?\d+)/(-?\d+) restored=(\d+) p1body=(\d+) dirty=(\d+) blocked=(\d+)/(\d+) charged=(\d+)/(\d+) cycles=(\d+)/(\d+) valid=(\d+)')
                        aa,bb=[motion.findall(t)for t in post];assert aa==bb and aa,'native motion was not observed on identical peers'
                        passed=[x for x in aa if x[-1]=='1']
                        moved=[x for x in passed if x[3]!='0000' and (x[9]!='0' or x[10]!='0')]
                        report['boss_motion_rows']=aa;report['boss_motion_valid_count']=len(passed);report['boss_motion_movement_count']=len(moved)
                        report['boss_motion_probe_passed']=len(passed)>=8 and len(moved)>=3
                        print('ORIGINAL_BOSS_MOTION',len(passed),'valid',len(moved),'movement',flush=True)

                    (here/'results-receipt.json').write_text(json.dumps(report,indent=2,sort_keys=True));print('ORIGINAL_BOSS_HANDOFF',new,'entries',len(ee),'returns',len(rr),'hashes',len(common),flush=True);return
                initialized=wait(lambda:next((x for x in shared(boot) if x[0]==new[0]),None),180)
                assert initialized[-1]==reward[0][3],(initialized,reward)
                print('ORIGINAL_HANDOFF_BOOTSTRAP',initialized,flush=True)
                time0=int(initialized[1]);q(1,'set_input',port=1,buttons='0xffef')
                def moved_next():
                    rows=shared(NATIVE_PERSIST_PATTERN)
                    after=[x for x in rows if int(x[0])>time0 and max(abs(int(x[6])-int(initialized[2])),abs(int(x[7])-int(initialized[4])))>=180 and x[-1]=='1']
                    return after[-1] if after else None
                moved=wait(moved_next,120);q(1,'set_input',port=1,buttons='0xffff')
                def next_digests():
                    post=[t.split('peer ready, resuming lockstep')[-1] for t in logs()]
                    a,b=map(digest_rows,post);common=sorted(set(a)&set(b));assert all(a[t]==b[t] for t in common)
                    return (post,common) if common and max(common)>=int(moved[0]) else None
                post,common=wait(next_digests,120)
                render=re.compile(r'BTJ_CAMPAIGN_RENDER level=(\d+) seat=(\d+) tick=(\d+) ok=(\d+) phase=(\d+) terrain=(\d+) regions=(\d+) world=(\d+) bodies=(\d+) hud=(\d+) state=([0-9a-f]+)/([0-9a-f]+) host=(\d+)')
                views=[[x for x in render.findall(t) if x[0]==new[0] and int(x[2])>=time0] for t in post]
                assert all(len(v)>=3 and all(x[3:5]==('1','7') and x[10]==x[11] and x[12]=='1' for x in v) for v in views)
                report.update({'native_handoff':True,'next_constructor':new,'next_bootstrap':initialized,'next_moved':moved,'canonical_matched_samples':common,'next_render_frames_per_seat':[len(v) for v in views]})
                if opt.save_next_stage:
                    baseline=[q(i,'savestate_status') for i in (0,1)]
                    q(0,'savestate',op='save',slot=9)
                    def both_saved():
                        status=[q(i,'savestate_status') for i in (0,1)]
                        return status if all(a['generation']>b['generation'] and a['last_ok']==1 and a['last_op']=='save' and a['last_slot']==9 and a['pending']==0 for a,b in zip(status,baseline)) else None
                    saved=wait(both_saved,120)
                    ll=logs();targets=[re.findall(r'save slot=9 — staging @ sim=(\d+) \(target=(\d+)\)',t) for t in ll]
                    assert all(targets) and targets[0][-1][1]==targets[1][-1][1]
                    tick=int(targets[0][-1][1]);rr=[NATIVE_PERSIST_PATTERN.findall(t.split('peer ready, resuming lockstep')[-1]) for t in ll]
                    at=[next(v for v in reversed(r) if int(v[0])<tick) for r in rr];assert at[0]==at[1]
                    paths=[list((here/f'data{i}'/'solo-cards').rglob('*slot09.pst')) for i in (0,1)]
                    assert all(len(p)==1 for p in paths)
                    hashes=[hashlib.sha256(p[0].read_bytes()).hexdigest() for p in paths];assert hashes[0]==hashes[1]
                    save_receipt={'scope':'Actual stock coordinated save after original campaign handoff; controlled source exit then original input and loading, no fabricated next-stage state.','level':int(new[0]),'identical_save':True,'save_sha256':hashes[0],'save_bytes':paths[0][0].stat().st_size,'coordinated_stock_save_tick':tick,'native_actor_saved_step':int(at[0][1]),'native_actor_saved_xy_hp':positions(at[0]),'native_save_relative_path':str(paths[0][0].relative_to(here/'data0'/'solo-cards')),'ok':True}
                    (here/'next-stage-save-receipt.json').write_text(json.dumps(save_receipt,indent=2,sort_keys=True))
                    report['next_stage_save']=save_receipt
                    print('ORIGINAL_HANDOFF_SAVED',save_receipt,flush=True)
                (here/'results-receipt.json').write_text(json.dumps(report,indent=2,sort_keys=True));print(json.dumps(report),flush=True);return
            status=[q(i,'netplay_status') for i in (0,1)];assert all(x['active'] and not x['desync'] for x in status)
            report={'scope':'Controlled placement at actual original main-level exit: one native player rejected, two admitted; all further original prerequisites and the single actual original result commit remain untouched.','placements':pa,'native_alone_rejected':alone,'native_both_admitted':both,'observed_original_commits':commits,'canonical_matched_samples':common,'netplay_status':status,'ok':True}
            (here/'receipt.json').write_text(json.dumps(report,indent=2,sort_keys=True));print(json.dumps(report),flush=True);return
        if opt.require_campaign_action or opt.require_campaign_dual_action:
            if opt.campaign_probe!=2:raise RuntimeError('controlled source action fixture requires Level02')
            def native_type(i):
                return int.from_bytes(bytes.fromhex(q(i,'read_ram',addr=hex(0x800854ec+449),len=1)['hex']),'little')
            before=[native_type(i) for i in (0,1)];assert before==[3,3],before
            if opt.require_campaign_dual_action:
                wait(lambda:q(0,'netplay_status')['tick']>=55,100)
            final=None
            for _ in range(7):
                if opt.require_campaign_dual_action:q(0,'set_input',port=1,buttons='0xffff')
                q(1,'set_input',port=1,buttons='0xffff')
                def edge():return q(1,'netplay_status')['tick']
                start=edge();wait(lambda:edge()>=start+6,30)
                if opt.require_campaign_dual_action:
                    q(0,'set_input',port=1,buttons='0x7fff')
                    def p1_attack():
                        state=int.from_bytes(bytes.fromhex(q(0,'read_ram',addr=hex(0x8007cf88+0x1c8),len=4)['hex']),'little')
                        return state==12
                    wait(p1_attack,60)

                q(1,'set_input',port=1,buttons='0x7fff')
                attack_start=edge()
                def result():
                    nonlocal final
                    vals=[native_type(i) for i in (0,1)]
                    if vals==[7,7]:final=vals;return True
                    return edge()>=attack_start+40
                wait(result,70)
                if final:break
            q(1,'set_input',port=1,buttons='0xffff')
            if opt.require_campaign_dual_action:q(0,'set_input',port=1,buttons='0xffff')
            if not final:raise AssertionError(('native overlap mechanism not activated',before,[native_type(i) for i in (0,1)]))
            place=re.compile(r'BTJ_CAMPAIGN_ACTION_PLACE tick=(\d+) id=(\d+) type=3 xyz=(-?\d+)/(-?\d+)/(-?\d+)')
            action=re.compile(r'BTJ_CAMPAIGN_ORIGINAL_ACTION level=2 tick=(\d+) kind=(\d+) id=(\d+) type=(\d+)/(\d+) p1state=(\d+) restored=(\d+) dual=(\d+)')
            def complete():
                post=[t.split('peer ready, resuming lockstep')[-1] for t in logs()]
                assert not any('BTJ_CAMPAIGN_ACTION_UNEXPECTED_EDGE' in t for t in post)
                pa=[place.findall(t) for t in post];rr=[action.findall(t) for t in post]
                if not all(pa) or not all(rr):return None
                assert pa[0]==pa[1]
                target=[[x for x in r if x[1:5]==('0','449','3','7')] for r in rr]
                assert len(target[0])==len(target[1])==1 and target[0]==target[1],target
                assert target[0][0][-2]=='1'
                if opt.require_campaign_dual_action:assert target[0][0][-1]=='1',target
                a,b=map(digest_rows,post);common=sorted(set(a)&set(b));assert all(a[t]==b[t] for t in common)
                if len(common)<3 or max(common)<int(target[0][0][0]):return None
                return pa[0],target[0],common
            pa,actions,common=wait(complete,240)
            status=[q(i,'netplay_status') for i in (0,1)];assert all(x['active'] and not x['desync'] for x in status)
            report={'scope':'Controlled placement of both players in the same original mechanism radius; real second-player Square input; original bounded action branch once, first-player context restored at original merge.','placements':pa,'native_action':actions,'canonical_matched_samples':common,'native_type_before':before,'native_type_after':final,'netplay_status':status,'ok':True}
            (here/'receipt.json').write_text(json.dumps(report,indent=2,sort_keys=True));print(json.dumps(report),flush=True);return
        if opt.require_campaign_overlap:
            if opt.campaign_probe!=2:raise RuntimeError('controlled source overlap fixture requires Level02')
            place=re.compile(r'BTJ_CAMPAIGN_OVERLAP_TEST_PLACE tick=(\d+) id=(\d+) type=1 xyz=(-?\d+)/(-?\d+)/(-?\d+) hp=(\d+)/(\d+)')
            replay=re.compile(r'BTJ_CAMPAIGN_OVERLAP_NATIVE level=2 tick=(\d+) kind=(\d+) region=(\d+) slots=(\d+) valid=(\d+) restored=(\d+) charged=(\d+) blocked=(\d+) p2hp=(\d+)/(\d+) death=(\d+) state=(\d+) p1hp=(\d+)/(\d+) cycles=(\d+)')
            p1hit=re.compile(r'BTJ_CAMPAIGN_OVERLAP_P1_NATIVE level=2 tick=(\d+) kind=(\d+) region=(\d+) hp=(\d+)/(\d+)')
            def complete():
                post=[t.split('peer ready, resuming lockstep')[-1] for t in logs()]
                pa=[place.findall(t) for t in post];rr=[replay.findall(t) for t in post];hh=[p1hit.findall(t) for t in post]
                if not all(pa):return None
                assert pa[0][0]==pa[1][0]
                shared=[x for x in rr[0] if x in rr[1]]
                both=[]
                for x in shared:
                    if x[4]!='1' or x[5]!='1' or x[6]!='0' or x[7]!='0' or int(x[9])>=int(x[8]):continue
                    assert x[12]==x[13],'P1 mutated during disposable P2 native contact'
                    for y in hh[0]:
                        if y in hh[1] and x[:3]==y[:3] and int(y[4])<int(y[3]):
                            both.append((x,y))
                if not both:return None
                assert any(x[1:3]==('0','21') and int(x[8])-int(x[9])==16 and int(y[3])-int(y[4])==16 for x,y in both),both
                a,b=map(digest_rows,post);common=sorted(set(a)&set(b));assert all(a[t]==b[t] for t in common)
                if len(common)<3 or max(common)<max(int(x[0]) for x,y in both):return None
                return pa[0],both,common
            pa,both,common=wait(complete,240)
            status=[q(i,'netplay_status') for i in (0,1)];assert all(x['active'] and not x['desync'] for x in status)
            report={'scope':'Controlled placement of both original players at the same actual Level02 mechanism. Native source personal contact for P2 from restored pre-P1 region, original canonical P1 contact. No synthetic health/phase effects.','placements':pa,'native_both_contacts':both,'canonical_matched_samples':common,'netplay_status':status,'ok':True}
            (here/'receipt.json').write_text(json.dumps(report,indent=2,sort_keys=True));print(json.dumps(report),flush=True);return
        if opt.require_campaign_mechanisms:
            if opt.campaign_probe!=2:raise RuntimeError('controlled source mechanism fixture requires Level02')
            def native_type(i):
                return int.from_bytes(bytes.fromhex(q(i,'read_ram',addr=hex(0x800854ec+449),len=1)['hex']),'little')
            before=[native_type(i) for i in (0,1)];assert before==[3,3],before
            final=None
            for _ in range(7):
                q(1,'set_input',port=1,buttons='0xffff')
                def edge():return q(1,'netplay_status')['tick']
                start=edge();wait(lambda:edge()>=start+6,30)
                q(1,'set_input',port=1,buttons='0x7fff')
                attack_start=edge()
                def result():
                    nonlocal final
                    vals=[native_type(i) for i in (0,1)]
                    if vals==[7,7]:final=vals;return True
                    return edge()>=attack_start+40
                wait(result,70)
                if final:break
            q(1,'set_input',port=1,buttons='0xffff')
            if not final:raise AssertionError(('native mechanism not activated',before,[native_type(i) for i in (0,1)]))
            place=re.compile(r'BTJ_CAMPAIGN_MECHANISM_TEST_PLACE tick=(\d+) kind=(\d+) id=(\d+) type=(\d+) xyz=(-?\d+)/(-?\d+)/(-?\d+)')
            visit=re.compile(r'BTJ_CAMPAIGN_NATIVE_MECHANISM level=2 tick=(\d+) kind=(\d+) id=(\d+) type=(\d+)/(\d+) p2hp=(\d+)/(\d+) death=(\d+) state=(\d+) frame=(\d+) p1hp=(\d+)/(\d+)')
            def complete():
                post=[t.split('peer ready, resuming lockstep')[-1] for t in logs()]
                assert not any('BTJ_CAMPAIGN_MECHANISM_REJECT' in t for t in post),'original mechanism scope rejected'
                pa=[place.findall(t) for t in post];vi=[visit.findall(t) for t in post]
                if not all(len(x)>=3 for x in pa):return None
                assert pa[0][:3]==pa[1][:3]
                shared=[x for x in vi[0] if x in vi[1]]
                activation=[x for x in shared if x[1:5]==('0','449','3','7')]
                hits=[x for x in shared if int(x[6])<int(x[5])]
                if not activation or not hits or not any(x[1]=='1' for x in shared):return None
                assert all(x[10]==x[11] for x in shared),'P1 personal health changed inside P2 scope'
                a,b=map(digest_rows,post);common=sorted(set(a)&set(b));assert all(a[t]==b[t] for t in common)
                if len(common)<3 or max(common)<max(int(x[0]) for x in pa[0][:3]):return None
                return pa[0],activation,hits,shared,common
            pa,activation,hits,visits,common=wait(complete,240)
            status=[q(i,'netplay_status') for i in (0,1)];assert all(x['active'] and not x['desync'] for x in status)
            report={'scope':'Controlled placement at actual original Level02 mechanism slots; real P2 input and original shared object change, original personal damage. Not natural traversal.','placements':pa,'native_activation':activation,'native_damage':hits,'native_visits_count':len(visits),'native_visited_kind_types':sorted(set((int(x[1]),int(x[3])) for x in visits)),'canonical_matched_samples':common,'native_type_before':before,'native_type_after':final,'netplay_status':status,'ok':True}
            (here/'receipt.json').write_text(json.dumps(report,indent=2,sort_keys=True));print(json.dumps(report),flush=True);return
        if opt.require_campaign_enemy_kill:
            if opt.campaign_probe!=2:raise RuntimeError('controlled source combat fixture requires Level02')
            # Actual Level02 native type2 first-hit score store 8001b85c
            # and kill-score/count stores 8001b7cc/8001b7d4. Both native
            # awards are +500, only actual death adds a kill.
            def native_state(i):
                def n(a,l):return int.from_bytes(bytes.fromhex(q(i,'read_ram',addr=hex(a),len=l)['hex']),'little')
                return (n(0x8007d24a,2),n(0x8007d734,1),n(0x800ae1b8+224*2,2))
            before=[native_state(i) for i in (0,1)]
            assert before[0]==before[1],before
            final=None
            for _ in range(7):
                q(1,'set_input',port=1,buttons='0xffff')
                def edge():return q(1,'netplay_status')['tick']
                start=edge()
                wait(lambda:edge()>=start+6,30)
                q(1,'set_input',port=1,buttons='0x7fff')
                attack_start=edge()
                def result():
                    nonlocal final
                    vals=[native_state(i) for i in (0,1)]
                    if vals[0]==vals[1] and vals[0][0]>before[0][0] and vals[0][1]>before[0][1]:final=vals;return True
                    return edge()>=attack_start+40
                wait(result,70)
                if final:break
            q(1,'set_input',port=1,buttons='0xffff')
            if not final:raise AssertionError(('native kill/score did not complete',before,[native_state(i) for i in (0,1)]))
            post=[t.split('peer ready, resuming lockstep')[-1] for t in logs()]
            rows=[NATIVE_PERSIST_PATTERN.findall(t) for t in post]
            attacks=[x for x in rows[0] if x in rows[1] and int(x[2]) in (12,51) and (int(x[4],16)&0x80)]
            assert attacks,'no original player2 attack through real input'
            assert final[0][0]-before[0][0]==1000 and final[0][1]-before[0][1]==1 and final[0][2]==6,(before,final)
            reward=re.compile(r'BTJ_CAMPAIGN_ENEMY_REWARD level=2 tick=(\d+) id=(\d+) score=(\d+)/(\d+) kills=(\d+)/(\d+) state=(\d+)')
            rr=[reward.findall(t) for t in post];assert rr[0]==rr[1] and len(rr[0])==2,rr
            assert [(int(x[1]),int(x[3])-int(x[2]),int(x[5])-int(x[4])) for x in rr[0]]==[(224,500,0),(224,500,1)],rr
            a,b=map(digest_rows,post);common=sorted(set(a)&set(b));assert all(a[t]==b[t] for t in common)
            status=[q(i,'netplay_status') for i in (0,1)];assert all(x['active'] and not x['desync'] for x in status)
            report={'scope':'Real second-player input and original native enemy death/score from controlled starting placement; no synthetic attack/award.','native_before':before,'native_after':final,'original_attack_rows':attacks,'native_rewards':rr[0],'canonical_matched_samples':common,'netplay_status':status,'ok':True}
            (here/'receipt.json').write_text(json.dumps(report,indent=2,sort_keys=True));print(json.dumps(report),flush=True);return
        if opt.require_campaign_enemies:
            if opt.campaign_probe!=2:raise RuntimeError('controlled source enemy fixture requires Level02')
            place=re.compile(r'BTJ_CAMPAIGN_ENEMY_TEST_PLACE tick=(\d+) id=(\d+) type=(\d+) xyz=(-?\d+)/(-?\d+)/(-?\d+)')
            visit=re.compile(r'BTJ_CAMPAIGN_NATIVE_ENEMY level=2 tick=(\d+) id=(\d+) type=(\d+) p2hp=(\d+)/(\d+) p2stock=(\d+)/(\d+) p2lives=(\d+)/(\d+) death=(\d+) p1hp=(\d+)/(\d+)')
            geometry=re.compile(r'BTJ_CAMPAIGN_ENEMY_GEOMETRY level=2 tick=(\d+) valid=(\d+) words=(\d+) charged=(\d+) blocked=(\d+) restored=(\d+) cycles=(\d+)')
            personal=re.compile(r'BTJ_CAMPAIGN_ENEMY_PERSONAL_STATE level=2 tick=(\d+) id=(\d+) state=(\d+) frame=(\d+) hp=(\d+)')
            expected=[(224,2),(321,1),(113,0),(336,3)]
            def all_enemies():
                post=[t.split('peer ready, resuming lockstep')[-1] for t in logs()]
                if any('BTJ_CAMPAIGN_ENEMY_REJECT' in t for t in post):raise AssertionError('original scoped enemy route rejected')
                pa=[place.findall(t) for t in post];vi=[visit.findall(t) for t in post]
                if not all(len(x)>=len(expected) for x in pa):return None
                assert pa[0][:len(expected)]==pa[1][:len(expected)],'different fixture placements'
                assert [tuple(map(int,x[1:3])) for x in pa[0][:len(expected)]]==expected
                shared=[x for x in vi[0] if x in vi[1]]
                if not set(expected)<={tuple(map(int,x[1:3])) for x in shared}:return None
                damage=[x for x in shared if int(x[4])<int(x[3])]
                if not damage:return None
                assert all(x[10]==x[11] for x in shared),'original P1 personal health changed inside P2 scope'
                a,b=map(digest_rows,post);common=sorted(set(a)&set(b));assert all(a[t]==b[t] for t in common), 'canonical digest differs'
                if len(common)<3 or max(common)<max(int(x[0]) for x in pa[0][:len(expected)]):return None
                assert len({(x[0],x[1]) for x in shared})==len(shared),'native original enemy executed twice in one frame'
                geom=[geometry.findall(t) for t in post];states=[personal.findall(t) for t in post]
                if not all(geom) or not all(states):return None
                assert not any(x[1]!='1' or int(x[2])<45 or x[3]!='0' or x[4]!='0' or x[5]!='1' or int(x[6])<=0 for rows in geom for x in rows),'canonical native body geometry rejected'
                shared_geom=[x for x in geom[0] if x in geom[1]]
                shared_states=[x for x in states[0] if x in states[1]]
                pers=[NATIVE_PERSIST_PATTERN.findall(t) for t in post]
                anim=[x for x in shared_states if any(z in pers[1] and z[0]==x[0] and z[2]==x[2] and int(z[3])>=int(x[3]) and z[12]==x[4] for z in pers[0])]
                if not shared_geom or not anim:return None
                return pa[0],shared,damage,common,shared_geom,shared_states,anim
            pa,visits,damage,common,geom,states,anim=wait(all_enemies,240)
            status=[q(i,'netplay_status') for i in (0,1)];assert all(x['active'] and not x['desync'] for x in status)
            report={'scope':'Controlled placement of P2 beside existing native Level02 enemy types; existing native AI executed once in selected actor context; no synthetic combat events. Not natural traversal.','placements':pa,'native_visits':visits,'native_damage':damage,'native_geometry':geom,'native_personal_states':states,'native_hurt_animation':anim,'canonical_matched_samples':common,'netplay_status':status,'ok':True,'save_sha256':hashes[0]}
            (here/'receipt.json').write_text(json.dumps(report,indent=2,sort_keys=True));print(json.dumps(report),flush=True);return
        if opt.require_campaign_pickups or opt.require_campaign_heal:
            if opt.campaign_probe!=2:raise RuntimeError('controlled source pickup qualification requires Level02')
            place=re.compile(r'BTJ_CAMPAIGN_PICKUP_TEST_PLACE tick=(\d+) id=(\d+) type=(\d+) xyz=(-?\d+)/(-?\d+)/(-?\d+) region=(\d+) prior=(\d+)')
            contact=re.compile(r'BTJ_CAMPAIGN_PICKUP_CONTACT level=2 tick=(\d+) id=(\d+) type=(\d+) d1=(\d+) d2=(\d+)')
            grant=re.compile(r'BTJ_CAMPAIGN_PICKUP_GRANT level=2 tick=(\d+) slots=(\d+) stock=(\d+) lives=(\d+) p1stock=(\d+)/(\d+) p2stock=(\d+)/(\d+) p1lives=(\d+)/(\d+) p2lives=(\d+)/(\d+)')
            checkpoint=re.compile(r'BTJ_CAMPAIGN_CHECKPOINT_COMMIT level=2 tick=(\d+) id=(\d+) xyz=(-?\d+)/(-?\d+)/(-?\d+) native_state=1 timer=128')
            heal=re.compile(r'BTJ_CAMPAIGN_NATIVE_HEAL level=2 tick=(\d+) id=(\d+) p2hp=(\d+)/(\d+) p2stock=(\d+)/(\d+) p1hp=(\d+)/(\d+) p1stock=(\d+)/(\d+) cycles=(\d+)')
            ids=[616,609,653,416]
            def fixture_complete():
                post=[t.split('peer ready, resuming lockstep')[-1] for t in logs()]
                if any('BTJ_CAMPAIGN_PICKUP_REJECT' in t for t in post):raise AssertionError('original grant/checkpoint rejected; inspect native receipt')
                pa,co,gr,cp=([pat.findall(t) for t in post] for pat in [place,contact,grant,checkpoint])
                if not all(len(x)>=4 for x in pa) or not all(cp) or not all(len(x)>=3 for x in gr):return None
                for rows in [pa,co,gr,cp]:
                    overlap=min(map(len,rows));assert rows[0][:overlap]==rows[1][:overlap], 'differing peer fixture rows'
                assert [int(x[1]) for x in pa[0][:4]]==ids,'wrong original source target'
                assert all(i in {int(x[1]) for x in co[0]} for i in (ids[:3] if opt.qualify_autosave and opt.checkpoint_seat==0 else ids)),'source contact not witnessed for all selected P2 items'
                valid=[x for x in gr[0] if int(x[2])+int(x[3])>0]
                assert {(int(x[2]),int(x[3])) for x in valid}>= {(1,0),(0,1),(5,0)}, 'original stock/life awards missing'
                for x in valid:
                    assert int(x[5])-int(x[4])==int(x[7])-int(x[6])==int(x[2])
                    assert int(x[9])-int(x[8])==int(x[11])-int(x[10])==int(x[3])
                assert int(cp[0][0][1])==ids[-1], 'wrong checkpoint'
                a,b=map(digest_rows,post);common=sorted(set(a)&set(b));assert all(a[t]==b[t] for t in common), 'canonical digest differs'
                if len(common)<3 or max(common)<int(cp[0][0][0]):return None
                heals=[heal.findall(t) for t in post]
                if opt.require_campaign_heal:
                    if not all(len(x)>=3 for x in heals):return None
                    assert heals[0][:3]==heals[1][:3]
                    for i,x in enumerate(heals[0][:3]):
                        assert tuple(map(int,x[1:10]))==(840,231+8*i,239+8*i,6-i,5-i,255,255,6,6),x
                    if max(common)<int(heals[0][2][0]):return None
                return pa[0],co[0],valid,cp[0],common,heals[0]
            pa,co,gr,cp,common,heals=wait(fixture_complete,180)
            status=[q(i,'netplay_status') for i in (0,1)];assert all(x['active'] and not x['desync'] for x in status)
            # Exact original native state bytes (not a synthetic grant ledger).
            native=[]
            for i in (0,1):
                states=[q(i,'read_ram',addr=hex(0x800af234+slot),len=1)['hex'] for slot in ids]
                xyz=q(i,'read_ram',addr='0x80085368',len=12)['hex'];native.append((states,xyz))
            assert native[0]==native[1] and native[0][0][:3]==['02','02','02'] and native[0][0][3]=='01','native world pickup bytes not shared'
            report={'scope':'Controlled placement beside actual original Level02 items in separate fixture-only build, no synthetic state or award; native two-peer co-op contact, grants and checkpoint commit. Not natural traversal.','placements':pa,'native_contacts':co,'native_heals':heals,'native_grants':gr,'native_checkpoint':cp,'canonical_matched_samples':common,'native_state_bytes':native[0][0],'native_checkpoint_xyz_hex':native[0][1],'netplay_status':status,'ok':True,'save_sha256':hashes[0]}
            if opt.qualify_autosave:
                def auto_completed():
                    st=[q(i,'savestate_status')for i in(0,1)]
                    return st if all(x['generation']>y['generation'] and x['last_ok']==1 and x['last_op']=='save' and x['last_slot']==0 and x['pending']==0 for x,y in zip(st,loaded))else None
                auto=wait(auto_completed,150)
                paths=[list((here/f'data{i}'/'solo-cards').rglob('*slot00.pst'))for i in (0,1)]
                assert all(len(p)==1 for p in paths),paths
                digest=[hashlib.sha256(p[0].read_bytes()).hexdigest()for p in paths];assert digest[0]==digest[1]
                assert all('btj-coop-v1' in str(p[0].relative_to(here))for p in paths)
                assert all(saved[i].is_file()for i in(0,1)) and all(hashlib.sha256(saved[i].read_bytes()).hexdigest()==hashes[0]for i in(0,1))
                if opt.checkpoint_seat==0:
                    assert all('BTJ_CAMPAIGN_CHECKPOINT_SOURCE seat=0' in t for t in logs()),'P1 source witness missing'
                report.update(autosave=True,autosave_slot=0,checkpoint_actor=opt.checkpoint_seat,autosave_bytes=paths[0][0].stat().st_size,autosave_sha256=digest[0],autosave_status=auto,separate_save_namespace=True,load_slot_unchanged=True)
                shutil.copyfile(paths[0][0],here/'retained-checkpoint-autosave.pst')
            (here/'receipt.json').write_text(json.dumps(report,indent=2,sort_keys=True));print(json.dumps(report),flush=True);return
        # Prove normal input advances after restore, not just snapshot ACK.
        q(1,'set_input',port=1,buttons='0xffef')
        def moved():
            rr=[NATIVE_PERSIST_PATTERN.findall(x) for x in logs()];cand=[v for v in rr[0] if v in rr[1] and int(v[1])>int(state[1]) and max(abs(positions(v)[j]-positions(state)[j]) for j in (0,1))>=180]
            return cand[-1] if cand else None
        m=wait(moved,90 if opt.require_campaign_render else 45);q(1,'set_input',port=1,buttons='0xffff');print('FRESH_NATIVE_ACTOR_MOVED',m[:13],flush=True)
        action_rows=[]
        if opt.all_native_actions:
            # One uninterrupted stock route rather than distinct load per
            # action. All masks are the original controller wire buttons.
            def advancing(ticks,seat=1):
                start=q(seat,'netplay_status')['tick'];wait(lambda:q(seat,'netplay_status')['tick']>=start+ticks,90)
            advancing(12)
            for name,mask,frames,settle,expected in [
                ('jump',0xbfff,12,24,0x40),
                ('crouch',0xf7ff,18,12,0x08),
                ('roll',0xf7ef,24,24,0x08),
                ('pickaxe',0x7fff,12,48,0x80)]:
                start=q(1,'netplay_status')['tick']
                q(1,'set_input',port=1,buttons=hex(mask));advancing(frames)
                q(1,'set_input',port=1,buttons='0xffff');advancing(settle)
                end=q(1,'netplay_status')['tick']
                post=[v.split('peer ready, resuming lockstep')[-1]for v in logs()]
                rr=[NATIVE_PERSIST_PATTERN.findall(t)for t in post]
                rows=[v for v in rr[0] if v in rr[1] and start<=int(v[0])<=end]
                observed=[v for v in rows if int(v[4],16)&expected and v[-1]=='1']
                action_rows.append(dict(action=name,wire_mask=hex(mask),start_tick=start,end_tick=end,native_samples=len(rows),native_input_samples=len(observed),native_pose_states=sorted(set(int(v[2])for v in observed)),committed=bool(observed),p1_body_unchanged=all(v[13]=='0'for v in rows)))
                print('STOCK_ACTION',action_rows[-1],flush=True)

        def post_digests():
            post=[x.split('peer ready, resuming lockstep')[-1] for x in logs()]
            a,b=map(digest_rows,post);common=sorted(set(a)&set(b))
            if any(a[t]!=b[t] for t in common):raise RuntimeError('restored canonical digest mismatch')
            return (post,common) if len(common)>=3 else None
        post,common=wait(post_digests,90 if opt.require_campaign_render else 45)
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
        campaign_views=[];render_stats=[];presented=[]
        if opt.require_campaign_render:
            if not opt.campaign_probe:raise RuntimeError('render qualification requires a campaign probe level')
            pat=re.compile(r'BTJ_CAMPAIGN_RENDER level=(\d+) seat=(\d+) tick=(\d+) ok=(\d+) phase=(\d+) terrain=(\d+) regions=(\d+) world=(\d+) bodies=(\d+) hud=(\d+) state=([0-9a-f]+)/([0-9a-f]+) host=(\d+)')
            for i,t in enumerate(post):
                rows=pat.findall(t);valid=[v for v in rows if int(v[0])==opt.campaign_probe and int(v[1])==i and v[3:5]==('1','7') and min(map(int,v[5:10]))>0 and v[10]==v[11] and v[12]=='1']
                if len(valid)<6 or len(valid)!=len(rows):raise RuntimeError(f'actual local view qualification failed seat={i} valid={len(valid)} total={len(rows)}')
                campaign_views.append(valid)
                render_stats.append(q(i,'render_pass_stats'))
                q(i,'screenshot',path=str(here/f'seat{i}-canonical.png'))
                ring=q(i,'present_image_ring_stats');print('PRESENTED_RING',i,ring,flush=True)
                if ring.get('count',0):
                    path=here/f'seat{i}-present.png';receipt=q(i,'present_image_ring_get',sequence=ring['newest_sequence'],path=str(path));presented.append({'seat':i,'ring':ring,'capture':receipt,'sha256':hashlib.sha256(path.read_bytes()).hexdigest()})
            a={v[2]:v for v in campaign_views[0]};b={v[2]:v for v in campaign_views[1]};both=sorted(set(a)&set(b),key=int)
            if len(both)<6 or any(a[t][10]!=b[t][10] for t in both):raise RuntimeError('both seat views did not preserve the same canonical actor state')
            if not any(a[t][5:10]!=b[t][5:10] for t in both):raise RuntimeError('both cameras produced identical render work')
        report={'postload_canonical_samples' :common,'postload_native_overlap':overlap,'postload_separate_views':len(views),'campaign_render_frames_per_seat':[len(v) for v in campaign_views],'campaign_render_matched_ticks':both if opt.require_campaign_render else [],'campaign_render_examples':([v[0] for v in campaign_views] if campaign_views else []),'campaign_render_stats':render_stats,'campaign_presented_images':presented,'campaign_probe_level':opt.campaign_probe,'postload_original_camera_samples':len(cameras),'postload_lives':int(integrated[-1][9]),'ok':True,'identical_saved_bytes':True,'save_sha256':hashes[0],'save_bytes':saved[0].stat().st_size,'save_target_tick':tick,'saved_step':expected_step,'expected_actor':expected_actor,'restored_step':int(state[1]),'restored_actor':positions(state),'moved_step':int(m[1]),'moved_actor':positions(m),'load_completion':loaded,'netplay_status':st,'scope':'Fresh matching native peers loaded an actual previously saved co-op slot using the stock coordinated PSXRecomp protocol; no replay/teleport.'}
        if opt.all_native_actions:
            report['stock_actions']=action_rows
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
    p.add_argument('--scourge-section-route',action='store_true')
    p.add_argument('--scourge-transition-observe',action='store_true')
    p.add_argument('--scourge-route2-inspect',action='store_true')
    p.add_argument('--scourge-conveyor-inspect',action='store_true')
    p.add_argument('--scourge-native-only',action='store_true')
    p.add_argument('--kryll-platform-inspect',action='store_true')
    p.add_argument('--kryll-opening-save',action='store_true')
    p.add_argument('--kryll-natural-mount',action='store_true')
    p.add_argument('--scourge-survivor',action='store_true',help='Verify original scripted restart when only one seat died')
    p.add_argument('--scourge-goal',type=int,choices=(3,6,10),default=3)
    p.add_argument('--scourge-retain',action='store_true',help='Retain private coordinated QA saves after genuine source hits; not a player feature')
    p.add_argument('--boss-result-resume',action='store_true',help='Resume coordinated original boss victory autosave and hold real two-seat confirms')
    p.add_argument('--load-slot',type=int,choices=range(10),default=9)
    p.add_argument('--previous',type=Path,help='Private prior run directory with both original saves and logs')
    p.add_argument('--save',type=Path,help='Private byte-identical coordinated stock save retained from prior run')
    p.add_argument('--prior-receipt',type=Path,help='Verified source receipt for the retained private save')
    p.add_argument('--campaign-probe',type=int,choices=range(2,12),help='Experimental original actor and camera state only; no independent render claim')
    p.add_argument('--all-native-actions',action='store_true',help='Single continuous original movement/jump/crouch/roll/attack input route after cold restore')
    p.add_argument('--require-campaign-render',action='store_true',help='Require actual original scene and HUD commits for both local seats')
    p.add_argument('--require-campaign-heal',action='store_true',help='Require three native healing effects in controlled fixture')
    p.add_argument('--stage-ready-diagnostic',action='store_true',help='Diagnose actual Level09 ready source state and original frame loop')
    p.add_argument('--retain-stage-ready',action='store_true',help='Retain real original gameplay state before movement qualification')
    p.add_argument('--bios-hle',type=int,choices=(0,1),default=1,help='Select existing pinned stock BIOS path for diagnostic comparison')
    p.add_argument('--stage-movement-ticks',type=int,default=60)
    p.add_argument('--stage-movement-wire',default='0xffef')
    p.add_argument('--stage-movement-seat',type=int,choices=(0,1),default=1)
    p.add_argument('--stage-constructor-resume',action='store_true',help='Resume authenticated original next stage constructor and use stock password continue')
    p.add_argument('--qualify-rollback-replay',action='store_true',help='Exercise normal changing inputs under existing rollback and inspect actual stock restores')
    p.add_argument('--rollback-qualification',action='store_true',help='Require pinned stock rollback mode in a distinct development profile')
    p.add_argument('--rollback-input-delay',type=int,choices=range(21),default=2,help='Private QA only; zero selects the existing legacy no-buffer stress mode')
    p.add_argument('--rollback-latency',type=int,default=0,help='Pinned recomp-net test-only one-way latency in milliseconds')
    p.add_argument('--rollback-jitter',type=int,default=0,help='Pinned recomp-net test-only jitter in milliseconds')
    p.add_argument('--rollback-loss',type=int,default=0,help='Pinned recomp-net test-only datagram loss percent')
    p.add_argument('--save-next-stage',action='store_true',help='Retain authentic coordinated next-stage development save after result test')
    p.add_argument('--retain-boss',action='store_true',help='Retain authentic coordinated development boss checkpoint before input test')
    p.add_argument('--boss-result-only',action='store_true',help='Stop after actual source two-seat result confirmation (cold result checkpoint)')
    p.add_argument('--boss-retain-result',action='store_true',help='Retain authentic native coordinated victory results checkpoint before voting')
    p.add_argument('--boss-software',action='store_true',help='Use the pinned stock software renderer for FMV diagnostic')
    p.add_argument('--boss-survivor-first-dead',type=int,choices=(0,1),help='Private combined fixture: original source death of one seat before source chain escape')
    p.add_argument('--boss-p2-first',action='store_true',help='Use P2 chain contact before P1 in controlled QA')
    p.add_argument('--boss-skip-movie',action='store_true',help='Use original Start skip input after shared boss confirmation')
    p.add_argument('--require-boss-victory',action='store_true',help='Qualify original Gladiator chain escape, two confirmations and actual Level05 handoff')
    p.add_argument('--require-boss-final',action='store_true',help='Exercise the original phase-five native proximity attack from the retained phase5 checkpoint')
    p.add_argument('--boss-untraced',action='store_true',help='Use no input-trace instrumentation and read actual canonical actor memory')
    p.add_argument('--retain-boss-after-valves',action='store_true',help='Retain stock coordinated checkpoint after four native world transitions')
    p.add_argument('--observe-boss-finish',action='store_true',help='Observe native victory/scene state without forcing a transition')
    p.add_argument('--all-boss-valves',action='store_true',help='Use all four actual source crank placements in one original boss world')
    p.add_argument('--require-boss-valve',action='store_true',help='Controlled placement at actual original valve then source action button')
    p.add_argument('--require-boss-contact',action='store_true',help='Exercise original isolated boss contact and damage through real directions')
    p.add_argument('--require-boss-target',action='store_true',help='Witness the original boss distance and angle calculations with selected input')
    p.add_argument('--boss-resume',action='store_true',help='Cold load a verified original boss development checkpoint')
    p.add_argument('--port-offset',type=int,default=0,help='Isolate an independent local two-peer test')
    p.add_argument('--kryll-victory-fixture',action='store_true')
    p.add_argument('--kryll-dual-fixture',action='store_true')
    p.add_argument('--kryll-pickup-fixture',action='store_true')
    p.add_argument('--kryll-gun-fixture',action='store_true')
    p.add_argument('--scourge-phase-fixture',action='store_true')
    p.add_argument('--scourge-hit-fixture',action='store_true')
    p.add_argument('--scourge-source-inspect',action='store_true')
    p.add_argument('--kryll-source-inspect',action='store_true')
    p.add_argument('--boss-render-smoke',action='store_true',help='Qualify original independent boss scene images and confirmed shared hashes')
    p.add_argument('--boss-natural-wait',action='store_true',help='Normal unified native-dead P2 wait without fixture')
    p.add_argument('--boss-lifecycle-first-seat',type=int,choices=(0,1),default=0)
    p.add_argument('--qualify-boss-lifecycle',action='store_true',help='Controlled original native damage/retry fixture through both pads')
    p.add_argument('--boss-reverse-route',action='store_true',help='Use genuine opposite directional inputs in boss qualification')
    p.add_argument('--qualify-boss-movement',action='store_true',help='Qualify authentic native boss 13/14 movement after original intro')
    p.add_argument('--require-boss-motion',action='store_true',help='Also exercise original private-controller motion in diagnostic boss profile')
    p.add_argument('--require-boss-handoff',action='store_true',help='Observe exact original boss construction and controller after stock handoff, not playable P2 combat')
    p.add_argument('--require-campaign-result',action='store_true',help='Require actual original result gate and attempt natural next-stage handoff')
    p.add_argument('--require-campaign-exit',action='store_true',help='Require actual original one-player reject and both-player exit admission')
    p.add_argument('--require-campaign-dual-action',action='store_true',help='Require two actual attacks and original range priority')
    p.add_argument('--require-campaign-action',action='store_true',help='Require actual P2 input and one native world action with P1 nearby')
    p.add_argument('--require-campaign-overlap',action='store_true',help='Require both native players hit by the same original mechanism')
    p.add_argument('--require-campaign-mechanisms',action='store_true',help='Require actual P2 source mechanism activation/damage')
    p.add_argument('--require-campaign-enemy-kill',action='store_true',help='Require actual P2 pad attack and original shared kill/score')
    p.add_argument('--require-campaign-enemies',action='store_true',help='Require actual original enemy scope and independent hit in controlled fixture')
    p.add_argument('--qualify-result-autosave',action='store_true',help='Require actual automatic slot 0 stock coordinated save from original result panel')
    p.add_argument('--qualify-autosave',action='store_true',help='Require actual automatic slot 0 stock coordinated save from real checkpoint fixture')
    p.add_argument('--checkpoint-seat',type=int,choices=(0,1),default=1)
    p.add_argument('--require-campaign-pickups',action='store_true',help='Require original stock +1/+5, life and checkpoint in separately compiled controlled-placement fixture')
    a=p.parse_args()
    if a.stage_constructor_resume and (a.previous or not a.save or not a.prior_receipt or a.boss_resume):p.error('stage-constructor-resume requires a private constructor save and its verified receipt')
    if a.boss_resume and (a.previous or not a.save or not a.prior_receipt):p.error('boss-resume requires a private boss save and its verified receipt')
    if a.require_boss_handoff and not a.require_campaign_result:p.error('boss-handoff requires campaign result')
    if a.require_boss_motion and not a.require_boss_handoff:p.error('boss motion requires boss handoff')
    if a.retain_boss and not(a.require_boss_motion or a.qualify_boss_movement):p.error('retaining boss requires original boss motion qualification')
    if a.require_boss_victory and not a.boss_resume:p.error('boss victory requires retained phase-five checkpoint')
    if a.require_boss_final and not a.boss_resume:p.error('phase-five attack requires a retained boss checkpoint')
    if a.boss_untraced and not a.boss_resume:p.error('boss-untraced requires boss-resume')
    if a.retain_boss_after_valves and not (a.require_boss_valve and a.all_boss_valves):p.error('retain after valves requires all four')
    if a.observe_boss_finish and not a.boss_resume:p.error('observe boss finish requires boss-resume')
    if not 0<=a.port_offset<=1000:p.error('port-offset outside local qualification range')
    run(a)
