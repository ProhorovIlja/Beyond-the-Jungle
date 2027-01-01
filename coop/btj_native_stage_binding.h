#ifndef BTJ_NATIVE_STAGE_BINDING_H
#define BTJ_NATIVE_STAGE_BINDING_H
/* Relocated shared controller fields; the original personal state bank owns
 * actor-local fields. Neither is a replacement game controller. */
typedef struct {uint32_t level,step,yaw,pitch,distance,mode,pause,start_mask;const char *actor_call_sha;} NativeStageBinding;
#include "btj_native_stage_binding_contract.h"
static const NativeActorRuntimeContract *native_stage_actor(const CPUState *cpu,uint32_t address) {
    if(!cpu)return NULL;
    for(unsigned i=0;i<NATIVE_ACTOR_RUNTIME_COUNT;++i){
        const NativeActorRuntimeContract *d=&native_actor_runtimes[i];
        if(cpu->gpr[28]==d->gp&&address==d->actor&&cpu->gpr[31]==d->actor_return&&
           identity(d->actor_return-8u,native_stage_bindings[i].actor_call_sha)&&native_actor_runtime_identity(cpu,d))return d;
    }
    return NULL;
}
static NativeActorBankField native_stage_field(const NativeActorRuntimeContract *d,uint32_t offset) {
    const NativeStageBinding *s=&native_stage_bindings[d->level-1u];
    switch(offset){
        case 0x804u:return (NativeActorBankField){d->gp+s->step,4u};
        case 0x258u:return (NativeActorBankField){d->gp+s->mode,4u};
        case 0x244u:return (NativeActorBankField){d->gp+s->pause,4u};
        case 0x108u:return (NativeActorBankField){d->gp+s->start_mask,4u};
        case 0x620u:return (NativeActorBankField){d->gp+d->held,4u};
        case 0x704u:return (NativeActorBankField){d->gp+d->pressed,4u};
        case 0x740u:return (NativeActorBankField){d->gp+s->yaw,4u};
        case 0x744u:return (NativeActorBankField){d->gp+s->pitch,4u};
        case 0x150u:return (NativeActorBankField){d->gp+s->distance,4u};
        default:break;
    }
    static const uint16_t logical[]={0x1b8,0x1cc,0x1d0,0x23c,0x240,0x27c,0x27d,0x27e,0x280,0x284,0x288,0x290,0x298,0x29c,0x2a4,0x2a8,0x2aa,0x2ac,0x2ae,0x2b0,0x2b2,0x2b4,0x2b8,0x2bc,0x2c4,0x520,0x540,0x70c,0x798,0x824,0x84c,0x850,0x85c,0x380,0x2fc,0x270,0x278,0x7ec};
    for(unsigned i=0;i<sizeof logical/sizeof logical[0];++i)if(logical[i]==offset)return native_actor_banks[d->level-1u][i];
    return (NativeActorBankField){0,0};
}
static uint32_t native_stage_read(const NativeActorRuntimeContract *d,uint32_t offset){return native_actor_bank_get(native_stage_field(d,offset));}
static void native_stage_write(const NativeActorRuntimeContract *d,uint32_t offset,uint32_t value){native_actor_bank_set(native_stage_field(d,offset),value);}
#endif
