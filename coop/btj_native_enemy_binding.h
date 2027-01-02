#ifndef BTJ_NATIVE_ENEMY_BINDING_H
#define BTJ_NATIVE_ENEMY_BINDING_H
/* The original enemy dispatcher executes each real enemy once. Choose the
 * nearer living actor before its original broad phase and use that actor's
 * original personal context during the actual native AI call. Shared world
 * state, enemy motion, AI, death, score, sound and original effects are not
 * replayed. Each proven original call has an exact native return boundary. */
typedef struct { uint32_t call,call_word,ret,ret_word,entry;const char *call_sha,*ret_sha,*entry_sha; } NativeEnemyCall;
typedef struct {
    uint32_t level,entry,count,pos,types,root_site,root_word,root_reg,region_gate,region_word,call_count;
    const char *root_sha,*region_sha;
    NativeEnemyCall calls[16];
} NativeEnemyBinding;
#include "btj_native_enemy_binding_contract.h"
static int native_enemy_binding_identity(const NativeEnemyBinding *b) {
    if(!b->call_count||b->call_count>16u||!ram(b->count,36u)||!ram(b->types,576u)||!ram(b->pos,576u*16u)||
       psx_mod_read_word(b->root_site)!=b->root_word||!identity(b->root_site,b->root_sha)||psx_mod_read_word(b->region_gate)!=b->region_word||!identity(b->region_gate,b->region_sha))return 0;
    for(unsigned i=0;i<b->call_count;++i){const NativeEnemyCall *q=&b->calls[i];
        if(psx_mod_read_word(q->call)!=q->call_word||psx_mod_read_word(q->ret)!=q->ret_word||!identity(q->call,q->call_sha)||!identity(q->ret,q->ret_sha)||!identity(q->entry,q->entry_sha))return 0;
    }
    return 1;
}
static int native_enemy_choose(const NativeEnemyBinding *b,uint32_t p1,uint32_t p2,unsigned region,unsigned slot,unsigned *id) {
    if(!ram(p1,NODE_BYTES)||region>=36u||slot>=16u||psx_mod_read_byte(b->count+region)>16u||slot>=psx_mod_read_byte(b->count+region))return 0;
    *id=region*16u+slot;const uint32_t at=b->pos+16u*(*id),x=psx_mod_read_word(at),z=psx_mod_read_word(at+8u);
    const uint32_t d1=horizontal_distance(p1,x,z),d2=horizontal_distance(p2,x,z);
    return d2<d1&&d2<=44999999u;
}
typedef struct {
    uint32_t bank[NATIVE_ACTOR_BANK_FIELDS],table[BODY_PARTS],alias_addr[576],alias_value[576];
    uint32_t root,held,pressed;
    unsigned aliases;
} NativeEnemyPersonalScope;
static int native_enemy_scope_enter(NativeEnemyPersonalScope *s,const NativeActorRuntimeContract *d,
                                     uint32_t p2,uint32_t p2table,const uint32_t bank[NATIVE_ACTOR_BANK_FIELDS],uint32_t hp,uint32_t stock,uint32_t lives,uint32_t held,uint32_t pressed) {
    if(!s||!ram(d->root,4u)||!ram(d->table,BODY_PARTS*4u)||!ram(d->gp,0x900u)||hp>255u||lives>99u)return 0;
    s->root=psx_mod_read_word(d->root);if(!ram(s->root,NODE_BYTES))return 0;
    uint32_t p2parts[BODY_PARTS];
    for(unsigned i=0;i<BODY_PARTS;++i){s->table[i]=psx_mod_read_word(d->table+i*4u);p2parts[i]=psx_mod_read_word(p2table+i*4u);
        if(!ram(s->table[i],NODE_BYTES)||!p2parts[i])return 0;
    }
    if(!p2||p2==s->root)return 0;
    native_actor_bank_capture(d->level,s->bank);s->held=psx_mod_read_word(d->gp+d->held);s->pressed=psx_mod_read_word(d->gp+d->pressed);s->aliases=0;
    /* Original actor bank already identifies exact personal scalar fields.
     * The original controller also substitutes resident GP actor aliases:
     * use the same pointer-identity rule here, with complete restoration. */
    for(unsigned off=0;off<0x900u;off+=4u){
        const uint32_t a=d->gp+off,v=psx_mod_read_word(a);
        for(unsigned i=0;i<BODY_PARTS;++i)if(v==s->table[i]){
            s->alias_addr[s->aliases]=a;s->alias_value[s->aliases++]=v;break;
        }
    }
    native_actor_bank_project(d->level,bank);
    for(unsigned j=0;j<s->aliases;++j)for(unsigned i=0;i<BODY_PARTS;++i)if(s->alias_value[j]==s->table[i]){psx_mod_write_word(s->alias_addr[j],p2parts[i]);break;}
    psx_mod_write_word(d->root,p2);for(unsigned i=0;i<BODY_PARTS;++i)psx_mod_write_word(d->table+i*4u,p2parts[i]);
    psx_mod_write_half(d->gp+d->health,(uint16_t)hp);psx_mod_write_word(d->gp+d->stock,stock);native_actor_set_lives(d,lives);
    psx_mod_write_word(d->gp+d->held,held);psx_mod_write_word(d->gp+d->pressed,pressed);
    return 1;
}
static void native_enemy_scope_leave(const NativeEnemyPersonalScope *s,const NativeActorRuntimeContract *d,uint32_t bank[NATIVE_ACTOR_BANK_FIELDS]) {
    native_actor_bank_capture(d->level,bank);
    native_actor_bank_project(d->level,s->bank);
    for(unsigned j=0;j<s->aliases;++j)psx_mod_write_word(s->alias_addr[j],s->alias_value[j]);
    psx_mod_write_word(d->root,s->root);
    for(unsigned i=0;i<BODY_PARTS;++i)psx_mod_write_word(d->table+i*4u,s->table[i]);
    psx_mod_write_word(d->gp+d->held,s->held);psx_mod_write_word(d->gp+d->pressed,s->pressed);
}
/* Original body model output uses signed 16-bit transform coordinates.
 * For world-position mechanisms (not enemy-local model comparisons),
 * recover the congruent coordinate nearest the actual canonical root.
 * This retains every original anchor offset, not a recreated hitbox. */
static uint32_t native_world_anchor(uint32_t value,uint32_t root_local) {
    return root_local+(uint32_t)(int32_t)(int16_t)((uint16_t)value-(uint16_t)root_local);
}
#ifdef BTJ_COOP_EXPERIMENTAL_CAMPAIGN
static NativeEnemyPersonalScope campaign_enemy_scope;
static unsigned campaign_interaction_kind;
static uint32_t campaign_enemy_return,campaign_enemy_id,campaign_enemy_tick,campaign_enemy_hp,campaign_enemy_stock,campaign_enemy_lives;
static uint32_t campaign_enemy_output_saved[P2_OUTPUT_BYTES/4u];
static uint64_t campaign_enemy_output_mask;
#ifdef BTJ_COOP_TEST_CAMPAIGN_ENEMY_ATTACK_ROUTE
static uint32_t campaign_enemy_score_before,campaign_enemy_kills_before;
#endif
static unsigned campaign_enemy_nearby(const NativeEnemyBinding *b,uint32_t p1,uint32_t p2,unsigned region){
    if(region>=36u)return 0;unsigned n=psx_mod_read_byte(b->count+region),id;if(n>16u)return 0;
    for(unsigned j=0;j<n;++j)if(native_enemy_choose(b,p1,p2,region,j,&id))return 1;return 0;
}
/* Canonical stock body transform: run the existing original renderer with
 * P2's original actor tree and the actual shared camera origin, borrowing
 * the runtime's reserved DMA arena. Only the original transformed anchors
 * are retained. The renderer's temporary RAM, GTE, CPU and packet output
 * are restored, never used to advance a second world or present a frame. */
static int campaign_enemy_geometry(CPUState *cpu,const NativeActorRuntimeContract *d,const NativeRenderBinding *v,uint32_t tick) {
    const uint32_t s=private_storage,p1=psx_mod_read_word(d->root),p2=psx_mod_read_word(s),gpu=btj_snapshot_gpu_arena(),sp=cpu->gpr[29],index=psx_mod_read_word(d->gp+v->ot_index);
    if(!gpu||index>=2u||!ram(p1,NODE_BYTES)||!ram(sp,32u)||!ram(v->ot+index*OT_BYTES,OT_BYTES)||!campaign_render_identity(v)||!g_psx_ram||g_psx_ram_mask!=0x1fffffu)return 0;
    const uint32_t ot=v->ot+index*OT_BYTES,bytes=g_psx_ram_mask+1u;
    uint8_t *before=malloc(bytes);uint32_t *packets=malloc(GPU_BLOCK);if(!before||!packets){free(before);free(packets);return 0;}
    memcpy(before,g_psx_ram,bytes);for(unsigned i=0;i<GPU_BLOCK/4u;++i)packets[i]=psx_mod_read_word(gpu+4u*i);
    uint32_t ext[ARENA_BYTES/4u],scratch[256],output[P2_OUTPUT_BYTES/4u];for(unsigned i=0;i<ARENA_BYTES/4u;++i)ext[i]=psx_mod_read_word(s+4u*i);
    for(unsigned i=0;i<256u;++i)scratch[i]=psx_mod_read_word(0x1f800000u+4u*i);
    CPUState w=*cpu;DirtyRamLoadDelay saved_delay;dirty_ram_ld_delay_save(&saved_delay);dirty_ram_ld_delay_discard();probe_saved_cpu=*cpu;probe_blocked_reads=probe_blocked_writes=0;
    probe_private_start=s&0x1fffffffu;probe_private_end=probe_private_start+ARENA_BYTES;probe_gpu_start=gpu&0x1fffffffu;probe_gpu_end=probe_gpu_start+GPU_BLOCK;
    w.read_word=probe_read_word;w.read_half=probe_read_half;w.read_byte=probe_read_byte;w.write_word=probe_write_word;w.write_half=probe_write_half;w.write_byte=probe_write_byte;
    native_projection_probe_active=1;
    NativeCameraState cam;native_camera_capture(d,&cam);
    const uint32_t px=psx_mod_read_word(p2+24u),py=psx_mod_read_word(p2+28u),pz=psx_mod_read_word(p2+32u);
    psx_mod_write_word(p2+24u,px-cam.ox);psx_mod_write_word(p2+28u,py-cam.oy);psx_mod_write_word(p2+32u,pz-cam.oz);
    psx_mod_write_word(p2+4u,psx_mod_read_word(p1+4u));psx_mod_write_word(p2+0x40u,psx_mod_read_word(p1+0x40u));
    psx_mod_write_word(d->gp+v->body_flag,1u);psx_mod_write_word(d->gp+v->packet,gpu);
    for(unsigned i=0;i<OT_BYTES/4u;++i)psx_mod_write_word(ot+4u*i,0x00ffffffu);
    for(unsigned i=0;i<P2_OUTPUT_BYTES/4u;++i)psx_mod_write_word(s+P2_OUTPUT_OFFSET+4u*i,COMBAT_SENTINEL);
    psx_mod_write_word(sp+16u,s+P2_OUTPUT_OFFSET);psx_mod_write_word(sp+20u,0u);psx_mod_write_word(sp+24u,0u);psx_mod_write_word(sp+28u,0u);
    int charged=0;uint64_t cycles=0;
    const uint32_t result=psx_mod_call_guest_uncharged_counted(&w,v->body,v->flip_return,p2,v->matrix,ot,0x1000u-(psx_mod_read_word(s+P2_HEADING)&4095u),2000000u,&charged,&cycles);
    const uint32_t cursor=psx_mod_read_word(d->gp+v->packet);
    unsigned used=0;for(unsigned i=0;i<P2_OUTPUT_BYTES/4u;++i){output[i]=psx_mod_read_word(s+P2_OUTPUT_OFFSET+4u*i);if(output[i]!=COMBAT_SENTINEL)++used;}
    const unsigned blocked=probe_blocked_reads+probe_blocked_writes;native_projection_probe_active=0;probe_gpu_start=probe_gpu_end=0;dirty_ram_ld_delay_discard();dirty_ram_ld_delay_restore(&saved_delay);
    for(uint32_t a=0;a<bytes;a+=4u)if(memcmp(before+a,g_psx_ram+a,4u)){uint32_t v0;memcpy(&v0,before+a,4u);psx_mod_write_word(0x80000000u+a,v0);}
    for(unsigned i=0;i<256u;++i)if(psx_mod_read_word(0x1f800000u+4u*i)!=scratch[i])psx_mod_write_word(0x1f800000u+4u*i,scratch[i]);
    for(unsigned i=0;i<ARENA_BYTES/4u;++i)if(psx_mod_read_word(s+4u*i)!=ext[i])psx_mod_write_word(s+4u*i,ext[i]);
    for(unsigned i=0;i<GPU_BLOCK/4u;++i)if(psx_mod_read_word(gpu+4u*i)!=packets[i])psx_mod_write_word(gpu+4u*i,packets[i]);
    int restored=!memcmp(before,g_psx_ram,bytes);
    for(unsigned i=0;i<256u;++i)if(psx_mod_read_word(0x1f800000u+4u*i)!=scratch[i])restored=0;
    for(unsigned i=0;i<ARENA_BYTES/4u;++i)if(psx_mod_read_word(s+4u*i)!=ext[i])restored=0;
    for(unsigned i=0;i<GPU_BLOCK/4u;++i)if(psx_mod_read_word(gpu+4u*i)!=packets[i])restored=0;
    free(before);free(packets);
    int valid=result&&!charged&&cycles&&restored&&!blocked&&cursor>=gpu&&cursor<=gpu+GPU_BLOCK&&used>=6u;
    for(unsigned j=0;j<3u;++j)if(output[j]==COMBAT_SENTINEL||output[0xb0u/4u+j]==COMBAT_SENTINEL)valid=0;
    psx_mod_write_word(s+P2_COMBAT_VALID,valid);if(valid){
        for(unsigned i=0;i<P2_OUTPUT_BYTES/4u;++i)psx_mod_write_word(s+P2_OUTPUT_OFFSET+4u*i,output[i]);
        psx_mod_write_word(s+P2_COMBAT_DRAW,tick);psx_mod_write_word(s+P2_COMBAT_ORIGIN,cam.ox);psx_mod_write_word(s+P2_COMBAT_ORIGIN+4u,cam.oy);psx_mod_write_word(s+P2_COMBAT_ORIGIN+8u,cam.oz);
        psx_mod_write_word(s+P2_COMBAT_ROOT,px);psx_mod_write_word(s+P2_COMBAT_ROOT+4u,py);psx_mod_write_word(s+P2_COMBAT_ROOT+8u,pz);
    }
    if(trace()&&(!valid||tick%24u<3u))fprintf(stderr,"BTJ_CAMPAIGN_ENEMY_GEOMETRY level=%u tick=%u valid=%d words=%u charged=%d blocked=%u restored=%d cycles=%llu\n",d->level,tick,valid,used,charged,blocked,restored,(unsigned long long)cycles);
    return valid;
}
static const NativeEnemyBinding *campaign_enemy_current(CPUState *cpu) {
    const uint32_t s=private_storage;
    if(!cpu||!s||!psx_netplay_active()||psx_mod_local_view_scope()||native_projection_probe_active||psx_mod_read_word(s+P2_READY)!=1u||!psx_mod_read_word(s+CONTEXT_STEPS)||!psx_mod_read_word(s+P2_HEALTH)||psx_mod_read_word(s+INTEGRATED_DEATH_PENDING))return NULL;
    const unsigned level=psx_mod_read_word(s+P2_CAMPAIGN_LEVEL);if(level<2u||level>NATIVE_ACTOR_RUNTIME_COUNT)return NULL;
    const NativeActorRuntimeContract *d=&native_actor_runtimes[level-1u];
    if(cpu->gpr[28]!=d->gp||native_stage_read(d,0x258u)!=UINT32_MAX)return NULL;
    const uint32_t root=psx_mod_read_word(s);
    if(root<private_heap||root>private_end-NODE_BYTES||!private_table)return NULL;
    return &native_enemy_bindings[level-1u];
}
static void campaign_enemy_region_gate(CPUState *cpu,uint32_t address) {
    const NativeEnemyBinding *b=campaign_enemy_current(cpu);if(!b||campaign_enemy_projection_active||address!=b->region_gate||!identity(address,b->region_sha))return;
    const NativeWorldBinding *w=&native_world_bindings[b->level-1u];const uint32_t root=psx_mod_read_word(private_storage);
#ifdef BTJ_COOP_TEST_CAMPAIGN_ENEMY_ROUTE
    /* Controlled placement only in the separately identified fixture.
     * Each source enemy remains a real original slot and its AI runs normally. */
    const uint32_t s=private_storage,tick=psx_netplay_sim_tick();
    const unsigned sequence=psx_mod_read_word(s+NP_TEST_PLACED);
#ifdef BTJ_COOP_TEST_CAMPAIGN_ENEMY_ATTACK_ROUTE
    static const unsigned ids[]={224u,224u,224u,224u};
#else
    static const unsigned ids[]={224u,321u,113u,336u};
#endif
    if(b->level==2u&&tick>=4u&&sequence<sizeof ids/sizeof ids[0]&&(!sequence||tick-psx_mod_read_word(s+NP_PROBE_TICK)>=60u)){
        const unsigned id=ids[sequence];if(id%16u<psx_mod_read_byte(b->count+id/16u)){
            const uint32_t a=b->pos+16u*id,x=psx_mod_read_word(a)+384u,y=psx_mod_read_word(a+4u),z=psx_mod_read_word(a+8u);
            psx_mod_write_word(root+24u,x);psx_mod_write_word(root+28u,y);psx_mod_write_word(root+32u,z);
            psx_mod_write_word(s+P2_VERTICAL_BASE,y);psx_mod_write_word(s+P2_ANIM_Y,0u);psx_mod_write_word(s+INTEGRATED_RAW_Y,y);psx_mod_write_word(s+P2_POSE_STATE,0u);
            psx_mod_write_word(s+CONTEXT_BANK+11u*4u,y);psx_mod_write_word(s+CONTEXT_BANK+10u*4u,0u);
#ifdef BTJ_COOP_TEST_CAMPAIGN_ENEMY_ATTACK_ROUTE
            /* Set only starting pose/facing at an actual encounter. The
             * test then presses the authentic second-pad attack, never
             * writes an attack/kill state or enemy HP. */
            psx_mod_write_word(s+P2_HEADING,0xc00u);psx_mod_write_word(s+CONTEXT_BANK+9u*4u,0xc00u);
            psx_mod_write_word(s+P2_POSE_FRAME,0u);psx_mod_write_word(s+CONTEXT_BANK+4u,0u);psx_mod_write_word(s+CONTEXT_BANK+8u,0u);
#endif
            psx_mod_write_word(s+NP_TEST_PLACED,sequence+1u);psx_mod_write_word(s+NP_PROBE_TICK,tick);
            fprintf(stderr,"BTJ_CAMPAIGN_ENEMY_TEST_PLACE tick=%u id=%u type=%u xyz=%d/%d/%d\n",tick,id,psx_mod_read_byte(b->types+id),(int32_t)x,(int32_t)y,(int32_t)z);
        }
    }
#endif
    const unsigned reg=(b->region_word>>21)&31u,before=psx_mod_read_byte(w->gp+w->region_count);
    if(cpu->gpr[reg]!=before)return;
    unsigned chosen=0,prior=0;const int n=native_world_region_union(w,psx_mod_read_word(root+24u),psx_mod_read_word(root+32u),&chosen,&prior);
    if(n==1){cpu->gpr[reg]=before+1u;if(trace())fprintf(stderr,"BTJ_CAMPAIGN_ENEMY_REGION level=%u tick=%u region=%u prior=%u after=%u\n",b->level,psx_netplay_sim_tick(),chosen,prior,before+1u);}
    const NativeActorRuntimeContract *d=&native_actor_runtimes[b->level-1u];const uint32_t p1=psx_mod_read_word(d->root),tick_now=psx_netplay_sim_tick();
    unsigned near=0,count=psx_mod_read_byte(w->gp+w->region_count);
    if(count<=36u)for(unsigned j=0;j<count&&!near;++j)near=campaign_enemy_nearby(b,p1,root,psx_mod_read_byte(w->region_list+j));
    psx_mod_write_word(private_storage+P2_COMBAT_VALID,0u);
    if(near)(void)campaign_enemy_geometry(cpu,d,&native_render_bindings[b->level-1u],tick_now);
}
static void campaign_enemy_root(CPUState *cpu,uint32_t address) {
    const NativeEnemyBinding *b=campaign_enemy_current(cpu);if(!b||campaign_enemy_projection_active||address!=b->root_site||!identity(address,b->root_sha)||!psx_mod_read_word(private_storage+P2_COMBAT_VALID)||psx_mod_read_word(private_storage+P2_COMBAT_DRAW)!=psx_netplay_sim_tick())return;
    const NativeActorRuntimeContract *d=&native_actor_runtimes[b->level-1u];const uint32_t p1=psx_mod_read_word(d->root),p2=psx_mod_read_word(private_storage);unsigned id;
    if(cpu->gpr[b->root_reg]==p1&&native_enemy_choose(b,p1,p2,cpu->gpr[17],cpu->gpr[16],&id))cpu->gpr[b->root_reg]=p2;
}
/* Shared original encounter/mechanism personal projection. No gameplay
 * arithmetic or object logic belongs here. */
static int campaign_player_scope_begin(const NativeActorRuntimeContract *d,unsigned world_axes) {
#ifdef BTJ_COOP_TEST_RENDER09_DIAG
    const char *diag=getenv("BTJ_COOP_TEST_RENDER09");
    if(d->level==9u&&diag&&!strcmp(diag,"skip-shared-contact"))return 0;
#endif
    const uint32_t s=private_storage,p2=psx_mod_read_word(s);
    const NativeRenderBinding *v=&native_render_bindings[d->level-1u];
    if(!psx_mod_read_word(s+P2_COMBAT_VALID)||psx_mod_read_word(s+P2_COMBAT_DRAW)!=psx_netplay_sim_tick()||!ram(v->output,P2_OUTPUT_BYTES))return 0;
    for(unsigned i=0;i<BODY_PARTS;++i){const uint32_t p=psx_mod_read_word(private_table+i*4u);if(p<private_heap||p>private_end-NODE_BYTES)return 0;}
    uint32_t bank[NATIVE_ACTOR_BANK_FIELDS];for(unsigned i=0;i<NATIVE_ACTOR_BANK_FIELDS;++i)bank[i]=psx_mod_read_word(s+CONTEXT_BANK+i*4u);
    campaign_enemy_hp=psx_mod_read_word(s+P2_HEALTH);campaign_enemy_stock=psx_mod_read_word(s+P2_CRYSTAL_BALANCE);campaign_enemy_lives=psx_mod_read_word(s+P2_LIVES);
    if(!native_enemy_scope_enter(&campaign_enemy_scope,d,p2,private_table,bank,campaign_enemy_hp,campaign_enemy_stock,campaign_enemy_lives,psx_mod_read_word(s+P2_NATIVE_HELD),psx_mod_read_word(s+P2_NATIVE_PRESSED)))return 0;
    const NativeCameraBinding *cb=&native_camera_bindings[d->level-1u];
    const uint32_t root_local[3]={psx_mod_read_word(p2+24u)-psx_mod_read_word(cb->origin),psx_mod_read_word(p2+28u)-psx_mod_read_word(cb->origin+4u),psx_mod_read_word(p2+32u)-psx_mod_read_word(cb->origin+8u)};
    campaign_enemy_output_mask=0;for(unsigned i=0;i<P2_OUTPUT_BYTES/4u;++i){
        uint32_t val=psx_mod_read_word(s+P2_OUTPUT_OFFSET+4u*i);
        if(val==COMBAT_SENTINEL)continue;campaign_enemy_output_mask|=UINT64_C(1)<<i;
        if(world_axes)val=native_world_anchor(val,root_local[i%3u]);
        campaign_enemy_output_saved[i]=psx_mod_read_word(v->output+4u*i);psx_mod_write_word(v->output+4u*i,val);
    }
    return 1;
}
typedef struct {uint32_t hp,stock,lives,death,lock,state,frame;} NativeInteractionResult;
static int campaign_player_scope_end(CPUState *cpu,const NativeActorRuntimeContract *d,NativeInteractionResult *out) {
    const unsigned level=d->level;const uint32_t s=private_storage;
    const int16_t signed_hp=(int16_t)psx_mod_read_half(d->gp+d->health);const uint32_t hp=signed_hp<0?0u:(uint32_t)signed_hp,stock=psx_mod_read_word(d->gp+d->stock),lives=native_actor_lives(d),death=psx_mod_read_byte(d->gp+d->death),lock=psx_mod_read_half(d->gp+d->lock);
    const NativeRenderBinding *v=&native_render_bindings[level-1u];for(unsigned i=0;i<P2_OUTPUT_BYTES/4u;++i)if(campaign_enemy_output_mask&(UINT64_C(1)<<i))psx_mod_write_word(v->output+4u*i,campaign_enemy_output_saved[i]);campaign_enemy_output_mask=0;
    uint32_t bank[NATIVE_ACTOR_BANK_FIELDS];native_enemy_scope_leave(&campaign_enemy_scope,d,bank);campaign_enemy_projection_active=0;campaign_enemy_return=0;campaign_interaction_kind=0;
    if(cpu->gpr[28]!=d->gp||campaign_enemy_tick!=psx_netplay_sim_tick()||hp>255u||lives>99u){fprintf(stderr,"BTJ_CAMPAIGN_ENEMY_REJECT level=%u tick=%u id=%u\n",level,campaign_enemy_tick,campaign_enemy_id);return 0;}
    /* Keep only personal source state. The original controller will consume
     * an original damage/death flag using its ordinary checkpoint routine. */
    for(unsigned i=0;i<NATIVE_ACTOR_BANK_FIELDS;++i)psx_mod_write_word(s+CONTEXT_BANK+4u*i,bank[i]);
    psx_mod_write_word(s+P2_HEALTH,hp);psx_mod_write_word(s+P2_CRYSTAL_BALANCE,stock);psx_mod_write_word(s+P2_LIVES,lives);
    /* The existing original controller explicitly seeds these canonical
     * scalars before its frame. Carry native hurt/attack state into it;
     * do not let an old idle pose overwrite the original damage animation. */
    psx_mod_write_word(s+P2_POSE_STATE,bank[2]);psx_mod_write_word(s+P2_POSE_FRAME,bank[1]);
    psx_mod_write_word(s+P2_HEADING,bank[9]);psx_mod_write_word(s+P2_ANIM_Y,bank[10]);psx_mod_write_word(s+P2_VERTICAL_BASE,bank[11]);
    psx_mod_write_word(s+INTEGRATED_HUD,bank[34]);
    if(death){psx_mod_write_word(s+INTEGRATED_DEATH_PENDING,death);psx_mod_write_word(s+INTEGRATED_DEATH_LOCK,lock);}
    *out=(NativeInteractionResult){hp,stock,lives,death,lock,bank[2],bank[1]};
    return 1;
}
static void campaign_enemy_call(CPUState *cpu,uint32_t address) {
    const NativeEnemyBinding *b=campaign_enemy_current(cpu);if(!b||campaign_enemy_projection_active)return;
    const NativeActorRuntimeContract *d=&native_actor_runtimes[b->level-1u];const uint32_t s=private_storage,p1=psx_mod_read_word(d->root),p2=psx_mod_read_word(s);unsigned id;
    if(!native_enemy_choose(b,p1,p2,cpu->gpr[17],cpu->gpr[16],&id))return;
    const NativeEnemyCall *q=NULL;for(unsigned i=0;i<b->call_count;++i)if(b->calls[i].call==address){q=&b->calls[i];break;}
    if(!q||!identity(q->call,q->call_sha)||!identity(q->ret,q->ret_sha)||!identity(q->entry,q->entry_sha))return;
    if(!campaign_player_scope_begin(d,0u))return;
#ifdef BTJ_COOP_TEST_CAMPAIGN_ENEMY_ATTACK_ROUTE
    if(b->level==2u){campaign_enemy_score_before=psx_mod_read_half(0x8007d24au);campaign_enemy_kills_before=psx_mod_read_byte(0x8007d734u);}
#endif
    campaign_interaction_kind=1u;campaign_enemy_return=q->ret;campaign_enemy_projection_active=b->level;campaign_enemy_id=id;campaign_enemy_tick=psx_netplay_sim_tick();
}
static void campaign_enemy_after(CPUState *cpu,uint32_t address) {
    const unsigned level=campaign_enemy_projection_active;
    if(campaign_interaction_kind!=1u||!level||level>NATIVE_ACTOR_RUNTIME_COUNT||address!=campaign_enemy_return)return;
    const NativeActorRuntimeContract *d=&native_actor_runtimes[level-1u];const NativeEnemyBinding *b=&native_enemy_bindings[level-1u];const uint32_t s=private_storage;
    NativeInteractionResult result;
    if(!campaign_player_scope_end(cpu,d,&result))return;
    const uint32_t hp=result.hp,stock=result.stock,lives=result.lives,death=result.death;
#ifdef BTJ_COOP_TEST_CAMPAIGN_ENEMY_ATTACK_ROUTE
    if(level==2u){
        const unsigned score=psx_mod_read_half(0x8007d24au),kills=psx_mod_read_byte(0x8007d734u);
        if(score!=campaign_enemy_score_before||kills!=campaign_enemy_kills_before)fprintf(stderr,"BTJ_CAMPAIGN_ENEMY_REWARD level=2 tick=%u id=%u score=%u/%u kills=%u/%u state=%u\n",campaign_enemy_tick,campaign_enemy_id,campaign_enemy_score_before,score,campaign_enemy_kills_before,kills,psx_mod_read_half(0x800ae1b8u+2u*campaign_enemy_id));
    }
#endif
    if(trace()&&(hp!=campaign_enemy_hp||death))fprintf(stderr,"BTJ_CAMPAIGN_ENEMY_PERSONAL_STATE level=%u tick=%u id=%u state=%u frame=%u hp=%u\n",level,campaign_enemy_tick,campaign_enemy_id,result.state,result.frame,hp);
    if(trace()&&(
#ifdef BTJ_COOP_TEST_CAMPAIGN_ENEMY_ROUTE
    1||
#endif
    campaign_enemy_tick%24u<3u||hp!=campaign_enemy_hp||stock!=campaign_enemy_stock||lives!=campaign_enemy_lives||death))fprintf(stderr,"BTJ_CAMPAIGN_NATIVE_ENEMY level=%u tick=%u id=%u type=%u p2hp=%u/%u p2stock=%u/%u p2lives=%u/%u death=%u p1hp=%u/%u\n",level,campaign_enemy_tick,campaign_enemy_id,psx_mod_read_byte(b->types+campaign_enemy_id),campaign_enemy_hp,hp,campaign_enemy_stock,stock,campaign_enemy_lives,lives,death,campaign_enemy_scope.bank[23],psx_mod_read_half(d->gp+d->health));
}
#endif
#endif
