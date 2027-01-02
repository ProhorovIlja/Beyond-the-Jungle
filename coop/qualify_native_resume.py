#!/usr/bin/env python3
"""Resume the actual previously saved co-op session in fresh matching peers.
Uses stock PSXRecomp netplay LOAD and original snapshot files, not a bypass.
All inputs and save files remain in a private scratch directory.
"""
import argparse,hashlib,json,os,re,shutil,socket,subprocess,time,concurrent.futures
from pathlib import Path
from qualify_live_receipt import NATIVE_PERSIST_PATTERN
from qualify_live_evidence import digest_rows
from qualify_integrated_session import VIEWS,INTEGRATED
from fixture_link import FixtureLink,PROFILES,verify_blackout
from qualify_campaign_link import campaign_profile,strict_resume_interval,verify_phases,CampaignEvidenceError,LOAD_BARRIER,verify_campaign_view_counters

def run(opt):
    kit,exe,disc,bios,here=[getattr(opt,k).resolve() for k in ('kit','exe','disc','bios','output')]
    link=None;profile=None;load_traffic=None
    fault_profile=getattr(opt,'link_profile',None)
    blackout_ms=getattr(opt,'blackout_ms',None)
    if blackout_ms is not None and not fault_profile:raise RuntimeError('blackout requires --link-profile')
    if fault_profile:
        # Restrict to the real, no-placement campaign route. The other
        # qualification branches are deliberately separate fixture builds.
        if not opt.campaign_probe or not opt.require_campaign_render or any(
            v for k,v in vars(opt).items() if k.startswith('require_campaign_') and k!='require_campaign_render'
        ) or opt.save_next_stage:
            raise RuntimeError('link test requires ordinary campaign probe + both-seat render, no fixture')
        profile=campaign_profile(exe.read_bytes())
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
        if fault_profile and (prior.get('ok') is not True or prior.get('level')!=opt.campaign_probe):
            raise RuntimeError('fault test requires a verified checkpoint receipt for the selected level')
        tick=int(prior['coordinated_stock_save_tick']);expected_step=int(prior['native_actor_saved_step']);expected_actor=tuple(prior['native_actor_saved_xy_hp'])
        relative=[Path('btj-coop-v1/state_8008DB88_slot09.pst')]*2
    hashes=[hashlib.sha256(x.read_bytes()).hexdigest() for x in saved]
    if hashes[0]!=hashes[1]:raise RuntimeError('original coordinated save files differ')
    here.mkdir(parents=True,exist_ok=False);ps=[];files=[];ports=(14580,14581);net_ports=(29120,29121)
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
            if link and not link.thread.is_alive():raise RuntimeError('fixture link stopped unexpectedly')
            try:
                r=fn()
                if r:return r
            except (OSError,ValueError,RuntimeError):pass
            time.sleep(.2)
        raise RuntimeError('timeout')
    try:
        if fault_profile:link=FixtureLink(net_ports,fault_profile,opt.link_seed).start()
        for i in (0,1):
            d=here/f'data{i}';mc=d/'solo-cards';mc.mkdir(parents=True)
            dst=mc/relative[i];dst.parent.mkdir(parents=True);shutil.copyfile(saved[i],dst)
            env=dict(os.environ,PSX_BIOS_HLE='1',PSX_NETPLAY='1',PSX_NET_SLOT=str(i),PSX_NET_SLOTS='2',PSX_NET_INPUT_PLAYER=str(i),PSX_NET_DELAY='2',PSX_NET_SESSION_ID='949',PSX_NET_BIND=f'127.0.0.1:{29120+i}',PSX_NET_PEER=f'127.0.0.1:{29121-i}',PSX_NET_TRANSPORT='lan',PSX_NET_MODE='delay',BTJ_COOP_INPUT_TRACE='1',BTJ_COOP_TEST_EXIT_LEVEL=str(opt.campaign_probe or 2),PSX_NET_DIAG='1',PSX_NET_DIGEST='1',PSX_INTERNAL_RESOLUTION='native',SDL_VIDEODRIVER='offscreen',LIBGL_ALWAYS_SOFTWARE='1',PSX_RENDER_PASS_VERIFY='1',MESA_SHADER_CACHE_DIR=str(d/'mesa-cache'))
            if blackout_ms is not None:
                # Match the pinned runtime's normal liveness threshold,
                # not an inherited development override that masks timeout.
                env["PSX_NET_LIVENESS_MS"]="1500"
            if link:
                host,port=link.endpoint(i)
                env["PSX_NET_PEER"]=f"{host}:{port}"
            f=(here/f'peer{i}.log').open('w');files.append(f);ps.append(subprocess.Popen([str(exe),'--no-launcher','--netplay','--headless-opengl','--renderer','opengl','--game',str(kit/'game.toml'),'--disc',str(disc),'--bios',str(bios),'--data-dir',str(d),'--memcard-dir',str(mc),'--debug-port',str(ports[i])],cwd=kit,env=env,stdout=f,stderr=subprocess.STDOUT))
        def ready():
            s=[q(i,'netplay_status') for i in (0,1)]
            return s if all(a['active'] and a['players']==2 and a['tick']>=80 and not a['desync'] for a in s) else None
        st=wait(ready,180);print('FRESH_PEERS_READY',st,flush=True)
        if link:
            link.activate()
            print('CAMPAIGN_FAULT_LINK_ACTIVE',fault_profile,opt.link_seed,flush=True)
        log_offsets=[len(t) for t in logs()]
        def load_epoch():
            return [t[o:] for t,o in zip(logs(),log_offsets)]
        def postload_actor_logs():
            if not link:return logs()
            t=load_epoch()
            return [x.rsplit(LOAD_BARRIER,1)[-1] if LOAD_BARRIER in x else '' for x in t]
        before=[q(i,'savestate_status') for i in (0,1)];print('FRESH_LOAD_REQUEST',q(0,'savestate',op='load',slot=9),flush=True)
        def completed():
            s=[q(i,'savestate_status') for i in (0,1)]
            return s if all(v['generation']>a['generation'] and v['last_op']=='load' and v['last_ok']==1 and v['last_slot']==9 and v['pending']==0 for v,a in zip(s,before)) else None
        loaded=wait(completed,150);print('FRESH_NATIVE_LOAD_COMPLETED',loaded,flush=True)
        if link:load_traffic=link.progress()
        def resumed():
            rr=[NATIVE_PERSIST_PATTERN.findall(x) for x in postload_actor_logs()]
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
                assert all(i in {int(x[1]) for x in co[0]} for i in ids),'source contact not witnessed for all four items'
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
            (here/'receipt.json').write_text(json.dumps(report,indent=2,sort_keys=True));print(json.dumps(report),flush=True);return
        # Prove normal input advances after restore, not just snapshot ACK.
        q(1,'set_input',port=1,buttons='0xffef')
        def moved():
            rr=[NATIVE_PERSIST_PATTERN.findall(x) for x in postload_actor_logs()];cand=[v for v in rr[0] if v in rr[1] and int(v[1])>int(state[1]) and max(abs(positions(v)[j]-positions(state)[j]) for j in (0,1))>=180]
            return cand[-1] if cand else None
        m=wait(moved,90 if opt.require_campaign_render else 45);q(1,'set_input',port=1,buttons='0xffff');print('FRESH_NATIVE_ACTOR_MOVED',m[:13],flush=True)
        outage=None;last_move=m
        if blackout_ms is not None:
            # First reach admitted gameplay beyond the runtime's early
            # boot liveness exemption (sim <48); neutral before the cut.
            def cut_ready():
                ss=[q(i,'netplay_status') for i in (0,1)]
                if not all(x['active'] and x['players']==2 and not x['desync'] and x['tick']>=96 for x in ss):
                    return None
                r=[NATIVE_PERSIST_PATTERN.findall(t) for t in postload_actor_logs()]
                rows=[v for v in r[0] if v in r[1] and int(v[0])>int(m[0]) and not int(v[4],16)&0xf000]
                return (rows[-1],ss) if rows else None
            before_cut,pre_status=wait(cut_ready,90)
            barrier_counts=[t.count(LOAD_BARRIER) for t in load_epoch()]
            if barrier_counts!=[1,1]:raise CampaignEvidenceError('unexpected load epoch before blackout')
            print('CAMPAIGN_BLACKOUT_START',blackout_ms,pre_status,flush=True)
            link.begin_blackout()
            time.sleep(blackout_ms/1000)
            cut=link.end_blackout()
            print('CAMPAIGN_BLACKOUT_END',cut,flush=True)
            # Original directional input only. Require a new native motion
            # row after reopening, with the original directional held bits.
            # Try another direction if the actor reached a terrain wall.
            def resumed_motion():
                if [t.count(LOAD_BARRIER) for t in load_epoch()]!=barrier_counts:
                    raise CampaignEvidenceError('new LOAD barrier during blackout recovery')
                ss=[q(i,'netplay_status') for i in (0,1)]
                if not all(x['active'] and x['players']==2 and not x['desync'] for x in ss):
                    raise CampaignEvidenceError('session did not survive blackout')
                if any(x.get('host')!=y.get('host') or x.get('architecture')!=y.get('architecture')
                       for x,y in zip(ss,pre_status)):
                    raise CampaignEvidenceError('peer identity or transport changed during blackout')
                if not all(x['tick']>max(y['tick'] for y in pre_status) for x in ss):return None
                r=[NATIVE_PERSIST_PATTERN.findall(t) for t in postload_actor_logs()]
                rows=[v for v in r[0] if v in r[1] and int(v[0])>int(before_cut[0])
                      and int(v[1])>int(before_cut[1]) and int(v[4],16)&0xf000
                      and max(abs(positions(v)[j]-positions(before_cut)[j]) for j in (0,1))>=180]
                return (rows[-1],ss) if rows else None
            continued=None
            for mask in ('0xffef','0xffbf','0xffdf','0xff7f'):
                q(1,'set_input',port=1,buttons=mask)
                try:continued=wait(resumed_motion,30)
                except RuntimeError as err:
                    if str(err)!='timeout':raise
                finally:q(1,'set_input',port=1,buttons='0xffff')
                if continued:break
            if not continued:raise CampaignEvidenceError('no native movement after blackout')
            last_move,after_status=continued
            outage={'requested_ms':blackout_ms,'cut':cut,'before_native':before_cut[:13],
                   'after_native':last_move[:13],'before_status':pre_status,'after_status':after_status,
                   'load_barrier_counts':barrier_counts}
        def post_digests():
            if link:return strict_resume_interval(load_epoch(),int(state[0]),int(last_move[0]))
            post=[x.split('peer ready, resuming lockstep')[-1] for x in logs()]
            a,b=map(digest_rows,post);common=sorted(set(a)&set(b))
            if any(a[t]!=b[t] for t in common):raise RuntimeError('restored canonical digest mismatch')
            return (post,common) if len(common)>=3 else None
        post,common=wait(post_digests,90 if opt.require_campaign_render else 45)
        movement_traffic=link.progress() if link else None
        rr=[NATIVE_PERSIST_PATTERN.findall(t) for t in post];overlap=min(map(len,rr))
        if not overlap or rr[0][:overlap]!=rr[1][:overlap]:raise RuntimeError('restored native actor mismatch')
        if link:
            common_rows=rr[0][:overlap]
            if state not in common_rows or m not in common_rows or last_move not in common_rows or any(
                int(v[0])>=int(w[0]) or int(v[1])+1!=int(w[1])
                for v,w in zip(common_rows,common_rows[1:])
            ) or any(v[-1]!='1' for v in common_rows):
                raise CampaignEvidenceError('post-load native actor witnesses missing, nonconsecutive or uncommitted')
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
        if link:
            # Final active peer status, then concurrent clean quit. A stuck
            # process or forced termination must not qualify the route.
            if not verify_campaign_view_counters(render_stats,campaign_views):
                raise CampaignEvidenceError('stock renderer counters do not qualify both local views')
            final_status=[q(i,'netplay_status') for i in (0,1)]
            if not all(x['active'] and x['players']==2 and not x['desync'] for x in final_status):
                raise CampaignEvidenceError('peer inactive or divergent after movement')
            with concurrent.futures.ThreadPoolExecutor(2) as pool:
                futures=[pool.submit(q,i,'quit') for i in (0,1)]
                for job in futures:
                    try:job.result()
                    except (OSError,RuntimeError):pass # stock debug socket can close on normal quit
            clean=True
            for proc in ps:
                try:proc.wait(timeout=10)
                except subprocess.TimeoutExpired:
                    clean=False;proc.terminate()
                    try:proc.wait(timeout=5)
                    except subprocess.TimeoutExpired:proc.kill();proc.wait()
            clean=clean and all(proc.returncode==0 for proc in ps)
            link.close();result=link.result()
            phases=verify_phases(result,fault_profile,load_traffic,movement_traffic)
            blackout_ok=(blackout_ms is None or verify_blackout(result,blackout_ms))
            report.update({'ok':bool(clean and phases and blackout_ok),'blackout_verified':blackout_ok if blackout_ms is not None else None,
                'blackout_recovery':outage,'campaign_executable_profile':profile,
                'executable_sha256':hashlib.sha256(exe.read_bytes()).hexdigest(),
                'network_fault_profile':fault_profile,'network_fault_result':result,
                'network_load_traffic':load_traffic,'network_postload_traffic':movement_traffic,
                'network_phases_verified':phases,'clean_peer_exit':clean,
                'peer_exit_codes':[proc.returncode for proc in ps],
                'restored_tick':int(state[0]),'moved_tick':int(m[0]),'final_netplay_status':final_status})
            report['scope']+=' Loopback UDP latency/jitter/drop applied before stock LOAD through movement; not WAN/NAT or live reconnect qualification.'
        (here/'receipt.json').write_text(json.dumps(report,indent=2,sort_keys=True));print(json.dumps(report),flush=True)
        if link and not report['ok']:raise CampaignEvidenceError('impaired campaign route did not fully qualify')
    finally:
        try:
            for i,p in enumerate(ps):
                if p.poll() is None:
                    try:q(i,'quit')
                    except (OSError,RuntimeError):pass
            for p in ps:
                try:p.wait(timeout=10)
                except subprocess.TimeoutExpired:
                    p.terminate()
                    try:p.wait(timeout=5)
                    except subprocess.TimeoutExpired:p.kill();p.wait()
        finally:
            try:
                if link:
                    link.close()
                    (here/'network-fault-receipt.json').write_text(json.dumps(link.result(),indent=2,sort_keys=True))
            finally:
                for f in files:f.close()
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for k in ('kit','exe','disc','bios','output'):p.add_argument('--'+k,type=Path,required=True)
    p.add_argument('--previous',type=Path,help='Private prior run directory with both original saves and logs')
    p.add_argument('--save',type=Path,help='Private byte-identical coordinated stock save retained from prior run')
    p.add_argument('--prior-receipt',type=Path,help='Verified source receipt for the retained private save')
    p.add_argument('--campaign-probe',type=int,choices=range(2,12),help='Experimental original actor and camera state only; no independent render claim')
    p.add_argument('--require-campaign-render',action='store_true',help='Require actual original scene and HUD commits for both local seats')
    p.add_argument('--require-campaign-heal',action='store_true',help='Require three native healing effects in controlled fixture')
    p.add_argument('--save-next-stage',action='store_true',help='Retain authentic coordinated next-stage development save after result test')
    p.add_argument('--require-campaign-result',action='store_true',help='Require actual original result gate and attempt natural next-stage handoff')
    p.add_argument('--require-campaign-exit',action='store_true',help='Require actual original one-player reject and both-player exit admission')
    p.add_argument('--require-campaign-dual-action',action='store_true',help='Require two actual attacks and original range priority')
    p.add_argument('--require-campaign-action',action='store_true',help='Require actual P2 input and one native world action with P1 nearby')
    p.add_argument('--require-campaign-overlap',action='store_true',help='Require both native players hit by the same original mechanism')
    p.add_argument('--require-campaign-mechanisms',action='store_true',help='Require actual P2 source mechanism activation/damage')
    p.add_argument('--require-campaign-enemy-kill',action='store_true',help='Require actual P2 pad attack and original shared kill/score')
    p.add_argument('--require-campaign-enemies',action='store_true',help='Require actual original enemy scope and independent hit in controlled fixture')
    p.add_argument('--require-campaign-pickups',action='store_true',help='Require original stock +1/+5, life and checkpoint in separately compiled controlled-placement fixture')
    p.add_argument('--link-profile',choices=PROFILES,help='Isolated loopback UDP fault link, active before coordinated LOAD through native movement')
    p.add_argument('--link-seed',type=int,default=1)
    p.add_argument('--blackout-ms',type=int,choices=(250,500,750),help='One complete bidirectional packet cut in admitted gameplay after stock LOAD; require continued native movement without new LOAD')
    run(p.parse_args())
