/* Native source death/animation gates shared by the three boss profiles.
 * Personal waiting state lives in canonical mod memory (stock snapshots).
 * Original source retry stays the sole handler when BOTH seats are dead. */
#ifndef BTJ_NATIVE_BOSS_LIFECYCLE_H
#define BTJ_NATIVE_BOSS_LIFECYCLE_H
#include "btj_native_boss_lifecycle_contract.h"
#define BOSS_DEAD_MASK 0x1260u
#define BOSS_RETRY_PENDING 0x1264u
#define BOSS_RETRY_GENERATION 0x1268u
_Static_assert(BOSS_RETRY_GENERATION+4u<=ARENA_BYTES,"boss lifecycle arena");
static const NativeBossLifecycle *boss_lifecycle(unsigned level) {
    return level>=12u&&level<=14u?&native_boss_lifecycle[level-12u]:NULL;
}
static int boss_lifecycle_fatal(const NativeBossLifecycle *d,int32_t hp,uint32_t mode) {
    return d&&mode==d->fatal&&(d->level==14u?hp<=0:hp<0);
}
static unsigned boss_lifecycle_mask(uint32_t s) {return s?psx_mod_read_word(s+BOSS_DEAD_MASK)&3u:0u;}
static void boss_lifecycle_mark(const NativeBossLifecycle *d,unsigned seat,int32_t hp,uint32_t mode) {
    const uint32_t s=private_storage;
    if(!s||seat>1u||!boss_lifecycle_fatal(d,hp,mode)||!psx_mod_read_word(s+BOSS_STEPS))return;
    const unsigned prior=boss_lifecycle_mask(s),mask=prior|(1u<<seat);
    if(mask==prior)return;
    psx_mod_write_word(s+BOSS_DEAD_MASK,mask);
    if(trace())fprintf(stderr,"BTJ_BOSS_NATIVE_DEAD level=%u tick=%u seat=%u hp=%d mode=%u mask=%u\n",d->level,psx_netplay_sim_tick(),seat,hp,mode,mask);
}
static void boss_lifecycle_pre(const NativeBossController *control) {
    const NativeBossLifecycle *d=boss_lifecycle(control->level);const uint32_t s=private_storage;
    static const uint32_t primary[]={0x8001c808u,0x8001da5cu,0x8001c85cu};
    if(!d||control->entry!=primary[d->level-12u])return;
    if(!d||!s||!identity(d->gate,d->gate_sha)||!identity(d->damage,d->damage_sha)||!identity(d->retry,d->retry_sha))return;
    const int32_t hp=(int32_t)psx_mod_read_word(d->hp);const unsigned mode=psx_mod_read_word(d->mode);
    if(boss_lifecycle_mask(s)==3u&&psx_mod_read_word(s+BOSS_RETRY_PENDING)&&mode!=d->fatal&&
       (d->level==14u?hp>0:hp>=0)){
        /* The native retry already restored the original player state. The
         * existing actor factory/body projection reseeds P2 from that state.
         * Never reset the survivor's shared world for a one-seat death. */
        psx_mod_write_word(s+BOSS_DEAD_MASK,0u);psx_mod_write_word(s+BOSS_RETRY_PENDING,0u);
        psx_mod_write_word(s+BOSS_RETRY_GENERATION,psx_mod_read_word(s+BOSS_RETRY_GENERATION)+1u);
        psx_mod_write_word(s+BOSS_STEPS,0u);psx_mod_write_word(s+BOSS_LAST,0u);
        psx_mod_write_word(s+BOSS_CHAIN_READY,0u);psx_mod_write_word(s+BOSS_CHAIN_COMMIT,0u);
        psx_mod_write_word(s+BOSS_CHUTE_EXIT_READY,0u);
        if(d->level==13u){
            psx_mod_write_word(s+KRYLL_P2_AMMO,0u);psx_mod_write_word(s+KRYLL_P2_COOLDOWN,0u);
            psx_mod_write_word(s+KRYLL_PICKUP_RULE,0u);psx_mod_write_word(s+KRYLL_PICKUP_ACTIVE,0u);
        }
        psx_mod_write_word(s+BOSS_FINISH_VALID,0u);psx_mod_write_word(s+BOSS_CAMERA_VALID,0u);psx_mod_write_word(s+P2_READY,0u);psx_mod_write_word(s+P2_HELD,0u);
        if(trace())fprintf(stderr,"BTJ_BOSS_NATIVE_RETRY_DONE level=%u tick=%u native_hp=%d mode=%u generation=%u\n",d->level,psx_netplay_sim_tick(),hp,mode,psx_mod_read_word(s+BOSS_RETRY_GENERATION));
    }else boss_lifecycle_mark(d,0u,hp,mode);
}
static void boss_lifecycle_gate(CPUState *cpu,uint32_t address) {
    const uint32_t s=private_storage;
    if(!cpu||!s||!psx_netplay_active()||native_projection_probe_active||!psx_mod_read_word(s+BOSS_STEPS))return;
    const NativeBossLifecycle *d=boss_lifecycle(psx_mod_read_word(s+P2_CAMPAIGN_LEVEL));
    if(!d||d->gp!=cpu->gpr[28]||address!=d->gate||!identity(d->gate,d->gate_sha)||!identity(d->retry,d->retry_sha)||
       !boss_lifecycle_fatal(d,(int32_t)psx_mod_read_word(d->hp),psx_mod_read_word(d->mode)))return;
    boss_lifecycle_mark(d,0u,(int32_t)psx_mod_read_word(d->hp),psx_mod_read_word(d->mode));
    if(cpu->gpr[d->cond_reg])return; /* original animation not completed */
    const unsigned mask=boss_lifecycle_mask(s);
    if(mask==3u){
        if(!psx_mod_read_word(s+BOSS_RETRY_PENDING)&&trace())fprintf(stderr,"BTJ_BOSS_NATIVE_RETRY_ADMIT level=%u tick=%u mask=3\n",d->level,psx_netplay_sim_tick());
        psx_mod_write_word(s+BOSS_RETRY_PENDING,1u);return;
    }
    if(mask!=1u)return;
    const uint32_t frames=cpu->gpr[d->len_reg];if(!frames||frames>65535u)return;
    /* Original SLT failed because the native death animation reached its
     * length. Hold its actual last valid frame and take the source branch
     * that does not retry the shared arena. */
    psx_mod_write_word(d->frame,frames-1u);cpu->gpr[d->cond_reg]=1u;
    if(trace())fprintf(stderr,"BTJ_BOSS_NATIVE_WAIT level=%u tick=%u seat=0 mask=1 frame=%u\n",d->level,psx_netplay_sim_tick(),frames-1u);
}
#ifdef BTJ_COOP_TEST_BOSS_LIFECYCLE_FIXTURE
#ifdef BTJ_COOP_TEST_BOSS_SURVIVOR_FIXTURE
#define BOSS_DAMAGE_QA_CHORD 9u
#else
#define BOSS_DAMAGE_QA_CHORD 5u
#endif
/* Controlled QA only: inject fatal DAMAGE through the original exact source
 * routine using a reserved pad chord. No health/mode writes or fake death.
 * This is not a substitute for validating real combat hit paths. */
static int boss_lifecycle_fixture_damage(CPUState *cpu,const NativeBossLifecycle *d,uint32_t ra,unsigned seat) {
    if(!cpu||!d||!identity(d->damage,d->damage_sha)||boss_lifecycle_mask(private_storage)&(1u<<seat))return 0;
    const int32_t hp=(int32_t)psx_mod_read_word(d->hp);if(hp<0||hp>255)return 0;
    int charged=0;uint64_t cyc=0;
    (void)psx_mod_call_guest_uncharged_counted(cpu,d->damage,ra,(unsigned)hp+1u,0,0,0,100000u,&charged,&cyc);
    if(trace())fprintf(stderr,"BTJ_BOSS_QA_DAMAGE level=%u tick=%u seat=%u source=%08x hp=%d/%d mode=%u cycles=%llu\n",d->level,psx_netplay_sim_tick(),seat,d->damage,hp,(int32_t)psx_mod_read_word(d->hp),psx_mod_read_word(d->mode),(unsigned long long)cyc);
    return !charged&&cyc&&boss_lifecycle_fatal(d,(int32_t)psx_mod_read_word(d->hp),psx_mod_read_word(d->mode));
}
#endif
#endif
