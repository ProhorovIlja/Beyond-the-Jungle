#ifndef BTJ_NATIVE_MECHANISM_BINDING_H
#define BTJ_NATIVE_MECHANISM_BINDING_H
/* Original special-mechanic and static/3D-object loops. A remote P2 may
 * use the same original handler once, without re-running shared world
 * logic or stealing P1's existing nearby contact. Both-near simultaneous
 * personal contacts require separate native contact routing. */
typedef struct {
    uint32_t level,kind,entry,count,types,positions,index_reg,root_reg,root_site,root_word,tail,tail_word,ret,ret_word,visible,visible_word,visible_reg,visible2,visible2_word,visible2_reg;
    const char *root_sha,*tail_sha,*ret_sha,*visible_sha,*visible2_sha;
} NativeMechanismBinding;
#include "btj_native_mechanism_binding_contract.h"
#define NATIVE_MECHANISM_RADIUS2 65000000u
static int native_mechanism_identity(const NativeMechanismBinding *b) {
    return ram(b->count,36u)&&ram(b->types,1152u)&&ram(b->positions,1152u*16u)&&
        psx_mod_read_word(b->root_site)==b->root_word&&identity(b->root_site,b->root_sha)&&
        psx_mod_read_word(b->tail)==b->tail_word&&identity(b->tail,b->tail_sha)&&
        psx_mod_read_word(b->ret)==b->ret_word&&identity(b->ret,b->ret_sha)&&
        (!b->visible||(psx_mod_read_word(b->visible)==b->visible_word&&identity(b->visible,b->visible_sha)))&&
        (!b->visible2||(psx_mod_read_word(b->visible2)==b->visible2_word&&identity(b->visible2,b->visible2_sha)));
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
#ifdef BTJ_COOP_EXPERIMENTAL_CAMPAIGN
static const NativeMechanismBinding *campaign_mechanism_open;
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
    const NativeMechanismBinding *b=campaign_mechanism_open;
    if(campaign_interaction_kind!=2u||!b||campaign_enemy_projection_active!=b->level)return;
    if(address==b->visible&&identity(address,b->visible_sha))cpu->gpr[b->visible_reg]=1u;
    else if(address==b->visible2&&identity(address,b->visible2_sha))cpu->gpr[b->visible2_reg]=1u;
}
static void campaign_mechanism_after(CPUState *cpu,uint32_t address) {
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
#ifdef BTJ_COOP_TEST_CAMPAIGN_MECHANISM_ROUTE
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
