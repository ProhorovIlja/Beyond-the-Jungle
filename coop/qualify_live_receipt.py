#!/usr/bin/env python3
"""Produce a compact non-asset receipt from one completed native fixture run.

The receipt does not assert a failed fixture passed. The driver exit and
complete stage gates are separate from the strict common-interval evidence.
It contains only hashes, counts and stage numbers, not paths or original data.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
from qualify_live_evidence import digest_rows, verify_digest_interval, verify_local_view_stats
from fixture_link import PROFILES, verify_link_result

STAGE = re.compile(r"BTJ_FIXTURE_PASS stage=(\d+) tick=(\d+)(?: |$)", re.M)
SUPPORT = re.compile(r"BTJ_P2_PLATFORM_SUPPORT tick=(\d+) (.+)")
REMOTE = re.compile(r"BTJ_P2_PLATFORM_REMOTE_UPDATE tick=(\d+) (.+)")
WRAP = re.compile(r"BTJ_P2_PLATFORM_NATIVE_WRAP tick=(\d+) (.+)")
TRACK = re.compile(r"BTJ_P2_PLATFORM_REMOTE_UPDATE tick=(\d+) id=(\d+) mode=(\d+) phase=(\d+)/(\d+) old=([-\d/]+) new=([-\d/]+) p1dist=(\d+) p2dist=(\d+)")
FALL = re.compile(r"BTJ_FIXTURE_PLATFORM_FALL tick=(\d+) phase=(\d+) support=(\d+)/(\d+) state=(\d+)/(\d+) base=(-?\d+)/(-?\d+) steps=(\d+)/(\d+) x=([-\d/]+) z=([-\d/]+) floor=(-?\d+) hp=(\d+)/(\d+)")
DROP = re.compile(r"BTJ_P2_PLATFORM_DROP tick=(\d+) (.+)")
SUPPORT_DETAIL = re.compile(r"BTJ_P2_PLATFORM_SUPPORT tick=(\d+) id=(\d+) from=([-\d/]+) to=([-\d/]+) delta=([-\d/]+) floor=(-?\d+) state=(\d+) p1_unchanged=1")
MODE5_REFERENCE = re.compile(r"BTJ_MODE5_REFERENCE tick=(\d+) phase=(\d+) pos=([-\d/]+) hp=(\d+)/(\d+)")
MODE5_EFFECT = re.compile(r"BTJ_PLATFORM_EFFECT tick=(\d+) path=(\d+) id=770 type=11 duration=(\d+) rotation=(\d+) pos=([-\d/]+) region=(\d+) before=(\d+) after=(\d+) flag=(\d+)")
MODE5_CONSUMER = re.compile(r"BTJ_PLATFORM_EFFECT_CONSUMER tick=(\d+) path=(\d+) id=770 duration=(\d+) remaining=(-?\d+) matches=(\d+) count=(\d+)")
JUMP_STEP = re.compile(r"BTJ_PLATFORM_JUMP_STEP tick=(\d+) path=(\d+) phase=(\d+) state=(\d+) base=(-?\d+) steps=(\d+) support=(\d+) x=(-?\d+) z=(-?\d+) other_state=(\d+) other_support=(\d+)")



def sha(path):
    h=hashlib.sha256()
    with Path(path).open('rb') as f:
        for chunk in iter(lambda:f.read(1024*1024),b''):h.update(chunk)
    return h.hexdigest()


def common_events(logs, pattern, bounds=None):
    a,b=[[(int(t),v) for t,v in pattern.findall(log) if bounds is None or bounds[0]<=int(t)<=bounds[1]] for log in logs]
    if not a or not b:
        return {"counts":[len(a),len(b)],"common":0,"match":not a and not b}
    first=max(a[0][0],b[0][0]);last=min(a[-1][0],b[-1][0])
    x,y=[[v for v in group if first<=v[0]<=last] for group in (a,b)]
    result={"counts":[len(a),len(b)],"common":len(x),"match":bool(x) and x==y,
            "first":first,"last":last}
    if pattern is SUPPORT and result["match"]:
        result["nonzero_carry"]=sum(bool(re.search(r"delta=(?!0/0(?: |$))[-\d/]+",v)) for _,v in x)
    return result


def track_cycle(logs,target,bounds,period=128):
    rows=[[v for v in TRACK.findall(t) if bounds[0]<int(v[0])<=bounds[1] and int(v[1])==target] for t in logs]
    a,b=rows
    match=bool(a) and a==b
    continuous=match and all((int(v[2]) in (2,3) and period==128 or int(v[2])==5 and period==64) and (int(v[3])+1)%period==int(v[4]) and
        int(v[7])>45000000 and int(v[8])<=45000000 for v in a) and all(
        int(x[0])<int(y[0]) and x[2]==y[2] and x[4]==y[3] and x[6]==y[5] for x,y in zip(a,a[1:]))
    wraps=sum(v[3:5]==(str(period-1),"0") for v in a)
    return {"target":target,"counts":[len(a),len(b)],"match":match,"phase_xyz_continuous":continuous,
        "wraps":wraps,"period":period,"full_cycle":bool(continuous and len(a)>=period and wraps)}


def fall_reference(logs,bounds=None):
    rows=[[v for v in FALL.findall(t) if bounds is None or bounds[0]<int(v[0])<=bounds[1]] for t in logs]
    a,b=rows
    if not a or not b:
        return {"counts":[len(a),len(b)],"match":False,"fall_reference_pass":False}
    first=max(int(a[0][0]),int(b[0][0]));last=min(int(a[-1][0]),int(b[-1][0]))
    x,y=[[v for v in group if first<=int(v[0])<=last] for group in rows]
    match=bool(x) and x==y
    support=[v for v in x if v[2:6]==("1","1","0","0") and v[6]==v[7]]
    fall=[v for v in x if v[2:6]==("0","0","33","33") and v[6]==v[7] and v[8]==v[9] and int(v[8])>0]
    prior=[v for v in support if fall and int(v[0])<int(fall[0][0])]
    recurrence=bool(prior and fall and int(fall[0][8])==1 and int(fall[0][6])-int(prior[-1][6])==5 and all(
        int(b[8])==int(a[8])+1 and int(b[6])-int(a[6])==5*int(b[8])**2 for a,b in zip(fall,fall[1:])))
    per_player=[sum(v[2+i]=="1" for v in x) for i in (0,1)]
    per_air=[sum(v[4+i]=="33" and int(v[8+i])>0 for v in x) for i in (0,1)]
    return {"counts":[len(a),len(b)],"common":len(x),"match":match,"supported_both":len(support),
        "support_per_player":per_player,"fall_per_player":per_air,"matched_fall_steps":len(fall),
        "first_step_and_recurrence":recurrence,"fall_reference_pass":bool(match and len(prior)>=3 and len(fall)>=6 and recurrence)}


def native_support_same_ticks(logs,target,bounds):
    updates=[[int(v[0]) for v in TRACK.findall(t) if int(v[1])==target and bounds[0]<int(v[0])<=bounds[1]] for t in logs]
    contacts=[[int(v[0]) for v in SUPPORT_DETAIL.findall(t) if int(v[1])==target and bounds[0]<int(v[0])<=bounds[1]] for t in logs]
    drop_counts=[sum(bounds[0]<int(tick)<=bounds[1] for tick,_ in DROP.findall(t)) for t in logs]
    return {"update_counts":list(map(len,updates)),"support_counts":list(map(len,contacts)),
            "exact_same_ticks":bool(updates[0]) and updates[0]==updates[1]==contacts[0]==contacts[1],
            "drop_counts":drop_counts}


def compare_native_reference(logs,reference,target,bounds):
    """Compare only independently matching live original P1 reference
    samples to matching canonical P2-only samples at the same native phase."""
    ref_rows=[{int(v[1]):(v[6],v[10].split("/")[0],v[11].split("/")[0]) for v in FALL.findall(t) if v[2:4]==("1","1") and v[6]==v[7]} for t in reference]
    ref={p:v for p,v in ref_rows[0].items() if ref_rows[1].get(p)==v}
    maps=[]
    for log in logs:
        support={int(v[0]):(v[5],*v[3].split("/")) for v in SUPPORT_DETAIL.findall(log) if int(v[1])==target}
        maps.append({int(v[4]):support[int(v[0])] for v in TRACK.findall(log) if
                     int(v[1])==target and bounds[0]<int(v[0])<=bounds[1] and int(v[0]) in support})
    phases=set(ref)&set(maps[0])&set(maps[1])
    matches=sum(ref[p]==maps[0][p]==maps[1][p] for p in phases)
    return {"reference_phases":len(ref),"common_phases":len(phases),"matched_phases":matches,
            "exact_match":bool(phases) and matches==len(phases),"native_phase_64_present":64 in phases,
            "native_phase_127_present":127 in phases,"native_phase_0_present":0 in phases}


def mode5_event_reference(logs,bounds=None):
    """Independent sanitized comparison of original phase records and one
    type11 shared record/consumer lifecycle, never a private effect draw."""
    refs=[MODE5_REFERENCE.findall(t) for t in logs]
    remote=[[v for v in TRACK.findall(t) if v[1:3]==("770","5") and (bounds is None or bounds[0]<int(v[0])<=bounds[1])] for t in logs]
    effect=[[v for v in MODE5_EFFECT.findall(t) if bounds is None or int(v[0])<=bounds[1]] for t in logs]
    consume=[[v for v in MODE5_CONSUMER.findall(t) if bounds is None or int(v[0])<=bounds[1]] for t in logs]
    refmatch=bool(refs[0]) and refs[0]==refs[1]
    remmatch=bool(remote[0]) and remote[0]==remote[1]
    a={int(v[1]):v[2] for v in refs[0]};b={int(v[4]):v[6] for v in remote[0]}
    phases=set(a)&set(b)
    matches=sum(a[p]==b[p] for p in phases)
    once=(effect[0]==effect[1] and consume[0]==consume[1] and
        len(effect[0])==len(consume[0])==2 and [v[1] for v in effect[0]]==["1","2"] and [v[1] for v in consume[0]]==["1","2"])
    same_fields=False;same_consumer=False;append_once=False
    out={"reference_counts":list(map(len,refs)),"remote_counts":list(map(len,remote)),
         "reference_match":refmatch,"remote_match":remmatch,"comparison_phases":len(phases),"matched_phases":matches,
         "effect_counts":list(map(len,effect)),"consumer_counts":list(map(len,consume)),"single_event_per_path":once}
    if once:
        x,y=effect[0];c,d=consume[0]
        same_fields=x[2:6]==y[2:6] and x[8]==y[8]=="1"
        append_once=int(y[7])==int(y[6])+1
        same_consumer=c[2:5]==d[2:5] and (x[0],y[0])==(c[0],d[0])
        out["native_duration"]=int(x[2]);out["consumer_remaining"]=int(c[3]);out["consumer_matches"]=int(c[4])
    out.update({"event_fields_match":same_fields,"one_remote_append":append_once,"consumer_lifecycle_match":same_consumer,
                "reference_event_pass":bool(refmatch and remmatch and len(refs[0])==len(remote[0])==len(phases)==matches==64 and once and same_fields and append_once and same_consumer)})
    return out


def platform_jump_reference(logs,driver):
    """Preserve native reference/remote jump evidence without inventing
    a matched landing when one actor failed or a camera gate failed."""
    rows=[JUMP_STEP.findall(t) for t in logs]
    a,b=rows
    common=min(len(a),len(b))
    exact=common>0 and a[:common]==b[:common]
    ref=[v for v in a[:common] if v[1]=="1"];remote=[v for v in a[:common] if v[1]=="2"]
    def landing(p):
        return bool(p) and p[0][3]=="14" and any(v[3]=="48" for v in p) and p[-1][3]=="28" and p[-1][5:7]==("0","1") and p[-1][4]==p[0][4]
    def trajectory(p):return [(v[3],v[4],v[5]) for v in p]
    same=bool(ref and remote) and trajectory(ref)==trajectory(remote)
    support_same=bool(ref and remote) and [v[6] for v in ref]==[v[6] for v in remote]
    phase_same=bool(ref and remote) and [v[2] for v in ref]==[v[2] for v in remote]
    def relative_xz(p):
        return [(int(v[7])-int(p[0][7]),int(v[8])-int(p[0][8])) for v in p] if p else []
    xz_same=bool(ref and remote) and relative_xz(ref)==relative_xz(remote)
    inputs=all(driver.count(x)==1 for x in ("ORIGINAL P1 CROSS_PRESS","ORIGINAL P1 CROSS_RELEASE","REMOTE P2 CROSS_PRESS","REMOTE P2 CROSS_RELEASE"))
    other=bool(ref) and all(v[9:11]==("0","1") for v in ref)
    return {"peer_record_counts":[len(a),len(b)],"common":common,"peer_match":exact,
            "original_samples":len(ref),"remote_samples":len(remote),"original_landing":landing(ref),
            "remote_landing":landing(remote),"vertical_state_counter_match":same,"actual_pad_press_release":inputs,
            "support_timing_match":support_same,"native_phase_match":phase_same,"relative_xz_match":xz_same,
            "other_player_standing_during_reference":other,
            "reference_jump_pass":bool(exact and landing(ref) and landing(remote) and same and support_same and (not phase_same or xz_same) and inputs and other)}


def platform_depart_reference(logs,driver):
    pat=re.compile(r"BTJ_PLATFORM_DEPART_STEP tick=(\d+) path=(\d+) phase=(\d+) state=(\d+) base=(-?\d+) steps=(\d+) support=(\d+) x=(-?\d+) z=(-?\d+) other_state=(\d+) other_support=(\d+) floor=(-?\d+) attr=(-?\d+) valid=(\d+) yaw=(\d+) heading=(\d+)")
    rows=[pat.findall(t) for t in logs]
    a,b=rows
    peer=bool(a) and a==b
    ref=[v for v in a if v[1]=="1"];remote=[v for v in a if v[1]=="2"]
    def landing(p):
        return bool(p) and p[0][3]=="1" and any(v[3]=="49" and v[6]=="0" for v in p) and p[-1][3] in ("9","37") and p[-1][5:7]==("0","0") and p[-1][4]==p[-1][11] and p[-1][13]=="1" and int(p[-1][12])<-3583 and ((int(p[-1][7])-int(p[0][7]))**2+(int(p[-1][8])-int(p[0][8]))**2)>=700**2
    inputs=all(driver.count(f"DEPART P{i} {what}")==1 for i in (1,2) for what in ("CROSS_PRESS","CROSS_RELEASE","DIRECTION_RELEASE"))
    other=bool(ref) and all(v[9:11]==("0","1") for v in ref)
    safe=not any("BTJ_P2_AIR_ROLLBACK" in t or "BTJ_P2_AIR_REJECT" in t for t in logs)
    # Strictly distinguish route qualification from exact same-phase parity.
    phase_same=bool(ref and remote) and [v[2] for v in ref]==[v[2] for v in remote]
    heading_same=bool(ref and remote) and [v[15] for v in ref]==[v[15] for v in remote]
    # The pickup-edge P1 sample is before its original root pose advances;
    # reconstruct the actual post-pose world coordinates at the guarded
    # native draw edge. P2's pose has already run at the pickup edge.
    postpat=re.compile(r"BTJ_PLATFORM_DEPART_POSTPOSE tick=(\d+) path=(\d+) p1=(-?\d+)/(-?\d+) p2=(-?\d+)/(-?\d+)")
    ticks={(v[0],v[1]) for v in a}
    posts=[[v for v in postpat.findall(t) if v[:2] in ticks] for t in logs]
    postmap={(v[0],v[1]):v for v in posts[0]}
    postvalid=posts[0]==posts[1] and len(posts[0])==len(postmap)==len(a)>0
    def offsets(p):
        if not p or not postvalid:return []
        coords=[tuple(map(int,postmap[v[:2]][2:4] if v[1]=="1" else postmap[v[:2]][4:6])) for v in p]
        return [(x-coords[0][0],z-coords[0][1],v[3],v[4],v[5],v[6]) for (x,z),v in zip(coords,p)]
    parity=bool(ref and remote and postvalid) and offsets(ref)==offsets(remote)
    vertical_support=bool(ref and remote) and [v[3:7] for v in ref]==[v[3:7] for v in remote]
    # Relative post-pose step differences are useful even when pad delivery
    # advanced the platform by a different native phase. They do not prove
    # exact trajectory parity.
    prelanding_dx=None;landing_dx=None
    aoff,boff=offsets(ref),offsets(remote)
    if aoff and boff and len(aoff)==len(boff)>1:
        prelanding_dx=boff[-2][0]-aoff[-2][0]
        landing_dx=boff[-1][0]-aoff[-1][0]
    # Remove the actual validated slot583 carry for each supported sample.
    # In path1 the other (standing) actor is on the same original polygon
    # and provides the same-tick native platform translation reference.
    # In path2 the moving actor's own exact support transaction supplies it.
    carrypat=re.compile(r"BTJ_P2_PLATFORM_SUPPORT tick=(\d+) id=583 from=[-\d/]+ to=[-\d/]+ delta=(-?\d+)/(-?\d+) floor=-?\d+ state=\d+ p1_unchanged=1")
    expected_carries={v[0] for v in a if v[6]=="1"}
    carries=[[v for v in carrypat.findall(t) if v[0] in expected_carries] for t in logs]
    carrymap={v[0]:(int(v[1]),int(v[2])) for v in carries[0]}
    carryvalid=bool(expected_carries) and carries[0]==carries[1] and len(carries[0])==len(carrymap)==len(expected_carries)
    def normalized(p):
        values=offsets(p)
        if not carryvalid or not values:return []
        cx=cz=0;out=[]
        for i,(row,v) in enumerate(zip(p,values)):
            if i and row[6]=="1":
                dx,dz=carrymap[row[0]];cx+=dx;cz+=dz
            out.append((v[0]-cx,v[1]-cz,*v[2:]))
        return out
    norm_a,norm_b=normalized(ref),normalized(remote)
    norm_match=bool(norm_a and norm_b) and norm_a==norm_b
    hostpat=re.compile(r"BTJ_PLATFORM_DEPART_HOST_IDLE tick=(\d+) state=(\d+) held=(\d+) pressed=(\d+) dx=(-?\d+) dz=(-?\d+)")
    remote_ticks={v[0] for v in remote}
    hosts=[[v for v in hostpat.findall(t) if v[0] in remote_ticks] for t in logs]
    hostvalid=bool(remote) and hosts[0]==hosts[1] and len(hosts[0])==len(remote) and all(v[1] in ("0","2","3","35","54") and v[2:4]==("0","0") and int(v[4])**2+int(v[5])**2<=256**2 for v in hosts[0])
    steerpat=re.compile(r"BTJ_P2_AIR_STEER tick=(\d+) angle=(\d+) speed=16")
    steers=[[v for v in steerpat.findall(t) if v[0] in remote_ticks] for t in logs]
    steervalid=bool(steers[0]) and steers[0]==steers[1]
    geometry=bool(peer and landing(ref) and landing(remote) and other and safe and postvalid and hostvalid and steervalid and vertical_support and carryvalid and (not heading_same or norm_match) and (not (phase_same and heading_same) or parity))
    return {"peer_match":peer,"original_samples":len(ref),"remote_samples":len(remote),"original_landing":landing(ref),"remote_landing":landing(remote),"actual_pad_press_release":inputs,"other_stayed_supported":other,"no_fallback":safe,"native_phase_match":phase_same,"heading_match":heading_same,"trajectory_match":parity,"vertical_support_match":vertical_support,"actual_carry_samples":len(carries[0]),"actual_carry_match":carryvalid,"normalized_motion_match":norm_match,"relative_x_delta_before_landing":prelanding_dx,"relative_x_delta_on_landing":landing_dx,"paired_postpose_samples":len(posts[0]),"postpose_match":postvalid,"host_neutral":hostvalid,"original_steering_steps":len(steers[0]),"steering_peer_match":steervalid,"geometry_pass":geometry,"departure_pass":bool(geometry and inputs)}


def platform_walk_reference(logs,driver):
    pat=re.compile(r"BTJ_PLATFORM_WALK_STEP tick=(\d+) phase=(\d+) state=(\d+)/(\d+) support=(\d+)/(\d+) base=(-?\d+)/(-?\d+) steps=(\d+)/(\d+) x=(-?\d+)/(-?\d+) z=(-?\d+)/(-?\d+) terrain=(-?\d+)/(-?\d+) valid=(\d+)/(\d+) drift=(-?\d+)/(-?\d+) private=(-?\d+)/(-?\d+)")
    rows=[pat.findall(t) for t in logs]
    a,b=rows
    peer=bool(a) and a==b
    ready=[re.findall(r"BTJ_PLATFORM_WALK_READY tick=(\d+) phase=(\d+) pad=(\d+) heading=(\d+) base=(-?\d+)",t) for t in logs]
    start=int(ready[0][0][4]) if ready[0] and ready[0]==ready[1] else None
    def actor(i):
        walk=any(v[2+i]=="8" and v[4+i]=="1" for v in a)
        fall=[v for v in a if v[2+i]=="33" and v[4+i]=="0" and int(v[8+i])>0]
        first=fall[:5]
        recurrence=bool(start is not None and len(first)==5 and [int(v[8+i]) for v in first]==list(range(1,6)))
        if recurrence:
            recurrence=all(int(v[6+i])==start+sum(5*n*n for n in range(1,j+1)) for j,v in enumerate(first,1))
        return walk,fall,recurrence
    w1,f1,r1=actor(0);w2,f2,r2=actor(1)
    ticks={v[0] for v in a}
    posts=[[v for v in re.findall(r"BTJ_PLATFORM_WALK_POSTPOSE tick=(\d+) p1=(-?\d+)/(-?\d+) p2=(-?\d+)/(-?\d+)",t) if v[0] in ticks] for t in logs]
    postvalid=posts[0]==posts[1] and len(posts[0])==len(ticks)>0
    sameticks=bool(f1 and f2) and [v[0] for v in f1[:5]]==[v[0] for v in f2[:5]]
    postmap={v[0]:v for v in posts[0]}
    parity=bool(sameticks and postvalid) and all(postmap[v[0]][1:3]==postmap[v[0]][3:5] for v in f1[:5])
    drop=[re.findall(r"BTJ_P2_WALK_DROP tick=(\d+) prior=(-?\d+) floor=(-?\d+) mean=(-?\d+)/(-?\d+)",t) for t in logs]
    drop_ok=bool(drop[0] and drop[0]==drop[1] and len(drop[0])==1 and int(drop[0][0][2])-int(drop[0][0][1])>256)
    inputs=all(driver.count(f"WALK P{i} DIRECTION_{what}")==1 for i in (1,2) for what in ("PRESS","RELEASE"))
    nofallback=not any("BTJ_P2_AIR_ROLLBACK" in t or "BTJ_P2_AIR_REJECT" in t for t in logs)
    geometry=bool(peer and w1 and w2 and r1 and r2 and drop_ok and postvalid and nofallback and (not sameticks or parity))
    return {"peer_match":peer,"original_walk":w1,"remote_walk":w2,"original_fall_samples":len(f1),"remote_fall_samples":len(f2),"original_fall_recurrence":r1,"remote_fall_recurrence":r2,"same_fall_ticks":sameticks,"same_tick_postpose_match":parity,"postpose_samples":len(posts[0]),"postpose_match":postvalid,"native_class2_drop":drop_ok,"no_fallback":nofallback,"actual_direction_press_release":inputs,"geometry_pass":geometry,"walk_fall_pass":bool(geometry and inputs)}


def native_context_reference(logs,driver):
    p=re.compile(r"BTJ_NATIVE_CONTEXT_PROBE tick=(\d+) native_state=(\d+) frame=(\d+) input=([0-9a-f]+)/([0-9a-f]+) root=(\d+) delta=(-?\d+)/(-?\d+) gp_words=(\d+) other_words=(\d+) private_words=(\d+) p1_body_words=(\d+) blocked=(\d+)/(\d+) restored=(\d+) charged=(\d+) cycles=(\d+)")
    rows=[p.findall(t) for t in logs]
    peer=len(rows[0])==len(rows[1])==1 and rows[0]==rows[1]
    row=rows[0][0] if rows[0] else None
    valid=bool(peer and row[1]=="1" and int(row[4],16)&0x40 and row[5]=="1" and int(row[10])>0 and row[11:16]==("0","0","0","1","0"))
    inputs=driver.count("CONTEXT P2 UP_CROSS_PRESS")==1 and driver.count("CONTEXT P2 UP_CROSS_RELEASE")==1
    return {"peer_match":peer,"native_actor_state":int(row[1]) if row else None,"private_body_words":int(row[10]) if row else 0,
            "original_body_writes":int(row[11]) if row else None,"blocked_device_reads":int(row[12]) if row else None,
            "blocked_device_writes":int(row[13]) if row else None,"restored":bool(row and row[14]=="1"),"charged":bool(row and row[15]=="1"),
            "direct_gp_changed_words":int(row[8]) if row else None,"other_main_changed_words":int(row[9]) if row else None,
            "actual_input":inputs,"probe_pass":valid,"dryrun_pass":bool(valid and inputs)}


NATIVE_PERSIST_PATTERN=re.compile(r"BTJ_NATIVE_PERSIST_STEP tick=(\d+) step=(\d+) state=(\d+) frame=(\d+) input=([0-9a-f]+)/([0-9a-f]+) position=(-?\d+)/(-?\d+) delta=(-?\d+)/(-?\d+) base=(-?\d+) floor=(-?\d+) hp=(\d+) p1_body_words=(\d+) blocked=(\d+)/(\d+) restored=(\d+) charged=(\d+)/(\d+)/(\d+) cycles=(\d+)/(\d+)/(\d+) committed=(\d+)")

def native_persistent_reference(logs,driver):
    rows=[NATIVE_PERSIST_PATTERN.findall(t) for t in logs]
    peer=bool(rows[0] and rows[0]==rows[1])
    r=rows[0]
    consecutive=len(r)==24 and all(int(v[1])==i+1 and (i==0 or int(v[0])==int(r[i-1][0])+3) for i,v in enumerate(r))
    isolation=bool(r and all(v[13:20]==("0","0","0","1","0","0","0") and v[23]=="1" and all(int(c)>0 for c in v[20:23]) for v in r))
    continuity=bool(r and all(int(v[6])-int(prev[6])==int(v[8]) and int(v[7])-int(prev[7])==int(v[9]) for prev,v in zip(r,r[1:])))
    native_input=bool(r and int(r[0][5],16)&0x40 and any(int(v[4],16)==0 for v in r[1:]))
    varied=len({(v[2],v[3]) for v in r})>1
    motion=bool(r and any(int(v[8]) or int(v[9]) for v in r[1:]))
    geometry=bool(peer and consecutive and isolation and continuity and native_input and varied and motion)
    inputs=driver.count("CONTEXT P2 UP_CROSS_PRESS")==1 and driver.count("CONTEXT P2 UP_CROSS_RELEASE")==1
    return {"peer_match":peer,"steps":len(r),"consecutive":consecutive,"isolation":isolation,"position_continuity":continuity,
            "native_input_press_release":native_input,"native_animation_progress":varied,"motion_after_first_step":motion,
            "states":sorted({int(v[2]) for v in r}),"actual_input":inputs,"geometry_pass":geometry,"persistent_pass":bool(geometry and inputs)}


def native_batch_reference(logs,driver,limit=120):
    rows=[NATIVE_PERSIST_PATTERN.findall(t) for t in logs];r=rows[0]
    peer=bool(r and r==rows[1]);consecutive=len(r)==limit and all(int(v[1])==i+1 and (i==0 or int(v[0])==int(r[i-1][0])+3) for i,v in enumerate(r))
    isolation=bool(r and all(v[13:20]==("0","0","0","1","0","0","0") and v[23]=="1" and all(int(c)>0 for c in v[20:23]) for v in r))
    place=re.compile(r"BTJ_NATIVE_BATCH_PLACE tick=(\d+) after_step=24 id=(\d+) xyz=(-?\d+)/(-?\d+)/(-?\d+) state=0")
    placements=[place.findall(t) for t in logs]
    cp_place=re.compile(r"BTJ_NATIVE_CP_PLACE tick=(\d+) after_step=120 id=(\d+) xyz=(-?\d+)/(-?\d+)/(-?\d+) state=(\d+) timer=(\d+)")
    cps=[cp_place.findall(t) for t in logs]
    placement_ok=placements[0]==placements[1] and len(placements[0])<=1 and cps[0]==cps[1] and len(cps[0])==(1 if limit==240 else 0)
    continuity=True
    for i,(prev,v) in enumerate(zip(r,r[1:]),2):
        prior_x,prior_z=int(prev[6]),int(prev[7])
        if i==25 and placements[0]:
            prior_x,prior_z=int(placements[0][0][2]),int(placements[0][0][4])
        if i==121 and cps[0]:
            prior_x,prior_z=int(cps[0][0][2]),int(cps[0][0][4])
        continuity&=int(v[6])-prior_x==int(v[8]) and int(v[7])-prior_z==int(v[9])
    required={"CROUCH":0x0008,"ROLL":0x1008,"ATTACK":0x0080,"CROUCH_ATTACK":0x0088,"CYCLE":0x0010,"USE":0x0020,"HEALTH":0x0004}
    inputs={k:bool(any(int(v[4],16)==m for v in r)) for k,m in required.items()}
    action_states={k:sorted({int(v[2]) for v in r if int(v[4],16)==m}) for k,m in required.items()}
    scheduled=all(driver.count("BATCH P2 "+k+" ")==1 for k in required)
    geometry=bool(peer and consecutive and isolation and placement_ok and continuity and all(inputs.values()))
    return {"peer_match":peer,"steps":len(r),"consecutive":consecutive,"isolation":isolation,"placement_match":placement_ok,
      "position_continuity":bool(r and continuity),"native_input_delivery":inputs,"native_input_states":action_states,
      "actual_batch_schedule":scheduled,"batch_geometry_pass":geometry,"batch_pass":bool(geometry and scheduled)}

def native_pickup_reference(logs,driver):
    contacts=re.compile(r"BTJ_NATIVE_PICKUP_CONTACT tick=(\d+) id=(\d+) d1=(\d+) d2=(\d+) xyz=(-?\d+)/(-?\d+)/(-?\d+) action=(\d+)")
    witnesses=re.compile(r"BTJ_NATIVE_PICKUP_WITNESS tick=(\d+) id=(\d+) pc=([0-9a-f]+) state=(\d+) timer=(\d+) p1=(\d+) p2=(\d+) shared=(\d+)")
    commits=re.compile(r"BTJ_NATIVE_PICKUP_COMMIT tick=(\d+) id=(\d+) state=(\d+) timer=(\d+) ledger=(\d+) p1=(\d+) p2=(\d+) shared=(\d+) count=(\d+)")
    c=[contacts.findall(t) for t in logs];w=[witnesses.findall(t) for t in logs];k=[commits.findall(t) for t in logs]
    peer=bool(c[0] and c[0]==c[1] and w[0] and w[0]==w[1] and k[0] and k[0]==k[1] and len(w[0])==len(k[0]))
    witness_by_id={v[1]:v for v in w[0]};commit_by_id={v[1]:v for v in k[0]}
    unique=bool(peer and len(witness_by_id)==len(w[0])==len(commit_by_id)==len(k[0]) and witness_by_id.keys()==commit_by_id.keys())
    categories={"80045920":1,"80045a7c":5}
    contacts_ok=bool(unique and all(any(v[0]==row[0] and v[1]==row[1] and int(v[2])>79999>=int(v[3]) for v in c[0]) for row in w[0]))
    states=bool(unique and all(row[3]=="0" and row[2] in categories and commit_by_id[row[1]][2:5]==("2","100","3") for row in w[0]))
    balances=bool(unique and states)
    if balances:
        first=w[0][0];p2=int(first[6]);shared=int(first[7]);p1=int(first[5])
        for number,end in enumerate(k[0],1):
            row=witness_by_id[end[1]];units=categories[row[2]]
            p2+=units;shared+=units;p1+=units
            if int(end[8])!=number or int(end[6])!=p2 or int(end[7])!=shared or int(end[5])<p1:
                balances=False;break
        balances=balances and int(k[0][-1][5])==p1
    valid=bool(peer and unique and contacts_ok and states and balances)
    inputs=driver.count("CONTEXT P2 UP_CROSS_PRESS")==1 and driver.count("CONTEXT P2 UP_CROSS_RELEASE")==1
    return {"peer_match":peer,"contact_count":len(c[0]),"original_grant_count":len(w[0]),"commit_count":len(k[0]),
            "distinct_slots":sorted(map(int,witness_by_id)),"unique_slot_grants":unique,"original_sites":sorted({v[2] for v in w[0]}),
            "contact_selection":contacts_ok,"native_consumed_state":states,"balance_totals":balances,
            "event_pass":valid,"actual_input":inputs,"pickup_pass":bool(valid and inputs)}


def native_checkpoint_reference(logs):
    patterns={
      "placed":r"BTJ_NATIVE_CP_PLACE tick=(\d+) after_step=120 id=(\d+) xyz=(-?\d+)/(-?\d+)/(-?\d+) state=(\d+) timer=(\d+)",
      "witness":r"BTJ_NATIVE_CP_WITNESS tick=(\d+) id=(\d+) pc=([0-9a-f]+) state=(\d+) timer=(\d+) xyz=(-?\d+)/(-?\d+)/(-?\d+)",
      "commit":r"BTJ_NATIVE_CP_COMMIT tick=(\d+) id=(\d+) state=(\d+) timer=(\d+) xyz=(-?\d+)/(-?\d+)/(-?\d+) p1root=([0-9a-f]+)",
      "seed":r"BTJ_NATIVE_CP_RESPAWN_SEED tick=(\d+) hp=(\d+) lives=(\d+) away=(-?\d+)/(-?\d+) checkpoint=(-?\d+)/(-?\d+)",
      "respawn":r"BTJ_NATIVE_CP_RESPAWN tick=(\d+) id=(\d+) xyz=(-?\d+)/(-?\d+)/(-?\d+) hp=(\d+) lives=(\d+)/(\d+) p1lives=(\d+)/(\d+) p1hp=(\d+)/(\d+) native_cycles=(\d+) restored=(\d+)",
      "timer":r"BTJ_NATIVE_CP_TIMER tick=(\d+) id=(\d+) before=(\d+)/(\d+) after=(\d+)/(\d+)",
      "stage":r"BTJ_FIXTURE_PASS stage=63 tick=(\d+) native_grants=(\d+) distinct_slots=(\d+) cp=(\d+) respawn=(\d+) region_passes=(\d+) region_restores=(\d+)"
    }
    rows={k:[re.findall(p,t) for t in logs] for k,p in patterns.items()}
    peer=all(a==b for a,b in rows.values())
    singles=all(len(rows[k][0])==1 for k in ("placed","witness","commit","seed","respawn","stage"))
    valid=False;timers=False;independent=False;regions=False
    if peer and singles:
        p,w,c,s,r,g=[rows[k][0][0] for k in ("placed","witness","commit","seed","respawn","stage")]
        timers=all((v[2]=="1" and int(v[3])>=1 and int(v[5])==int(v[3])-1 and v[4]==("0" if int(v[5])==0 else "1")) or (v[2:6]==("0","0","1","128")) for v in rows["timer"][0])
        timer_rows=rows["timer"][0]
        # At least one real grant transition for the same checkpoint and a
        # monotonically advancing native timer trace, not all([]) == True.
        timers=timers and bool(timer_rows) and all(v[1]==c[1] for v in timer_rows)
        timers=timers and all(int(a[0])<int(b[0]) for a,b in zip(timer_rows,timer_rows[1:]))
        timers=timers and sum(v[2:6]==("0","0","1","128") and int(w[0])<=int(v[0])<=int(c[0]) for v in timer_rows)==1
        if p[5]=="1":
            timers=timers and any(v[4:6]==("0","0") and int(p[0])<=int(v[0])<=int(w[0]) for v in timer_rows)
        independent=r[5]=="255" and int(r[6])==int(r[7])+1 and r[8]==r[9] and r[10]==r[11] and int(r[12])>0 and r[13]=="1"
        regions=int(g[5])>0 and g[5]==g[6] and g[4]=="1"
        valid=bool(p[1]==w[1]==c[1]==r[1]==g[3] and w[2:5]==("80045780","0","0") and c[2:4]==("1","128") and w[5:8]==c[4:7]==r[2:5]
            and s[1]=="0" and s[2]==r[6] and s[3:5]!=s[5:7] and s[5:7]==(c[4],c[6])
            and int(p[0])<=int(w[0])<=int(c[0])<int(s[0])==int(r[0])<=int(g[0]) and timers and independent and regions)
    return {"peer_match":peer,"complete_original_commit":singles,"original_timer_steps":len(rows["timer"][0]),
            "native_timer_recurrence":timers,"independent_native_respawn":independent,"region_list_restored":regions,"checkpoint_pass":valid}


# Terminal-stage contracts from the existing driver and probe headers.
# Never infer a successful profile solely from which optional trace lines
# happened to survive log capture. Stage 62 has two legitimate profiles.
NATIVE_PROFILES={
    "context":(60,{"native_context_probe":"dryrun_pass"}),
    "persistent":(61,{"native_persistent":"persistent_pass"}),
    "pickup":(62,{"native_persistent":"persistent_pass","native_pickup":"pickup_pass"}),
    "batch":(62,{"native_batch":"batch_pass","native_pickup":"pickup_pass"}),
    "world":(63,{"native_batch":"batch_pass","native_pickup":"pickup_pass","native_checkpoint":"checkpoint_pass"}),
}


def native_profile_gate(logs, driver, events, stages, parsed, requested=None):
    if requested is not None and requested not in NATIVE_PROFILES:
        raise ValueError("unknown native profile")
    terminal={stage for group in stages for stage,_ in group if stage in (60,61,62,63)}
    declared=[line.split(maxsplit=1)[-1].strip() for line in driver.splitlines()
              if line=="NATIVE_PROFILE" or line.startswith("NATIVE_PROFILE ")]
    if not terminal and requested is None and not declared:
        return None
    if declared and (len(declared)!=1 or declared[0] not in NATIVE_PROFILES):
        return {"pass":False,"profile":requested,"errors":["invalid_driver_profile_declaration"]}
    if declared and requested is not None and declared[0]!=requested:
        return {"pass":False,"profile":requested,"errors":["driver_profile_mismatch"]}
    selected=requested or (declared[0] if declared else None)
    batch_hint=("BATCH P2 " in driver or any("BTJ_NATIVE_BATCH_PLACE " in t or
        len(NATIVE_PERSIST_PATTERN.findall(t))>24 for t in logs))
    inferred={60:"context",61:"persistent",62:"batch" if batch_hint else "pickup",63:"world"}
    profile=selected or (inferred[next(iter(terminal))] if len(terminal)==1 else None)
    if profile is None:
        return {"pass":False,"profile":None,"errors":["ambiguous_or_missing_terminal_stage"]}
    stage,required=NATIVE_PROFILES[profile]
    errors=[]
    # Stage 62 did not distinguish legacy pickup from batch in the terminal
    # marker. A truncated 120-step run could otherwise look like 24 steps.
    if profile=="pickup" and selected is None:
        errors.append("ambiguous_legacy_stage62_requires_profile")
    if terminal!={stage} or any(len(group)!=1 or group[0][0]!=stage for group in stages):
        errors.append("wrong_terminal_stage")
    if len(events[0])!=1 or events[0]!=events[1]:
        errors.append("stage_payload_mismatch")
    for section,key in required.items():
        if parsed.get(section,{}).get(key) is not True:
            errors.append("missing_or_failed:"+section)
    if profile=="pickup" and batch_hint:
        errors.append("batch_evidence_in_pickup_profile")
    if profile in ("batch","world"):
        wanted=240 if profile=="world" else 120
        if parsed.get("native_batch",{}).get("steps")!=wanted:
            errors.append("wrong_actor_step_count")
    if profile in ("pickup","batch","world"):
        marker=events[0][0] if len(events[0])==1 else ""
        pattern=(r"BTJ_FIXTURE_PASS stage=63 tick=\d+ native_grants=(\d+) distinct_slots=(\d+) cp=\d+ respawn=1 region_passes=\d+ region_restores=\d+"
          if profile=="world" else r"BTJ_FIXTURE_PASS stage=62 tick=\d+ native_grants=(\d+) distinct_slots=(\d+) state=2 ledger=3")
        match=re.fullmatch(pattern,marker.strip())
        pickup=parsed.get("native_pickup",{})
        if match is None:
            errors.append("missing_grant_counters")
        else:
            grants,slots=map(int,match.groups())
            if not (grants>0 and grants==slots==pickup.get("commit_count")==pickup.get("original_grant_count")==len(pickup.get("distinct_slots",[]))):
                errors.append("grant_count_mismatch")
    # Exact expected terminal payload for the single-step/24-step profiles.
    elif len(events[0])==1:
        pattern=(r"BTJ_FIXTURE_PASS stage=60 tick=\d+ actual_native_actor=1 restore=1" if profile=="context"
          else r"BTJ_FIXTURE_PASS stage=61 tick=\d+ actual_native_actor=1 actual_native_collision=1 commits=24")
        if not re.fullmatch(pattern,events[0][0].strip()):
            errors.append("invalid_terminal_payload")
    return {"pass":not errors,"profile":profile,
            "profile_explicit":selected is not None,"errors":errors}


def link_profile_gate(driver,requested=None):
    if requested is not None and requested not in PROFILES:
        raise ValueError("unknown fixture link profile")
    declared=[line.split(maxsplit=1)[-1] for line in driver.splitlines() if
              line=="NET_FAULT_PROFILE" or line.startswith("NET_FAULT_PROFILE ")]
    results=[line[len("NET_FAULT_RESULT "):] for line in driver.splitlines() if line.startswith("NET_FAULT_RESULT ")]
    if not declared and not results and requested is None:return None
    if len(declared)!=1 or declared[0] not in PROFILES or (requested and declared[0]!=requested):
        return {"pass":False,"profile":requested,"error":"missing_or_mismatched_link_declaration"}
    if len(results)!=1:
        return {"pass":False,"profile":declared[0],"error":"missing_or_duplicate_link_result"}
    try:result=json.loads(results[0])
    except ValueError:
        return {"pass":False,"profile":declared[0],"error":"malformed_link_result"}
    return {"pass":verify_link_result(result,declared[0]),"profile":declared[0],"result":result}


def receipt(logs, driver, stats, exit_code, native_profile=None, link_profile=None):
    if len(logs)!=2:raise ValueError("two logs required")
    events=[re.findall(r'BTJ_FIXTURE_PASS.*',t) for t in logs]
    stages=[[(int(a),int(b)) for a,b in STAGE.findall(t)] for t in logs]
    complete=all('BTJ_FIXTURE_COMPLETE' in t and 'BTJ_FIXTURE_FAIL' not in t for t in logs)
    r={"driver_exit":exit_code,"full_pass":exit_code==0 and complete and bool(stages[0]) and stages[0]==stages[1],
       "stages":stages,"fixture_complete":complete,"driver_clean_peer_exit":"RESULT [0, 0]" in driver,
       "support":common_events(logs,SUPPORT),"remote_platform":common_events(logs,REMOTE)}
    try:
        # Even a failed placement may have matching boot samples, but only
        # report qualifying stage-bracketed native evidence if one passed.
        n,a,b=verify_digest_interval(logs,events[0])
        r["sampled_canonical"]={"count":n,"first":a,"last":b,"match":True}
    except ValueError:
        r["sampled_canonical"]={"match":False,"stage_bracketed":False}
    if stages[0] and stages[0]==stages[1]:
        bounds=(stages[0][0][1],stages[0][-1][1])
        r["support_through_final_stage"]=common_events(logs,SUPPORT,bounds)
        r["remote_through_final_stage"]=common_events(logs,REMOTE,bounds)
        if any(WRAP.search(t) for t in logs):
            r["native_wrap_through_final_stage"]=common_events(logs,WRAP,bounds)
            # Mode3 has an independently qualified original reference
            # stage before the remote cycle. Use only its final two stage
            # markers for remote bounds, not the reference support window.
            finalstage=stages[0][-1][0]
            target=re.search(rf"BTJ_FIXTURE_PASS stage={finalstage} tick=\d+ id=(\d+)",logs[0])
            if target:
                ident=int(target.group(1))
                cycle_bounds=(stages[0][-2][1],stages[0][-1][1]) if len(stages[0])>=2 else bounds
                mode5=ident==770 and any(MODE5_REFERENCE.search(t) for t in logs)
                r["track_cycle"]=track_cycle(logs,ident,cycle_bounds,64 if mode5 else 128)
                if mode5:
                    r["mode5_effect_reference"]=mode5_event_reference(logs,cycle_bounds)
                    contact=native_support_same_ticks(logs,ident,cycle_bounds)
                    if any(contact["support_counts"]):r["continuous_support"]=contact
                else:
                    r["continuous_support"]=native_support_same_ticks(logs,ident,cycle_bounds)
                if finalstage==47 and any(FALL.search(t) for t in logs):
                    r["original_reference_comparison"]=compare_native_reference(logs,logs,ident,cycle_bounds)
    category=re.search(r"NATIVE_MODE5_EFFECT_CATEGORY (\d+)/(\d+)",driver)
    if category:
        a,b=map(int,category.groups())
        r["native_mode5_effect_category"]={"peer_values":[a,b],"match":a==b,
            "original_draw_switch_valid":a==b and a<5}
    if any(JUMP_STEP.search(t) for t in logs):
        r["native_platform_jump"]=platform_jump_reference(logs,driver)
    if any("BTJ_PLATFORM_DEPART_READY" in t or "BTJ_PLATFORM_DEPART_STEP" in t for t in logs):
        r["native_platform_departure"]=platform_depart_reference(logs,driver)
    if any("BTJ_PLATFORM_WALK_READY" in t or "BTJ_PLATFORM_WALK_STEP" in t for t in logs):
        r["native_platform_walk"]=platform_walk_reference(logs,driver)
    if any("BTJ_NATIVE_PICKUP_" in t for t in logs):
        r["native_pickup"]=native_pickup_reference(logs,driver)
    if any("BTJ_NATIVE_CP_PLACE " in t for t in logs):
        r["native_checkpoint"]=native_checkpoint_reference(logs)
        r["native_batch"]=native_batch_reference(logs,driver,240)
    elif "BATCH P2 " in driver:
        r["native_batch"]=native_batch_reference(logs,driver)
    elif any("BTJ_NATIVE_PERSIST_STEP " in t for t in logs):
        r["native_persistent"]=native_persistent_reference(logs,driver)
    if any("BTJ_NATIVE_CONTEXT_PROBE " in t for t in logs):
        r["native_context_probe"]=native_context_reference(logs,driver)
    if any(MODE5_REFERENCE.search(t) for t in logs) and "mode5_effect_reference" not in r:
        r["mode5_effect_reference"]=mode5_event_reference(logs)
    if any(FALL.search(t) for t in logs):
        # Even if the final fixture stage failed, preserve the common
        # actual reference samples, without promoting the whole run.
        window=(stages[0][0][1],stages[0][-1][1]) if len(stages[0])>=2 and stages[0]==stages[1] else None
        if len(stages[0])>=3 and stages[0][-1][0]==47:
            reference_window=(stages[0][0][1],stages[0][1][1])
            r["native_standing_reference"]=fall_reference(logs,reference_window)
        else:
            r["native_fall_reference"]=fall_reference(logs,window)
        r["private_drop"]=common_events(logs,DROP,window)
    if stats:
        count=stats[1]["local_views"]
        r["local_views"]={"count":count,"attempts":stats[1]["local_attempts"],"restores":stats[1]["verify_checks"],"mismatches":stats[1]["verify_mismatch"],"leaks":stats[1]["vram_leaks"],"verified":False}
        try:
            verify_local_view_stats(stats,count)
            r["local_views"]["verified"]=True
        except ValueError:pass
    if r["full_pass"] and (not r["sampled_canonical"]["match"] or not r["driver_clean_peer_exit"] or (stats and not r["local_views"]["verified"]) or
        ("native_platform_jump" in r and not r["native_platform_jump"]["reference_jump_pass"]) or
        ("native_platform_departure" in r and not r["native_platform_departure"]["departure_pass"]) or
        ("native_platform_walk" in r and not r["native_platform_walk"]["walk_fall_pass"]) or
        ("native_context_probe" in r and not r["native_context_probe"]["dryrun_pass"]) or
        ("native_persistent" in r and not r["native_persistent"]["persistent_pass"]) or
        ("native_pickup" in r and not r["native_pickup"]["pickup_pass"]) or
        ("native_batch" in r and not r["native_batch"]["batch_pass"]) or
        ("native_checkpoint" in r and not r["native_checkpoint"]["checkpoint_pass"])):
        r["full_pass"]=False
    gate=native_profile_gate(logs,driver,events,stages,r,native_profile)
    if gate is not None:
        r["native_profile_gate"]=gate
        if not gate["pass"]:r["full_pass"]=False
    link=link_profile_gate(driver,link_profile)
    if link is not None:
        r["link_profile_gate"]=link
        if not link["pass"]:r["full_pass"]=False
    return r


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--run-dir',type=Path,required=True)
    p.add_argument('--driver-log',type=Path,required=True)
    p.add_argument('--exe',type=Path,required=True)
    p.add_argument('--exit-code',type=int,required=True)
    p.add_argument('--reference-run-dir',type=Path,help='optional actual original P1 comparison logs')
    p.add_argument('--native-profile',choices=tuple(NATIVE_PROFILES),help='expected focused native profile; use explicitly for stage 62 batch vs pickup')
    p.add_argument('--link-profile',choices=tuple(PROFILES),help='require evidence for a specific loopback WAN fault profile')
    p.add_argument('--output',type=Path,required=True)
    a=p.parse_args()
    paths=[a.run_dir/f'peer{i}.log' for i in range(2)]
    logs=[v.read_text(errors='replace') for v in paths]
    stats_path=a.run_dir/'render-pass-stats.json'
    stats=json.loads(stats_path.read_text()) if stats_path.exists() else None
    r=receipt(logs,a.driver_log.read_text(errors='replace'),stats,a.exit_code,a.native_profile,a.link_profile)
    r['sha256']={'peers':[sha(v) for v in paths],'driver':sha(a.driver_log),'fixture':sha(a.exe)}
    if a.reference_run_dir:
        refpaths=[a.reference_run_dir/f"peer{i}.log" for i in range(2)]
        if len(r["stages"][0])>=2 and r["stages"][0]==r["stages"][1] and "track_cycle" in r:
            bounds=(r["stages"][0][0][1],r["stages"][0][-1][1])
            r["original_reference_comparison"]=compare_native_reference(logs,[v.read_text(errors="replace") for v in refpaths],r["track_cycle"]["target"],bounds)
            r["sha256"]["reference_peers"]=[sha(v) for v in refpaths]

    a.output.write_text(json.dumps(r,indent=2,sort_keys=True)+'\n')

if __name__=='__main__':main()
