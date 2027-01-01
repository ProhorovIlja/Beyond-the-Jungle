"""Exercise the pinned framework's authentic coordinated netplay save/load.
No external snapshot format or actor teleport. Isolated scratch save slot only.
"""
import time,re
from qualify_live_receipt import NATIVE_PERSIST_PATTERN

def exercise_recovery(q,inp,here,log):
    def logs():return [(here/f'peer{i}.log').read_text(errors='replace') for i in (0,1)]
    def wait(fn,timeout=80):
        end=time.monotonic()+timeout
        while time.monotonic()<end:
            try:
                x=fn()
                if x:return x
            except (OSError,ValueError,RuntimeError):pass
            time.sleep(.15)
        raise RuntimeError('stock recovery step timed out')
    def rows(t):return NATIVE_PERSIST_PATTERN.findall(t)
    def status():return [q(i,'savestate_status') for i in (0,1)]
    def done(before,op):
        s=status()
        return s if all(a['generation']>b['generation'] and a['last_ok']==1 and a['last_op']==op and a['last_slot']==9 and a['pending']==0 for a,b in zip(s,before)) else None
    def positions(t):return (int(t[6]),int(t[7]),int(t[12]))
    def same_last():
        rr=[rows(t) for t in logs()]
        if not rr[0] or not rr[1]:return None
        b={v[0]:v for v in rr[1]}; common=[v for v in rr[0] if v[0] in b and v==b[v[0]]]
        return common[-1] if common else None
    inp(0,0xffff);inp(1,0xffff)
    start=wait(same_last)
    baseline=status();log('RECOVERY_SAVE_REQUEST '+str(start[:2]));q(0,'savestate',op='save',slot=9)
    saved=wait(lambda:done(baseline,'save'),100)
    ll=logs();targets=[re.findall(r'save slot=9 — staging @ sim=(\d+) \(target=(\d+)\)',t) for t in ll]
    if not all(targets) or targets[0][-1][1]!=targets[1][-1][1]:raise RuntimeError('no matching native SAVE target')
    tick=int(targets[0][-1][1]);rr=[rows(t) for t in ll];at=[next(v for v in reversed(r) if int(v[0])<=tick) for r in rr]
    if at[0]!=at[1]:raise RuntimeError('native actor state differed at save target')
    pos=positions(at[0]);saved_step=int(at[0][1]);log('RECOVERY_SAVED '+str((tick,saved_step,pos)))
    # Actual controller input only; require physical motion away from capture.
    inp(1,0xffef)
    moved=wait(lambda: (v if max(abs(positions(v)[j]-pos[j]) for j in (0,1))>=600 and int(v[1])>=saved_step+4 else None) if (v:=same_last()) else None,45)
    inp(1,0xffff);log('RECOVERY_MOVED '+str(positions(moved)))
    before=status();offsets=[len(t) for t in logs()];q(0,'savestate',op='load',slot=9)
    loaded=wait(lambda:done(before,'load'),130)
    # Require the framework to resume lockstep, plus a native actor output
    # near the exact saved position and HP, not just a successful ACK.
    def resumed():
        t=[x[o:] for x,o in zip(logs(),offsets)]
        r=[rows(x) for x in t]
        if not all(r):return None
        common=[v for v in r[0] if v in r[1]]
        if not common:return None
        candidates=[v for v in common if saved_step<=int(v[1])<=saved_step+3 and int(v[1])<int(moved[1]) and positions(v)[2]==pos[2] and max(abs(positions(v)[j]-pos[j]) for j in (0,1))<=180]
        if not candidates:return None
        ss=[q(i,'netplay_status') for i in (0,1)]
        if any(s['desync'] or not s['active'] for s in ss):return None
        return (candidates[0],ss)
    restored,ss=wait(resumed,130);log('RECOVERY_LOAD_RESTORED '+str(positions(restored)))
    return {'ok':True,'save_target_tick':tick,'saved_actor':pos,'saved_step':saved_step,'moved_actor':positions(moved),'moved_step':int(moved[1]),'restored_actor':positions(restored),'restored_step':int(restored[1]),'runtime_save_status':saved,'runtime_load_status':loaded,'netplay_status':ss,'scope':'authentic coordinated development save/load in one native session, not campaign save or rollback qualification'}
