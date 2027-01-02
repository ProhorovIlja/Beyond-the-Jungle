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
#endif
static void boss_controller_entry(CPUState *cpu,uint32_t addr) {
    if(native_projection_probe_active)return;
    const NativeBossController *d=boss_controller(cpu,addr,0);if(!d)return;
#ifdef BTJ_COOP_TEST_BOSS_MOTION
    boss_motion_probe(cpu,d);
#endif
    if(!trace())return;
    const uint32_t root=psx_mod_read_word(d->root);
    if(!ram(root,NODE_BYTES))return;
    fprintf(stderr,"BTJ_BOSS_NATIVE_ENTRY level=%u tick=%u entry=%08x args=%08x/%08x/%08x/%08x root=%08x xyz=%d/%d/%d\n",
        d->level,psx_netplay_sim_tick(),d->entry,cpu->gpr[4],cpu->gpr[5],cpu->gpr[6],cpu->gpr[7],root,
        (int32_t)psx_mod_read_word(root+24u),(int32_t)psx_mod_read_word(root+28u),(int32_t)psx_mod_read_word(root+32u));
}
static void boss_controller_return(CPUState *cpu,uint32_t addr) {
    if(native_projection_probe_active)return;
    const NativeBossController *d=boss_controller(cpu,addr,1);if(!d||!trace())return;
    const uint32_t root=psx_mod_read_word(d->root);
    if(!ram(root,NODE_BYTES))return;
    fprintf(stderr,"BTJ_BOSS_NATIVE_RETURN level=%u tick=%u entry=%08x xyz=%d/%d/%d\n",
        d->level,psx_netplay_sim_tick(),d->entry,(int32_t)psx_mod_read_word(root+24u),
        (int32_t)psx_mod_read_word(root+28u),(int32_t)psx_mod_read_word(root+32u));
}
