#ifndef BTJ_NATIVE_HEAL_BINDING_H
#define BTJ_NATIVE_HEAL_BINDING_H
/* Existing original energy-column effect. The shared mechanic loop still
 * executes once; P2's independent personal debit/heal uses original code. */
typedef struct {
    uint32_t level,gate,gate_word,count,types,positions,index_reg,type_reg,heal_type,threshold,timer_offset,start,stop,exits[3];
    const char *gate_sha,*span_sha;
} NativeHealBinding;
#include "btj_native_heal_binding_contract.h"
static int native_heal_span_identity(const NativeHealBinding *h) {
    if(h->stop<=h->start||h->stop-h->start>256u||!ram(h->start,h->stop-h->start))return 0;
    uint8_t bytes[256],hash[32];static const char hex[]="0123456789abcdef";
    for(unsigned i=0;i<h->stop-h->start;++i)bytes[i]=psx_mod_read_byte(h->start+i);
    psx_sha256_compute(bytes,h->stop-h->start,hash);for(unsigned i=0;i<32u;++i)if(h->span_sha[2u*i]!=hex[hash[i]>>4]||h->span_sha[2u*i+1u]!=hex[hash[i]&15u])return 0;return 1;
}
static int native_heal_projected(CPUState *cpu,const NativeActorRuntimeContract *d,const NativeHealBinding *h,uint32_t hp,uint32_t stock,uint32_t *out_hp,uint32_t *out_stock,uint64_t *cycles) {
    if(!cpu||cpu->gpr[28]!=d->gp||h->level!=d->level||!native_heal_span_identity(h)||!ram(cpu->gpr[29],32u)||hp>255u||stock>INT32_MAX)return 0;
    const uint32_t old_hp=psx_mod_read_half(d->gp+d->health),old_stock=psx_mod_read_word(d->gp+d->stock),sp=cpu->gpr[29];
    uint32_t stack[8];for(unsigned i=0;i<8u;++i)stack[i]=psx_mod_read_word(sp+4u*i);
    CPUState w=*cpu;DirtyRamLoadDelay delay;dirty_ram_ld_delay_save(&delay);dirty_ram_ld_delay_discard();
    psx_mod_write_half(d->gp+d->health,(uint16_t)hp);psx_mod_write_word(d->gp+d->stock,stock);
    PsxCycleFreeze f;int ok=psx_cycle_uncharged_begin(&f,100000u);
    if(ok){int ran=dirty_ram_run_span(&w,h->start,h->stop,256u);DirtyRamSpanFailure fail={0};if(!ran)dirty_ram_span_last_failure(&fail);
        int early=0;for(unsigned i=0;i<3u;++i)if(h->exits[i]&&fail.pc==h->exits[i])early=1;
        *cycles+=psx_cycle_uncharged_counted();const int uncharged=psx_cycle_uncharged_end(&f);ok=uncharged&&(ran||(fail.reason==2u&&early));}
    *out_hp=psx_mod_read_half(d->gp+d->health);*out_stock=psx_mod_read_word(d->gp+d->stock);
    ok=ok&&*cycles&&*out_hp>=hp&&*out_hp<=255u&&*out_stock<=stock&&stock-*out_stock<=1u;
    psx_mod_write_half(d->gp+d->health,(uint16_t)old_hp);psx_mod_write_word(d->gp+d->stock,old_stock);for(unsigned i=0;i<8u;++i)psx_mod_write_word(sp+4u*i,stack[i]);
    dirty_ram_ld_delay_discard();dirty_ram_ld_delay_restore(&delay);
    return ok&&psx_mod_read_half(d->gp+d->health)==old_hp&&psx_mod_read_word(d->gp+d->stock)==old_stock;
}
#ifdef BTJ_COOP_EXPERIMENTAL_CAMPAIGN
static void campaign_heal_contact(CPUState *cpu,uint32_t address) {
    const uint32_t s=private_storage,tick=psx_netplay_sim_tick();
    if(!s||!cpu||!psx_netplay_active()||psx_mod_local_view_scope()||native_projection_probe_active||psx_mod_read_word(s+P2_READY)!=1u||!psx_mod_read_word(s+CONTEXT_STEPS))return;
    const unsigned level=psx_mod_read_word(s+P2_CAMPAIGN_LEVEL);if(level<2u||level>NATIVE_ACTOR_RUNTIME_COUNT)return;
    const NativeActorRuntimeContract *d=&native_actor_runtimes[level-1u];const NativeHealBinding *h=&native_heal_bindings[level-1u];
    if(address!=h->gate||cpu->gpr[28]!=d->gp||native_stage_read(d,0x258u)!=UINT32_MAX||!identity(h->gate,h->gate_sha)||cpu->gpr[h->type_reg]!=h->heal_type)return;
    const uint32_t at=cpu->gpr[h->index_reg];if(at>=1152u*16u||(at&15u))return;const unsigned id=at/16u;
    if(id%32u>=psx_mod_read_byte(h->count+id/32u)||psx_mod_read_byte(h->types+id)!=h->heal_type)return;
    const uint32_t root=psx_mod_read_word(s),pos=h->positions+at,hp=psx_mod_read_word(s+P2_HEALTH),stock=psx_mod_read_word(s+P2_CRYSTAL_BALANCE);
    if(!hp||hp>=255u||!stock||root<private_heap||root>private_end-NODE_BYTES||!ram(pos,12u)||psx_mod_read_word(d->gp+h->timer_offset)&3u)return;
    const uint32_t distance=horizontal_distance(root,psx_mod_read_word(pos),psx_mod_read_word(pos+8u));if(distance>h->threshold)return;
    const unsigned n=psx_mod_read_word(s+EFFECT_QUEUE_COUNT);if(n>=EFFECT_QUEUE_CAP)return;
    for(unsigned i=0;i<n;++i){const uint32_t a=s+EFFECT_QUEUE_DATA+i*EFFECT_QUEUE_STRIDE;if(psx_mod_read_word(a)==5u&&psx_mod_read_word(a+4u)==id&&psx_mod_read_word(a+8u)==tick)return;}
    const uint32_t a=s+EFFECT_QUEUE_DATA+n*EFFECT_QUEUE_STRIDE;psx_mod_write_word(a,5u);psx_mod_write_word(a+4u,id);psx_mod_write_word(a+8u,tick);psx_mod_write_word(a+12u,distance);psx_mod_write_word(s+EFFECT_QUEUE_COUNT,n+1u);
}
static void campaign_heal_drain(CPUState *cpu,uint32_t tick,const NativeActorRuntimeContract *d) {
    const uint32_t s=private_storage,n=psx_mod_read_word(s+EFFECT_QUEUE_COUNT);if(!s||!n)return;const NativeHealBinding *h=&native_heal_bindings[d->level-1u];
    if(n>EFFECT_QUEUE_CAP){psx_mod_write_word(s+EFFECT_QUEUE_COUNT,0u);return;}
    for(unsigned i=0;i<n;++i){const uint32_t a=s+EFFECT_QUEUE_DATA+i*EFFECT_QUEUE_STRIDE;const unsigned kind=psx_mod_read_word(a),id=psx_mod_read_word(a+4u),qtick=psx_mod_read_word(a+8u),distance=psx_mod_read_word(a+12u);
        if(kind!=5u||id>=1152u||tick-qtick>6u||distance>h->threshold)continue;
        const uint32_t hp=psx_mod_read_word(s+P2_HEALTH),stock=psx_mod_read_word(s+P2_CRYSTAL_BALANCE);if(!hp||hp>=255u||!stock)continue;
        const uint32_t p1hp=psx_mod_read_half(d->gp+d->health),p1stock=psx_mod_read_word(d->gp+d->stock);uint32_t oh=0,os=0;uint64_t cy=0;
        if(!native_heal_projected(cpu,d,h,hp,stock,&oh,&os,&cy)){fprintf(stderr,"BTJ_CAMPAIGN_HEAL_REJECT level=%u tick=%u id=%u\n",d->level,tick,id);continue;}
        psx_mod_write_word(s+P2_HEALTH,oh);psx_mod_write_word(s+P2_CRYSTAL_BALANCE,os);
        if(os<stock)psx_mod_write_word(s+P2_CRYSTAL_SPENT,psx_mod_read_word(s+P2_CRYSTAL_SPENT)+stock-os);
        if(trace()&&os<stock)fprintf(stderr,"BTJ_CAMPAIGN_NATIVE_HEAL level=%u tick=%u id=%u p2hp=%u/%u p2stock=%u/%u p1hp=%u/%u p1stock=%u/%u cycles=%llu\n",d->level,tick,id,hp,oh,stock,os,p1hp,psx_mod_read_half(d->gp+d->health),p1stock,psx_mod_read_word(d->gp+d->stock),(unsigned long long)cy);
    }
    for(unsigned i=0;i<EFFECT_QUEUE_CAP*EFFECT_QUEUE_STRIDE;i+=4u)psx_mod_write_word(s+EFFECT_QUEUE_DATA+i,0u);psx_mod_write_word(s+EFFECT_QUEUE_COUNT,0u);
}
#endif
#endif
