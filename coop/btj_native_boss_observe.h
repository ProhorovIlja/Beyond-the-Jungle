/* Development-only exact source observations at the native controller edges.
 * The canonical world still executes its original routine once. */
#include "btj_native_boss_controller_contract.h"
#define NATIVE_BOSS_CONTROLLER_COUNT (sizeof native_boss_controllers/sizeof native_boss_controllers[0])
static const NativeBossController *boss_controller(CPUState *cpu,uint32_t addr,int returning) {
    if(!cpu||!psx_netplay_active()||!private_table||!private_storage)return NULL;
    const unsigned level=psx_mod_read_word(private_storage+P2_CAMPAIGN_LEVEL);
    for(unsigned i=0;i<NATIVE_BOSS_CONTROLLER_COUNT;++i){
        const NativeBossController *d=&native_boss_controllers[i];
        if(level==d->level&&cpu->gpr[28]==d->gp&&addr==(returning?d->ret:d->entry)&&
           (returning||cpu->gpr[31]==d->ret)&&identity(d->entry,d->entry_sha)&&identity(d->call,d->call_sha))return d;
    }
    return NULL;
}
#ifdef BTJ_COOP_TEST_BOSS_MOTION
#include "btj_native_boss_motion_probe.h"
#include "btj_native_boss_target.h"
#include "btj_native_boss_shared_gates.h"
#endif
static void boss_controller_entry(CPUState *cpu,uint32_t addr) {
    if(native_projection_probe_active||psx_mod_local_view_scope())return;
    const NativeBossController *d=boss_controller(cpu,addr,0);if(!d)return;
#ifdef BTJ_COOP_TEST_BOSS_MOTION
#ifdef BTJ_COOP_TEST_BOSS_VALVE
    /* Separate controlled QA chord: actual original source coordinate only. */
    PsxNetPad fixture_p1;
    if(d->level==12u&&!psx_mod_read_word(private_storage+BOSS_CHAIN_COMMIT)&&psx_mod_read_word(d->gp+0x138u)==5u&&
       psx_netplay_sim_pad(0,&fixture_p1)&&((~fixture_p1.buttons)&0xffffu)==6u){
        const uint32_t root=psx_mod_read_word(d->root),x=psx_mod_read_word(0x800609d4u),z=psx_mod_read_word(0x800609dcu);
        if(ram(root,NODE_BYTES)){
            psx_mod_write_word(0x80051d04u,x);psx_mod_write_word(0x80051d0cu,z);
            psx_mod_write_word(root+24u,x);psx_mod_write_word(root+32u,z);
            psx_mod_write_word(d->gp+0x278u,0);psx_mod_write_word(d->gp+0x27cu,0);
            cpu->gpr[4]=cpu->gpr[5]=0u;
            if(trace())fprintf(stderr,"BTJ_BOSS_CHAIN_PLACE tick=%u seat=0 xyz=%d/%d\n",psx_netplay_sim_tick(),(int32_t)x,(int32_t)z);
        }
    }
#endif
#ifdef BTJ_COOP_EXPERIMENTAL_BOSS_LIFECYCLE
    boss_lifecycle_pre(d);
    /* Native cinematic state may briefly move the original primary body
     * during a section transition. A latched dead seat must still not
     * supply gameplay input, even if the stock animation mode changes.
     * Permit the stock pause control and shared victory confirmation. */
    if(d->level>=13u&&boss_lifecycle_mask(private_storage)==1u){
        const unsigned menu=psx_mod_read_word(d->gp+(d->level==13u?0x1b0u:0x160u))||
                            psx_mod_read_word(d->gp+(d->level==13u?0x19cu:0x164u));
        if(!menu){cpu->gpr[4]&=0x800u;cpu->gpr[5]&=0x800u;}
    }
#ifdef BTJ_COOP_TEST_BOSS_LIFECYCLE_FIXTURE
    PsxNetPad fixture_damage;
    if(psx_mod_read_word(private_storage+BOSS_STEPS)&&psx_netplay_sim_pad(0,&fixture_damage)&&((~fixture_damage.buttons)&0xffffu)==BOSS_DAMAGE_QA_CHORD){
        if(boss_lifecycle_fixture_damage(cpu,boss_lifecycle(d->level),d->ret,0u))boss_lifecycle_pre(d);
        cpu->gpr[4]=cpu->gpr[5]=0u;
    }
#endif
#endif
#ifdef BTJ_COOP_TEST_KRYLL_GUN_FIXTURE
    PsxNetPad fixture_gun;
    if(d->level==13u&&psx_mod_read_word(private_storage+KRYLL_P2_AMMO)>0u&&
       psx_netplay_sim_pad(0,&fixture_gun)&&((~fixture_gun.buttons)&0xffffu)==3u&&psx_mod_read_word(KRYLL_GP+0x370u)!=8u){
        const unsigned n=psx_mod_read_word(KRYLL_GP+0x178u);
        if(n<=256u)for(unsigned i=0;i<n;++i){
            const uint32_t obj=0x8006d1b4u+120u*i;if(psx_mod_read_byte(obj)!=5u)continue;
            const uint32_t root=psx_mod_read_word(d->root);
            if(!ram(root,NODE_BYTES))break;
            psx_mod_write_word(KRYLL_GP+0x370u,8u);psx_mod_write_word(KRYLL_GP+0x2b8u,0x30u);
            psx_mod_write_word(KRYLL_GP+0x2bcu,0u);psx_mod_write_word(KRYLL_GP+0x2d0u,i);
            psx_mod_write_word(KRYLL_GP+0x2ccu,0xffffffffu);
            for(unsigned k=0;k<3u;++k){const uint32_t v=psx_mod_read_word(obj+4u+k*4u);psx_mod_write_word(0x8005fd80u+k*4u,v);psx_mod_write_word(root+24u+k*4u,v);}
            cpu->gpr[4]=cpu->gpr[5]=0u;
            if(trace())fprintf(stderr,"BTJ_KRYLL_DUAL_FIXTURE tick=%u index=%u p1=%u p2=%u\n",psx_netplay_sim_tick(),i,psx_mod_read_word(KRYLL_AMMO),psx_mod_read_word(private_storage+KRYLL_P2_AMMO));
            break;
        }
    }
#endif
    boss_motion_probe(cpu,d);
    if(d->level==14u&&psx_mod_read_word(private_storage+BOSS_STEPS)){
        scourge_chute_enter(psx_mod_read_word(d->root),0u);
        scourge_section_attach(psx_mod_read_word(d->root),0u);
    }
#endif
    if(!trace())return;
    const uint32_t root=psx_mod_read_word(d->root);
    if(!ram(root,NODE_BYTES))return;
    fprintf(stderr,"BTJ_BOSS_NATIVE_ENTRY level=%u tick=%u entry=%08x args=%08x/%08x/%08x/%08x root=%08x xyz=%d/%d/%d\n",
        d->level,psx_netplay_sim_tick(),d->entry,cpu->gpr[4],cpu->gpr[5],cpu->gpr[6],cpu->gpr[7],root,
        (int32_t)psx_mod_read_word(root+24u),(int32_t)psx_mod_read_word(root+28u),(int32_t)psx_mod_read_word(root+32u));
}
static void boss_controller_return(CPUState *cpu,uint32_t addr) {
    if(native_projection_probe_active||psx_mod_local_view_scope())return;
    const NativeBossController *d=boss_controller(cpu,addr,1);if(!d||!trace())return;
    const uint32_t root=psx_mod_read_word(d->root);
    if(!ram(root,NODE_BYTES))return;
    fprintf(stderr,"BTJ_BOSS_NATIVE_RETURN level=%u tick=%u entry=%08x xyz=%d/%d/%d\n",
        d->level,psx_netplay_sim_tick(),d->entry,(int32_t)psx_mod_read_word(root+24u),
        (int32_t)psx_mod_read_word(root+28u),(int32_t)psx_mod_read_word(root+32u));
}
