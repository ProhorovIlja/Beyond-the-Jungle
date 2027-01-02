#!/usr/bin/env python3
"""Fast, original-loader campaign smoke route. QA executable only.

Each route starts the stock game and sends the original menu input. The
instrumented shell loader chooses the source-proven actual scene ID.
No gameplay RAM or actor coordinates are written by this driver.
"""
import argparse,hashlib,json,os,re,shutil,socket,subprocess,time
from pathlib import Path
from qualify_live_receipt import NATIVE_PERSIST_PATTERN
from qualify_live_evidence import digest_rows

def qualify(opt,level):
    kit,exe,disc,bios=[getattr(opt,k).resolve() for k in ('kit','exe','disc','bios')]
    here=(opt.output/f'level{level:02d}').resolve();here.mkdir(parents=True,exist_ok=False)
    ports=[14580+opt.port_offset+2*level+i for i in (0,1)]
    net=[29120+opt.port_offset+2*level+i for i in (0,1)]
    ps=[];files=[]
    base=Path(__file__).parent
    runtime=(base/'btj_native_actor_runtime_contract.h').read_text().splitlines()[level+1] if level<=11 else ''
    stage=(base/'btj_native_stage_binding_contract.h').read_text().splitlines()
    def field(name):return int(re.search(rf'\.{name}=0x([0-9a-f]+)u',runtime)[1],16)
    gp=field('gp') if runtime else 0
    if runtime:
        row=next(x for x in stage if re.match(r'^\s*\{0x'+f'{level:x}'+r'u,',x))
        v=[int(x,16)for x in re.findall(r'0x([0-9a-f]+)u',row)]
        step,mode=v[1],v[5]
    def q(i,cmd,**a):
        with socket.create_connection(('127.0.0.1',ports[i]),timeout=4) as s:
            s.sendall((json.dumps(dict(cmd=cmd,id=1,**a))+'\n').encode());data=b''
            while len(data)<65536:
                part=s.recv(8192)
                if not part:break
                data+=part
                try:r=json.loads(data)
                except ValueError:continue
                if not r.get('ok'):raise RuntimeError(str(r))
                return r
        raise RuntimeError(cmd)
    def logs():return [(here/f'peer{i}.log').read_text(errors='replace')for i in (0,1)]
    def both(pattern):
        a,b=[pattern.findall(t)for t in logs()];return [x for x in a if x in b]
    def wait(fn,secs):
        end=time.monotonic()+secs
        while time.monotonic()<end:
            if any(p.poll()is not None for p in ps):raise RuntimeError('peer exited')
            try:
                r=fn()
                if r:return r
            except (OSError,ValueError,RuntimeError):pass
            time.sleep(.15)
        raise RuntimeError('timeout')
    def inp(i,b):q(i,'set_input',port=1,buttons=hex(b))
    def word(i,a):return int.from_bytes(bytes.fromhex(q(i,'read_ram',addr=hex(a),len=4)['hex']),'little')
    def coordinated_save(label,extra):
        baseline=[q(i,'savestate_status')for i in (0,1)]
        q(0,'savestate',op='save',slot=9)
        def done():
            st=[q(i,'savestate_status')for i in (0,1)]
            return st if all(x['generation']>y['generation'] and x['last_ok']==1 and x['last_op']=='save' and x['last_slot']==9 and x['pending']==0 for x,y in zip(st,baseline))else None
        wait(done,120)
        paths=[list((here/f'data{i}'/'solo-cards').rglob('*slot09.pst'))for i in (0,1)]
        assert all(len(p)==1 for p in paths)
        hashes=[hashlib.sha256(p[0].read_bytes()).hexdigest()for p in paths];assert hashes[0]==hashes[1]
        targets=[re.findall(r'save slot=9 — staging @ sim=(\d+) \(target=(\d+)\)',t)for t in logs()]
        assert all(targets)and targets[0][-1][1]==targets[1][-1][1]
        receipt=dict(extra,coordinated_stock_save_tick=int(targets[0][-1][1]),identical_save=True,save_bytes=paths[0][0].stat().st_size,save_sha256=hashes[0],native_save_relative_path=str(paths[0][0].relative_to(here/'data0'/'solo-cards')),ok=True)
        shutil.copyfile(paths[0][0],here/f'{label}.pst')
        (here/f'{label}.json').write_text(json.dumps(receipt,indent=2,sort_keys=True))
        print('RETAINED_NATIVE_STOCK',label,receipt,flush=True)
        return receipt
    menu=None
    if opt.menu_save:
        menu=json.loads(opt.menu_receipt.read_text())
        if not menu.get('authentic_pre_scene_menu') or not menu.get('identical_save') or menu['save_sha256']!=hashlib.sha256(opt.menu_save.read_bytes()).hexdigest():raise RuntimeError('invalid original pre-scene stock checkpoint')
    try:
        for i in (0,1):
            d=here/f'data{i}';mc=d/'solo-cards';mc.mkdir(parents=True)
            if menu:
                dest=mc/menu['native_save_relative_path'];dest.parent.mkdir(parents=True)
                shutil.copyfile(opt.menu_save,dest)
            env=dict(os.environ,PSX_BIOS_HLE='1',PSX_NETPLAY='1',PSX_NET_SLOT=str(i),PSX_NET_SLOTS='2',PSX_NET_INPUT_PLAYER=str(i),PSX_NET_DELAY='2',PSX_NET_SESSION_ID='949',PSX_NET_BIND=f'127.0.0.1:{net[i]}',PSX_NET_PEER=f'127.0.0.1:{net[1-i]}',PSX_NET_TRANSPORT='lan',PSX_NET_MODE='delay',BTJ_COOP_INPUT_TRACE='1',BTJ_COOP_TEST_SCENE=str(level),PSX_NET_DIAG='1',PSX_NET_DIGEST='1',PSX_INTERNAL_RESOLUTION='native',SDL_VIDEODRIVER='offscreen',LIBGL_ALWAYS_SOFTWARE='1',PSX_RENDER_PASS_VERIFY='1',MESA_SHADER_CACHE_DIR=str(d/'mesa-cache'))
            f=(here/f'peer{i}.log').open('w');files.append(f)
            ps.append(subprocess.Popen([str(exe),'--no-launcher','--netplay','--headless-opengl','--renderer','opengl','--game',str(kit/'game.toml'),'--disc',str(disc),'--bios',str(bios),'--data-dir',str(d),'--memcard-dir',str(mc),'--debug-port',str(ports[i])],cwd=kit,env=env,stdout=f,stderr=subprocess.STDOUT))
        route=re.compile(rf'BTJ_NATIVE_SOURCE_SCENE_ROUTE level={level} scene={level+2} tick=(\d+) source_call=([0-9a-f]+)')
        ctor=re.compile(rf'BTJ_CAMPAIGN_CONSTRUCTOR level={level} previous=(\d+) generation=(\d+) carry=(\d+) root=([0-9a-f]+)')
        if menu:
            wait(lambda:all(q(i,'netplay_status')['active'] and q(i,'netplay_status')['tick']>=80 for i in (0,1)),180)
            before=[q(i,'savestate_status')for i in (0,1)]
            q(0,'savestate',op='load',slot=9)
            def loaded():
                st=[q(i,'savestate_status')for i in (0,1)]
                return st if all(x['generation']>y['generation'] and x['last_op']=='load' and x['last_ok']==1 and x['pending']==0 for x,y in zip(st,before))else None
            wait(loaded,120);print('AUTHENTIC_PRE_SCENE_LOADED',level,flush=True)
        boot=[];idx=0;last=0;retained=False
        for t,b in [(443,65527),(1880,65527),(1890,49151),(2765,49151),(3260,65527),(3270,49151)]:
            boot.extend([(t,b),(t+7,65535)])
        def stock_menu():
            nonlocal idx,last,retained
            rows=both(route)
            if rows:inp(0,0xffff);return rows
            frames=[q(i,'get_registers')['frame']for i in (0,1)];now=min(frames)
            if menu:
                tick=min(q(i,'netplay_status')['tick']for i in (0,1))
                # The actual original menu animation may still be settling
                # at the recovered source frame. Only ordinary Cross edges,
                # never a synthetic title state or actor placement.
                target=20+(idx//2)*60+(15 if idx%2 else 0)
                if tick>=target:
                    inp(0,0xffff if idx%2 else 0xbfff);idx+=1
                return None
            if opt.retain_menu and not retained and 2680<=now<2765:
                # The stock source route is not yet selected. Preserve this
                # exact original pre-Cross state on both independent peers.
                coordinated_save('retained-pre-scene-menu',dict(authentic_pre_scene_menu=True,source_frames=frames,scope='Actual stock original pre-scene menu snapshot; no selector has executed.'))
                retained=True
                frames=[q(i,'get_registers')['frame']for i in (0,1)];now=min(frames)
            while idx<len(boot)and now>=boot[idx][0]:
                inp(0,boot[idx][1]);idx+=1
            if now-last>=300:
                print('STOCK_MENU',level,frames,flush=True);last=now
            return None
        actual_route=wait(stock_menu,480)[0];print('ACTUAL_SOURCE_ROUTE',level,actual_route,flush=True)
        actual_ctor=wait(lambda:both(ctor),220)[0];print('ACTUAL_SOURCE_CONSTRUCTOR',level,actual_ctor,flush=True)
        receipt=dict(level=level,source_route=actual_route,original_constructor=actual_ctor,gameplay_qualified=False)
        (here/'constructor.json').write_text(json.dumps(receipt,indent=2))
        if opt.retain_stage:
            receipt['constructor_save']=coordinated_save('retained-constructor',dict(level=level,source_route=actual_route,next_constructor=[str(level),*actual_ctor],scope='Actual stock original direct scene constructor; before gameplay qualification.'))
        if level>11:
            entry=re.compile(rf'BTJ_BOSS_NATIVE_ENTRY level={level} tick=(\d+) entry=([0-9a-f]+)')
            receipt['original_boss_controller']=wait(lambda:both(entry),120)[0]
            print('BOSS_SOURCE_CONTROLLER',level,receipt['original_boss_controller'],flush=True)
            if opt.qualify_boss_movement:
                native=re.compile(rf'BTJ_BOSS_MOTION_PROBE level={level} tick=(\d+) step=(\d+) input=([0-9a-f]+)/([0-9a-f]+) state=(\d+) frame=(\d+) position=(-?\d+)/(-?\d+) delta=(-?\d+)/(-?\d+) restored=(\d+) p1body=(\d+) dirty=(\d+) blocked=(\d+)/(\d+) charged=(\d+)/(\d+) cycles=(\d+)/(\d+) valid=(\d+)')
                world=re.compile(rf'BTJ_BOSS_NATIVE_WORLD level={level} tick=(\d+) step=(\d+) input=([0-9a-f]+) before=(-?\d+)/(-?\d+)/(-?\d+) after=(-?\d+)/(-?\d+)/(-?\d+) p1_unchanged=(\d+) valid=(\d+)')
                ready=wait(lambda:[v for v in both(native)if v[-1]=='1'],220)[0]
                actions=[]
                for name,mask,n in [('forward',0xffef,60),('right',0xffdf,42),('neutral',0xffff,24)]:
                    tick=q(1,'netplay_status')['tick'];inp(1,mask);wait(lambda:q(1,'netplay_status')['tick']>=tick+n,120);actions.append((name,tick,q(1,'netplay_status')['tick']))
                aa=both(native);wa=both(world)
                moved=[v for v in wa if v[-2:]==('1','1') and v[2]!='0000' and (v[3]!=v[6] or v[5]!=v[8])]
                good=[v for v in aa if v[-1]=='1']
                receipt.update(boss_movement=dict(ready=ready,actions=actions,valid_count=len(good),world_move_count=len(moved),source_motion_rows=aa,world_rows=wa,ok=len(good)>=8 and len(moved)>=3 and all(abs(int(v[i]))<32768 for v in wa for i in (4,7))))
                print('BOSS_NATIVE_WORLD_MOVEMENT',level,len(good),len(moved),flush=True)
                if opt.retain_stage and receipt['boss_movement']['ok']:
                    receipt['boss_motion_save']=coordinated_save('retained-boss-motion',dict(level=level,first_source_controller=receipt['original_boss_controller'],constructor=[str(level),*actual_ctor],scope='Actual stock isolated native boss motion, no full combat qualification.'))
        else:
            bootstrap=re.compile(rf'BTJ_CAMPAIGN_BOOTSTRAP level={level} tick=(\d+) p2=(-?\d+)/(-?\d+)/(-?\d+) hp=(\d+) lives=(\d+)')
            prev=-999;press=None;seen=[]
            def continue_source():
                nonlocal prev,press
                rows=both(bootstrap)
                if rows:return rows
                status=[q(i,'netplay_status')for i in (0,1)];tick=status[0]['tick']
                if press is not None and tick>=press+8:inp(0,0xffff);press=None
                modes=[word(i,gp+mode)for i in (0,1)];steps=[word(i,gp+step)for i in (0,1)]
                if press is None and tick>=prev+45 and modes==[0xffffffe2]*2 and steps==[0,0]:
                    inp(0,0xbfff);press=prev=tick;seen.append(tick);print('STOCK_PASSWORD_CONTINUE',level,tick,flush=True)
                return None
            initial=wait(continue_source,220)[0];inp(0,0xffff);inp(1,0xffef)
            start=q(1,'netplay_status')['tick'];wait(lambda:q(1,'netplay_status')['tick']>=start+60,120);inp(1,0xffff)
            rows=[v for v in both(NATIVE_PERSIST_PATTERN)if int(v[0])>=int(initial[0])]
            moved=[v for v in rows if v[-1]=='1' and max(abs(int(v[6])-int(initial[1])),abs(int(v[7])-int(initial[3])))>=180]
            render=re.compile(rf'BTJ_CAMPAIGN_RENDER level={level} seat=(\d+) tick=(\d+) ok=(\d+) phase=(\d+) terrain=(\d+) regions=(\d+) world=(\d+) bodies=(\d+) hud=(\d+) state=([0-9a-f]+)/([0-9a-f]+) host=(\d+)')
            views=[render.findall(t)for t in logs()]
            receipt.update(initial=initial,password_continue_ticks=seen,actor_samples=len(rows),moved=moved[-1]if moved else None,views=list(map(len,views)),gameplay_qualified=bool(moved and all(len(v)>=3 and all(x[2:4]==('1','7')and x[9]==x[10]and x[11]=='1'for x in v)for v in views)))
        if opt.retain_stage and level<12 and receipt['gameplay_qualified']:
            # Retain the actual qualified native state, not just the pre-intro
            # constructor. Bind the receipt to the last paired actor frame
            # before the stock coordinated save tick.
            ready=coordinated_save('retained-playable',dict(level=level,scope='Actual qualified native main-level gameplay after ordinary input.'))
            target=ready['coordinated_stock_save_tick']
            paired=[v for v in both(NATIVE_PERSIST_PATTERN) if int(v[0])<target]
            assert paired;last=paired[-1]
            ready.update(native_actor_saved_step=int(last[1]),native_actor_saved_xy_hp=[int(last[6]),int(last[7]),int(last[12])])
            (here/'retained-playable.json').write_text(json.dumps(ready,indent=2,sort_keys=True));receipt['playable_save']=ready
        canonical_logs=[t.split('peer ready, resuming lockstep')[-1] for t in logs()] if menu else logs()
        h0,h1=map(digest_rows,canonical_logs);common=sorted(set(h0)&set(h1));receipt['matching_digest_ticks']=common
        receipt['digest_match']=bool(common and all(h0[t]==h1[t]for t in common))
        receipt['status']=[q(i,'netplay_status')for i in (0,1)]
        (here/'receipt.json').write_text(json.dumps(receipt,indent=2,sort_keys=True));print('SOURCE_SMOKE',receipt,flush=True)
        return receipt
    finally:
        for i,p in enumerate(ps):
            if p.poll()is None:
                try:q(i,'quit')
                except (OSError,RuntimeError):pass
        for p in ps:
            try:p.wait(timeout=10)
            except subprocess.TimeoutExpired:p.terminate();p.wait(timeout=5)
        for f in files:f.close()

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for k in ('kit','exe','disc','bios','output'):p.add_argument('--'+k,type=Path,required=True)
    route=p.add_mutually_exclusive_group(required=True)
    route.add_argument('--level',type=int,choices=range(2,15))
    route.add_argument('--levels',type=int,choices=range(2,15),nargs='+',help='One-shot sequential smoke pass against the same authenticated stock menu (one pair at a time)')
    p.add_argument('--port-offset',type=int,default=200)
    p.add_argument('--retain-menu',action='store_true',help='Retain authentic original pre-scene menu for broad smoke tests')
    p.add_argument('--menu-save',type=Path);p.add_argument('--menu-receipt',type=Path)
    p.add_argument('--retain-stage',action='store_true',help='Retain authentic stock constructor state before gameplay')
    p.add_argument('--qualify-boss-movement',action='store_true',help='Qualify isolated original controller and world-coordinate motion in boss QA build')
    a=p.parse_args()
    if bool(a.menu_save)!=bool(a.menu_receipt):p.error('supply both private original menu snapshot and receipt')
    if not any(x in a.exe.read_bytes() for x in (b'btj-native-coop-integrated-v73-scene-route-qa\0',b'btj-native-coop-integrated-v74-scene-route-qa\0')):p.error('requires dedicated source route QA profile')
    if a.levels:
        if not a.menu_save:p.error('multi-scene qualification requires the authenticated original menu checkpoint')
        reports=[]
        for level in dict.fromkeys(a.levels):
            try:reports.append(qualify(a,level))
            except RuntimeError as err:
                reports.append(dict(level=level,error=str(err),gameplay_qualified=False))
        (a.output/'matrix.json').write_text(json.dumps(reports,indent=2,sort_keys=True))
    else:qualify(a,a.level)
