#include "btj_native_boss_shared_gates_contract.h"
static int kryll_gun_occupied(uint32_t s) {
    const NativeBossMotion *d=&native_boss_motion[1];
    const uint32_t m=boss_bank_word(d,s,KRYLL_GP+0x370u),idx=boss_bank_word(d,s,KRYLL_GP+0x2d0u);
    return (m==7u||m==8u)&&idx<psx_mod_read_word(KRYLL_GP+0x178u)&&idx<256u&&
        psx_mod_read_byte(0x8006d1b4u+120u*idx)==5u;
}
static void boss_shared_gate(CPUState *cpu,uint32_t pc) {
    const uint32_t s=private_storage;
    if(!cpu||!s||native_projection_probe_active||psx_mod_local_view_scope()||!psx_netplay_active()||!psx_mod_read_word(s+BOSS_STEPS))return;
    const unsigned level=psx_mod_read_word(s+P2_CAMPAIGN_LEVEL);
#ifdef BTJ_COOP_EXPERIMENTAL_BOSS_LIFECYCLE
    /* The original Scourge AI has its own scripted Restart Point rules
     * independent of the controller's death-animation retry gate. Feed
     * its original actor-mode operand from the actual surviving seat.
     * Each authored condition, comparison, action and phase stays stock.
     * Both-dead is deliberately NOT redirected. */
    if(level==14u&&cpu->gpr[28]==0x8005c728u&&((pc==native_scourge_world_site.pc&&identity(pc,native_scourge_world_site.sha))||(pc==native_scourge_mechanism_world_site.pc&&identity(pc,native_scourge_mechanism_world_site.sha)))){
        /* The original fatal damage routine clears gp+0x158, which
         * skips the stock shared world/effect/timer update block. Restore
         * only its branch operand while the other seat truly survives;
         * the original primary death contact and animation stay untouched. */
        if(boss_lifecycle_mask(s)==1u&&!cpu->gpr[2]&&!psx_mod_read_word(0x8005c888u)&&!psx_mod_read_word(0x8005ca10u)&&
           (int32_t)psx_mod_read_word(0x8005c9ccu)<=0&&
           boss_bank_word(&native_boss_motion[2],s,0x8005ca88u)!=19u&&psx_mod_read_word(s+P2_HEALTH)>0u){
            cpu->gpr[2]=1u;
            if(trace()&&!(psx_netplay_sim_tick()&31u))fprintf(stderr,"BTJ_BOSS_WORLD_SURVIVOR level=14 tick=%u hits=%u\n",psx_netplay_sim_tick(),psx_mod_read_word(SCOURGE_HITS));
        }
        return;
    }
    /* The original shared boss world update computes actor-to-boss
     * distances and publishes authored global 233 from the primary XYZ.
     * After a primary death, provide the same native subtraction operands
     * from the survivor. Original multiply, shift, global stores, AI and
     * object update are untouched and remain single-copy. */
    if(level==14u&&cpu->gpr[28]==0x8005c728u){
        for(unsigned i=0;i<sizeof native_scourge_distance_sites/sizeof native_scourge_distance_sites[0];++i){
            const NativeBossSharedGate *a=&native_scourge_distance_sites[i];
            if(pc!=a->pc||!identity(pc,a->sha))continue;
            if(boss_lifecycle_mask(s)==1u&&(int32_t)psx_mod_read_word(0x8005c9ccu)<=0&&psx_mod_read_word(s+P2_HEALTH)>0u){
                cpu->gpr[3]=boss_bank_word(&native_boss_motion[2],s,0x80054df0u+a->reg);
                if(trace()&&!(psx_netplay_sim_tick()&31u))fprintf(stderr,"BTJ_SCOURGE_DISTANCE_NATIVE tick=%u axis=%u value=%d\n",psx_netplay_sim_tick(),a->reg,(int32_t)cpu->gpr[3]);
            }
            return;
        }
    }
    if(level==14u&&cpu->gpr[28]==0x8005c728u&&pc==native_scourge_script_site.pc&&identity(pc,native_scourge_script_site.sha)){
        if(boss_lifecycle_mask(s)==1u){
            const uint32_t cond=cpu->gpr[19];
            if(ram(cond,12u)){
                const uint32_t type=psx_mod_read_byte(cond),rhs=psx_mod_read_byte(cond+4u);
                const NativeBossMotion *d=&native_boss_motion[2];
                const uint32_t mode=boss_bank_word(d,s,0x8005ca88u);
                /* These are the stock expression operand types 0..4:
                 * authored region, actor mode, animation frame, HP,
                 * and actor state. Shared variables/objects are untouched. */
                const uint32_t actor[5]={boss_camera_region_word(s,14u),mode,
                    boss_bank_word(d,s,0x8005c9e4u),psx_mod_read_word(s+P2_HEALTH),boss_bank_word(d,s,0x8005c9d8u)};
                if(type<5u&&(type||psx_mod_read_word(s+BOSS_CAMERA_VALID)))cpu->gpr[18]=actor[type];
                if(rhs<5u&&(rhs||psx_mod_read_word(s+BOSS_CAMERA_VALID)))cpu->gpr[17]=actor[rhs];
                /* Original motion publishes Harry's current X as authored
                 * global 239 (source 0x80026598). Its lane-camera comparisons
                 * must use the actual surviving actor, not the dead seat. */
                const uint32_t survivor_x=boss_bank_word(d,s,0x80054df0u);
                if(type==5u&&psx_mod_read_half(cond+2u)==239u)cpu->gpr[18]=survivor_x;
                if(rhs==5u&&psx_mod_read_half(cond+6u)==239u)cpu->gpr[17]=survivor_x;
                if(trace()&&type==1u&&mode!=19u&&psx_mod_read_half(cond+6u)==19u&&psx_mod_read_word(cond+8u)==0u)
                    fprintf(stderr,"BTJ_BOSS_SCRIPT_SURVIVOR level=14 tick=%u source_mode=%u survivor_mode=%u hits=%u\n",psx_netplay_sim_tick(),psx_mod_read_word(0x8005ca88u),mode,psx_mod_read_word(SCOURGE_HITS));
            }
        }
        /* This exact original region-21 rule must not pre-empt the
         * earlier authored End-of-Line rule at Baku frame 215. Two
         * independently controlled actors can hit the narrow region
         * early; retain the genuine region result in canonical rollback
         * state and admit it only after the stock timer action fired. */
        const uint32_t cond=cpu->gpr[19],phase=psx_mod_read_word(0x80063dccu);
        if(phase!=3u||boss_lifecycle_mask(s)==3u)psx_mod_write_word(s+BOSS_CHUTE_EXIT_READY,0u);
        else if(ram(cond,12u)&&psx_mod_read_byte(cond)==0u&&psx_mod_read_byte(cond+4u)==7u&&
                psx_mod_read_half(cond+6u)==21u&&psx_mod_read_word(cond+8u)==0u&&psx_mod_read_word(0x80065dfcu)==1u){
            const int32_t frame=(int32_t)psx_mod_read_word(0x80065f14u);
            if(cpu->gpr[18]==21u&&frame>=0){
                if(!psx_mod_read_word(s+BOSS_CHUTE_EXIT_READY)&&trace())fprintf(stderr,"BTJ_SCOURGE_EXIT_WAIT tick=%u source_frame=%d\n",psx_netplay_sim_tick(),frame);
                psx_mod_write_word(s+BOSS_CHUTE_EXIT_READY,1u);cpu->gpr[18]=0xffffffffu;
            }else if(frame<0&&psx_mod_read_word(s+BOSS_CHUTE_EXIT_READY)){
                cpu->gpr[18]=21u;
                if(trace())fprintf(stderr,"BTJ_SCOURGE_EXIT_ADMIT tick=%u source_frame=%d\n",psx_netplay_sim_tick(),frame);
            }
        }
        return;
    }
#endif
    if(level!=13u||cpu->gpr[28]!=KRYLL_GP)return;
    for(unsigned i=0;i<sizeof native_kryll_script_sites/sizeof native_kryll_script_sites[0];++i){
        const NativeBossSharedGate *a=&native_kryll_script_sites[i];
        if(a->pc!=pc||!identity(pc,a->sha))continue;
        const uint32_t rule=cpu->gpr[22];
        if(!ram(rule,4u))return;
        if(pc==0x8003ab74u){
            const uint32_t cond=cpu->gpr[19];
            if(!ram(cond,20u))return;
            const uint32_t type=psx_mod_read_word(cond),param=psx_mod_read_word(cond+4),
                rhs=psx_mod_read_word(cond+8),constant=psx_mod_read_word(cond+12),op=psx_mod_read_word(cond+16);
            const NativeBossMotion *d=&native_boss_motion[1];
#ifdef BTJ_COOP_EXPERIMENTAL_BOSS_LIFECYCLE
            if(boss_lifecycle_mask(s)==1u){
                const uint32_t mode=boss_bank_word(d,s,KRYLL_GP+0x370u);
                if(type==1u)cpu->gpr[18]=mode;
                if(rhs==1u)cpu->gpr[17]=mode;
            }
#endif
            /* Exact authored P-up L/R equality: the original contact
             * identifies either pickup, and its original shared script
             * grants stock once. P1 retains its reserve on a P2 pickup. */
            if(type==4u&&rhs==11u&&(constant==7u||constant==8u)&&op==0u&&cpu->gpr[18]!=constant&&
               boss_bank_word(d,s,KRYLL_GP+0x2b4u)==constant){
                cpu->gpr[18]=constant;psx_mod_write_word(s+KRYLL_PICKUP_RULE,rule);
                if(trace())fprintf(stderr,"BTJ_KRYLL_PICKUP_SOURCE tick=%u seat=1 index=%u\n",psx_netplay_sim_tick(),constant);
            }
            if(type==1u&&rhs==11u&&constant==8u&&(psx_mod_read_word(0x80070dd0u)||psx_mod_read_word(0x8006e968u)>0u)&&kryll_gun_occupied(s)&&boss_bank_word(d,s,KRYLL_GP+0x370u)==8u)cpu->gpr[18]=8u;
            /* The shared encounter sees remaining charges of either
             * operator, while each native fire retains its personal stock. */
            if(type==5u&&param==200u&&(psx_mod_read_word(0x80070dd0u)||psx_mod_read_word(0x8006e968u)>0u)&&kryll_gun_occupied(s)){
                const uint32_t p2=psx_mod_read_word(s+KRYLL_P2_AMMO);
                if(psx_mod_read_word(KRYLL_GP+0x370u)!=8u||cpu->gpr[18]<p2)cpu->gpr[18]=p2;
            }
        }else if(pc==0x8003ac20u){
            if(psx_mod_read_word(s+KRYLL_PICKUP_RULE)==rule){
                psx_mod_write_word(s+KRYLL_PICKUP_OLD,psx_mod_read_word(KRYLL_AMMO));
                psx_mod_write_word(s+KRYLL_PICKUP_ACTIVE,1u);
            }
        }else if(psx_mod_read_word(s+KRYLL_PICKUP_ACTIVE)){
            const uint32_t stock=psx_mod_read_word(KRYLL_AMMO),p1=psx_mod_read_word(s+KRYLL_PICKUP_OLD);
            if(stock==5u){psx_mod_write_word(s+KRYLL_P2_AMMO,stock);psx_mod_write_word(KRYLL_AMMO,p1);
                if(trace())fprintf(stderr,"BTJ_KRYLL_PICKUP_COMMIT tick=%u seat=1 p1=%u p2=%u\n",psx_netplay_sim_tick(),p1,stock);}
            psx_mod_write_word(s+KRYLL_PICKUP_ACTIVE,0u);psx_mod_write_word(s+KRYLL_PICKUP_RULE,0u);
        }
        return;
    }
}
