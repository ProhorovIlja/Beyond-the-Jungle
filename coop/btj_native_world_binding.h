#ifndef BTJ_NATIVE_WORLD_BINDING_H
#define BTJ_NATIVE_WORLD_BINDING_H
/* Original once-per-frame world region union. No second world tick. */
typedef struct {
    uint32_t level,gp,gate,gate_word,region_count,region_list,visibility;
    uint32_t pickup_contact,pickup_word,pickup_root_reg,pickup_positions,pickup_index_reg,pickup_origin_y;
    const char *gate_sha,*pickup_sha;
} NativeWorldBinding;
#include "btj_native_world_binding_contract.h"
/* Extend the native list in its existing order by one actual actor region.
 * It is rebuilt by the original code every frame. All native world handlers
 * see this same union, so one original object never receives two ticks. */
static int native_world_region_union(const NativeWorldBinding *w,uint32_t x,uint32_t z,unsigned *selected,unsigned *prior) {
    uint32_t region;unsigned tx,tz;
    if(!ram(w->region_list,36u)||!ram(w->visibility,36u)||!terrain_region(x,z,&region,&tx,&tz))return -1;
    const unsigned count=psx_mod_read_byte(w->gp+w->region_count);
    if(count>36u)return -1;
    uint64_t seen=0;
    for(unsigned i=0;i<count;++i){const unsigned r=psx_mod_read_byte(w->region_list+i);if(r>=36u||(seen&(UINT64_C(1)<<r)))return -1;seen|=UINT64_C(1)<<r;}
    *selected=region;*prior=count;
    if(seen&(UINT64_C(1)<<region))return 0;
    if(count>=36u)return -1;
    /* The native renderer's visible-region flag is temporary world dispatch
     * metadata, not terrain/object state. Keep P1's original entries intact. */
    psx_mod_write_byte(w->region_list+count,(uint8_t)region);
    psx_mod_write_byte(w->visibility+region,1u);
    psx_mod_write_byte(w->gp+w->region_count,(uint8_t)(count+1u));
    return 1;
}
#ifdef BTJ_COOP_EXPERIMENTAL_CAMPAIGN
#if defined(BTJ_COOP_TEST_CAMPAIGN_MECHANISM_ROUTE) || defined(BTJ_COOP_TEST_CAMPAIGN_OVERLAP_ROUTE) || defined(BTJ_COOP_TEST_CAMPAIGN_ACTION_ROUTE) || defined(BTJ_COOP_TEST_CAMPAIGN_EXIT_ROUTE)
static void campaign_mechanism_fixture_place(uint32_t level,uint32_t tick);
#endif
static void campaign_world_region_gate(CPUState *cpu,uint32_t address) {
    const uint32_t s=private_storage,tick=psx_netplay_sim_tick();
    if(!cpu||!s||!psx_netplay_active()||psx_mod_local_view_scope()||native_projection_probe_active||psx_mod_read_word(s+P2_READY)!=1u||!psx_mod_read_word(s+P2_HEALTH))return;
    const unsigned level=psx_mod_read_word(s+P2_CAMPAIGN_LEVEL);
    if(level<2u||level>NATIVE_ACTOR_RUNTIME_COUNT)return;
    const NativeWorldBinding *w=&native_world_bindings[level-1u];const NativeActorRuntimeContract *d=&native_actor_runtimes[level-1u];
    if(address!=w->gate||cpu->gpr[28]!=w->gp||native_stage_read(d,0x258u)!=UINT32_MAX||!identity(w->gate,w->gate_sha))return;
    const uint32_t root=psx_mod_read_word(s);if(root<private_heap||root>private_end-NODE_BYTES)return;
#if defined(BTJ_COOP_TEST_CAMPAIGN_MECHANISM_ROUTE) || defined(BTJ_COOP_TEST_CAMPAIGN_OVERLAP_ROUTE) || defined(BTJ_COOP_TEST_CAMPAIGN_ACTION_ROUTE) || defined(BTJ_COOP_TEST_CAMPAIGN_EXIT_ROUTE)
    campaign_mechanism_fixture_place(level,tick);
#endif
    unsigned selected=0,prior=0;const int added=native_world_region_union(w,psx_mod_read_word(root+24u),psx_mod_read_word(root+32u),&selected,&prior);
    if(trace()&&(added||tick%24u<3u))fprintf(stderr,"BTJ_CAMPAIGN_REGION_UNION level=%u tick=%u region=%u prior=%u added=%d after=%u\n",level,tick,selected,prior,added,psx_mod_read_byte(w->gp+w->region_count));
}
#endif
#endif
