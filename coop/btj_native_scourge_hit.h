/* Native final-boss contact: the original authored hit counter, shared
 * recovery timer and original impact effect are the only accepted delta.
 * Its original phase script stays canonical, never a second boss update. */
#define SCOURGE_HITS 0x80065dd4u
#define SCOURGE_RECOVERY 0x8005c928u
#define SCOURGE_IMPACTS 0x8005fcf4u
#define SCOURGE_IMPACT_COUNT 20u
/* Stock contact compares the active boss joint in camera-relative native
 * coordinates. The shared model has already been updated by the original
 * world pass for seat 0. Translate only its source-listed hit joints into
 * the projected seat's original camera origin; do not move the boss. */
static unsigned scourge_rebase_targets(const uint8_t *canonical,uint32_t target[3]){
    const uint32_t form=psx_mod_read_word(0x800730acu);
    if(form>1u)return 0u;
    const unsigned count=psx_mod_read_byte(0x8005c924u+form);
    const uint32_t table=form?0x80053488u:0x800534aau,root=psx_mod_read_word(form?0x800534e8u:0x80053578u);
    if(!count||count>32u||!ram(root,4u))return 0u;
    unsigned valid=0u;uint32_t seen[32];
    for(unsigned i=0;i<count;++i){
        const unsigned idx=psx_mod_read_half(table+2u*i);
        if(idx>=128u||!ram(root+4u*idx,4u))continue;
        const uint32_t joint=psx_mod_read_word(root+4u*idx);
        if(!ram(joint,0x34u))continue;
        int duplicate=0;for(unsigned j=0;j<valid;++j)if(seen[j]==joint)duplicate=1;
        if(duplicate)continue;
        uint32_t world[3];int sane=1;
        for(unsigned k=0;k<3u;++k){
            const int64_t local=(int32_t)psx_mod_read_word(joint+0x28u+4u*k);
            const int64_t origin=(int32_t)kryll_before_word(canonical,0x80054500u+4u*k);
            const int64_t w=local+origin,center=(int32_t)psx_mod_read_word(0x80073074u+4u*k);
            if(w<-100000||w>100000||w-center<-12000||w-center>12000)sane=0;
            world[k]=(uint32_t)w;
        }
        if(!sane)continue;
        for(unsigned k=0;k<3u;++k)psx_mod_write_word(joint+0x28u+4u*k,world[k]-psx_mod_read_word(0x80054500u+4u*k));
        if(!valid)memcpy(target,world,12u);
        seen[valid++]=joint;
    }
    return valid;
}
#ifdef BTJ_COOP_TEST_SCOURGE_HIT_FIXTURE
/* No input/state overrides: the private contact-boundary fixture supplies
 * a world coordinate to the source hit test only after earlier actual
 * actor collision code has run. Native mode/vulnerability/radius gates
 * are not bypassed. The source actor position is put back after the call. */
static unsigned scourge_fixture_enabled,scourge_fixture_placed;
static uint32_t scourge_fixture_xyz[3],scourge_fixture_original[3];
static void scourge_fixture_gate(CPUState *cpu,uint32_t pc){
    if(!cpu||!native_projection_probe_active||!scourge_fixture_enabled||cpu->gpr[28]!=0x8005c728u||
       pc!=0x80020a60u||!identity(pc,"76401c855cb6d775c6ae40d67ffe25d8a747efb6484cc0ceb1ed6acab050d921"))return;
    if(psx_mod_read_word(0x8006625cu)||psx_mod_read_word(SCOURGE_RECOVERY))return;
    const unsigned mode=psx_mod_read_word(0x8005ca88u),anim=psx_mod_read_word(0x8005c9dcu);
    if(!(mode==11u||mode==14u||mode==20u||(mode==2u&&(anim==5u||anim==13u))))return;
    if(scourge_fixture_placed)return;
    for(unsigned k=0;k<3u;++k){scourge_fixture_original[k]=psx_mod_read_word(0x80054df0u+4u*k);psx_mod_write_word(0x80054df0u+4u*k,scourge_fixture_xyz[k]);}
    scourge_fixture_placed=1u;
    if(trace())fprintf(stderr,"BTJ_SCOURGE_HIT_PLACE tick=%u mode=%u anim=%u joints=%u target=%d/%d/%d\n",
        psx_netplay_sim_tick(),mode,anim,scourge_fixture_enabled,(int32_t)scourge_fixture_xyz[0],(int32_t)scourge_fixture_xyz[1],(int32_t)scourge_fixture_xyz[2]);
}
#endif
typedef struct {
    uint32_t hits,timer,timer_after,old_effect[SCOURGE_IMPACT_COUNT][5],effect[5],slot;
    unsigned active,hit,valid,impact;
} NativeScourgeHit;
static NativeScourgeHit scourge_hit_begin(unsigned level){
    NativeScourgeHit v={0};
    if(level!=14u||
       !identity(0x800209ccu,"43976c2dd12e5f216c9b5f8810972115afd3993e994d7459e78daf865f15cf65")||
       !identity(0x80020b4cu,"02c27dd99dee7928f7c803b6d24fcb86cf79bbd36f4c10c31007efc19459bea0")||
       !identity(0x80020b98u,"70c9dedc350ee995859f78777a9365a68b527ee822222885234b071a3de2ff61")||
       !identity(0x8002a178u,"98227a375e07977398c442df1bad798885bea027b6b91e76bc5c4a896aed64f6"))return v;
    v.active=1u;v.hits=psx_mod_read_word(SCOURGE_HITS);v.timer=psx_mod_read_word(SCOURGE_RECOVERY);
    for(unsigned i=0;i<SCOURGE_IMPACT_COUNT;++i)for(unsigned j=0;j<5u;++j)
        v.old_effect[i][j]=psx_mod_read_word(SCOURGE_IMPACTS+20u*i+4u*j);
    return v;
}
static void scourge_hit_capture(NativeScourgeHit *v){
    if(!v->active)return;
    const uint32_t now=psx_mod_read_word(SCOURGE_HITS),timer=psx_mod_read_word(SCOURGE_RECOVERY);
    v->timer_after=timer;
    if(now==v->hits){v->valid=1u;return;}
    if(v->hits>=10u||now!=v->hits+1u||v->timer||timer!=20u)return;
    v->hit=1u;
    /* Source impact factory selects the first free slot; it may omit the
     * purely visual impact if all 20 slots are occupied. */
    unsigned first=SCOURGE_IMPACT_COUNT;
    for(unsigned i=0;i<SCOURGE_IMPACT_COUNT;++i)if((int8_t)v->old_effect[i][0]<0){first=i;break;}
    if(first<SCOURGE_IMPACT_COUNT){
        v->slot=first;
        for(unsigned j=0;j<5u;++j)v->effect[j]=psx_mod_read_word(SCOURGE_IMPACTS+20u*first+4u*j);
        if((v->effect[0]&0xffffu)!=0u)return;
        for(unsigned j=1;j<=3u;++j)if((int32_t)v->effect[j]<-100000||(int32_t)v->effect[j]>100000)return;
        v->impact=1u;
    }
    v->valid=1u;
}
static int scourge_hit_commit(const NativeScourgeHit *v,unsigned source_primary_dead){
    if(!v->active)return 1;
    if(!v->hit&&v->valid){
        /* Source primary contact is skipped while its native death pose
         * waits. In that case the surviving actor owns the exact original
         * decrement, otherwise seat 0's canonical pass owns it. */
        if(source_primary_dead&&v->timer&&v->timer_after==v->timer-1u&&psx_mod_read_word(SCOURGE_RECOVERY)==v->timer)
            psx_mod_write_word(SCOURGE_RECOVERY,v->timer_after);
        return 1;
    }
    int ok=v->valid&&psx_mod_read_word(SCOURGE_HITS)==v->hits&&psx_mod_read_word(SCOURGE_RECOVERY)==v->timer;
    const uint32_t a=SCOURGE_IMPACTS+20u*v->slot;
    if(v->impact)for(unsigned j=0;j<5u;++j)if(psx_mod_read_word(a+4u*j)!=v->old_effect[v->slot][j])ok=0;
    if(ok){
        psx_mod_write_word(SCOURGE_HITS,v->hits+1u);psx_mod_write_word(SCOURGE_RECOVERY,20u);
        if(v->impact)for(unsigned j=0;j<5u;++j)psx_mod_write_word(a+4u*j,v->effect[j]);
    }
    if(trace())fprintf(stderr,"BTJ_SCOURGE_HIT_COMMIT tick=%u hits=%u/%u recovery=%u impact=%u slot=%u ok=%d\n",
       psx_netplay_sim_tick(),v->hits,psx_mod_read_word(SCOURGE_HITS),psx_mod_read_word(SCOURGE_RECOVERY),v->impact,v->slot,ok);
    return ok;
}
