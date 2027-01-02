/* Original region loop plus original type1 checkpoint handler, once per
 * shared world frame. Extend only the remote actor's real region; do not
 * replay P1 regions or manufacture marker availability. Test placement
 * is isolated from the ordinary build and occurs after the action batch. */
static void native_checkpoint_region_begin(CPUState *cpu,uint32_t address) {
    const uint32_t s=private_storage;
    if(!s||native_projection_probe_active||!cpu||cpu->gpr[28]!=GP||!psx_netplay_active()||
       address!=0x80021fc4u||!identity(address,checkpoint_region_loop_sha)||
       !identity(0x80021ffcu,pickup_end_edge_sha)||!pickup_census()||
       psx_mod_read_word(GP+0x804u)!=1u||psx_mod_read_word(GP+0x258u)!=UINT32_MAX||
       psx_mod_read_word(s+P2_PICKUP_INIT)!=1u||psx_mod_read_word(s+CP_REGION_ERROR))return;
    const uint32_t step=psx_mod_read_word(s+CONTEXT_STEPS),root=psx_mod_read_word(s);
    if(root<private_heap||root>private_end-NODE_BYTES||!psx_mod_read_word(s+P2_HEALTH))return;
#ifdef BTJ_COOP_NATIVE_INTEGRATED
    if(!step||psx_mod_read_word(s+INTEGRATED_STATUS)!=1u)return;
#else
    if(step<120u)return;
    if(!psx_mod_read_word(s+CP_PLACED)&&step==120u) {
        const uint32_t pos=PICKUP_POS+CP_TARGET*16u;
        const unsigned state=psx_mod_read_byte(PICKUP_STATE+CP_TARGET),timer=psx_mod_read_half(PICKUP_TIMER+CP_TARGET*2u);
        if((psx_mod_read_byte(PICKUP_TYPE+CP_TARGET)&127u)!=1u||state>1u||timer>128u) {
            fprintf(stderr,"BTJ_FIXTURE_FAIL stage=63 reason=original checkpoint not resident\n");return;
        }
        const uint32_t x=psx_mod_read_word(pos),y=psx_mod_read_word(pos+4u),z=psx_mod_read_word(pos+8u);
        const uint32_t base=y-psx_mod_read_word(s+P2_ANIM_Y);
        psx_mod_write_word(root+24u,x);psx_mod_write_word(root+28u,y);psx_mod_write_word(root+32u,z);
        psx_mod_write_word(s+P2_VERTICAL_BASE,base);
        for(unsigned i=0;i<CONTEXT_FIELD_COUNT;++i)if(personal_fields[i].address==GP+0x290u)psx_mod_write_word(s+CONTEXT_BANK+i*4u,base);
        psx_mod_write_word(s+CP_PLACED,1u);
        fprintf(stderr,"BTJ_NATIVE_CP_PLACE tick=%u after_step=120 id=%u xyz=%d/%d/%d state=%u timer=%u\n",
            psx_netplay_sim_tick(),CP_TARGET,(int32_t)x,(int32_t)y,(int32_t)z,state,timer);
    }
    if(!psx_mod_read_word(s+CP_PLACED))return;
#endif
    if(psx_mod_read_word(s+CP_REGION_ACTIVE))return;
    uint32_t region;unsigned tx,tz;
    if(!terrain_region(psx_mod_read_word(root+24u),psx_mod_read_word(root+32u),&region,&tx,&tz))return;
    const unsigned count=psx_mod_read_byte(REGION_COUNT);
    if(!count||count>=36u)return;
    uint64_t seen=0;
    for(unsigned i=0;i<count;++i) {
        const unsigned r=psx_mod_read_byte(REGION_LIST+i);
        if(r>=36u||(seen&(UINT64_C(1)<<r)))return;
        seen|=UINT64_C(1)<<r;
    }
    if(seen&(UINT64_C(1)<<region))return;
    for(unsigned i=0;i<36u;++i)psx_mod_write_byte(s+CP_REGION_SAVED+i,psx_mod_read_byte(REGION_LIST+i));
    psx_mod_write_word(s+CP_REGION_COUNT,count);psx_mod_write_word(s+CP_REGION_ACTIVE,region+1u);
    psx_mod_write_word(s+CP_TIMER_BEFORE,psx_mod_read_half(PICKUP_TIMER+CP_TARGET*2u));
    psx_mod_write_word(s+CP_TIMER_STATE,psx_mod_read_byte(PICKUP_STATE+CP_TARGET));
    psx_mod_write_byte(REGION_LIST+count,(uint8_t)region);psx_mod_write_byte(REGION_COUNT,(uint8_t)(count+1u));
    psx_mod_write_word(s+CP_REGION_PASSES,psx_mod_read_word(s+CP_REGION_PASSES)+1u);
    if(trace()&&psx_mod_read_word(s+CP_REGION_PASSES)==1u)
        fprintf(stderr,"BTJ_NATIVE_CP_REGION_BEGIN tick=%u original=%u added=%u\n",psx_netplay_sim_tick(),count,region);
}
static void native_checkpoint_region_end(CPUState *cpu,uint32_t address) {
    const uint32_t s=private_storage;
    if(!s||!cpu||cpu->gpr[28]!=GP||address!=0x80021ffcu||!identity(address,pickup_end_edge_sha))return;
    const unsigned active=psx_mod_read_word(s+CP_REGION_ACTIVE);
    if(!active)return;
    const unsigned count=psx_mod_read_word(s+CP_REGION_COUNT);
    int exact=count<36u&&psx_mod_read_byte(REGION_COUNT)==count+1u&&psx_mod_read_byte(REGION_LIST+count)==active-1u;
    for(unsigned i=0;i<36u;++i)if(i!=count&&psx_mod_read_byte(REGION_LIST+i)!=psx_mod_read_byte(s+CP_REGION_SAVED+i))exact=0;
    for(unsigned i=0;i<36u;++i)psx_mod_write_byte(REGION_LIST+i,psx_mod_read_byte(s+CP_REGION_SAVED+i));
    psx_mod_write_byte(REGION_COUNT,(uint8_t)count);psx_mod_write_word(s+CP_REGION_ACTIVE,0u);
    if(!exact) {
        psx_mod_write_word(s+CP_REGION_ERROR,1u);
#ifdef BTJ_COOP_NATIVE_INTEGRATED
        psx_mod_write_word(s+INTEGRATED_STATUS,2u);fprintf(stderr,"BTJ_NATIVE_INTEGRATED_REJECT reason=original pickup region list changed\n");
#else
        fprintf(stderr,"BTJ_FIXTURE_FAIL stage=63 reason=original pickup region list changed\n");
#endif
        return;
    }
    psx_mod_write_word(s+CP_REGION_RESTORES,psx_mod_read_word(s+CP_REGION_RESTORES)+1u);
    const unsigned timer=psx_mod_read_half(PICKUP_TIMER+CP_TARGET*2u),state=psx_mod_read_byte(PICKUP_STATE+CP_TARGET);
    if(active==CP_TARGET/PICKUP_SLOTS+1u&&(timer!=psx_mod_read_word(s+CP_TIMER_BEFORE)||state!=psx_mod_read_word(s+CP_TIMER_STATE)))
        fprintf(stderr,"BTJ_NATIVE_CP_TIMER tick=%u id=%u before=%u/%u after=%u/%u\n",
            psx_netplay_sim_tick(),CP_TARGET,psx_mod_read_word(s+CP_TIMER_STATE),psx_mod_read_word(s+CP_TIMER_BEFORE),state,timer);
}
/* Original routine gates items on P1's camera visibility before its
 * native contact branch. Preserve its already-computed physical distance
 * and action eligibility, but allow a physically contacted remote actor
 * to reach that original branch even when P1's camera culls the object. */
static void native_checkpoint_visibility(CPUState *cpu,uint32_t address) {
    const uint32_t s=private_storage;unsigned id;
    if(address!=0x8004518cu||!identity(address,"226151a2857d39e1e918736293d19239019c81fedf4efaec0ae1166793d2cf0e")||
       !native_pickup_loop_id(cpu,&id)||psx_mod_read_word(s+NP_SELECTED)!=id+1u||cpu->gpr[2])return;
    const int64_t dy=(int32_t)cpu->gpr[20];
    if(dy<-282||dy>282||(uint64_t)cpu->gpr[30]+(uint64_t)(dy*dy)>PICKUP_RADIUS2)return;
    cpu->gpr[2]=1u;
    if(trace())fprintf(stderr,"BTJ_NATIVE_PICKUP_REMOTE_VIS tick=%u id=%u original_distance2=%llu\n",
        psx_netplay_sim_tick(),id,(unsigned long long)((uint64_t)cpu->gpr[30]+(uint64_t)(dy*dy)));
}
static void native_checkpoint_eligibility(CPUState *cpu,uint32_t address) {
    const uint32_t s=private_storage;unsigned id;
    if(!native_pickup_loop_id(cpu,&id)||(psx_mod_read_byte(PICKUP_TYPE+id)&127u)!=1u||psx_mod_read_word(s+NP_SELECTED)!=id+1u)return;
    if(address==0x8004566cu&&identity(address,"909e7451bad9a23f7bcf5199d95fa951250d92bbb50abf4ece0d5e3d6d4c639b")) {
        for(unsigned i=0;i<CONTEXT_FIELD_COUNT;++i)if(personal_fields[i].address==GP+0x280u)
            cpu->gpr[2]=psx_mod_read_word(s+CONTEXT_BANK+i*4u);
    } else if(address==0x8004567cu&&identity(address,"bf902696e3c8b156b389fbae5acb4406c91a1de4c56f30bfd96fc843b246811d"))
        cpu->gpr[3]=psx_mod_read_word(s+P2_POSE_STATE);
}
static void native_checkpoint_witness(CPUState *cpu,uint32_t address) {
    const uint32_t s=private_storage;unsigned id;
    if(address!=0x80045780u||!identity(address,checkpoint_commit_sha)||
       !native_pickup_loop_id(cpu,&id)||(psx_mod_read_byte(PICKUP_TYPE+id)&127u)!=1u||
       psx_mod_read_word(s+CP_WITNESSED))return;
    const uint32_t selected=psx_mod_read_word(s+NP_SELECTED);
#ifdef BTJ_COOP_NATIVE_INTEGRATED
    if(selected&&selected!=id+1u)return;
    const uint32_t proxy=selected?s+NP_PROXY:psx_mod_read_word(ROOT_SLOT);
    if(!selected&&!ram(proxy,NODE_BYTES))return;
#else
    if(selected!=id+1u)return;
    const uint32_t proxy=s+NP_PROXY;
#endif
    psx_mod_write_word(s+CP_WITNESSED,id+1u);
#ifdef BTJ_COOP_NATIVE_INTEGRATED
    psx_mod_write_word(s+CP_COMMITTED,0u);
#endif
    psx_mod_write_word(s+CP_EXPECT_X,psx_mod_read_word(proxy+24u));
    psx_mod_write_word(s+CP_EXPECT_Y,psx_mod_read_word(proxy+28u));
    psx_mod_write_word(s+CP_EXPECT_Z,psx_mod_read_word(proxy+32u));
    fprintf(stderr,"BTJ_NATIVE_CP_WITNESS tick=%u id=%u pc=%08x state=%u timer=%u xyz=%d/%d/%d\n",
        psx_netplay_sim_tick(),id,address,psx_mod_read_byte(PICKUP_STATE+id),psx_mod_read_half(PICKUP_TIMER+id*2u),
        (int32_t)psx_mod_read_word(s+CP_EXPECT_X),(int32_t)psx_mod_read_word(s+CP_EXPECT_Y),(int32_t)psx_mod_read_word(s+CP_EXPECT_Z));
}
static void native_checkpoint_copy(CPUState *cpu,uint32_t address) {
    const uint32_t s=private_storage;
    if(!s||!cpu||cpu->gpr[28]!=GP||address!=0x800457a0u||
       !identity(address,"2e6c3bbff5dd7fb9268cf20e980ecb096d05c95fe6309b2d51644c7c1a194acb"))return;
    const unsigned w=psx_mod_read_word(s+CP_WITNESSED);
    if(!w||psx_mod_read_word(s+NP_SELECTED)!=w||psx_mod_read_word(s+CP_COMMITTED))return;
    const unsigned id=w-1u;
    if(cpu->gpr[21]!=PICKUP_STATE+id||psx_mod_read_byte(PICKUP_STATE+id)!=1u||
       psx_mod_read_half(PICKUP_TIMER+id*2u)!=128u||cpu->gpr[3]!=psx_mod_read_word(ROOT_SLOT))return;
    cpu->gpr[3]=s+NP_PROXY; /* original checkpoint copy reads P2 coordinates */
}
static int native_checkpoint_after(CPUState *cpu,uint32_t tick) {
    const uint32_t s=private_storage,w=psx_mod_read_word(s+CP_WITNESSED);
    if(!w)return 0;
    const unsigned id=w-1u;
    if(!psx_mod_read_word(s+CP_COMMITTED)) {
        const uint32_t x=psx_mod_read_word(NATIVE_CHECKPOINT),y=psx_mod_read_word(NATIVE_CHECKPOINT+4u),z=psx_mod_read_word(NATIVE_CHECKPOINT+8u);
        if(
#ifndef BTJ_COOP_NATIVE_INTEGRATED
           id!=CP_TARGET||
#endif
           psx_mod_read_byte(PICKUP_STATE+id)!=1u||psx_mod_read_half(PICKUP_TIMER+id*2u)!=128u||
           x!=psx_mod_read_word(s+CP_EXPECT_X)||y!=psx_mod_read_word(s+CP_EXPECT_Y)||z!=psx_mod_read_word(s+CP_EXPECT_Z)) {
#ifdef BTJ_COOP_NATIVE_INTEGRATED
            psx_mod_write_word(s+INTEGRATED_STATUS,2u);fprintf(stderr,"BTJ_NATIVE_INTEGRATED_REJECT reason=original checkpoint snapshot mismatch id=%u\n",id);
#else
            fprintf(stderr,"BTJ_FIXTURE_FAIL stage=63 reason=original checkpoint snapshot mismatch id=%u\n",id);
#endif
            return 1;
        }
        psx_mod_write_word(s+P2_CHECKPOINT_ID,w);psx_mod_write_word(s+CP_COMMITTED,1u);psx_mod_write_word(s+CP_COMMIT_TICK,tick);
#ifdef BTJ_COOP_CHECKPOINT_AUTOSAVE
        btj_autosave_note(1u,1u,w,tick);
#endif
        /* Cache an actual ground sample, not the native local-Y payload. */
        uint32_t floor;
        if(native_ground_height(cpu,x,z,&floor))set_p1_checkpoint_cache(x,floor,z);
        fprintf(stderr,"BTJ_NATIVE_CP_COMMIT tick=%u id=%u state=1 timer=128 xyz=%d/%d/%d p1root=%08x\n",tick,id,(int32_t)x,(int32_t)y,(int32_t)z,psx_mod_read_word(ROOT_SLOT));
#ifdef BTJ_COOP_NATIVE_INTEGRATED
        psx_mod_write_word(s+CP_WITNESSED,0u);
#endif
        return 1;
    }
#ifndef BTJ_COOP_NATIVE_INTEGRATED
    if(!psx_mod_read_word(s+CP_RESPAWN_DONE)&&!psx_mod_read_word(s+CP_RESPAWN_PENDING)&&tick-psx_mod_read_word(s+CP_COMMIT_TICK)>=12u)
        psx_mod_write_word(s+CP_RESPAWN_PENDING,1u);
#endif
    return 0;
}
