/* Original personal effects, not a second damage/healing implementation.
 * Invoked only by the existing guarded native contact hooks. The bounded
 * spans stop before original audio/world side effects. P1's original
 * registers, singleton fields and borrowed stack are restored exactly. */
#include "dirty_ram_interp.h"
#include "psx_cycle_freeze.h"
typedef struct { uint32_t hp,state,frame,stock,hud,heading,pitch,death; uint64_t cycles; } NativeEffect;
typedef struct { uint32_t start,end; const char *sha; } EffectCodeRange;
static const EffectCodeRange effect_code_ranges[]={
    {0x8001cba4u,0x8001cba8u,"2c819e8bdfd9a859816fe45367bff50425d0fc7d36098808f933dbe3d4d0596a"},
    {0x8001cbe0u,0x8001cc24u,"6fe3fbc2405f039752f61cb14681524a91b3df4242d0e80b082b38e000d59f0d"},
    {0x80043c80u,0x80043c84u,"c35841aea092f73811568d3f02a6dc3b51cf76a76e45fc1cf2fe9fb9b73eb5e2"},
    {0x80043c94u,0x80043cb8u,"96a3ecbeb8c90b2f1e8391df6e2926e2f3515897ebf5945179128afedba58bbc"},
    {0x800438d8u,0x800438fcu,"f5539a2131ef280b570ff553368ae1cb24916592a559b73e3a3897b4d809ff8d"},
    {0x80043920u,0x80043924u,"f927d9359f92ba5fb684cb38768504f0e33260bd4751d898380681acb54ce040"},
    {0x800429fcu,0x80042aa8u,"cece142a65e0906c184bca5f17c896862ac70f00c18e07c95ded7deb79d4058e"},
    {0x80043e24u,0x80043e38u,"519a9162c99b42db2167df249e9c475653607477a62c28cdc401ccee2e53cdd6"},
    {0x80043e4cu,0x80043e50u,"880388c95930c62921c82d8bfdac99ea7de40756be627b8cf1a39a4825b78733"},
    {0x80043e80u,0x80043edcu,"38a7246692fbfb2fdb00697c58aaefa802f92c768dbb5b1ee2cf3e1732c05946"},
    {0x80043edcu,0x80043ef8u,"2355c0b8dc40a0c3dba83326c4634447378c5b1b6b721ec2de6f8491fd6b6828"},
    {0x80044bb8u,0x80044c24u,"abb3f4b050a77c8175b4b608f80f167e9a5e8d923e155107fc027a50ee045cde"},
};
static int effect_code_identity(uint32_t start,uint32_t end) {
    for(unsigned i=0;i<sizeof effect_code_ranges/sizeof effect_code_ranges[0];++i) {
        const EffectCodeRange *r=&effect_code_ranges[i];
        if(start!=r->start||end!=r->end)continue;
        uint8_t bytes[256],hash[32];static const char hex[]="0123456789abcdef";
        if(end<=start||end-start>sizeof bytes||!ram(start,end-start))return 0;
        for(unsigned j=0;j<end-start;++j)bytes[j]=psx_mod_read_byte(start+j);
        psx_sha256_compute(bytes,end-start,hash);
        for(unsigned j=0;j<32;++j)if(r->sha[j*2]!=hex[hash[j]>>4]||r->sha[j*2+1]!=hex[hash[j]&15u])return 0;
        return 1;
    }
    return 0;
}
static int effect_span2(CPUState *w,uint32_t start,uint32_t end,uint32_t allowed_exit,uint32_t allowed_exit2,uint32_t *edge,uint64_t *cycles) {
    if(!effect_code_identity(start,end))return 0;
    PsxCycleFreeze f;
    if(!psx_cycle_uncharged_begin(&f,100000u))return 0;
    const int ok=dirty_ram_run_span(w,start,end,256u);
    DirtyRamSpanFailure fail={0};if(!ok)dirty_ram_span_last_failure(&fail);
    *cycles+=psx_cycle_uncharged_counted();
    const int uncharged=psx_cycle_uncharged_end(&f);
    *edge=ok?end:fail.pc;
    return uncharged&&(ok||(fail.reason==2u&&((allowed_exit&&fail.pc==allowed_exit)||(allowed_exit2&&fail.pc==allowed_exit2))));
}
static int effect_span(CPUState *w,uint32_t start,uint32_t end,uint32_t allowed_exit,uint32_t *edge,uint64_t *cycles) {
    return effect_span2(w,start,end,allowed_exit,0u,edge,cycles);
}
static int effect_scope_ready(CPUState *cpu) {
    uint32_t lo=0,hi=0;dirty_ram_span_get(&lo,&hi);
    return cpu&&cpu->gpr[28]==GP&&private_storage&&!native_projection_probe_active&&!lo&&!hi&&
           psx_mod_read_word(private_storage+INTEGRATED_STATUS)==1u;
}
static void effect_reject(uint32_t tick,const char *kind) {
    psx_mod_write_word(private_storage+INTEGRATED_STATUS,2u);
    fprintf(stderr,"BTJ_NATIVE_INTEGRATED_REJECT tick=%u reason=native %s effect scope\n",tick,kind);
}
static int native_damage_effect(CPUState *cpu,unsigned kind,unsigned enemy,NativeEffect *out) {
    const uint32_t s=private_storage,tick=psx_netplay_sim_tick();
    if(!effect_scope_ready(cpu)||!ram(cpu->gpr[29],20u))return 0;
    const uint32_t hp1=psx_mod_read_half(GP+0x2bcu),st1=psx_mod_read_word(GP+0x1d0u),fr1=psx_mod_read_word(GP+0x1ccu);
    const uint32_t sp=cpu->gpr[29],stack=psx_mod_read_word(sp+16u);
    const uint32_t oldenemy=kind==1u?psx_mod_read_half(ENEMY_STATE+enemy*2u):0u;
    CPUState w=*cpu;DirtyRamLoadDelay delay;dirty_ram_ld_delay_save(&delay);dirty_ram_ld_delay_discard();
    psx_mod_write_half(GP+0x2bcu,(uint16_t)psx_mod_read_word(s+P2_HEALTH));
    psx_mod_write_word(GP+0x1d0u,psx_mod_read_word(s+P2_POSE_STATE));
    psx_mod_write_word(GP+0x1ccu,psx_mod_read_word(s+P2_POSE_FRAME));
    uint32_t edge=0;uint64_t cycles=0;int ok=0;
    if(kind==1u) {
        w.gpr[8]=ENEMY_STATE+enemy*2u; /* actual selected native enemy slot */
        ok=identity(0x8001cba4u,"2725b85b2a058b4b17bddd3883e39be94217af3d821a8243ca8b03b99fcca16d")&&
           identity(0x8001cbe0u,enemy_debit_sha)&&
           effect_span(&w,0x8001cba4u,0x8001cba8u,0,&edge,&cycles)&&
           effect_span(&w,0x8001cbe0u,0x8001cc24u,0,&edge,&cycles);
    } else if(kind==2u) {
        ok=identity(0x80043c80u,"cb3291276dfc3523ea2fe37d0739c5e11b96ce3c5d850274622a46b433526589")&&
           identity(0x80043c94u,trap_debit_sha)&&
           effect_span(&w,0x80043c80u,0x80043c84u,0,&edge,&cycles)&&
           effect_span(&w,0x80043c94u,0x80043cb8u,0,&edge,&cycles);
    } else if(kind==3u) {
        ok=identity(0x800438d8u,swept_debit_sha)&&
           identity(0x80043920u,"5285d9e61f5d06ed311f303ad22fb8d45979718ec6f10999bdfefec2e4dc5da1")&&
           effect_span(&w,0x800438d8u,0x800438fcu,0,&edge,&cycles)&&
           effect_span(&w,0x80043920u,0x80043924u,0,&edge,&cycles);
    }
    const int16_t signedhp=(int16_t)psx_mod_read_half(GP+0x2bcu);
    out->hp=signedhp<0?0u:(uint32_t)signedhp;out->state=psx_mod_read_word(GP+0x1d0u);
    out->frame=psx_mod_read_word(GP+0x1ccu);out->cycles=cycles;
    /* On failure, roll back even the candidate shared enemy reaction. */
    ok=ok&&cycles&&out->hp<=255u&&out->hp<=psx_mod_read_word(s+P2_HEALTH)&&
       out->state==(kind==1u?P2_HURT_STATE:P2_TRAP_HURT_STATE)&&out->frame==0u;
    if(kind==1u) {
        const uint32_t state=psx_mod_read_half(ENEMY_STATE+enemy*2u);
        ok=ok&&(state&255u)==0x1du&&(state&0xff00u)==(oldenemy&0xff00u);
        if(!ok)psx_mod_write_half(ENEMY_STATE+enemy*2u,(uint16_t)oldenemy);
    }
    psx_mod_write_half(GP+0x2bcu,(uint16_t)hp1);psx_mod_write_word(GP+0x1d0u,st1);
    psx_mod_write_word(GP+0x1ccu,fr1);psx_mod_write_word(sp+16u,stack);
    dirty_ram_ld_delay_discard();dirty_ram_ld_delay_restore(&delay);
    ok=ok&&hp1==psx_mod_read_half(GP+0x2bcu)&&st1==psx_mod_read_word(GP+0x1d0u)&&fr1==psx_mod_read_word(GP+0x1ccu)&&stack==psx_mod_read_word(sp+16u);
    if(!ok){effect_reject(tick,"damage");return 0;}
    psx_mod_write_word(s+P2_HEALTH,out->hp);psx_mod_write_word(s+P2_POSE_STATE,out->state);psx_mod_write_word(s+P2_POSE_FRAME,out->frame);
    if(trace())fprintf(stderr,"BTJ_NATIVE_PERSONAL_EFFECT tick=%u kind=%u id=%u hp=%u state=%u frame=%u cycles=%llu restored=1\n",
       tick,kind,enemy,out->hp,out->state,out->frame,(unsigned long long)cycles);
    return 1;
}
static int native_station_effect(CPUState *cpu,unsigned r,unsigned j,NativeEffect *out) {
    const uint32_t s=private_storage,tick=psx_netplay_sim_tick(),p2=psx_mod_read_word(s);
    if(!effect_scope_ready(cpu)||cpu->gpr[29]<0x358u||!ram(cpu->gpr[29]-0x358u,0x358u))return 0;
    const uint32_t hp1=psx_mod_read_half(GP+0x2bcu),stock1=psx_mod_read_word(GP+0x380u),hud1=psx_mod_read_word(GP+0x2fcu),root1=psx_mod_read_word(ROOT_SLOT);
    const uint32_t hp2=psx_mod_read_word(s+P2_HEALTH),stock2=psx_mod_read_word(s+P2_CRYSTAL_BALANCE),hud2=psx_mod_read_word(s+INTEGRATED_HUD);
    CPUState w=*cpu;w.gpr[29]-=0x358u;const uint32_t sp=w.gpr[29];
    uint32_t stack[0x358u/4u];for(unsigned k=0;k<0x358u/4u;++k)stack[k]=psx_mod_read_word(sp+4u*k);
    DirtyRamLoadDelay delay;dirty_ram_ld_delay_save(&delay);dirty_ram_ld_delay_discard();
    psx_mod_write_word(ROOT_SLOT,p2);psx_mod_write_half(GP+0x2bcu,(uint16_t)hp2);
    psx_mod_write_word(GP+0x380u,stock2);psx_mod_write_word(GP+0x2fcu,hud2);
    /* Original mechanism dispatcher frame, same region/slot indexing. */
    psx_mod_write_word(sp+0x298u,r);psx_mod_write_word(sp+0x318u,j*16u);
    psx_mod_write_word(sp+0x2c0u,r*32u);psx_mod_write_word(sp+0x2a0u,j);
    uint64_t cycles=0;uint32_t edge=0;
    int ok=identity(0x800429fcu,"f3e970974915c7ddf7bb7c3a3f5e508b1868a35a72fed5adcbb91a36e66d08d6")&&
      identity(0x80043e24u,"9a6736fe65280e98bcf77ae46345e0e5baa1851a9a291fa47b7d08946bbaa308")&&
      identity(0x80043e4cu,"7f6488a84a42136e3a2a9c5c0233f9f15f049a277819cad3ffeafa057679b019")&&
      identity(0x80043e80u,"39a71efc3a545dab0bbc0e0c3652ed20886562b85f3f9e181c5331e2dd6880d3")&&
      identity(0x80043edcu,"cf6758d77ed862f0781d75a64fda49cc509845055d8a9f1af3a29ec8158b70cc")&&
      effect_span(&w,0x800429fcu,0x80042aa8u,0x80042afcu,&edge,&cycles)&&
      effect_span(&w,0x80043e24u,0x80043e38u,0x80044e70u,&edge,&cycles);
    const uint32_t distance=psx_mod_read_word(sp+0x2b8u);
    const int contact=ok&&edge==0x80043e38u;
    if(contact) {
        ok=effect_span(&w,0x80043e4cu,0x80043e50u,0,&edge,&cycles);
        if(ok) {
            /* The native debit has two early exits plus its original
             * cap branch. Stop before either original audio call. */
            ok=effect_span2(&w,0x80043e80u,0x80043edcu,0x80044e70u,0x80043f08u,&edge,&cycles);
            if(ok&&edge==0x80043edcu)ok=effect_span(&w,0x80043edcu,0x80043ef8u,0,&edge,&cycles);
        }
    }
    out->hp=psx_mod_read_half(GP+0x2bcu);out->stock=psx_mod_read_word(GP+0x380u);
    out->hud=psx_mod_read_word(GP+0x2fcu);out->cycles=cycles;
    ok=ok&&cycles&&out->hp<=255u&&out->hp>=hp2&&out->stock<=stock2&&stock2-out->stock<=1u;
    if(!contact)ok=ok&&out->hp==hp2&&out->stock==stock2&&out->hud==hud2;
    psx_mod_write_word(ROOT_SLOT,root1);psx_mod_write_half(GP+0x2bcu,(uint16_t)hp1);
    psx_mod_write_word(GP+0x380u,stock1);psx_mod_write_word(GP+0x2fcu,hud1);
    for(unsigned k=0;k<0x358u/4u;++k)psx_mod_write_word(sp+4u*k,stack[k]);
    dirty_ram_ld_delay_discard();dirty_ram_ld_delay_restore(&delay);
    ok=ok&&root1==psx_mod_read_word(ROOT_SLOT)&&hp1==psx_mod_read_half(GP+0x2bcu)&&stock1==psx_mod_read_word(GP+0x380u)&&hud1==psx_mod_read_word(GP+0x2fcu);
    if(!ok){effect_reject(tick,"station");return 0;}
    psx_mod_write_word(s+P2_HEALTH,out->hp);psx_mod_write_word(s+P2_CRYSTAL_BALANCE,out->stock);
    psx_mod_write_word(s+INTEGRATED_HUD,out->hud);
    const uint32_t spent=psx_mod_read_word(s+P2_CRYSTAL_SPENT);
    if(stock2>out->stock&&spent!=UINT32_MAX)psx_mod_write_word(s+P2_CRYSTAL_SPENT,spent+1u);
    if(trace())fprintf(stderr,"BTJ_NATIVE_STATION_EFFECT tick=%u id=%u contact=%d d2=%u hp=%u/%u stock=%u/%u cycles=%llu restored=1\n",
       tick,r*32u+j,contact,distance,hp2,out->hp,stock2,out->stock,(unsigned long long)cycles);
    return 1;
}
static int native_fatal_effect(CPUState *cpu,unsigned r,unsigned j) {
    const uint32_t s=private_storage,tick=psx_netplay_sim_tick(),p2=psx_mod_read_word(s);
    if(!effect_scope_ready(cpu)||cpu->gpr[29]<0x358u||!ram(cpu->gpr[29]-0x358u,0x358u))return 0;
    const uint32_t sp=cpu->gpr[29]-0x358u,root1=psx_mod_read_word(ROOT_SLOT);
    uint32_t stack[0x358u/4u];for(unsigned k=0;k<0x358u/4u;++k)stack[k]=psx_mod_read_word(sp+4u*k);
    const uint32_t state1=psx_mod_read_word(GP+0x1d0u),frame1=psx_mod_read_word(GP+0x1ccu),
      hp1=psx_mod_read_half(GP+0x2bcu),lock1=psx_mod_read_half(GP+0x27eu),death1=psx_mod_read_byte(GP+0x280u),
      heading1=psx_mod_read_half(GP+0x1b8u),pitch1=psx_mod_read_word(GP+0x744u);
    const uint32_t x0=psx_mod_read_word(p2+24u),z0=psx_mod_read_word(p2+32u);
    CPUState w=*cpu;w.gpr[29]=sp;DirtyRamLoadDelay delay;dirty_ram_ld_delay_save(&delay);dirty_ram_ld_delay_discard();
    psx_mod_write_word(sp+0x298u,r);psx_mod_write_word(sp+0x318u,j*16u);
    psx_mod_write_word(ROOT_SLOT,p2);
    uint64_t cycles=0;uint32_t edge=0;
    int ok=effect_span(&w,0x80044bb8u,0x80044c24u,0,&edge,&cycles);
    const uint32_t state=psx_mod_read_word(GP+0x1d0u),frame=psx_mod_read_word(GP+0x1ccu),
      hp=psx_mod_read_half(GP+0x2bcu),lock=psx_mod_read_half(GP+0x27eu),death=psx_mod_read_byte(GP+0x280u),
      heading=psx_mod_read_half(GP+0x1b8u);
    const uint32_t x=psx_mod_read_word(p2+24u),z=psx_mod_read_word(p2+32u),pos=MECHANIC_POS+(r*32u+j)*16u;
    ok=ok&&cycles&&state==33u&&frame==0u&&hp==255u&&lock==1u&&death==1u&&
       x==psx_mod_read_word(pos)&&z==psx_mod_read_word(pos+8u);
    psx_mod_write_word(ROOT_SLOT,root1);psx_mod_write_word(GP+0x1d0u,state1);psx_mod_write_word(GP+0x1ccu,frame1);
    psx_mod_write_half(GP+0x2bcu,(uint16_t)hp1);psx_mod_write_half(GP+0x27eu,(uint16_t)lock1);
    psx_mod_write_byte(GP+0x280u,(uint8_t)death1);psx_mod_write_half(GP+0x1b8u,(uint16_t)heading1);
    psx_mod_write_word(GP+0x744u,pitch1);
    for(unsigned k=0;k<0x358u/4u;++k)psx_mod_write_word(sp+4u*k,stack[k]);
    dirty_ram_ld_delay_discard();dirty_ram_ld_delay_restore(&delay);
    ok=ok&&root1==psx_mod_read_word(ROOT_SLOT)&&hp1==psx_mod_read_half(GP+0x2bcu)&&death1==psx_mod_read_byte(GP+0x280u)&&state1==psx_mod_read_word(GP+0x1d0u);
    if(!ok){psx_mod_write_word(p2+24u,x0);psx_mod_write_word(p2+32u,z0);effect_reject(tick,"fatal");return 0;}
    /* The original trap publishes its actual private death flag, not a
     * made-up lethal HP subtraction. The existing original-life-debit and
     * checkpoint restore transaction consumes that native flag next frame. */
    psx_mod_write_word(s+P2_HEALTH,hp);psx_mod_write_word(s+P2_POSE_STATE,state);
    psx_mod_write_word(s+P2_POSE_FRAME,frame);psx_mod_write_word(s+P2_HEADING,heading);
    psx_mod_write_word(s+INTEGRATED_DEATH_PENDING,death);psx_mod_write_word(s+INTEGRATED_DEATH_LOCK,lock);
    if(trace())fprintf(stderr,"BTJ_NATIVE_FATAL_EFFECT tick=%u id=%u death=%u hp=%u state=%u xyz=%d/%d cycles=%llu restored=1\n",
       tick,r*32u+j,death,hp,state,(int32_t)x,(int32_t)z,(unsigned long long)cycles);
    return 1;
}


/* The upstream instruction-hook contract forbids re-entry while branch/load
 * state is live. Record the original contact at that edge, then run its
 * original effect at the existing safe actor function-entry boundary.
 * This is deterministic private RAM, and thus part of the current native
 * arena snapshot/digest rather than a second transport or host queue. */
#define EFFECT_QUEUE_COUNT 0x1780u
#define EFFECT_QUEUE_DATA 0x1788u
#define EFFECT_QUEUE_CAP 7u
#define EFFECT_QUEUE_STRIDE 16u
_Static_assert(EFFECT_QUEUE_DATA+EFFECT_QUEUE_CAP*EFFECT_QUEUE_STRIDE<=ARENA_BYTES,"effect queue bounds");
static int native_effect_queue(unsigned kind,unsigned id,unsigned flags,uint32_t tick) {
    const uint32_t s=private_storage;
    if(!s||psx_mod_read_word(s+INTEGRATED_STATUS)!=1u||kind<1u||kind>4u||
       id>=(kind==1u?36u*16u:36u*32u))return 0;
    const uint32_t n=psx_mod_read_word(s+EFFECT_QUEUE_COUNT);
    if(n>EFFECT_QUEUE_CAP){effect_reject(tick,"queue corrupt");return 0;}
    for(unsigned i=0;i<n;++i){
        const uint32_t a=s+EFFECT_QUEUE_DATA+i*EFFECT_QUEUE_STRIDE;
        if(psx_mod_read_word(a)==kind&&psx_mod_read_word(a+4u)==id&&psx_mod_read_word(a+8u)==tick)return 1;
    }
    if(n==EFFECT_QUEUE_CAP){effect_reject(tick,"queue full");return 0;}
    const uint32_t a=s+EFFECT_QUEUE_DATA+n*EFFECT_QUEUE_STRIDE;
    psx_mod_write_word(a,kind);psx_mod_write_word(a+4u,id);psx_mod_write_word(a+8u,tick);psx_mod_write_word(a+12u,flags);
    psx_mod_write_word(s+EFFECT_QUEUE_COUNT,n+1u);
    if(trace())fprintf(stderr,"BTJ_NATIVE_EFFECT_QUEUED tick=%u kind=%u id=%u\n",tick,kind,id);
    return 1;
}
static void native_effect_drain(CPUState *cpu,uint32_t tick) {
    const uint32_t s=private_storage;
    if(!s)return;
    const uint32_t n=psx_mod_read_word(s+EFFECT_QUEUE_COUNT);
    if(!n)return;
    if(n>EFFECT_QUEUE_CAP||!effect_scope_ready(cpu)){effect_reject(tick,"queue boundary");return;}
    for(unsigned i=0;i<n;++i) {
        const uint32_t a=s+EFFECT_QUEUE_DATA+i*EFFECT_QUEUE_STRIDE;
        const unsigned kind=psx_mod_read_word(a),id=psx_mod_read_word(a+4u),flags=psx_mod_read_word(a+12u);
        if(tick-psx_mod_read_word(a+8u)>12u||kind<1u||kind>4u||id>=(kind==1u?36u*16u:36u*32u)){
            effect_reject(tick,"queue event");break;
        }
        /* Original native hurt-state eligibility prevents duplicate damage;
         * a native fatal flag owns the next independent life transition. */
        const uint32_t pose=psx_mod_read_word(s+P2_POSE_STATE);
        if(!psx_mod_read_word(s+P2_HEALTH)||psx_mod_read_word(s+INTEGRATED_DEATH_PENDING))break;
        if((kind==1u&&(pose==P2_HURT_STATE||psx_mod_read_byte(ENEMY_STATE+id*2u)==0x22u))||
           ((kind==2u||kind==3u)&&pose==P2_TRAP_HURT_STATE)||
           (kind==4u&&pose!=P2_IDLE_STATE&&pose!=P2_DIRECTION_STATE))continue;
        NativeEffect e={0};
        const int ok=kind==4u?native_fatal_effect(cpu,id/32u,id%32u):native_damage_effect(cpu,kind,id,&e);
        if(!ok){effect_reject(tick,"queued scope");break;}
        if(kind==1u){count_target(P2_COMBAT_HITS);if(flags&1u)count_target(P2_REMOTE_DAMAGE);}
        else if(kind==4u){count_target(P2_FATAL_HITS);if(flags&4u)count_target(P2_REMOTE_MECH_FATAL);
            psx_mod_write_word(s+P2_FATAL_LAST_ID,id+1u);psx_mod_write_word(s+P2_FATAL_TICK,tick);}
        else {count_target(P2_TRAP_HITS);if(kind==3u)count_target(P2_SWEPT_HITS);if(flags&2u)count_target(P2_REMOTE_MOVING_HITS);}
    }
    for(unsigned i=0;i<EFFECT_QUEUE_CAP*EFFECT_QUEUE_STRIDE;i+=4u)psx_mod_write_word(s+EFFECT_QUEUE_DATA+i,0);
    psx_mod_write_word(s+EFFECT_QUEUE_COUNT,0u);
}
