import unittest
from qualify_live_receipt import common_events,receipt,SUPPORT,WRAP,track_cycle,fall_reference,compare_native_reference,mode5_event_reference,platform_jump_reference,platform_depart_reference,platform_walk_reference,native_context_reference,native_persistent_reference,native_pickup_reference,native_batch_reference,native_checkpoint_reference
from qualify_live_evidence import DIGEST_FIELDS

def log(stage=True,complete=True,fail=False,suffix=''):
    p=' '.join(k+'=00000000' for k in DIGEST_FIELDS)
    return f'rb live dig local sim=0 {p}\n'+('BTJ_FIXTURE_PASS stage=45 tick=3\n' if stage else '')+('BTJ_FIXTURE_COMPLETE\n' if complete else '')+('BTJ_FIXTURE_FAIL reason=missing\n' if fail else '')+f'rb live dig local sim=32 {p}\n'+suffix

class ReceiptTest(unittest.TestCase):
    def test_partial_is_never_pass(self):
        r=receipt([log(complete=False),log(complete=False)],'RESULT [0, 0]',None,1)
        self.assertFalse(r['full_pass'])
        self.assertTrue(r['sampled_canonical']['match'])
        self.assertEqual(r['sampled_canonical']['count'],2)
    def test_full_requires_complete_and_clean(self):
        self.assertTrue(receipt([log(),log()],'RESULT [0, 0]',None,0)['full_pass'])
        self.assertFalse(receipt([log(),log()],'',None,0)['full_pass'])
        self.assertFalse(receipt([log(fail=True),log()],'RESULT [0, 0]',None,0)['full_pass'])
    def test_wrap_event_matches_exact_peer_and_bounds(self):
        a='BTJ_P2_PLATFORM_NATIVE_WRAP tick=9 id=771 mode=2 exact=1 large=1\n'
        b=a+'BTJ_P2_PLATFORM_NATIVE_WRAP tick=13 id=771 mode=2 exact=1 large=1\n'
        self.assertEqual(common_events([a,b],WRAP,(3,10))['common'],1)
        self.assertTrue(common_events([a,b],WRAP,(3,10))['match'])
        self.assertFalse(common_events([a,a.replace('large=1','large=0')],WRAP,(3,10))['match'])
    def test_track_cycle_proves_real_128_phase_continuity_even_if_renderer_fails(self):
        rows=[f"BTJ_P2_PLATFORM_REMOTE_UPDATE tick={i+4} id=771 mode=2 phase={i%128}/{(i+1)%128} old={i%128}/0/0 new={(i+1)%128}/0/0 p1dist=45000001 p2dist=0" for i in range(128)]
        a="\n".join(rows)
        self.assertTrue(track_cycle([a,a],771,(3,131))["full_cycle"])
        x=a.replace("phase=127/0","phase=127/1")
        self.assertFalse(track_cycle([x,x],771,(3,131))["full_cycle"])
        x=a.replace("old=31/0/0","old=30/0/0")
        self.assertFalse(track_cycle([x,x],771,(3,131))["full_cycle"])
        self.assertFalse(track_cycle([a,x],771,(3,131))["match"])
        wrong="\n".join(rows[:63]+[rows[63].replace("phase=63/64","phase=63/0")])
        self.assertFalse(track_cycle([wrong,wrong],771,(3,131))["full_cycle"])

    def test_reference_comparison_uses_original_phase_and_actual_support(self):
        a="BTJ_P2_PLATFORM_REMOTE_UPDATE tick=4 id=771 mode=2 phase=63/64 old=4/0/0 new=4/0/0 p1dist=45000001 p2dist=0\nBTJ_P2_PLATFORM_SUPPORT tick=4 id=771 from=5/0 to=5/0 delta=0/0 floor=-47 state=0 p1_unchanged=1"
        ref="BTJ_FIXTURE_PLATFORM_FALL tick=100 phase=64 support=1/1 state=0/0 base=-47/-47 steps=0/0 x=5/5 z=0/0 floor=-47 hp=255/255"
        out=compare_native_reference([a,a],[ref,ref],771,(3,5))
        self.assertEqual(out["matched_phases"],1)
        self.assertTrue(out["native_phase_64_present"])
        self.assertTrue(out["exact_match"])
        self.assertFalse(compare_native_reference([a,a],[ref.replace("x=5/5","x=6/6")]*2,771,(3,5))["exact_match"])
    def test_combined_reference_and_remote_receipt_separates_windows(self):
        rows=["BTJ_FIXTURE_PASS stage=45 tick=3 actual_platform=583"]
        for i in range(128):
            phase=(i+1)%128;t=i+4
            rows.append(f"BTJ_FIXTURE_PLATFORM_FALL tick={t} phase={phase} support=1/1 state=0/0 base=-47/-47 steps=0/0 x={phase}/{phase} z=0/0 floor=-47 hp=255/255")
            rows.append(f"BTJ_P2_PLATFORM_SUPPORT tick={t} id=583 from={i}/0 to={phase}/0 delta=1/0 floor=-47 state=0 p1_unchanged=1")
        rows.append("BTJ_FIXTURE_PASS stage=46 tick=131 id=583 reference=128 wrap=1")
        for i in range(128):
            phase=(i+1)%128;t=i+132
            rows.append(f"BTJ_P2_PLATFORM_REMOTE_UPDATE tick={t} id=583 mode=3 phase={i}/{phase} old={i}/-47/0 new={phase}/-47/0 p1dist=45000001 p2dist=0")
            rows.append(f"BTJ_P2_PLATFORM_SUPPORT tick={t} id=583 from={i}/0 to={phase}/0 delta=1/0 floor=-47 state=0 p1_unchanged=1")
        rows.extend(["BTJ_P2_PLATFORM_NATIVE_WRAP tick=259 id=583 mode=3 exact=1 large=0","BTJ_FIXTURE_PASS stage=47 tick=259 id=583 support=128"])
        a="\n".join(rows)
        r=receipt([a,a],"RESULT [0, 0]",None,1)
        self.assertTrue(r["track_cycle"]["full_cycle"])
        self.assertTrue(r["continuous_support"]["exact_same_ticks"])
        self.assertEqual(r["continuous_support"]["support_counts"],[128,128])
        self.assertEqual(r["original_reference_comparison"]["matched_phases"],128)
        self.assertTrue(r["original_reference_comparison"]["exact_match"])
    def test_mode5_effect_original_and_remote_must_match_once(self):
        rows=[]
        for i in range(64):
            phase=(i+1)%64;t=i+4
            rows.append(f"BTJ_MODE5_REFERENCE tick={t} phase={phase} pos={phase}/0/0 hp=255/255")
            rows.append(f"BTJ_P2_PLATFORM_REMOTE_UPDATE tick={t+64} id=770 mode=5 phase={i}/{phase} old={i}/0/0 new={phase}/0/0 p1dist=45000001 p2dist=0")
        rows += [f"BTJ_PLATFORM_EFFECT tick={t} path={path} id=770 type=11 duration=47 rotation=512 pos=63/0/0 region=24 before=0 after=1 flag=1" for t,path in ((67,1),(131,2))]
        rows += [f"BTJ_PLATFORM_EFFECT_CONSUMER tick={t} path={path} id=770 duration=47 remaining=46 matches=1 count=1" for t,path in ((67,1),(131,2))]
        a="\n".join(rows)
        self.assertTrue(mode5_event_reference([a,a],(67,131))["reference_event_pass"])
        bad=a.replace("path=2 id=770 duration=47 remaining=46","path=2 id=770 duration=47 remaining=45")
        self.assertFalse(mode5_event_reference([bad,bad],(67,131))["reference_event_pass"])
        dup=a+"\n"+rows[-3]
        self.assertFalse(mode5_event_reference([dup,dup],(67,131))["single_event_per_path"])
        self.assertTrue(track_cycle([a,a],770,(67,131),64)["full_cycle"])
        self.assertFalse(track_cycle([a,a],770,(67,131),128)["full_cycle"])
    def test_jump_reference_requires_real_input_and_complete_matching_landing(self):
        rows=[]
        for path in (1,2):
            for i,(state,base,steps,support) in enumerate(((14,-47,0,1),(48,-685,1,0),(48,-665,2,0),(28,-47,0,1))):
                rows.append(f"BTJ_PLATFORM_JUMP_STEP tick={i+path*10} path={path} phase={52+i} state={state} base={base} steps={steps} support={support} x=0 z=0 other_state=0 other_support=1")
        a="\n".join(rows)
        driver="ORIGINAL P1 CROSS_PRESS\nORIGINAL P1 CROSS_RELEASE\nREMOTE P2 CROSS_PRESS\nREMOTE P2 CROSS_RELEASE"
        self.assertTrue(platform_jump_reference([a,a],driver)["reference_jump_pass"])
        self.assertFalse(platform_jump_reference([a,a],"")["reference_jump_pass"])
        self.assertFalse(platform_jump_reference([a[:a.rfind("BTJ_PLATFORM_JUMP_STEP")]]*2,driver)["remote_landing"])
        b=a.replace("path=2 phase=54 state=48 base=-665","path=2 phase=54 state=48 base=-664")
        self.assertFalse(platform_jump_reference([b,b],driver)["vertical_state_counter_match"])
        b=a.replace("path=2 phase=52 state=14 base=-47 steps=0 support=1","path=2 phase=52 state=14 base=-47 steps=0 support=0")
        r=platform_jump_reference([b,b],driver)
        self.assertTrue(r["vertical_state_counter_match"])
        self.assertFalse(r["support_timing_match"])
        self.assertFalse(r["reference_jump_pass"])

    def test_departure_requires_both_actual_ground_landings_and_input(self):
        rows=[]
        for path in (1,2):
            for i,(state,base,steps,support,x) in enumerate(((1,32,0,1,0),(49,-378,1,0,600),(49,-358,2,0,690),(37,5,0,0,900))):
                rows.append(f"BTJ_PLATFORM_DEPART_STEP tick={i+path*20} path={path} phase={52+i} state={state} base={base} steps={steps} support={support} x={x} z=0 other_state=0 other_support={2-path} floor=5 attr=-4096 valid=1 yaw=3072 heading=1024")
        # Keep STEP as the final record for the partial-trace rejection case.
        extra=[]
        for path in (1,2):
            for i,x in enumerate((0,600,690,900)):
                tick=i+path*20
                extra.append(f"BTJ_PLATFORM_DEPART_POSTPOSE tick={tick} path={path} p1={x}/0 p2={x}/0")
                if i==0:extra.append(f"BTJ_P2_PLATFORM_SUPPORT tick={tick} id=583 from=0/0 to=0/0 delta=0/0 floor=32 state=0 p1_unchanged=1")
                if path==2:extra.append(f"BTJ_PLATFORM_DEPART_HOST_IDLE tick={tick} state=3 held=0 pressed=0 dx=1 dz=0")
            if path==2:extra.append(f"BTJ_P2_AIR_STEER tick={path*20+1} angle=1024 speed=16")
        a="\n".join(extra+rows)
        driver="\n".join(f"DEPART P{i} {what}" for i in (1,2) for what in ("CROSS_PRESS","CROSS_RELEASE","DIRECTION_RELEASE"))
        self.assertTrue(platform_depart_reference([a,a],driver)["departure_pass"])
        self.assertTrue(platform_depart_reference([a,a],driver)["normalized_motion_match"])
        bad=a.replace("tick=20 id=583","tick=21 id=583")
        self.assertFalse(platform_depart_reference([bad,bad],driver)["actual_carry_match"])
        self.assertFalse(platform_depart_reference([a,a],"")["departure_pass"])
        bad=a.replace("state=3 held=0 pressed=0","state=3 held=4096 pressed=0")
        self.assertFalse(platform_depart_reference([bad,bad],driver)["host_neutral"])
        bad=a.replace("path=2 p1=600/0 p2=600/0","path=2 p1=600/0 p2=616/0")
        self.assertFalse(platform_depart_reference([bad,bad],driver)["trajectory_match"])
        self.assertFalse(platform_depart_reference([bad,bad],driver)["geometry_pass"])
        self.assertFalse(platform_depart_reference([a,a.replace("path=2 phase=55","path=2 phase=56")],driver)["geometry_pass"])
        b=a[:a.rfind("BTJ_PLATFORM_DEPART_STEP")]
        self.assertFalse(platform_depart_reference([b,b],driver)["remote_landing"])
        b=a.replace("path=2 phase=55 state=37 base=5 steps=0 support=0","path=2 phase=55 state=37 base=5 steps=0 support=1")
        self.assertFalse(platform_depart_reference([b,b],driver)["geometry_pass"])
        self.assertFalse(platform_depart_reference([a+"\nBTJ_P2_AIR_ROLLBACK",a+"\nBTJ_P2_AIR_ROLLBACK"],driver)["geometry_pass"])
    def test_walk_fall_receipt_requires_actual_class2_drop_and_five_steps(self):
        rows=["BTJ_PLATFORM_WALK_READY tick=1 phase=1 pad=16 heading=1024 base=32",
              "BTJ_P2_WALK_DROP tick=4 prior=32 floor=600 mean=20/0"]
        for i in range(6):
            t=3+i;state=8 if not i else 33;support=1 if not i else 0
            base=32+sum(5*n*n for n in range(1,i+1))
            rows.append(f"BTJ_PLATFORM_WALK_STEP tick={t} phase={t} state={state}/{state} support={support}/{support} base={base}/{base} steps={i}/{i} x={i}/{i} z=0/0 terrain=600/600 valid=1/1 drift=20/0 private=20/0")
            rows.append(f"BTJ_PLATFORM_WALK_POSTPOSE tick={t} p1={i}/0 p2={i}/0")
        a="\n".join(rows)
        drv="\n".join(f"WALK P{i} DIRECTION_{v}" for i in (1,2) for v in ("PRESS","RELEASE"))
        r=platform_walk_reference([a,a],drv)
        self.assertTrue(r["walk_fall_pass"])
        self.assertFalse(platform_walk_reference([a,a],"")["walk_fall_pass"])
        bad=a.replace("prior=32 floor=600","prior=32 floor=288")
        self.assertFalse(platform_walk_reference([bad,bad],drv)["native_class2_drop"])
        bad=a.replace("base=307/307","base=307/306")
        self.assertFalse(platform_walk_reference([bad,bad],drv)["walk_fall_pass"])
        bad=a.replace("p1=5/0 p2=5/0","p1=5/0 p2=6/0")
        self.assertFalse(platform_walk_reference([bad,bad],drv)["same_tick_postpose_match"])
        self.assertFalse(platform_walk_reference([bad,bad],drv)["walk_fall_pass"])
    def test_native_context_requires_actual_input_exact_restoration_and_no_old_body_or_device_writes(self):
        a="BTJ_NATIVE_CONTEXT_PROBE tick=100 native_state=1 frame=0 input=1040/1040 root=1 delta=60/0 gp_words=8 other_words=3 private_words=10 p1_body_words=0 blocked=0/0 restored=1 charged=0 cycles=1234"
        driver="CONTEXT P2 UP_CROSS_PRESS\nCONTEXT P2 UP_CROSS_RELEASE"
        self.assertTrue(native_context_reference([a,a],driver)["dryrun_pass"])
        self.assertFalse(native_context_reference([a,a],"")["dryrun_pass"])
        for x,y in (("native_state=1","native_state=0"),("p1_body_words=0","p1_body_words=1"),("blocked=0/0","blocked=0/1"),("restored=1","restored=0")):
            b=a.replace(x,y)
            self.assertFalse(native_context_reference([b,b],driver)["dryrun_pass"])
            self.assertFalse(native_context_reference([a,b],driver)["peer_match"])
    def test_native_checkpoint_requires_original_timer_snapshot_and_personal_respawn(self):
        rows=[
          "BTJ_NATIVE_CP_PLACE tick=100 after_step=120 id=800 xyz=-32208/-368/25648 state=1 timer=1",
          "BTJ_NATIVE_CP_TIMER tick=101 id=800 before=1/1 after=0/0",
          "BTJ_NATIVE_CP_WITNESS tick=103 id=800 pc=80045780 state=0 timer=0 xyz=-32208/-220/25648",
          "BTJ_NATIVE_CP_TIMER tick=104 id=800 before=0/0 after=1/128",
          "BTJ_NATIVE_CP_COMMIT tick=104 id=800 state=1 timer=128 xyz=-32208/-220/25648 p1root=8017c754",
          "BTJ_NATIVE_CP_RESPAWN_SEED tick=119 hp=0 lives=5 away=-44763/35581 checkpoint=-32208/25648",
          "BTJ_NATIVE_CP_RESPAWN tick=119 id=800 xyz=-32208/-220/25648 hp=255 lives=5/4 p1lives=5/5 p1hp=255/255 native_cycles=300 restored=1",
          "BTJ_FIXTURE_PASS stage=63 tick=140 native_grants=3 distinct_slots=3 cp=800 respawn=1 region_passes=20 region_restores=20"
        ]
        a="\n".join(rows);self.assertTrue(native_checkpoint_reference([a,a])["checkpoint_pass"])
        for x,y in (("after=0/0","after=0/1"),("pc=80045780","pc=800457a0"),("p1lives=5/5","p1lives=5/4"),("lives=5/4","lives=5/3"),("region_restores=20","region_restores=19")):
            b=a.replace(x,y);self.assertFalse(native_checkpoint_reference([b,b])["checkpoint_pass"])
    def test_native_pickup_accepts_distinct_items_not_duplicate_witness(self):
        def event(t,i,prior,count):
            return f"BTJ_NATIVE_PICKUP_CONTACT tick={t} id={i} d1=1000000 d2=1000 xyz=1/2/3 action=50\nBTJ_NATIVE_PICKUP_WITNESS tick={t} id={i} pc=80045920 state=0 timer=0 p1={prior} p2={prior} shared={prior}\nBTJ_NATIVE_PICKUP_COMMIT tick={t+1} id={i} state=2 timer=100 ledger=3 p1={prior+1} p2={prior+1} shared={prior+1} count={count}"
        driver="CONTEXT P2 UP_CROSS_PRESS\nCONTEXT P2 UP_CROSS_RELEASE"
        a=event(100,962,0,1)+"\n"+event(103,961,1,2)
        r=native_pickup_reference([a,a],driver)
        self.assertTrue(r["pickup_pass"]);self.assertEqual(r["distinct_slots"],[961,962])
        b=event(100,962,0,1)+"\n"+event(103,962,1,2)
        self.assertFalse(native_pickup_reference([b,b],driver)["pickup_pass"])
        b=a.replace("p1=2 p2=2 shared=2","p1=2 p2=3 shared=2")
        self.assertFalse(native_pickup_reference([b,b],driver)["pickup_pass"])
    def test_native_batch_preserves_all_actions_and_only_declared_placement(self):
        names={"CROUCH":0x0008,"ROLL":0x1008,"ATTACK":0x0080,"CROUCH_ATTACK":0x0088,"CYCLE":0x0010,"USE":0x0020,"HEALTH":0x0004}
        masks=list(names.values())
        rows=[]
        for i in range(120):
            inp=masks[i-25] if 25<=i<25+len(masks) else 0
            x=i+1+(1000 if i>=24 else 0)
            rows.append(f"BTJ_NATIVE_PERSIST_STEP tick={100+3*i} step={i+1} state={1 if i<9 else 0} frame={i} input={inp:04x}/{inp:04x} position={x}/0 delta=1/0 base=4 floor=4 hp=255 p1_body_words=0 blocked=0/0 restored=1 charged=0/0/0 cycles=100/200/300 committed=1")
        rows.append("BTJ_NATIVE_BATCH_PLACE tick=169 after_step=24 id=962 xyz=1024/4/0 state=0")
        a="\n".join(rows);driver="\n".join("BATCH P2 "+k+" observed_step=42" for k in names)
        self.assertTrue(native_batch_reference([a,a],driver)["batch_pass"])
        self.assertFalse(native_batch_reference([a,a],"")["batch_pass"])
        for x,y in (("xyz=1024/4/0","xyz=1025/4/0"),("input=0008/0008","input=0000/0000"),("p1_body_words=0","p1_body_words=1")):
            b=a.replace(x,y,1)
            self.assertFalse(native_batch_reference([b,b],driver)["batch_pass"])
    def test_native_pickup_requires_one_original_grant_and_both_balances(self):
        a="BTJ_NATIVE_PICKUP_CONTACT tick=100 id=962 d1=1000000 d2=1000 xyz=1/2/3 action=49\nBTJ_NATIVE_PICKUP_WITNESS tick=100 id=962 pc=80045920 state=0 timer=0 p1=2 p2=3 shared=4\nBTJ_NATIVE_PICKUP_COMMIT tick=100 id=962 state=2 timer=100 ledger=3 p1=3 p2=4 shared=5 count=1"
        driver="CONTEXT P2 UP_CROSS_PRESS\nCONTEXT P2 UP_CROSS_RELEASE"
        self.assertTrue(native_pickup_reference([a,a],driver)["pickup_pass"])
        self.assertFalse(native_pickup_reference([a,a],"")["pickup_pass"])
        for x,y in (("d1=1000000","d1=1000"),("pc=80045920","pc=80045bd8"),("state=2 timer=100","state=2 timer=99"),("p1=3 p2=4 shared=5","p1=3 p2=5 shared=5"),("count=1","count=2")):
            b=a.replace(x,y)
            self.assertFalse(native_pickup_reference([b,b],driver)["pickup_pass"])
            self.assertFalse(native_pickup_reference([a,b],driver)["peer_match"])
    def test_native_persistent_requires_original_calls_isolation_and_continuity(self):
        rows=[f"BTJ_NATIVE_PERSIST_STEP tick={100+3*i} step={i+1} state={1 if i<9 else 49} frame={i} input={'1040/1040' if i==0 else '0000/0000'} position={60*(i+1)}/0 delta=60/0 base=4 floor=4 hp=255 p1_body_words=0 blocked=0/0 restored=1 charged=0/0/0 cycles=100/200/300 committed=1" for i in range(24)]
        a="\n".join(rows);driver="CONTEXT P2 UP_CROSS_PRESS\nCONTEXT P2 UP_CROSS_RELEASE"
        self.assertTrue(native_persistent_reference([a,a],driver)["persistent_pass"])
        self.assertFalse(native_persistent_reference([a,a],"")["persistent_pass"])
        for x,y in (("position=120/0","position=121/0"),("step=7 ","step=8 "),("p1_body_words=0","p1_body_words=1"),("cycles=100/200/300","cycles=100/0/300"),("blocked=0/0","blocked=0/1"),("restored=1","restored=0")):
            b=a.replace(x,y,1)
            self.assertFalse(native_persistent_reference([b,b],driver)["persistent_pass"])
            self.assertFalse(native_persistent_reference([a,b],driver)["peer_match"])
    def test_native_fall_reference_requires_first_step_and_recurrence(self):
        def row(t,support,state,base,n):
            return f"BTJ_FIXTURE_PLATFORM_FALL tick={t} phase={t%64} support={support}/{support} state={state}/{state} base={base}/{base} steps={n}/{n} x=0/0 z=0/0 floor=2900 hp=255/255"
        rows=[row(t,1,0,-47,0) for t in range(1,4)]
        b=-47
        for n in range(1,7):
            b+=5*n**2;rows.append(row(n+3,0,33,b,n))
        a="\n".join(rows)
        self.assertTrue(fall_reference([a,a])["fall_reference_pass"])
        bad=a.replace("base=-42/-42","base=-41/-41")
        self.assertFalse(fall_reference([bad,bad])["fall_reference_pass"])
        self.assertFalse(fall_reference([a,bad])["match"])
        self.assertFalse(fall_reference([a,a],(3,9))["fall_reference_pass"])
    def test_tail_only_overlap(self):
        a='BTJ_P2_PLATFORM_SUPPORT tick=3 x\nBTJ_P2_PLATFORM_SUPPORT tick=6 y\n'
        b='BTJ_P2_PLATFORM_SUPPORT tick=3 x\n'
        self.assertEqual(common_events([a,b],SUPPORT)['common'],1)
        self.assertTrue(common_events([a,b],SUPPORT)['match'])
        self.assertFalse(common_events([a,b.replace(' x',' z')],SUPPORT)['match'])

if __name__=='__main__':unittest.main()
