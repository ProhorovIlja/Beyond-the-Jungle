#ifndef BTJ_NATIVE_MECHANISM_BINDING_H
#define BTJ_NATIVE_MECHANISM_BINDING_H
/* Original special-mechanic and static/3D-object loops. A remote P2 may
 * use the same original handler once, without re-running shared world
 * logic or stealing P1's existing nearby contact. Both-near simultaneous
 * personal contacts require separate native contact routing. */
typedef struct {
    uint32_t level,kind,entry,count,types,positions,index_reg,root_reg,root_site,root_word,tail,tail_word,ret,ret_word,visible,visible_word,visible_reg,visible2,visible2_word,visible2_reg,entry_word,gate,gate_word,distance_reg;
    const char *root_sha,*tail_sha,*ret_sha,*visible_sha,*visible2_sha,*entry_sha,*gate_sha;
} NativeMechanismBinding;
#include "btj_native_mechanism_binding_contract.h"
#define NATIVE_MECHANISM_RADIUS2 65000000u
static int native_mechanism_identity(const NativeMechanismBinding *b) {
    return ram(b->count,36u)&&ram(b->types,1152u)&&ram(b->positions,1152u*16u)&&
        psx_mod_read_word(b->root_site)==b->root_word&&identity(b->root_site,b->root_sha)&&
        psx_mod_read_word(b->tail)==b->tail_word&&identity(b->tail,b->tail_sha)&&
        psx_mod_read_word(b->ret)==b->ret_word&&identity(b->ret,b->ret_sha)&&
        (!b->visible||(psx_mod_read_word(b->visible)==b->visible_word&&identity(b->visible,b->visible_sha)))&&
        (!b->visible2||(psx_mod_read_word(b->visible2)==b->visible2_word&&identity(b->visible2,b->visible2_sha)))&&
        psx_mod_read_word(b->entry)==b->entry_word&&identity(b->entry,b->entry_sha)&&
        psx_mod_read_word(b->gate)==b->gate_word&&identity(b->gate,b->gate_sha);
}
static int native_mechanism_choose(const NativeMechanismBinding *b,uint32_t p1,uint32_t p2,uint32_t index,unsigned *id) {
    if(!ram(p1,NODE_BYTES)||index>=1152u*16u||(index&15u))return 0;
    *id=index/16u;const unsigned count=psx_mod_read_byte(b->count+*id/32u);
    if(count>32u||*id%32u>=count)return 0;
    const uint32_t pos=b->positions+index,x=psx_mod_read_word(pos),z=psx_mod_read_word(pos+8u);
    /* Native original P1 broad-phase retains priority. The selected P2
     * only replaces the original broad input when P1 cannot reach it. */
    return horizontal_distance(p1,x,z)>NATIVE_MECHANISM_RADIUS2&&horizontal_distance(p2,x,z)<=NATIVE_MECHANISM_RADIUS2;
}
/* Both actors in the original broad phase. Exact personal contact remains
 * exclusively the original native handler's decision. */
static int native_mechanism_overlap(const NativeMechanismBinding *b,uint32_t p1,uint32_t p2,uint32_t index,unsigned *id) {
    if(!ram(p1,NODE_BYTES)||index>=1152u*16u||(index&15u))return 0;
    *id=index/16u;const unsigned count=psx_mod_read_byte(b->count+*id/32u);
    if(count>32u||*id%32u>=count)return 0;
    const uint32_t pos=b->positions+index,x=psx_mod_read_word(pos),z=psx_mod_read_word(pos+8u);
    return horizontal_distance(p1,x,z)<=NATIVE_MECHANISM_RADIUS2&&horizontal_distance(p2,x,z)<=NATIVE_MECHANISM_RADIUS2;
}
typedef struct {
    uint32_t level,kind,entry,merge,table,entry_word,merge_word,output,range_end,reject_reg,range_word;
    const char *entry_sha,*merge_sha,*table_sha,*table2_sha,*range_sha;
} NativeActionBinding;
#include "btj_native_action_binding_contract.h"
#define NATIVE_ACTION_BINDING_COUNT (sizeof native_action_bindings/sizeof native_action_bindings[0])
static int native_action_identity(const NativeActionBinding *a) {
    return ram(a->table,64u)&&psx_mod_read_word(a->entry)==a->entry_word&&
        psx_mod_read_word(a->merge)==a->merge_word&&identity(a->entry,a->entry_sha)&&
        identity(a->merge,a->merge_sha)&&identity(a->table,a->table_sha)&&identity(a->table+32u,a->table2_sha);
}
static int native_action_range_identity(const NativeActionBinding *a) {
    if(a->range_end<=a->entry||a->range_end-a->entry>256u||a->reject_reg>=32u||
       !ram(a->entry,a->range_end-a->entry+4u)||psx_mod_read_word(a->range_end)!=a->range_word)return 0;
    uint8_t bytes[256],hash[32];static const char hex[]="0123456789abcdef";
    for(unsigned i=0;i<a->range_end-a->entry;++i)bytes[i]=psx_mod_read_byte(a->entry+i);
    psx_sha256_compute(bytes,a->range_end-a->entry,hash);
    for(unsigned i=0;i<32u;++i)if(a->range_sha[2u*i]!=hex[hash[i]>>4]||a->range_sha[2u*i+1u]!=hex[hash[i]&15u])return 0;
    return 1;
}
/* Execute the exact original read-only range calculation, stopping before
 * the original range rejection branch. No shared side effects are evaluated. */
static int native_action_range(CPUState *cpu,const NativeActionBinding *a,int *hit) {
    if(!native_action_range_identity(a))return 0;
    CPUState w=*cpu;DirtyRamLoadDelay saved;dirty_ram_ld_delay_save(&saved);dirty_ram_ld_delay_discard();
    PsxCycleFreeze f;const unsigned old_probe=native_projection_probe_active;native_projection_probe_active=1u;
    int ok=psx_cycle_uncharged_begin(&f,100000u);
    if(ok){int ran=dirty_ram_run_span(&w,a->entry,a->range_end,256u);uint64_t cycles=psx_cycle_uncharged_counted();
        int uncharged=psx_cycle_uncharged_end(&f);ok=ran&&cycles&&uncharged;}
    native_projection_probe_active=old_probe;dirty_ram_ld_delay_discard();dirty_ram_ld_delay_restore(&saved);
    if(ok)*hit=w.gpr[a->reject_reg]==0u;
    return ok;
}
static int native_action_select(const NativeActionBinding *a,uint32_t p1state,uint32_t p2state) {
    return p1state<64u&&p2state<64u&&psx_mod_read_byte(a->table+p1state)!=1u&&
        psx_mod_read_byte(a->table+p2state)==1u;
}
typedef struct {
    uint32_t level,gate,gate_word,compare_reg,distance_reg,threshold,commit,commit_word,mode,type,slot;
    const char *gate_sha,*commit_sha;
} NativeExitBinding;
#include "btj_native_exit_binding_contract.h"
#define NATIVE_EXIT_BINDING_COUNT (sizeof native_exit_bindings/sizeof native_exit_bindings[0])
static int native_exit_identity(const NativeExitBinding *e) {
    return psx_mod_read_word(e->gate)==e->gate_word&&psx_mod_read_word(e->commit)==e->commit_word&&
        identity(e->gate,e->gate_sha)&&identity(e->commit,e->commit_sha);
}
static unsigned native_exit_near_mask(const NativeExitBinding *e,const NativeMechanismBinding *b,uint32_t p1,uint32_t p2) {
    if(!ram(p1,NODE_BYTES)||!p2||e->slot>=1152u||
       e->slot%32u>=psx_mod_read_byte(b->count+e->slot/32u)||psx_mod_read_byte(b->types+e->slot)!=e->type)return 0;
    const uint32_t x=psx_mod_read_word(b->positions+16u*e->slot),z=psx_mod_read_word(b->positions+16u*e->slot+8u);
    return (horizontal_distance(p1,x,z)<=e->threshold?1u:0u)|(horizontal_distance(p2,x,z)<=e->threshold?2u:0u);
}
typedef struct {
    uint32_t level,latch,gate,gate_word,input_reg,press_bit,bonus,bonus_word,delta_reg,alternate_gate,alternate_word,alternate_reg;
    const char *gate_sha,*bonus_sha,*alternate_sha;
} NativeResultBinding;
#include "btj_native_result_binding_contract.h"
#define NATIVE_RESULT_BINDING_COUNT (sizeof native_result_bindings/sizeof native_result_bindings[0])
#define RESULT_ACTIVE 0x10u
#define RESULT_P2_ARMED 0x20u
#define RESULT_P2_HELD 0x40u
#define RESULT_BONUS 0x80u
#define RESULT_DONE 0x100u
static int native_result_identity(const NativeResultBinding *r) {
    return psx_mod_read_word(r->gate)==r->gate_word&&psx_mod_read_word(r->bonus)==r->bonus_word&&
        identity(r->gate,r->gate_sha)&&identity(r->bonus,r->bonus_sha)&&
        psx_mod_read_word(r->alternate_gate)==r->alternate_word&&identity(r->alternate_gate,r->alternate_sha);
}
static uint32_t native_result_intent(uint32_t state,int p1edge,int p2held) {
    state|=RESULT_ACTIVE;
    if(p1edge)state|=1u;
    if(!p2held)state|=RESULT_P2_ARMED;
    else if((state&RESULT_P2_ARMED)&&!(state&RESULT_P2_HELD))state|=2u;
    if(p2held)state|=RESULT_P2_HELD;else state&=~RESULT_P2_HELD;
    if((state&3u)==3u)state|=RESULT_DONE;
    return state;
}
static uint32_t native_result_life_bonus(uint32_t lives,int32_t delta) {
    if(lives>99u||delta<=0)return lives;
    return life_add(lives,(uint32_t)delta>99u?99u:(uint32_t)delta);
}
#ifdef BTJ_COOP_EXPERIMENTAL_CAMPAIGN
/* One formerly unused canonical arena word between effect count and data.
 * Retained by existing MODMEM snapshots; reset only on the original exit
 * commit/new actor construction. No host-local readiness or clock. */
#define P2_RESULT_STATE 0x1784u
_Static_assert(P2_RESULT_STATE==EFFECT_QUEUE_COUNT+4u&&P2_RESULT_STATE+4u==EFFECT_QUEUE_DATA,"result state does not overlap effect queue");
static const NativeMechanismBinding *campaign_mechanism_open;
static const NativeMechanismBinding *campaign_overlap_binding;
static uint32_t campaign_overlap_p1,campaign_overlap_p2;
static unsigned campaign_overlap_admitted,campaign_overlap_returned;
/* Synchronous scope: only the source action-class load and native pickaxe
 * geometry are projected. No second world tick or replacement attack. */
static const NativeActionBinding *campaign_action_open;
static uint32_t campaign_action_state,campaign_action_anchor[3],campaign_action_id,campaign_action_type,campaign_action_tick,campaign_action_dual;
#ifdef BTJ_COOP_TEST_CAMPAIGN_OVERLAP_ROUTE
static const NativeMechanismBinding *campaign_overlap_fixture_witness;
static unsigned campaign_overlap_fixture_region,campaign_overlap_fixture_tick,campaign_overlap_fixture_p1hp;
#endif
static uint32_t campaign_mechanism_id,campaign_mechanism_type,campaign_mechanism_origin,campaign_mechanism_root;
static int campaign_mechanism_geometry_ready(CPUState *cpu,const NativeActorRuntimeContract *d) {
    const uint32_t s=private_storage,p2=psx_mod_read_word(s),tick=psx_netplay_sim_tick();
    if(psx_mod_read_word(s+P2_COMBAT_VALID)&&psx_mod_read_word(s+P2_COMBAT_DRAW)==tick&&
       psx_mod_read_word(s+P2_COMBAT_ROOT)==psx_mod_read_word(p2+24u)&&
       psx_mod_read_word(s+P2_COMBAT_ROOT+4u)==psx_mod_read_word(p2+28u)&&
       psx_mod_read_word(s+P2_COMBAT_ROOT+8u)==psx_mod_read_word(p2+32u))return 1;
    psx_mod_write_word(s+P2_COMBAT_VALID,0u);
    return campaign_enemy_geometry(cpu,d,&native_render_bindings[d->level-1u],tick);
}
/* Original end-of-level admission remains in the game's own static
 * object handler. Only require both native actor positions at its actual
 * exit radius; leave every original key/lock/result/transition check intact.
 * Speculative or remote-P2-only object passes must never advance the level. */
static void campaign_exit_gate(CPUState *cpu,uint32_t address) {
    const uint32_t s=private_storage;if(!cpu||!s||!psx_netplay_active()||psx_mod_local_view_scope())return;
    const unsigned level=psx_mod_read_word(s+P2_CAMPAIGN_LEVEL);
    if(!level||level>NATIVE_EXIT_BINDING_COUNT)return;
    const NativeExitBinding *e=&native_exit_bindings[level-1u];
    const NativeActorRuntimeContract *d=&native_actor_runtimes[level-1u];
    const NativeMechanismBinding *b=&native_mechanism_bindings[level-1u][1];
    if(address!=e->gate||cpu->gpr[28]!=d->gp||!native_exit_identity(e)||cpu->gpr[b->index_reg]!=16u*e->slot)return;
    const int projected=campaign_overlap_binding||campaign_mechanism_open||native_projection_probe_active||campaign_enemy_projection_active;
    const uint32_t p1=psx_mod_read_word(d->root),p2=psx_mod_read_word(s);
    unsigned mask=0;
    if(!projected&&p2>=private_heap&&p2<=private_end-NODE_BYTES&&psx_mod_read_word(s+P2_READY)==1u&&psx_mod_read_word(s+P2_HEALTH)&&!psx_mod_read_word(s+INTEGRATED_DEATH_PENDING))
        mask=native_exit_near_mask(e,b,p1,p2);
    const int admit=mask==3u&&cpu->gpr[e->distance_reg]<=e->threshold;
    if(!admit)cpu->gpr[e->compare_reg]=UINT32_MAX; /* existing signed SLT rejects */
    if(trace()&&!projected&&mask)
        fprintf(stderr,"BTJ_CAMPAIGN_EXIT_GATE level=%u tick=%u slot=%u mask=%u admit=%d distance=%u threshold=%u\n",
            level,psx_netplay_sim_tick(),e->slot,mask,admit,cpu->gpr[e->distance_reg],e->threshold);
}
static void campaign_exit_commit(CPUState *cpu,uint32_t address) {
    const uint32_t s=private_storage;if(!s||!cpu||!psx_netplay_active()||psx_mod_local_view_scope()||native_projection_probe_active)return;
    const unsigned level=psx_mod_read_word(s+P2_CAMPAIGN_LEVEL);
    if(!level||level>NATIVE_EXIT_BINDING_COUNT)return;
    const NativeExitBinding *e=&native_exit_bindings[level-1u];
    if(address==e->commit&&cpu->gpr[28]==native_actor_runtimes[level-1u].gp&&native_exit_identity(e)){
        psx_mod_write_word(s+P2_RESULT_STATE,RESULT_ACTIVE);
        if(trace())fprintf(stderr,"BTJ_CAMPAIGN_EXIT_COMMIT level=%u tick=%u slot=%u\n",level,psx_netplay_sim_tick(),e->slot);
    }
}
/* The original single-player score panel remains the only result screen.
 * Its actual native Cross edge is admitted only after both seats confirm.
 * P2 samples the canonical reserved actor input, not a local UI input. */
static const NativeResultBinding *campaign_result_current(CPUState *cpu,uint32_t address,unsigned bonus) {
    const uint32_t s=private_storage;
    if(!s||!cpu||!psx_netplay_active()||psx_mod_local_view_scope()||native_projection_probe_active||
       psx_mod_read_word(s+P2_READY)!=1u)return NULL;
    const unsigned level=psx_mod_read_word(s+P2_CAMPAIGN_LEVEL);
    if(!level||level>NATIVE_RESULT_BINDING_COUNT)return NULL;
    const NativeResultBinding *r=&native_result_bindings[level-1u];
    if((bonus?address!=r->bonus:(address!=r->gate&&address!=r->alternate_gate))||cpu->gpr[28]!=native_actor_runtimes[level-1u].gp||!native_result_identity(r))return NULL;
    return r;
}
static void campaign_result_confirm(CPUState *cpu,uint32_t address) {
    const NativeResultBinding *r=campaign_result_current(cpu,address,0u);if(!r)return;
#ifdef BTJ_COOP_CHECKPOINT_AUTOSAVE
    btj_autosave_tick();
#endif
    const unsigned reg=address==r->alternate_gate?r->alternate_reg:r->input_reg;
    const uint32_t s=private_storage,prior=psx_mod_read_word(s+P2_RESULT_STATE),input=cpu->gpr[reg];
    PsxNetPad second;
    if(!psx_netplay_actor_pad_for_port(1,&second)){cpu->gpr[reg]=input&~r->press_bit;return;}
    const int held=(native_mask((uint32_t)(~second.buttons)&0xffffu)&r->press_bit)!=0u;
    const uint32_t state=native_result_intent(prior,(input&r->press_bit)!=0u,held);
    psx_mod_write_word(s+P2_RESULT_STATE,state);
    cpu->gpr[reg]=(input&~r->press_bit)|((state&RESULT_DONE)?r->press_bit:0u);
    if(trace()&&(!(prior&RESULT_P2_ARMED)||(prior&3u)!=(state&3u)||(state&RESULT_DONE)))
        fprintf(stderr,"BTJ_CAMPAIGN_RESULT_READY level=%u tick=%u mask=%u admit=%u p1edge=%u p2held=%u site=%08x\n",
            r->level,psx_netplay_sim_tick(),state&3u,(state&RESULT_DONE)!=0u,(input&r->press_bit)!=0u,held,address);
}
/* Mirror the original source-calculated bonus, not P1's life total.
 * The existing independent life cap is the same native 99 limit. */
static void campaign_result_bonus(CPUState *cpu,uint32_t address) {
    const NativeResultBinding *r=campaign_result_current(cpu,address,1u);if(!r)return;
    const uint32_t s=private_storage,state=psx_mod_read_word(s+P2_RESULT_STATE);
    if(!(state&RESULT_ACTIVE)||(state&RESULT_BONUS))return;
    const int32_t delta=(int32_t)cpu->gpr[r->delta_reg];const uint32_t before=psx_mod_read_word(s+P2_LIVES),after=native_result_life_bonus(before,delta);
    psx_mod_write_word(s+P2_LIVES,after);psx_mod_write_word(s+P2_RESULT_STATE,state|RESULT_BONUS);
#ifdef BTJ_COOP_CHECKPOINT_AUTOSAVE
    btj_autosave_note(2u,r->level,0u,psx_netplay_sim_tick());
#endif
    if(trace())fprintf(stderr,"BTJ_CAMPAIGN_RESULT_BONUS level=%u tick=%u delta=%d p2lives=%u/%u\n",r->level,psx_netplay_sim_tick(),delta,before,after);
}
static void campaign_action_restore(CPUState *cpu,uint32_t address) {
    const NativeActionBinding *a=campaign_action_open;
    if(!a||address!=a->merge)return;
    const NativeActorRuntimeContract *d=&native_actor_runtimes[a->level-1u];
    const NativeRenderBinding *v=&native_render_bindings[a->level-1u];
    const NativeMechanismBinding *b=&native_mechanism_bindings[a->level-1u][a->kind];
    psx_mod_write_word(d->gp+d->state,campaign_action_state);
    for(unsigned j=0;j<3u;++j)psx_mod_write_word(v->output+0xb0u+4u*j,campaign_action_anchor[j]);
    const unsigned after=psx_mod_read_byte(b->types+campaign_action_id);
    if(trace()&&after!=campaign_action_type)
        fprintf(stderr,"BTJ_CAMPAIGN_ORIGINAL_ACTION level=%u tick=%u kind=%u id=%u type=%u/%u p1state=%u restored=%u dual=%u\n",
            a->level,campaign_action_tick,a->kind,campaign_action_id,campaign_action_type,after,
            campaign_action_state,psx_mod_read_word(d->gp+d->state)==campaign_action_state,campaign_action_dual);
    campaign_action_open=NULL;(void)cpu;
}
static void campaign_action_begin(CPUState *cpu,uint32_t address) {
    const NativeEnemyBinding *current=campaign_enemy_current(cpu);
    if(!current||campaign_enemy_projection_active||campaign_overlap_binding||campaign_action_open)return;
    const NativeActionBinding *a=NULL;
    for(unsigned j=0;j<NATIVE_ACTION_BINDING_COUNT;++j)
        if(native_action_bindings[j].level==current->level&&native_action_bindings[j].entry==address){a=&native_action_bindings[j];break;}
    if(!a||!native_action_identity(a))return;
    const NativeActorRuntimeContract *d=&native_actor_runtimes[a->level-1u];
    const NativeMechanismBinding *b=&native_mechanism_bindings[a->level-1u][a->kind];
    const NativeRenderBinding *v=&native_render_bindings[a->level-1u];
    const uint32_t s=private_storage,p1=psx_mod_read_word(d->root),p2=psx_mod_read_word(s);
    const uint32_t p1state=psx_mod_read_word(d->gp+d->state),p2state=psx_mod_read_word(s+P2_POSE_STATE);
    unsigned id;
    if(p1state>=64u||p2state>=64u||psx_mod_read_byte(a->table+p2state)!=1u||!native_mechanism_overlap(b,p1,p2,cpu->gpr[b->index_reg],&id)||
       !campaign_mechanism_geometry_ready(cpu,d)||a->output!=v->output||!ram(v->output+0xb0u,12u))return;
    const NativeCameraBinding *cb=&native_camera_bindings[d->level-1u];
    uint32_t anchors[3];
    for(unsigned j=0;j<3u;++j){
        uint32_t value=psx_mod_read_word(s+P2_OUTPUT_OFFSET+0xb0u+4u*j);
        if(value==COMBAT_SENTINEL)return;
        anchors[j]=native_world_anchor(value,psx_mod_read_word(p2+24u+4u*j)-psx_mod_read_word(cb->origin+4u*j));
    }
    const int dual=!native_action_select(a,p1state,p2state);
    /* Both are attacking: original P1 range test retains priority if it
     * succeeds. Otherwise use the same original range prefix for P2;
     * execute the actual shared action body only once, canonically. */
    if(dual){
        int p1hit=0,p2hit=0;
        if(!native_action_range(cpu,a,&p1hit)||p1hit)return;
        uint32_t saved[3];
        for(unsigned j=0;j<3u;++j){saved[j]=psx_mod_read_word(v->output+0xb0u+4u*j);psx_mod_write_word(v->output+0xb0u+4u*j,anchors[j]);}
        psx_mod_write_word(d->gp+d->state,p2state);
        const int valid=native_action_range(cpu,a,&p2hit);
        psx_mod_write_word(d->gp+d->state,p1state);
        for(unsigned j=0;j<3u;++j)psx_mod_write_word(v->output+0xb0u+4u*j,saved[j]);
        if(!valid||!p2hit)return;
    }
    campaign_action_dual=dual;
    campaign_action_open=a;campaign_action_state=p1state;campaign_action_id=id;
    campaign_action_type=psx_mod_read_byte(b->types+id);campaign_action_tick=psx_netplay_sim_tick();
    for(unsigned j=0;j<3u;++j){campaign_action_anchor[j]=psx_mod_read_word(v->output+0xb0u+4u*j);psx_mod_write_word(v->output+0xb0u+4u*j,anchors[j]);}
    psx_mod_write_word(d->gp+d->state,p2state);
}
/* Original mechanism region replay, solely to evaluate P2 personal contact
 * from the same shared object state before the canonical P1 pass. It runs
 * the actual source on a temporary CPU/guest transaction. Only native HP/
 * death reactions and their existing personal actor state can be retained.
 * Shared animation, world type changes, scores, audio queues, packets and
 * the original P1 context are rolled back before P1's actual one world tick. */
static void campaign_overlap_cull(CPUState *cpu,uint32_t address) {
    const NativeMechanismBinding *b=campaign_overlap_binding;
    if(!b||address!=b->gate||!identity(address,b->gate_sha))return;
    unsigned id=0;const NativeHealBinding *h=&native_heal_bindings[b->level-1u];
    const int eligible=native_mechanism_overlap(b,campaign_overlap_p1,campaign_overlap_p2,cpu->gpr[b->index_reg],&id)&&
        !(b->kind==0u&&psx_mod_read_byte(b->types+id)==h->heal_type);
    if(!eligible)cpu->gpr[b->distance_reg]=NATIVE_MECHANISM_RADIUS2+1u;
    else ++campaign_overlap_admitted;
}
static void campaign_mechanism_gate_dispatch(CPUState *cpu,uint32_t address) {
    if(campaign_overlap_binding){campaign_overlap_cull(cpu,address);return;}
    campaign_heal_contact(cpu,address);
}
static void campaign_mechanism_region_replay(CPUState *cpu,uint32_t address) {
    const NativeEnemyBinding *current=campaign_enemy_current(cpu);if(!current||campaign_enemy_projection_active||campaign_overlap_binding||campaign_action_open)return;
    const NativeActorRuntimeContract *d=&native_actor_runtimes[current->level-1u];
    const NativeMechanismBinding *b=NULL;for(unsigned i=0;i<2u;++i){const NativeMechanismBinding *v=&native_mechanism_bindings[d->level-1u][i];if(address==v->entry){b=v;break;}}
    if(!b||!native_mechanism_identity(b)||cpu->gpr[4]>=36u)return;
    const uint32_t s=private_storage,p1=psx_mod_read_word(d->root),p2=psx_mod_read_word(s),tick=psx_netplay_sim_tick();
    const unsigned region=cpu->gpr[4],count=psx_mod_read_byte(b->count+region);
    if(!count||count>32u)return;
    const NativeHealBinding *h=&native_heal_bindings[b->level-1u];unsigned have=0;
    for(unsigned j=0;j<count&&!have;++j){unsigned id;if(native_mechanism_overlap(b,p1,p2,16u*(32u*region+j),&id)&&!(b->kind==0u&&psx_mod_read_byte(b->types+id)==h->heal_type))have=1;}
    if(!have||!campaign_mechanism_geometry_ready(cpu,d)||!g_psx_ram||g_psx_ram_mask!=0x1fffffu)return;
    const NativeRenderBinding *v=&native_render_bindings[d->level-1u];const uint32_t gpu=btj_snapshot_gpu_arena(),bytes=g_psx_ram_mask+1u;
    if(!gpu||!ram(v->output,P2_OUTPUT_BYTES))return;
    uint8_t *before=malloc(bytes);uint32_t *packets=malloc(GPU_BLOCK);if(!before||!packets){free(before);free(packets);return;}
    memcpy(before,g_psx_ram,bytes);for(unsigned i=0;i<GPU_BLOCK/4u;++i)packets[i]=psx_mod_read_word(gpu+4u*i);
    uint32_t ext[ARENA_BYTES/4u],scratch[256],bank[NATIVE_ACTOR_BANK_FIELDS];
    for(unsigned i=0;i<ARENA_BYTES/4u;++i)ext[i]=psx_mod_read_word(s+4u*i);
    for(unsigned i=0;i<256u;++i)scratch[i]=psx_mod_read_word(0x1f800000u+4u*i);
    const uint32_t p2hp=psx_mod_read_word(s+P2_HEALTH),p1hp=psx_mod_read_half(d->gp+d->health);
    const uint32_t origin=psx_mod_read_word(native_world_bindings[d->level-1u].pickup_origin_y),old_y=psx_mod_read_word(p2+28u);
    if(!campaign_player_scope_begin(d,1u)){free(before);free(packets);return;}
    psx_mod_write_word(p2+28u,old_y-origin);
    const uint32_t index=psx_mod_read_word(d->gp+v->ot_index),ot=v->ot+index*OT_BYTES;
    if(index>=2u||!ram(ot,OT_BYTES)){ /* all scope writes restored below */ }
    else {psx_mod_write_word(d->gp+v->packet,gpu);for(unsigned i=0;i<OT_BYTES/4u;++i)psx_mod_write_word(ot+4u*i,0x00ffffffu);}
    CPUState w=*cpu;DirtyRamLoadDelay saved_delay;dirty_ram_ld_delay_save(&saved_delay);dirty_ram_ld_delay_discard();
    probe_saved_cpu=*cpu;probe_blocked_reads=probe_blocked_writes=0;
    probe_private_start=s&0x1fffffffu;probe_private_end=probe_private_start+ARENA_BYTES;probe_gpu_start=gpu&0x1fffffffu;probe_gpu_end=probe_gpu_start+GPU_BLOCK;
    w.read_word=probe_read_word;w.read_half=probe_read_half;w.read_byte=probe_read_byte;w.write_word=probe_write_word;w.write_half=probe_write_half;w.write_byte=probe_write_byte;
    campaign_overlap_binding=b;campaign_overlap_p1=p1;campaign_overlap_p2=p2;campaign_overlap_admitted=campaign_overlap_returned=0;native_projection_probe_active=1;
    int charged=1;uint64_t cycles=0;
    if(index<2u&&ram(ot,OT_BYTES))(void)psx_mod_call_guest_uncharged_counted(&w,b->entry,cpu->gpr[31],region,cpu->gpr[5],cpu->gpr[6],cpu->gpr[7],4000000u,&charged,&cycles);
    const unsigned admitted=campaign_overlap_admitted,returned=campaign_overlap_returned,blocked=probe_blocked_reads+probe_blocked_writes;
    campaign_overlap_binding=NULL;native_projection_probe_active=0;probe_gpu_start=probe_gpu_end=0;dirty_ram_ld_delay_discard();dirty_ram_ld_delay_restore(&saved_delay);
    const int16_t signed_hp=(int16_t)psx_mod_read_half(d->gp+d->health);const uint32_t hp=signed_hp<0?0u:(uint32_t)signed_hp,death=psx_mod_read_byte(d->gp+d->death),lock=psx_mod_read_half(d->gp+d->lock),lives=native_actor_lives(d),stock=psx_mod_read_word(d->gp+d->stock),cursor=psx_mod_read_word(d->gp+v->packet);
    const uint32_t px=psx_mod_read_word(p2+24u),py=psx_mod_read_word(p2+28u)+origin,pz=psx_mod_read_word(p2+32u);
    native_actor_bank_capture(d->level,bank);
    /* Restore shared native state before publishing any personal result.
     * Captured native source output is not itself a canonical world tick. */
    for(uint32_t a=0;a<bytes;a+=4u)if(memcmp(before+a,g_psx_ram+a,4u)){uint32_t value;memcpy(&value,before+a,4u);psx_mod_write_word(0x80000000u+a,value);}
    for(unsigned i=0;i<256u;++i)if(psx_mod_read_word(0x1f800000u+4u*i)!=scratch[i])psx_mod_write_word(0x1f800000u+4u*i,scratch[i]);
    for(unsigned i=0;i<ARENA_BYTES/4u;++i)if(psx_mod_read_word(s+4u*i)!=ext[i])psx_mod_write_word(s+4u*i,ext[i]);
    for(unsigned i=0;i<GPU_BLOCK/4u;++i)if(psx_mod_read_word(gpu+4u*i)!=packets[i])psx_mod_write_word(gpu+4u*i,packets[i]);
    int restored=!memcmp(before,g_psx_ram,bytes);
    for(unsigned i=0;i<256u;++i)if(psx_mod_read_word(0x1f800000u+4u*i)!=scratch[i])restored=0;
    for(unsigned i=0;i<ARENA_BYTES/4u;++i)if(psx_mod_read_word(s+4u*i)!=ext[i])restored=0;
    for(unsigned i=0;i<GPU_BLOCK/4u;++i)if(psx_mod_read_word(gpu+4u*i)!=packets[i])restored=0;
    free(before);free(packets);campaign_enemy_output_mask=0;
    const int personal=hp<p2hp||death;
    const int valid=restored&&!charged&&!blocked&&cycles&&admitted&&returned&&hp<=255u&&lives==psx_mod_read_word(s+P2_LIVES)&&stock==psx_mod_read_word(s+P2_CRYSTAL_BALANCE)&&cursor>=gpu&&cursor<=gpu+GPU_BLOCK;
    if(valid&&personal){
        for(unsigned i=0;i<NATIVE_ACTOR_BANK_FIELDS;++i)psx_mod_write_word(s+CONTEXT_BANK+4u*i,bank[i]);
        psx_mod_write_word(s+P2_HEALTH,hp);psx_mod_write_word(s+P2_POSE_STATE,bank[2]);psx_mod_write_word(s+P2_POSE_FRAME,bank[1]);
        psx_mod_write_word(s+P2_HEADING,bank[9]);psx_mod_write_word(s+P2_ANIM_Y,bank[10]);psx_mod_write_word(s+P2_VERTICAL_BASE,bank[11]);psx_mod_write_word(s+INTEGRATED_HUD,bank[34]);
        psx_mod_write_word(p2+24u,px);psx_mod_write_word(p2+28u,py);psx_mod_write_word(p2+32u,pz);
        psx_mod_write_word(s+INTEGRATED_RAW_Y,psx_mod_read_word(s+INTEGRATED_RAW_Y)+py-old_y);
        psx_mod_write_word(s+P2_COMBAT_VALID,0u);
        if(death){psx_mod_write_word(s+INTEGRATED_DEATH_PENDING,death);psx_mod_write_word(s+INTEGRATED_DEATH_LOCK,lock);}
    }
#ifdef BTJ_COOP_TEST_CAMPAIGN_OVERLAP_ROUTE
    campaign_overlap_fixture_witness=b;campaign_overlap_fixture_region=region;campaign_overlap_fixture_tick=tick;campaign_overlap_fixture_p1hp=p1hp;
#endif
    if(trace()&&(personal||!valid||tick%24u<3u))
        fprintf(stderr,"BTJ_CAMPAIGN_OVERLAP_NATIVE level=%u tick=%u kind=%u region=%u slots=%u valid=%d restored=%d charged=%d blocked=%u p2hp=%u/%u death=%u state=%u p1hp=%u/%u cycles=%llu\n",d->level,tick,b->kind,region,admitted,valid,restored,charged,blocked,p2hp,hp,death,bank[2],p1hp,psx_mod_read_half(d->gp+d->health),(unsigned long long)cycles);
}
static void campaign_mechanism_root_hook(CPUState *cpu,uint32_t address) {
    const NativeEnemyBinding *current=campaign_enemy_current(cpu);if(!current||campaign_enemy_projection_active)return;
    const NativeActorRuntimeContract *d=&native_actor_runtimes[current->level-1u];
    const NativeMechanismBinding *b=NULL;for(unsigned i=0;i<2u;++i){const NativeMechanismBinding *v=&native_mechanism_bindings[d->level-1u][i];if(address==v->root_site){b=v;break;}}
    if(!b)return;
    const uint32_t s=private_storage,p1=psx_mod_read_word(d->root),p2=psx_mod_read_word(s);
    unsigned id;if(cpu->gpr[b->root_reg]!=p1||!native_mechanism_choose(b,p1,p2,cpu->gpr[b->index_reg],&id)||!native_mechanism_identity(b))return;
    const unsigned type=psx_mod_read_byte(b->types+id);
    /* Energy columns already execute the exact original independent
     * personal refill span for both players. Never run it twice. */
    if(b->kind==0u&&type==native_heal_bindings[d->level-1u].heal_type)return;
    if(!campaign_mechanism_geometry_ready(cpu,d))return;
#ifdef BTJ_COOP_TEST_CAMPAIGN_MECHANISM_ROUTE
    if(b->kind==0u&&id==449u&&psx_mod_read_word(s+P2_POSE_STATE)==12u){
        const NativeCameraBinding *cb=&native_camera_bindings[d->level-1u];const uint32_t p=b->positions+id*16u;
        int32_t dx=(int32_t)(native_world_anchor(psx_mod_read_word(s+P2_OUTPUT_OFFSET+0xb0u),psx_mod_read_word(p2+24u)-psx_mod_read_word(cb->origin))+psx_mod_read_word(cb->origin)-psx_mod_read_word(p));
        int32_t dy=(int32_t)(native_world_anchor(psx_mod_read_word(s+P2_OUTPUT_OFFSET+0xb4u),psx_mod_read_word(p2+28u)-psx_mod_read_word(cb->origin+4u))+psx_mod_read_word(cb->origin+4u)-psx_mod_read_word(p+4u));
        int32_t dz=(int32_t)(native_world_anchor(psx_mod_read_word(s+P2_OUTPUT_OFFSET+0xb8u),psx_mod_read_word(p2+32u)-psx_mod_read_word(cb->origin+8u))+psx_mod_read_word(cb->origin+8u)-psx_mod_read_word(p+8u));
        fprintf(stderr,"BTJ_MECHANISM_ATTACK_ANCHOR tick=%u frame=%u dx=%d dy=%d dz=%d distance=%lld\n",psx_netplay_sim_tick(),psx_mod_read_word(s+P2_POSE_FRAME),dx,dy,dz,(long long)dx*dx+(long long)dy*dy+(long long)dz*dz);
    }
#endif
    if(!campaign_player_scope_begin(d,1u))return;
    campaign_mechanism_open=b;campaign_mechanism_id=id;campaign_mechanism_type=type;campaign_mechanism_root=p2;
    /* Native P1's X/Z are world coordinates but its Y is stored relative
     * to the original actor origin. Use the existing pickup source's
     * exact native axis convention for P2, then restore its world Y. */
    campaign_mechanism_origin=psx_mod_read_word(native_world_bindings[d->level-1u].pickup_origin_y);
    psx_mod_write_word(p2+28u,psx_mod_read_word(p2+28u)-campaign_mechanism_origin);
    cpu->gpr[b->root_reg]=p2;
    campaign_interaction_kind=2u;campaign_enemy_projection_active=d->level;campaign_enemy_tick=psx_netplay_sim_tick();campaign_enemy_id=id;
}
/* The original single-player screen cull can no longer hide a remote
 * selected actor's actual nearby world object. Keep the original success
 * branch and all original collision, animation and shared event code. */
static void campaign_mechanism_visibility(CPUState *cpu,uint32_t address) {
    const NativeMechanismBinding *b=campaign_overlap_binding?campaign_overlap_binding:campaign_mechanism_open;
    if(!b||(!campaign_overlap_binding&&(campaign_interaction_kind!=2u||campaign_enemy_projection_active!=b->level)))return;
    if(address==b->visible&&identity(address,b->visible_sha))cpu->gpr[b->visible_reg]=1u;
    else if(address==b->visible2&&identity(address,b->visible2_sha))cpu->gpr[b->visible2_reg]=1u;
}
static void campaign_mechanism_after(CPUState *cpu,uint32_t address) {
    if(campaign_action_open){const NativeActionBinding *a=campaign_action_open;const NativeMechanismBinding *b=&native_mechanism_bindings[a->level-1u][a->kind];
        if(address==b->tail||address==b->ret){fprintf(stderr,"BTJ_CAMPAIGN_ACTION_UNEXPECTED_EDGE level=%u\n",a->level);campaign_action_restore(cpu,a->merge);}
    }
    if(campaign_overlap_binding){if(address==campaign_overlap_binding->ret)campaign_overlap_returned=1u;return;}
#ifdef BTJ_COOP_TEST_CAMPAIGN_OVERLAP_ROUTE
    if(campaign_overlap_fixture_witness&&address==campaign_overlap_fixture_witness->ret){
        const NativeActorRuntimeContract *d=&native_actor_runtimes[campaign_overlap_fixture_witness->level-1u];
        const unsigned hp=psx_mod_read_half(d->gp+d->health);
        if(hp!=campaign_overlap_fixture_p1hp)fprintf(stderr,"BTJ_CAMPAIGN_OVERLAP_P1_NATIVE level=%u tick=%u kind=%u region=%u hp=%u/%u\n",d->level,campaign_overlap_fixture_tick,campaign_overlap_fixture_witness->kind,campaign_overlap_fixture_region,campaign_overlap_fixture_p1hp,hp);
        campaign_overlap_fixture_witness=NULL;
    }
#endif
    const NativeMechanismBinding *b=campaign_mechanism_open;const unsigned level=campaign_enemy_projection_active;
    if(campaign_interaction_kind!=2u||!b||level!=b->level||(address!=b->tail&&address!=b->ret))return;
    const NativeActorRuntimeContract *d=&native_actor_runtimes[level-1u];const uint32_t s=private_storage;
    psx_mod_write_word(campaign_mechanism_root+28u,psx_mod_read_word(campaign_mechanism_root+28u)+campaign_mechanism_origin);
    campaign_mechanism_open=NULL;
    NativeInteractionResult result;
    if(!campaign_player_scope_end(cpu,d,&result)){fprintf(stderr,"BTJ_CAMPAIGN_MECHANISM_REJECT level=%u tick=%u kind=%u id=%u\n",level,campaign_enemy_tick,b->kind,campaign_mechanism_id);return;}
    const unsigned after_type=psx_mod_read_byte(b->types+campaign_mechanism_id);
    if(trace()&&(
#ifdef BTJ_COOP_TEST_CAMPAIGN_MECHANISM_ROUTE
    1||
#endif
    campaign_enemy_tick%24u<3u||result.hp!=campaign_enemy_hp||result.death||after_type!=campaign_mechanism_type))
        fprintf(stderr,"BTJ_CAMPAIGN_NATIVE_MECHANISM level=%u tick=%u kind=%u id=%u type=%u/%u p2hp=%u/%u death=%u state=%u frame=%u p1hp=%u/%u\n",level,campaign_enemy_tick,b->kind,campaign_mechanism_id,campaign_mechanism_type,after_type,campaign_enemy_hp,result.hp,result.death,result.state,result.frame,campaign_enemy_scope.bank[23],psx_mod_read_half(d->gp+d->health));
    (void)s;
}
#if defined(BTJ_COOP_TEST_CAMPAIGN_EXIT_ROUTE)
static void campaign_mechanism_fixture_place(uint32_t level,uint32_t tick) {
    const char *selected=getenv("BTJ_COOP_TEST_EXIT_LEVEL");
    const unsigned wanted=selected?(unsigned)strtoul(selected,NULL,10):2u;
    if(level!=wanted||level<2u||level>NATIVE_EXIT_BINDING_COUNT||tick<4u||campaign_enemy_projection_active)return;
    const uint32_t s=private_storage,p2=psx_mod_read_word(s);const unsigned seq=psx_mod_read_word(s+NP_TEST_PLACED);
    if(seq>=2u||(seq==1u&&tick-psx_mod_read_word(s+NP_PROBE_TICK)<36u))return;
    if(!seq){
        /* Test-only canonical pad chord arms placement after stock LOAD
         * has actually resumed. Never mutate the load barrier itself. */
        PsxNetPad second;
        if(!psx_netplay_actor_pad_for_port(1,&second)||(((uint32_t)(~second.buttons)&0xffffu)!=5u))return;
    }
    const NativeActorRuntimeContract *d=&native_actor_runtimes[level-1u];const NativeExitBinding *e=&native_exit_bindings[level-1u];
    const uint32_t p1=psx_mod_read_word(d->root);const NativeMechanismBinding *b=&native_mechanism_bindings[level-1u][1];
    if(psx_mod_read_byte(b->types+e->slot)!=e->type||!ram(p1,NODE_BYTES))return;
    const uint32_t a=b->positions+e->slot*16u,x=psx_mod_read_word(a),y=psx_mod_read_word(a+4u),z=psx_mod_read_word(a+8u);
    const uint32_t origin_addr=native_world_bindings[level-1u].pickup_origin_y,old_origin=psx_mod_read_word(origin_addr);
    const uint32_t dx=x-psx_mod_read_word(p1+24u),dy=y-(psx_mod_read_word(p1+28u)+old_origin),dz=z-psx_mod_read_word(p1+32u);
    NativeCameraState cam;native_camera_capture(d,&cam);cam.cx+=dx;cam.cz+=dz;cam.ox+=dx;cam.oy+=dy;cam.oz+=dz;native_camera_project(d,&cam);
    psx_mod_write_word(origin_addr,old_origin+dy);
    psx_mod_write_word(p1+24u,x);psx_mod_write_word(p1+28u,y-(old_origin+dy));psx_mod_write_word(p1+32u,z);
    native_actor_history_init(d,x,psx_mod_read_word(p1+28u),z);
    native_stage_write(d,0x290u,y);native_stage_write(d,0x288u,0u);native_stage_write(d,0x1d0u,0u);native_stage_write(d,0x1ccu,0u);
    if(seq==1u){
        psx_mod_write_word(p2+24u,x);psx_mod_write_word(p2+28u,y);psx_mod_write_word(p2+32u,z);
        psx_mod_write_word(s+P2_VERTICAL_BASE,y);psx_mod_write_word(s+P2_ANIM_Y,0u);psx_mod_write_word(s+INTEGRATED_RAW_Y,y);psx_mod_write_word(s+P2_POSE_STATE,0u);
        psx_mod_write_word(s+CONTEXT_BANK+11u*4u,y);psx_mod_write_word(s+CONTEXT_BANK+10u*4u,0u);psx_mod_write_word(s+P2_POSE_FRAME,0u);psx_mod_write_word(s+CONTEXT_BANK+4u,0u);psx_mod_write_word(s+CONTEXT_BANK+8u,0u);
        for(unsigned h=0;h<3u;++h){psx_mod_write_word(s+CONTEXT_BANK+(38u+3u*h)*4u,x);psx_mod_write_word(s+CONTEXT_BANK+(39u+3u*h)*4u,y);psx_mod_write_word(s+CONTEXT_BANK+(40u+3u*h)*4u,z);}
    }
    psx_mod_write_word(s+NP_TEST_PLACED,seq+1u);psx_mod_write_word(s+NP_PROBE_TICK,tick);psx_mod_write_word(s+P2_COMBAT_VALID,0u);
    fprintf(stderr,"BTJ_CAMPAIGN_EXIT_PLACE tick=%u slot=%u phase=%u xyz=%d/%d/%d\n",tick,e->slot,seq+1u,(int32_t)x,(int32_t)y,(int32_t)z);
}
#elif defined(BTJ_COOP_TEST_CAMPAIGN_ACTION_ROUTE)
static void campaign_mechanism_fixture_place(uint32_t level,uint32_t tick) {
    if(level!=2u||tick<4u||campaign_enemy_projection_active||psx_mod_read_word(private_storage+NP_TEST_PLACED))return;
    const uint32_t s=private_storage,p2=psx_mod_read_word(s);const NativeActorRuntimeContract *d=&native_actor_runtimes[1];
    const uint32_t p1=psx_mod_read_word(d->root),id=449u;const NativeMechanismBinding *b=&native_mechanism_bindings[1][0];
    if(id%32u>=psx_mod_read_byte(b->count+id/32u)||psx_mod_read_byte(b->types+id)!=3u||!ram(p1,NODE_BYTES))return;
    const uint32_t a=b->positions+id*16u,x=psx_mod_read_word(a)+384u,y=psx_mod_read_word(a+4u),z=psx_mod_read_word(a+8u);
    #ifdef BTJ_COOP_TEST_CAMPAIGN_DUAL_ACTION_ROUTE
    const uint32_t p1x=x+128u;
#else
    const uint32_t p1x=x;
#endif
    const uint32_t origin_addr=native_world_bindings[1].pickup_origin_y,old_origin=psx_mod_read_word(origin_addr);
    const uint32_t dx=p1x-psx_mod_read_word(p1+24u),dy=y-(psx_mod_read_word(p1+28u)+old_origin),dz=z-psx_mod_read_word(p1+32u);
    NativeCameraState cam;native_camera_capture(d,&cam);cam.cx+=dx;cam.cz+=dz;cam.ox+=dx;cam.oy+=dy;cam.oz+=dz;native_camera_project(d,&cam);
    psx_mod_write_word(origin_addr,old_origin+dy);
    psx_mod_write_word(p1+24u,p1x);psx_mod_write_word(p1+28u,y-(old_origin+dy));psx_mod_write_word(p1+32u,z);
    native_actor_history_init(d,p1x,psx_mod_read_word(p1+28u),z);
    #ifdef BTJ_COOP_TEST_CAMPAIGN_DUAL_ACTION_ROUTE
    native_stage_write(d,0x1b8u,0x400u);
#endif
    native_stage_write(d,0x290u,y);native_stage_write(d,0x288u,0u);native_stage_write(d,0x1d0u,0u);native_stage_write(d,0x1ccu,0u);
    psx_mod_write_word(p2+24u,x);psx_mod_write_word(p2+28u,y);psx_mod_write_word(p2+32u,z);
    psx_mod_write_word(s+P2_VERTICAL_BASE,y);psx_mod_write_word(s+P2_ANIM_Y,0u);psx_mod_write_word(s+INTEGRATED_RAW_Y,y);psx_mod_write_word(s+P2_POSE_STATE,0u);
    psx_mod_write_word(s+CONTEXT_BANK+11u*4u,y);psx_mod_write_word(s+CONTEXT_BANK+10u*4u,0u);psx_mod_write_word(s+P2_POSE_FRAME,0u);psx_mod_write_word(s+CONTEXT_BANK+4u,0u);psx_mod_write_word(s+CONTEXT_BANK+8u,0u);
    psx_mod_write_word(s+P2_HEADING,0xc00u);psx_mod_write_word(s+CONTEXT_BANK+9u*4u,0xc00u);
    for(unsigned h=0;h<3u;++h){psx_mod_write_word(s+CONTEXT_BANK+(38u+3u*h)*4u,x);psx_mod_write_word(s+CONTEXT_BANK+(39u+3u*h)*4u,y);psx_mod_write_word(s+CONTEXT_BANK+(40u+3u*h)*4u,z);}
    psx_mod_write_word(s+NP_TEST_PLACED,1u);psx_mod_write_word(s+P2_COMBAT_VALID,0u);
    fprintf(stderr,"BTJ_CAMPAIGN_ACTION_PLACE tick=%u id=%u type=3 xyz=%d/%d/%d\n",tick,id,(int32_t)x,(int32_t)y,(int32_t)z);
}
#elif defined(BTJ_COOP_TEST_CAMPAIGN_OVERLAP_ROUTE)
static void campaign_mechanism_fixture_place(uint32_t level,uint32_t tick) {
    if(level!=2u||tick<169u||campaign_enemy_projection_active||psx_mod_read_word(private_storage+NP_TEST_PLACED))return;
    const uint32_t s=private_storage,p2=psx_mod_read_word(s);const NativeActorRuntimeContract *d=&native_actor_runtimes[1];
    const uint32_t p1=psx_mod_read_word(d->root),id=672u;const NativeMechanismBinding *b=&native_mechanism_bindings[1][0];
    if(id%32u>=psx_mod_read_byte(b->count+id/32u)||psx_mod_read_byte(b->types+id)!=1u||!ram(p1,NODE_BYTES))return;
    const uint32_t a=b->positions+id*16u,x=psx_mod_read_word(a),y=psx_mod_read_word(a+4u),z=psx_mod_read_word(a+8u);
    const uint32_t origin_addr=native_world_bindings[1].pickup_origin_y,old_origin=psx_mod_read_word(origin_addr);
    const uint32_t dx=x-psx_mod_read_word(p1+24u),dy=y-(psx_mod_read_word(p1+28u)+old_origin),dz=z-psx_mod_read_word(p1+32u);
    /* Controlled original world placement only, preserving original camera
     * offset and rotation. No health/attack/phase/event writes. */
    NativeCameraState cam;native_camera_capture(d,&cam);cam.cx+=dx;cam.cz+=dz;cam.ox+=dx;cam.oy+=dy;cam.oz+=dz;native_camera_project(d,&cam);
    psx_mod_write_word(origin_addr,old_origin+dy);
    psx_mod_write_word(p1+24u,x);psx_mod_write_word(p1+28u,y-(old_origin+dy));psx_mod_write_word(p1+32u,z);
    native_actor_history_init(d,x,psx_mod_read_word(p1+28u),z);
    native_stage_write(d,0x290u,y);native_stage_write(d,0x288u,0u);native_stage_write(d,0x1d0u,0u);native_stage_write(d,0x1ccu,0u);
    psx_mod_write_word(p2+24u,x);psx_mod_write_word(p2+28u,y);psx_mod_write_word(p2+32u,z);
    psx_mod_write_word(s+P2_VERTICAL_BASE,y);psx_mod_write_word(s+P2_ANIM_Y,0u);psx_mod_write_word(s+INTEGRATED_RAW_Y,y);psx_mod_write_word(s+P2_POSE_STATE,0u);
    psx_mod_write_word(s+CONTEXT_BANK+11u*4u,y);psx_mod_write_word(s+CONTEXT_BANK+10u*4u,0u);psx_mod_write_word(s+P2_POSE_FRAME,0u);psx_mod_write_word(s+CONTEXT_BANK+4u,0u);psx_mod_write_word(s+CONTEXT_BANK+8u,0u);
    for(unsigned h=0;h<3u;++h){psx_mod_write_word(s+CONTEXT_BANK+(38u+3u*h)*4u,x);psx_mod_write_word(s+CONTEXT_BANK+(39u+3u*h)*4u,y);psx_mod_write_word(s+CONTEXT_BANK+(40u+3u*h)*4u,z);}
    psx_mod_write_word(s+NP_TEST_PLACED,1u);psx_mod_write_word(s+P2_COMBAT_VALID,0u);
    fprintf(stderr,"BTJ_CAMPAIGN_OVERLAP_TEST_PLACE tick=%u id=%u type=1 xyz=%d/%d/%d hp=%u/%u\n",tick,id,(int32_t)x,(int32_t)y,(int32_t)z,psx_mod_read_half(d->gp+d->health),psx_mod_read_word(s+P2_HEALTH));
}
#elif defined(BTJ_COOP_TEST_CAMPAIGN_MECHANISM_ROUTE)
static void campaign_mechanism_fixture_place(uint32_t level,uint32_t tick) {
    if(level!=2u||tick<4u||campaign_enemy_projection_active)return;
    const uint32_t s=private_storage,p2=psx_mod_read_word(s);const unsigned seq=psx_mod_read_word(s+NP_TEST_PLACED);
    /* Only controlled placement and initial facing. Source object state,
     * phase, health and attack are never written by the fixture. */
    static const unsigned ids[]={449u,1033u,672u};
    if(seq>=sizeof ids/sizeof ids[0])return;
    const NativeMechanismBinding *b=&native_mechanism_bindings[1][0];
    if(seq==1u&&psx_mod_read_byte(b->types+449u)!=7u)return;
    if(seq==2u&&tick-psx_mod_read_word(s+NP_PROBE_TICK)<96u)return;
    const unsigned id=ids[seq];if(id%32u>=psx_mod_read_byte(b->count+id/32u))return;
    const uint32_t a=b->positions+id*16u,x=psx_mod_read_word(a)+(seq==0u?384u:0u),y=psx_mod_read_word(a+4u),z=psx_mod_read_word(a+8u);
    psx_mod_write_word(p2+24u,x);psx_mod_write_word(p2+28u,y);psx_mod_write_word(p2+32u,z);
    psx_mod_write_word(s+P2_VERTICAL_BASE,y);psx_mod_write_word(s+P2_ANIM_Y,0u);psx_mod_write_word(s+INTEGRATED_RAW_Y,y);psx_mod_write_word(s+P2_POSE_STATE,0u);
    psx_mod_write_word(s+CONTEXT_BANK+11u*4u,y);psx_mod_write_word(s+CONTEXT_BANK+10u*4u,0u);
    psx_mod_write_word(s+P2_HEADING,0xc00u);psx_mod_write_word(s+CONTEXT_BANK+9u*4u,0xc00u);
    psx_mod_write_word(s+P2_POSE_FRAME,0u);psx_mod_write_word(s+CONTEXT_BANK+4u,0u);psx_mod_write_word(s+CONTEXT_BANK+8u,0u);
    psx_mod_write_word(s+NP_TEST_PLACED,seq+1u);psx_mod_write_word(s+NP_PROBE_TICK,tick);
    psx_mod_write_word(s+P2_COMBAT_VALID,0u);
    fprintf(stderr,"BTJ_CAMPAIGN_MECHANISM_TEST_PLACE tick=%u kind=0 id=%u type=%u xyz=%d/%d/%d\n",tick,id,psx_mod_read_byte(b->types+id),(int32_t)x,(int32_t)y,(int32_t)z);
}
#endif
#endif
#endif
