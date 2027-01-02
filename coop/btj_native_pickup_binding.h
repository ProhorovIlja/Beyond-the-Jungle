#ifndef BTJ_NATIVE_PICKUP_BINDING_H
#define BTJ_NATIVE_PICKUP_BINDING_H
/* Native item dispatcher owns the contact, state transition and award.
 * These hooks supply the correct player's original actor coordinates/state
 * and mirror only the original shared grants into both personal banks. */
typedef struct {unsigned type,stock,life,checkpoint;} NativePickupRoute;
typedef struct {uint32_t pc,word;unsigned reg,kind;const char *sha;} NativePickupSite;
typedef struct {
    uint32_t level,entry,entry_return,end,end_return,contact,contact_word,type_reg,state_reg,timer_reg,count,types,state,timer;
    uint32_t cp_copy,cp_root_reg,cp_base_reg,cp_xyz,cp_commit;
    const char *entry_sha,*end_sha,*contact_sha;
    unsigned route_count;NativePickupRoute routes[8];
    unsigned hook_count;NativePickupSite hooks[16];
} NativePickupBinding;
#include "btj_native_pickup_binding_contract.h"
static const NativePickupRoute *native_pickup_route(const NativePickupBinding *p,unsigned type) {
    for(unsigned i=0;i<p->route_count;++i)if(p->routes[i].type==type)return &p->routes[i];return NULL;
}
static int native_pickup_arrays(const NativePickupBinding *p) {
    if(!ram(p->count,36u)||!ram(p->types,1152u)||!ram(p->state,1152u)||!ram(p->timer,2304u)||!ram(p->cp_xyz,12u))return 0;
    for(unsigned r=0;r<36u;++r)if(psx_mod_read_byte(p->count+r)>32u)return 0;return 1;
}
/* Count original consumed slots only; the native game's actual grant field
 * is checked before any personal mirror. The receipt is source-bound, not
 * a guessed type number shared between overlays. */
static int native_pickup_grant_plan(const NativePickupBinding *p,uint32_t s,unsigned *stock,unsigned *lives,unsigned *new_count) {
    if(!native_pickup_arrays(p))return 0;*stock=*lives=*new_count=0;
    for(unsigned r=0;r<36u;++r)for(unsigned j=0;j<psx_mod_read_byte(p->count+r);++j){
        const unsigned id=r*32u+j;
        if(psx_mod_read_byte(s+P2_PICKUP_LEDGER+id)||psx_mod_read_byte(p->state+id)!=2u)continue;
        const NativePickupRoute *q=native_pickup_route(p,psx_mod_read_byte(p->types+id)&127u);
        if(q&&q->checkpoint)return 0;
        if(q&&q->stock+q->life&&psx_mod_read_half(p->timer+2u*id)!=100u)return 0;
        if(q){*stock+=q->stock;*lives+=q->life;}++*new_count;
    }return 1;
}
static void native_pickup_ledger_sync(const NativePickupBinding *p,uint32_t s) {
    for(unsigned r=0;r<36u;++r)for(unsigned j=0;j<psx_mod_read_byte(p->count+r);++j){
        const unsigned id=r*32u+j;if(psx_mod_read_byte(p->state+id)==2u)psx_mod_write_byte(s+P2_PICKUP_LEDGER+id,3u);
    }
}
#ifdef BTJ_COOP_EXPERIMENTAL_CAMPAIGN
static const NativePickupBinding *campaign_pickup_current(CPUState *cpu) {
    const uint32_t s=private_storage;
    if(!cpu||!s||!psx_netplay_active()||psx_mod_local_view_scope()||native_projection_probe_active||psx_mod_read_word(s+P2_READY)!=1u||!psx_mod_read_word(s+CONTEXT_STEPS))return NULL;
    const unsigned level=psx_mod_read_word(s+P2_CAMPAIGN_LEVEL);
    if(level<2u||level>NATIVE_ACTOR_RUNTIME_COUNT)return NULL;
    const NativeActorRuntimeContract *d=&native_actor_runtimes[level-1u];
    if(cpu->gpr[28]!=d->gp||native_stage_read(d,0x258u)!=UINT32_MAX)return NULL;
    return &native_pickup_bindings[level-1u];
}
#if defined(BTJ_COOP_TEST_ROLLBACK) || defined(BTJ_COOP_CAMPAIGN_UNIFIED)
/* A frame boundary can arrive between native pickup begin and end even
 * with no selected item or source grant. Verify original arrays and the
 * source award baseline before allowing the stock rollback snapshot. */
static int campaign_pickup_snapshot_safe(void) {
    const uint32_t s=private_storage;
    if(!s)return 0;
    const unsigned level=psx_mod_read_word(s+P2_CAMPAIGN_LEVEL);
    if(level<2u||level>NATIVE_ACTOR_RUNTIME_COUNT)return 0;
    const NativePickupBinding *p=&native_pickup_bindings[level-1u];
    const NativeActorRuntimeContract *d=&native_actor_runtimes[level-1u];
    if(!identity(p->entry,p->entry_sha)||!identity(p->end,p->end_sha)||
       psx_mod_read_word(s+NP_SELECTED)||psx_mod_read_word(s+CP_WITNESSED)||
       native_stage_read(d,0x380u)!=psx_mod_read_word(s+P2_P1_STOCK_BEFORE)||
       native_actor_lives(d)!=psx_mod_read_word(s+P2_P1_LIVES_BEFORE))return 0;
    unsigned stock=0,lives=0,n=0;
    return native_pickup_grant_plan(p,s,&stock,&lives,&n)&&!stock&&!lives&&!n;
}
#endif
static void campaign_pickup_begin(CPUState *cpu,uint32_t address) {
    const NativePickupBinding *p=campaign_pickup_current(cpu);const uint32_t s=private_storage,tick=psx_netplay_sim_tick();
    if(!p||address!=p->entry||cpu->gpr[31]!=p->entry_return||cpu->gpr[4]>=36u||!identity(p->entry,p->entry_sha)||!native_pickup_arrays(p))return;
    const NativeActorRuntimeContract *d=&native_actor_runtimes[p->level-1u];
    if(psx_mod_read_word(s+NP_COMPLETE)>1u)return;
    if(!psx_mod_read_word(s+NP_COMPLETE)){
        native_pickup_ledger_sync(p,s);psx_mod_write_word(s+NP_COMPLETE,1u);
        if(trace())fprintf(stderr,"BTJ_CAMPAIGN_PICKUP_BASELINE level=%u tick=%u p1stock=%u p2stock=%u p1lives=%u p2lives=%u\n",p->level,tick,native_stage_read(d,0x380u),psx_mod_read_word(s+P2_CRYSTAL_BALANCE),native_actor_lives(d),psx_mod_read_word(s+P2_LIVES));
    }else if(psx_mod_read_word(s+P2_PICKUP_BEGIN_TICK)==tick)return;
    psx_mod_write_word(s+P2_PICKUP_BEGIN_TICK,tick);psx_mod_write_word(s+P2_P1_STOCK_BEFORE,native_stage_read(d,0x380u));psx_mod_write_word(s+P2_P1_LIVES_BEFORE,native_actor_lives(d));
    psx_mod_write_word(s+NP_SELECTED,0u);psx_mod_write_word(s+CP_WITNESSED,0u);
#ifdef BTJ_COOP_TEST_CAMPAIGN_PICKUP_ROUTE
    /* Explicit test-only placement next to existing original Level02 items.
     * Never write an item's state, grant, timer or original P1 player. */
    if(p->level==2u&&tick>=4u){
        const unsigned sequence=psx_mod_read_word(s+NP_TEST_PLACED);static const unsigned ids[]={19u*32u+8u,19u*32u+1u,20u*32u+13u,13u*32u};
        if(sequence<sizeof ids/sizeof ids[0]&&(!sequence||tick-psx_mod_read_word(s+NP_PROBE_TICK)>=24u)){
            const unsigned id=ids[sequence];const NativeWorldBinding *w=&native_world_bindings[p->level-1u];
            if(id%32u<psx_mod_read_byte(p->count+id/32u)&&psx_mod_read_byte(p->state+id)==0u){
                const uint32_t a=w->pickup_positions+id*16u,x=psx_mod_read_word(a),y=psx_mod_read_word(a+4u),z=psx_mod_read_word(a+8u);
                const char *cp_seat=getenv("BTJ_COOP_TEST_CHECKPOINT_SEAT");const int p1_cp=sequence==3u&&cp_seat&&!strcmp(cp_seat,"0");
                if(p1_cp){
                    const uint32_t root=psx_mod_read_word(d->root);if(!ram(root,NODE_BYTES))return;
                    const uint32_t old_origin=psx_mod_read_word(w->pickup_origin_y),dx=x-psx_mod_read_word(root+24u),dy=y-(psx_mod_read_word(root+28u)+old_origin),dz=z-psx_mod_read_word(root+32u);
                    NativeCameraState cam;native_camera_capture(d,&cam);cam.cx+=dx;cam.cz+=dz;cam.ox+=dx;cam.oy+=dy;cam.oz+=dz;native_camera_project(d,&cam);
                    psx_mod_write_word(w->pickup_origin_y,old_origin+dy);
                    psx_mod_write_word(root+24u,x);psx_mod_write_word(root+28u,y-(old_origin+dy));psx_mod_write_word(root+32u,z);
                    native_actor_history_init(d,x,psx_mod_read_word(root+28u),z);
                    native_stage_write(d,0x290u,y);native_stage_write(d,0x288u,0u);native_stage_write(d,0x1d0u,0u);native_stage_write(d,0x1ccu,0u);
                    if(trace())fprintf(stderr,"BTJ_CAMPAIGN_CHECKPOINT_QA_PLACE seat=0 tick=%u id=%u\n",tick,id);
                }else{
                    const uint32_t root=psx_mod_read_word(s);psx_mod_write_word(root+24u,x);psx_mod_write_word(root+28u,y);psx_mod_write_word(root+32u,z);psx_mod_write_word(s+P2_VERTICAL_BASE,y);psx_mod_write_word(s+P2_ANIM_Y,0u);psx_mod_write_word(s+INTEGRATED_RAW_Y,y);psx_mod_write_word(s+P2_POSE_STATE,0u);
                    psx_mod_write_word(s+CONTEXT_BANK+11u*4u,y);psx_mod_write_word(s+CONTEXT_BANK+10u*4u,0u);
                }
                unsigned selected=0,prior=0;(void)native_world_region_union(w,x,z,&selected,&prior);
                psx_mod_write_word(s+NP_TEST_PLACED,sequence+1u);psx_mod_write_word(s+NP_PROBE_TICK,tick);
                fprintf(stderr,"BTJ_CAMPAIGN_PICKUP_TEST_PLACE tick=%u id=%u type=%u xyz=%d/%d/%d region=%u prior=%u\n",tick,id,psx_mod_read_byte(p->types+id)&127u,(int32_t)x,(int32_t)y,(int32_t)z,selected,prior);
            }
        }
#ifdef BTJ_COOP_TEST_CAMPAIGN_HEAL_ROUTE
        if(sequence==4u&&psx_mod_read_word(s+CP_COMMITTED)==1u&&tick-psx_mod_read_word(s+NP_PROBE_TICK)>=24u){
            const NativeHealBinding *h=&native_heal_bindings[1];const unsigned id=840u;
            if(id%32u<psx_mod_read_byte(h->count+id/32u)&&psx_mod_read_byte(h->types+id)==h->heal_type){
                const uint32_t a=h->positions+id*16u,root=psx_mod_read_word(s),x=psx_mod_read_word(a),y=psx_mod_read_word(a+4u),z=psx_mod_read_word(a+8u);
                psx_mod_write_word(root+24u,x);psx_mod_write_word(root+28u,y);psx_mod_write_word(root+32u,z);psx_mod_write_word(s+P2_VERTICAL_BASE,y);psx_mod_write_word(s+P2_ANIM_Y,0u);psx_mod_write_word(s+INTEGRATED_RAW_Y,y);psx_mod_write_word(s+P2_POSE_STATE,0u);
                psx_mod_write_word(s+CONTEXT_BANK+11u*4u,y);psx_mod_write_word(s+CONTEXT_BANK+10u*4u,0u);
                psx_mod_write_word(s+P2_HEALTH,231u);psx_mod_write_word(s+NP_TEST_PLACED,5u);
                fprintf(stderr,"BTJ_CAMPAIGN_HEAL_TEST_PLACE tick=%u id=%u xyz=%d/%d/%d\n",tick,id,(int32_t)x,(int32_t)y,(int32_t)z);
            }
        }
#endif
    }
#endif
}
static int campaign_pickup_slot(const NativePickupBinding *p,CPUState *cpu,unsigned *id) {
    const uint32_t pointer=cpu->gpr[p->state_reg];if(pointer<p->state||pointer>=p->state+1152u)return 0;
    const unsigned i=pointer-p->state;if(i%32u>=psx_mod_read_byte(p->count+i/32u)||cpu->gpr[p->type_reg]!=(psx_mod_read_byte(p->types+i)&127u))return 0;
    *id=i;return 1;
}
static void campaign_pickup_contact(CPUState *cpu,uint32_t address) {
    const NativePickupBinding *p=campaign_pickup_current(cpu);const uint32_t s=private_storage,tick=psx_netplay_sim_tick();
    if(!p||address!=p->contact||!identity(p->contact,p->contact_sha))return;
    psx_mod_write_word(s+NP_SELECTED,0u);
    if(psx_mod_read_word(s+NP_COMPLETE)!=1u||psx_mod_read_word(s+P2_PICKUP_BEGIN_TICK)!=tick||!psx_mod_read_word(s+P2_HEALTH))return;
    const NativeActorRuntimeContract *d=&native_actor_runtimes[p->level-1u];const NativeWorldBinding *w=&native_world_bindings[p->level-1u];
    unsigned id;if(!campaign_pickup_slot(p,cpu,&id)||cpu->gpr[w->pickup_index_reg]!=id*16u||psx_mod_read_byte(p->state+id)!=0u||!native_pickup_route(p,cpu->gpr[p->type_reg]))return;
    const uint32_t p1=psx_mod_read_word(d->root),p2=psx_mod_read_word(s),pos=w->pickup_positions+id*16u,origin=psx_mod_read_word(w->pickup_origin_y);
    if(cpu->gpr[w->pickup_root_reg]!=p1||!ram(p1,NODE_BYTES)||!ram(pos,12u)||p2<private_heap||p2>private_end-NODE_BYTES)return;
    const uint32_t x=psx_mod_read_word(p2+24u),z=psx_mod_read_word(p2+32u),y=psx_mod_read_word(s+P2_VERTICAL_BASE)+psx_mod_read_word(s+P2_ANIM_Y);
    const uint64_t d1=native_pickup_metric(psx_mod_read_word(p1+24u),psx_mod_read_word(p1+28u)+origin,psx_mod_read_word(p1+32u),pos),d2=native_pickup_metric(x,y,z,pos);
    /* Native handler still owns the actual radius/eligibility. Only choose
     * the nearer genuinely adjacent P2, ties keep original player. */
#ifdef BTJ_COOP_TEST_CAMPAIGN_PICKUP_ROUTE
    if(id==416u&&trace()&&d1<=1000000u)fprintf(stderr,"BTJ_CAMPAIGN_CHECKPOINT_QA_RANGE tick=%u d1=%llu d2=%llu state=%u\n",tick,(unsigned long long)d1,(unsigned long long)d2,native_stage_read(d,0x194u));
#endif
    if(d2>=d1||d2>PICKUP_RADIUS2)return;
    const uint32_t proxy=s+NP_PROXY;psx_mod_write_word(proxy+24u,x);psx_mod_write_word(proxy+28u,y-origin);psx_mod_write_word(proxy+32u,z);
    cpu->gpr[w->pickup_root_reg]=proxy;psx_mod_write_word(s+NP_SELECTED,id+1u);
    if(trace())fprintf(stderr,"BTJ_CAMPAIGN_PICKUP_CONTACT level=%u tick=%u id=%u type=%u d1=%llu d2=%llu\n",p->level,tick,id,cpu->gpr[p->type_reg],(unsigned long long)d1,(unsigned long long)d2);
}
static void campaign_pickup_site(CPUState *cpu,uint32_t address) {
    const NativePickupBinding *p=campaign_pickup_current(cpu);const uint32_t s=private_storage,tick=psx_netplay_sim_tick();
    if(!p||psx_mod_read_word(s+NP_COMPLETE)!=1u||psx_mod_read_word(s+P2_PICKUP_BEGIN_TICK)!=tick)return;
    const unsigned sel=psx_mod_read_word(s+NP_SELECTED);if(sel>1152u)return;
    unsigned id;if(!campaign_pickup_slot(p,cpu,&id)||(sel&&id+1u!=sel))return;
    const NativePickupRoute *q=native_pickup_route(p,cpu->gpr[p->type_reg]);if(!q)return;
    /* Both seats can activate the original shared checkpoint. Only P2
     * needs projection; a native P1 commit is observed without changing
     * any original actor eligibility or coordinate register. */
    if(!sel){
        if(!q->checkpoint)return;
        for(unsigned i=0;i<p->hook_count;++i){const NativePickupSite *h=&p->hooks[i];if(h->pc!=address||!identity(h->pc,h->sha))continue;
            if(h->kind==6&&psx_mod_read_byte(p->state+id)==0u)psx_mod_write_word(s+CP_WITNESSED,id+1u);
            else if(h->kind==5&&psx_mod_read_word(s+CP_WITNESSED)==id+1u&&psx_mod_read_byte(p->state+id)==1u&&psx_mod_read_half(p->timer+2u*id)==128u){
                const NativeActorRuntimeContract *d=&native_actor_runtimes[p->level-1u];const uint32_t root=cpu->gpr[p->cp_root_reg];
                if(root!=psx_mod_read_word(d->root)||!ram(root,NODE_BYTES))return;
                psx_mod_write_word(s+CP_EXPECT_X,psx_mod_read_word(root+24u));psx_mod_write_word(s+CP_EXPECT_Z,psx_mod_read_word(root+32u));psx_mod_write_word(s+CP_EXPECT_Y,p->cp_base_reg?cpu->gpr[p->cp_base_reg]-400u:psx_mod_read_word(root+28u));
                if(trace())fprintf(stderr,"BTJ_CAMPAIGN_CHECKPOINT_SOURCE seat=0 level=%u tick=%u id=%u\n",p->level,tick,id);
            }
            return;
        }
        return;
    }
    for(unsigned i=0;i<p->hook_count;++i){const NativePickupSite *h=&p->hooks[i];if(h->pc!=address||!identity(h->pc,h->sha))continue;
        switch(h->kind){
        case 1:case 2:if(psx_mod_read_byte(p->state+id)==0u)cpu->gpr[h->reg]=h->kind==1?1u:0u;break;
        case 3:if(psx_mod_read_byte(p->state+id)==0u)cpu->gpr[h->reg]=psx_mod_read_word(s+P2_POSE_STATE);break;
        case 4:if(q->checkpoint&&psx_mod_read_byte(p->state+id)==0u)cpu->gpr[h->reg]=psx_mod_read_word(s+INTEGRATED_DEATH_PENDING);break;
        case 6:if(q->checkpoint&&psx_mod_read_byte(p->state+id)==0u)psx_mod_write_word(s+CP_WITNESSED,sel);break;
        case 5:if(q->checkpoint&&psx_mod_read_word(s+CP_WITNESSED)==sel&&psx_mod_read_byte(p->state+id)==1u&&psx_mod_read_half(p->timer+2u*id)==128u){
            const uint32_t proxy=s+NP_PROXY;cpu->gpr[p->cp_root_reg]=proxy;if(p->cp_base_reg)cpu->gpr[p->cp_base_reg]=psx_mod_read_word(s+P2_VERTICAL_BASE);
            psx_mod_write_word(s+CP_EXPECT_X,psx_mod_read_word(proxy+24u));psx_mod_write_word(s+CP_EXPECT_Z,psx_mod_read_word(proxy+32u));psx_mod_write_word(s+CP_EXPECT_Y,p->cp_base_reg?psx_mod_read_word(s+P2_VERTICAL_BASE)-400u:psx_mod_read_word(proxy+28u));
        }break;
        }return;
    }
}
static void campaign_pickup_end(CPUState *cpu,uint32_t address) {
    const NativePickupBinding *p=campaign_pickup_current(cpu);const uint32_t s=private_storage,tick=psx_netplay_sim_tick();
    if(!p||address!=p->end||cpu->gpr[31]!=p->end_return||!identity(p->end,p->end_sha)||psx_mod_read_word(s+NP_COMPLETE)!=1u||psx_mod_read_word(s+P2_PICKUP_BEGIN_TICK)!=tick||psx_mod_read_word(s+P2_PICKUP_END_TICK)==tick)return;
    const NativeActorRuntimeContract *d=&native_actor_runtimes[p->level-1u];
    psx_mod_write_word(s+P2_PICKUP_END_TICK,tick);psx_mod_write_word(s+NP_SELECTED,0u);
    unsigned stock=0,lives=0,n=0;const uint32_t p1stock=native_stage_read(d,0x380u),before=psx_mod_read_word(s+P2_P1_STOCK_BEFORE),p1lives=native_actor_lives(d),old_lives=psx_mod_read_word(s+P2_P1_LIVES_BEFORE);
    if(!native_pickup_grant_plan(p,s,&stock,&lives,&n)||p1stock<before||p1stock-before!=stock||p1lives!=life_add(old_lives,lives)||psx_mod_read_word(s+P2_CRYSTAL_BALANCE)>INT32_MAX-stock||psx_mod_read_word(s+P2_SHARED_CRYSTAL_UNITS)>INT32_MAX-stock){
        psx_mod_write_word(s+NP_COMPLETE,2u);fprintf(stderr,"BTJ_CAMPAIGN_PICKUP_REJECT level=%u tick=%u native_stock=%u/%u planned=%u native_lives=%u/%u planned=%u\n",p->level,tick,before,p1stock,stock,old_lives,p1lives,lives);return;
    }
    if(n){
        /* Original native P1 field already contains original shared award.
         * Mirror that verified source grant to P2, with each native life cap
         * applied to its own bank (never copy the other player's balance). */
        const uint32_t p2before=psx_mod_read_word(s+P2_CRYSTAL_BALANCE),l2before=psx_mod_read_word(s+P2_LIVES);
        psx_mod_write_word(s+P2_CRYSTAL_BALANCE,p2before+stock);psx_mod_write_word(s+P2_SHARED_CRYSTAL_UNITS,psx_mod_read_word(s+P2_SHARED_CRYSTAL_UNITS)+stock);psx_mod_write_word(s+P2_LIVES,life_add(l2before,lives));psx_mod_write_word(s+P2_SHARED_LIFE_PICKUPS,psx_mod_read_word(s+P2_SHARED_LIFE_PICKUPS)+lives);
        native_pickup_ledger_sync(p,s);
        if(trace())fprintf(stderr,"BTJ_CAMPAIGN_PICKUP_GRANT level=%u tick=%u slots=%u stock=%u lives=%u p1stock=%u/%u p2stock=%u/%u p1lives=%u/%u p2lives=%u/%u\n",p->level,tick,n,stock,lives,before,p1stock,p2before,p2before+stock,old_lives,p1lives,l2before,life_add(l2before,lives));
    }
    const unsigned cp=psx_mod_read_word(s+CP_WITNESSED);if(cp){
        const unsigned id=cp-1u;const uint32_t x=psx_mod_read_word(p->cp_xyz),y=psx_mod_read_word(p->cp_xyz+4u),z=psx_mod_read_word(p->cp_xyz+8u);
        if(id>=1152u||psx_mod_read_byte(p->state+id)!=1u||psx_mod_read_half(p->timer+2u*id)!=128u||x!=psx_mod_read_word(s+CP_EXPECT_X)||y!=psx_mod_read_word(s+CP_EXPECT_Y)||z!=psx_mod_read_word(s+CP_EXPECT_Z)){
            psx_mod_write_word(s+NP_COMPLETE,2u);fprintf(stderr,"BTJ_CAMPAIGN_PICKUP_REJECT level=%u tick=%u checkpoint=%u native=%d/%d/%d expected=%d/%d/%d\n",p->level,tick,id,(int32_t)x,(int32_t)y,(int32_t)z,(int32_t)psx_mod_read_word(s+CP_EXPECT_X),(int32_t)psx_mod_read_word(s+CP_EXPECT_Y),(int32_t)psx_mod_read_word(s+CP_EXPECT_Z));return;
        }
        psx_mod_write_word(s+P2_CHECKPOINT_ID,cp);psx_mod_write_word(s+CP_COMMITTED,1u);psx_mod_write_word(s+CP_COMMIT_TICK,tick);psx_mod_write_word(s+CP_WITNESSED,0u);
#ifdef BTJ_COOP_CHECKPOINT_AUTOSAVE
        btj_autosave_note(1u,p->level,cp,tick);
#endif
        if(trace())fprintf(stderr,"BTJ_CAMPAIGN_CHECKPOINT_COMMIT level=%u tick=%u id=%u xyz=%d/%d/%d native_state=1 timer=128\n",p->level,tick,id,(int32_t)x,(int32_t)y,(int32_t)z);
    }
}
#endif
#endif
