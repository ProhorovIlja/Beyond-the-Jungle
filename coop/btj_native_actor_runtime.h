/* One source-bound original actor-frame entry contract. The original routines
 * remain the only implementation; non-Level01 full gameplay hooks stay gated
 * until their native context and shared event ownership are qualified. */
#ifndef BTJ_NATIVE_ACTOR_RUNTIME_H
#define BTJ_NATIVE_ACTOR_RUNTIME_H
#include "dirty_ram_interp.h"
#include "psx_cycle_freeze.h"
typedef struct {
    uint32_t level,gp,root,table,actor,actor_return,collision,collision_return;
    uint32_t attribute,attribute_return,attribute_field,support,held,pressed;
    uint32_t health,health_display,stock,lives,lives_width,death,lock;
    uint32_t life_start,life_stop,debit,checkpoint,history[3],state,frame;
    const char *actor_sha,*collision_sha,*collision_caller_sha,*attribute_sha,*life_sha;
} NativeActorRuntimeContract;
#include "btj_native_actor_runtime_contract.h"
#define NATIVE_ACTOR_RUNTIME_COUNT (sizeof native_actor_runtimes/sizeof native_actor_runtimes[0])
static int native_actor_runtime_identity(const CPUState *cpu,const NativeActorRuntimeContract *d) {
    return cpu&&cpu->gpr[28]==d->gp&&identity(d->actor,d->actor_sha)&&
        identity(d->collision,d->collision_sha)&&identity(d->collision_return-8u,d->collision_caller_sha)&&
        identity(d->attribute,d->attribute_sha)&&identity(d->life_start,d->life_sha)&&
        (d->lives_width==1u||d->lives_width==2u);
}
static void native_actor_history_init(const NativeActorRuntimeContract *d,uint32_t x,uint32_t y,uint32_t z) {
    for(unsigned i=0;i<3u;++i){psx_mod_write_word(d->history[i],x);psx_mod_write_word(d->history[i]+4u,y);psx_mod_write_word(d->history[i]+8u,z);}
}
static uint32_t native_actor_lives(const NativeActorRuntimeContract *d) {
    return d->lives_width==1u?psx_mod_read_byte(d->gp+d->lives):psx_mod_read_half(d->gp+d->lives);
}
static void native_actor_set_lives(const NativeActorRuntimeContract *d,uint32_t n) {
    if(d->lives_width==1u)psx_mod_write_byte(d->gp+d->lives,(uint8_t)n);
    else psx_mod_write_half(d->gp+d->lives,(uint16_t)n);
}
typedef struct {uint32_t start,stop;const char *sha;} NativeFrameSpan;
typedef struct {NativeFrameSpan timer_pre,timer,before_collision,after_collision;} NativeFrameSpans;
#include "btj_native_frame_spans_contract.h"
typedef struct {NativeFrameSpan restore,state;uint32_t ground,ground_return;const char *ground_sha;} NativeRespawnSpans;
#include "btj_native_respawn_contract.h"
static int native_actor_frame_span(CPUState *cpu,const NativeFrameSpan *span,uint64_t *cycles) {
    if(!span->start)return !span->stop&&!span->sha;
    PsxCycleFreeze freeze;
    if(!cpu||!identity(span->start,span->sha)||!psx_cycle_uncharged_begin(&freeze,100000u))return 0;
    const int ok=dirty_ram_run_span(cpu,span->start,span->stop,256u);
    *cycles+=psx_cycle_uncharged_counted();
    const int uncharged=psx_cycle_uncharged_end(&freeze);
    return ok&&uncharged;
}
static int native_actor_life_debit(CPUState *cpu,const NativeActorRuntimeContract *d,uint64_t *cycles) {
    PsxCycleFreeze freeze;
    if(!cpu||cpu->gpr[28]!=d->gp||!identity(d->life_start,d->life_sha)||
       !psx_cycle_uncharged_begin(&freeze,100000u))return 0;
    const int ok=dirty_ram_run_span(cpu,d->life_start,d->life_stop,256u);
    *cycles+=psx_cycle_uncharged_counted();
    const int uncharged=psx_cycle_uncharged_end(&freeze);
    return ok&&uncharged;
}
#endif
