/* One original boss AI update, selecting only the inputs at original
 * distance/heading calculations. Source-derived P2 native pose-output anchors
 * are retained by the existing isolated original actor scope. */
#include "btj_native_boss_target_contract.h"
#define BOSS_TARGET_SEAT 0x11f8u
#define BOSS_TARGET_TICK 0x11fcu
_Static_assert(BOSS_TARGET_TICK+4u<=0x1200u,"boss target state");
static uint32_t boss_bank_word(const NativeBossMotion *d,uint32_t s,uint32_t address) {
    for(unsigned i=0;i<d->count;++i)if(d->bank[i]==address)return psx_mod_read_word(s+BOSS_BANK+i*4u);
    return 0u;
}
static uint64_t boss_distance2(uint32_t bx,uint32_t bz,uint32_t x,uint32_t z) {
    const int64_t dx=(int64_t)(int32_t)bx-(int32_t)x,dz=(int64_t)(int32_t)bz-(int32_t)z;
    if(dx<-65535||dx>65535||dz<-65535||dz>65535)return UINT64_MAX;
    return (uint64_t)(dx*dx+dz*dz);
}
static uint64_t boss_distance3(const uint32_t a[3],const uint32_t b[3]) {
    uint64_t out=0;
    for(unsigned i=0;i<3u;++i){
        const int64_t d=(int64_t)(int32_t)a[i]-(int32_t)b[i];
        if(d<-65535||d>65535)return UINT64_MAX;
        out+=(uint64_t)(d*d);
    }
    return out;
}
static void boss_final_site(CPUState *cpu,uint32_t address,const NativeBossMotion *d,uint32_t s) {
    if(psx_mod_read_word(d->gp+0x138u)!=5u||psx_mod_read_word(s+BOSS_FINISH_VALID)!=1u)return;
    const uint32_t tick=psx_netplay_sim_tick();
    uint32_t ref[3],p1[3],p2[3];
    for(unsigned i=0;i<3u;++i){
        ref[i]=psx_mod_read_word(0x80067f84u+i*4u);
        p1[i]=psx_mod_read_word(0x8006e474u+i*4u);
        p2[i]=psx_mod_read_word(s+BOSS_FINISH_ANCHOR+i*4u);
    }
    const uint64_t dist1=boss_distance3(ref,p1),dist2=boss_distance3(ref,p2);
    if(address==0x8002e61cu){
        unsigned seat=(!psx_mod_read_word(s+BOSS_CHAIN_READY)&&dist2<dist1&&dist1!=UINT64_MAX&&dist2!=UINT64_MAX)?1u:0u;
        psx_mod_write_word(s+BOSS_FINISH_SEAT,seat);psx_mod_write_word(s+BOSS_FINISH_TICK,tick);
    }
    if(psx_mod_read_word(s+BOSS_FINISH_TICK)!=tick)return;
    const unsigned seat=psx_mod_read_word(s+BOSS_FINISH_SEAT);
    if(seat){
        if(address==0x8002e61cu)cpu->gpr[3]=p2[0];
        else if(address==0x8002e638u)cpu->gpr[3]=p2[1];
        else if(address==0x8002e658u)cpu->gpr[3]=p2[2];
    }
    if(trace()&&address==0x8002e67cu)
        fprintf(stderr,"BTJ_BOSS_FINAL_GATE tick=%u seat=%u native=%u expected=%llu threshold=%u p1=%d/%d/%d p2=%d/%d/%d reference=%d/%d/%d\n",
            tick,seat,cpu->gpr[2],(unsigned long long)(seat?dist2:dist1),0x7a11fu,
            (int32_t)p1[0],(int32_t)p1[1],(int32_t)p1[2],(int32_t)p2[0],(int32_t)p2[1],(int32_t)p2[2],(int32_t)ref[0],(int32_t)ref[1],(int32_t)ref[2]);
    if(address==0x8002e684u&&seat){
        /* The native phase-five proximity branch is a personal hit
         * (state14/15 later invokes native HP debit), not shared victory. */
        psx_mod_write_word(s+BOSS_FINISH_P1_STATE,psx_mod_read_word(d->state));
        psx_mod_write_word(s+BOSS_FINISH_P1_FRAME,psx_mod_read_word(d->frame));
    }
    if(address==0x8002e6a0u){
        const uint32_t state=psx_mod_read_word(d->state),frame=psx_mod_read_word(d->frame);
        if(state==14u&&frame==0u&&psx_mod_read_word(d->gp+0x34cu)==7u){
            if(seat){
                /* Let the actual original shared boss attack advance once,
                 * but its actual personal hit state belongs only to P2. */
                for(unsigned i=0;i<d->count;++i){
                    if(d->bank[i]==d->state)psx_mod_write_word(s+BOSS_BANK+i*4u,state);
                    if(d->bank[i]==d->frame)psx_mod_write_word(s+BOSS_BANK+i*4u,frame);
                }
                psx_mod_write_word(d->state,psx_mod_read_word(s+BOSS_FINISH_P1_STATE));
                psx_mod_write_word(d->frame,psx_mod_read_word(s+BOSS_FINISH_P1_FRAME));
            }
            if(trace())fprintf(stderr,"BTJ_BOSS_FINAL_COMMIT tick=%u seat=%u state=%u frame=%u bossstate=7 p1state=%u p1frame=%u\n",
                tick,seat,state,frame,psx_mod_read_word(d->state),psx_mod_read_word(d->frame));
        }
    }
}
#include "btj_native_boss_aim_contract.h"
static void boss_aim_site(CPUState *cpu,uint32_t address) {
    const uint32_t s=private_storage;
    if(!cpu||!s||native_projection_probe_active||psx_mod_local_view_scope()||!psx_netplay_active()||!psx_mod_read_word(s+BOSS_STEPS))return;
    const unsigned level=psx_mod_read_word(s+P2_CAMPAIGN_LEVEL);
    if(level<13u||level>14u)return;
    const NativeBossMotion *d=&native_boss_motion[level-12u];
    if(d->gp!=cpu->gpr[28])return;
    for(unsigned i=0;i<sizeof native_boss_aim/sizeof native_boss_aim[0];++i){
        const NativeBossAim *a=&native_boss_aim[i];
        if(a->level!=level||a->pc!=address||!identity(a->pc,a->sha))continue;
        const uint32_t bx=cpu->gpr[a->object_x],bz=cpu->gpr[a->object_z];
        const uint32_t p1x=cpu->gpr[a->player_x],p1z=cpu->gpr[a->player_z];
        if(p1x!=psx_mod_read_word(d->position)||p1z!=psx_mod_read_word(d->position+8u))return;
        const uint32_t p2x=boss_bank_word(d,s,d->position),p2z=boss_bank_word(d,s,d->position+8u);
        const uint64_t dist1=boss_distance2(bx,bz,p1x,p1z),dist2=boss_distance2(bx,bz,p2x,p2z);
        unsigned dead=0;
#ifdef BTJ_COOP_EXPERIMENTAL_BOSS_LIFECYCLE
        dead=boss_lifecycle_mask(s);
#endif
        const unsigned seat=!(dead&2u)&&dist2!=UINT64_MAX&&((dead&1u)||dist2<dist1);
        if(seat){cpu->gpr[a->player_x]=p2x;cpu->gpr[a->player_z]=p2z;}
        if(trace())fprintf(stderr,"BTJ_BOSS_AIM level=%u tick=%u source=%08x seat=%u dead=%u object=%d/%d p1=%d/%d p2=%d/%d\n",level,psx_netplay_sim_tick(),a->pc,seat,dead,(int32_t)bx,(int32_t)bz,(int32_t)p1x,(int32_t)p1z,(int32_t)p2x,(int32_t)p2z);
        return;
    }
}
static void boss_result_confirm(CPUState *cpu,uint32_t address);
static void boss_target_site(CPUState *cpu,uint32_t address) {
    const uint32_t s=private_storage;
    if(!cpu||native_projection_probe_active||psx_mod_local_view_scope()||!psx_netplay_active()||!s||
        psx_mod_read_word(s+P2_CAMPAIGN_LEVEL)!=12u||cpu->gpr[28]!=0x8005a268u)return;
    const NativeBossMotion *d=&native_boss_motion[0];
    const NativeBossTargetSite *site=NULL;
    for(unsigned i=0;i<sizeof native_boss_target_sites/sizeof native_boss_target_sites[0];++i)
        if(native_boss_target_sites[i].pc==address){site=&native_boss_target_sites[i];break;}
    if(!site||!identity(site->pc,site->sha))return;
    if(address==0x8001b970u||address==0x8001b8f8u){
#ifdef BTJ_COOP_EXPERIMENTAL_BOSS_LIFECYCLE
        /* The dead canonical seat's original contact-active flag is zero.
         * Admit the original routine only AFTER the living remote seat has
         * reached the actual original chain state. Its native branch owns
         * the shared outcome, not a synthetic level transition. */
        if(boss_lifecycle_mask(s)==1u&&psx_mod_read_word(s+BOSS_CHAIN_READY)==1u&&
           !psx_mod_read_word(s+BOSS_CHAIN_COMMIT)&&psx_mod_read_word(d->gp+0x138u)==5u&&
           psx_mod_read_word(d->state)==13u){
            if(address==0x8001b970u)cpu->gpr[3]=1u;else cpu->gpr[2]=0u;
            if(trace())fprintf(stderr,"BTJ_BOSS_SURVIVOR_CONTACT tick=%u seat=1 source=%08x\n",psx_netplay_sim_tick(),address);
        }
#endif
        return;
    }
    if(address==0x8002203cu){
        /* Source already computed its own P1 distance. No synthetic exit:
         * suppress only admission until P2 has genuinely reached the chain. */
#ifdef BTJ_COOP_EXPERIMENTAL_BOSS_LIFECYCLE
        const unsigned dead=boss_lifecycle_mask(s);
        const unsigned p1=(dead&1u)||cpu->gpr[2]==0u,p2=(dead&2u)||psx_mod_read_word(s+BOSS_CHAIN_READY)==1u;
        if(dead==3u){cpu->gpr[2]=1u;return;}
        if((dead&1u)&&p2)cpu->gpr[2]=0u;
#else
        const unsigned p1=cpu->gpr[2]==0u,p2=psx_mod_read_word(s+BOSS_CHAIN_READY)==1u;
#endif
        if(!p2)cpu->gpr[2]=1u;
        if(trace()&&(p1||p2))fprintf(stderr,"BTJ_BOSS_CHAIN_GATE tick=%u mask=%u admit=%u radius_dist=%u\n",
            psx_netplay_sim_tick(),p1|(p2<<1),p1&&p2,cpu->gpr[19]);
        return;
    }
    if(address==0x800220c8u){
        if(psx_mod_read_word(d->state)==16u&&(psx_mod_read_word(s+BOSS_CHAIN_READY)==1u
#ifdef BTJ_COOP_EXPERIMENTAL_BOSS_LIFECYCLE
           ||(boss_lifecycle_mask(s)&2u)
#endif
           )){
            psx_mod_write_word(s+BOSS_CHAIN_COMMIT,1u);
            if(trace())fprintf(stderr,"BTJ_BOSS_CHAIN_COMMIT tick=%u native_state=16\n",psx_netplay_sim_tick());
        }
        return;
    }
    if(address==0x80030dc0u||address==0x80030ddcu){boss_result_confirm(cpu,address);return;}
    if(!psx_mod_read_word(s+BOSS_STEPS))return;
    if(address>=0x8002e61cu&&address<=0x8002e6a0u){boss_final_site(cpu,address,d,s);return;}
    const uint32_t tick=psx_netplay_sim_tick();
    const uint32_t p1x=psx_mod_read_word(0x8006e404u),p1z=psx_mod_read_word(0x8006e40cu),
      p2x=boss_bank_word(d,s,0x8006e404u),p2z=boss_bank_word(d,s,0x8006e40cu);
    const uint32_t bx=psx_mod_read_word(0x8006d8a4u),bz=psx_mod_read_word(0x8006d8acu);
    const uint64_t dist1=boss_distance2(bx,bz,p1x,p1z),dist2=boss_distance2(bx,bz,p2x,p2z);
    if(address==0x8002b134u){
#ifdef BTJ_COOP_EXPERIMENTAL_BOSS_LIFECYCLE
        const unsigned dead=boss_lifecycle_mask(s);
        const unsigned seat=(dead&2u)?0u:(dead&1u)?1u:(!psx_mod_read_word(s+BOSS_CHAIN_READY)&&dist2<dist1&&dist2!=UINT64_MAX&&dist1!=UINT64_MAX?1u:0u);
#else
        const unsigned seat=!psx_mod_read_word(s+BOSS_CHAIN_READY)&&dist2<dist1&&dist2!=UINT64_MAX&&dist1!=UINT64_MAX?1u:0u;
#endif
        psx_mod_write_word(s+BOSS_TARGET_SEAT,seat);
        psx_mod_write_word(s+BOSS_TARGET_TICK,tick);
    }
    if(psx_mod_read_word(s+BOSS_TARGET_TICK)!=tick)return;
    const unsigned seat=psx_mod_read_word(s+BOSS_TARGET_SEAT);
    const uint32_t tx=boss_bank_word(d,s,d->position),tz=boss_bank_word(d,s,d->position+8u);
    if(seat){
        switch(address){
        case 0x8002b134u:cpu->gpr[2]=p2x;break;
        case 0x8002b150u:cpu->gpr[2]=p2z;break;
        case 0x8002b16cu:case 0x8002cc90u:cpu->gpr[4]=tz;break;
        case 0x8002b178u:case 0x8002cc94u:cpu->gpr[5]=tx;break;
        default:break;
        }
    }
    if(trace()&&address==0x8002b194u)
        fprintf(stderr,"BTJ_BOSS_TARGET tick=%u seat=%u boss=%d/%d p1=%d/%d p2=%d/%d distance=%u angle=%u expected=%llu\n",
          tick,seat,(int32_t)bx,(int32_t)bz,(int32_t)p1x,(int32_t)p1z,(int32_t)p2x,(int32_t)p2z,
          psx_mod_read_word(d->gp+0x7f8u),psx_mod_read_word(d->gp+0x8f8u),(unsigned long long)(seat?dist2:dist1));
    if(trace()&&address==0x8002ccacu)
        fprintf(stderr,"BTJ_BOSS_SECONDARY_TARGET tick=%u seat=%u angle=%u\n",tick,seat,psx_mod_read_word(d->gp+0x90cu));
}
