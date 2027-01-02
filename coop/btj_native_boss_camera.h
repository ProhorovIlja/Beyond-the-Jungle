#ifndef BTJ_NATIVE_BOSS_CAMERA_H
#define BTJ_NATIVE_BOSS_CAMERA_H
/* Same original boss camera functions; private state belongs to the same
 * actor snapshot as the original controller. Never advance the canonical
 * camera a second time. These fields are boss-only and do not overlap its
 * personal controller, lifecycle or result banks. */
#define BOSS_CAMERA_VALID 0x1270u
#define BOSS_CAMERA_TICK 0x1274u
#define BOSS_CAMERA_BANK 0x1280u
#define BOSS_CAMERA_FIELDS 48u
_Static_assert(BOSS_CAMERA_BANK+BOSS_CAMERA_FIELDS*4u<=ARENA_BYTES,"boss camera bank");
typedef struct {
    uint32_t level,gp,select,select_return,select2,select2_return,follow,follow_return;
    uint32_t origin,center,angles,distance,target_angles,target_distance,target_pointer,mask1,mask2,count;
    const char *select_sha,*select_call_sha,*select2_sha,*select2_call_sha,*follow_sha,*follow_call_sha;
    uint32_t fields[BOSS_CAMERA_FIELDS];
} NativeBossCamera;
#include "btj_native_boss_camera_contract.h"
static const NativeBossCamera *boss_camera_binding(unsigned level){
    return level>=12u&&level<=14u?&native_boss_cameras[level-12u]:NULL;
}
static int boss_camera_identity(const NativeBossCamera *c) {
    return c&&c->count<=BOSS_CAMERA_FIELDS&&identity(c->select,c->select_sha)&&
        identity(c->select_return-8u,c->select_call_sha)&&identity(c->follow,c->follow_sha)&&
        (c->select2?identity(c->select2,c->select2_sha)&&identity(c->select2_return-8u,c->select2_call_sha)&&
          identity(c->follow_return-8u,c->follow_call_sha):identity(c->follow_return,c->follow_call_sha));
}
static int boss_camera_project(const NativeBossCamera *c,uint32_t s) {
    if(!boss_camera_identity(c))return 0;
    if(psx_mod_read_word(s+BOSS_CAMERA_VALID)==1u)for(unsigned i=0;i<c->count;++i)
        psx_mod_write_word(c->fields[i],psx_mod_read_word(s+BOSS_CAMERA_BANK+4u*i));
    return 1;
}
static void boss_camera_capture(const NativeBossCamera *c,uint32_t bank[BOSS_CAMERA_FIELDS]) {
    for(unsigned i=0;i<c->count;++i)bank[i]=psx_mod_read_word(c->fields[i]);
}
static uint32_t boss_camera_saved(const NativeBossCamera *c,const uint32_t *bank,uint32_t field){
    for(unsigned i=0;i<c->count;++i)if(c->fields[i]==field)return bank[i];
    return 0u;
}
static uint32_t boss_camera_region_word(uint32_t s,unsigned level){
    const NativeBossCamera *c=boss_camera_binding(level);
    if(!c||!psx_mod_read_word(s+BOSS_CAMERA_VALID))return 0xffffffffu;
    const uint32_t addr=c->gp+(level==14u?0x770u:0x880u);
    for(unsigned i=0;i<c->count;++i)if(c->fields[i]==addr)return psx_mod_read_word(s+BOSS_CAMERA_BANK+4u*i);
    return 0xffffffffu;
}
/* Execute the exact original camera-zone selectors and the exact native
 * follow routine, using the already projected source actor. No host math. */
static int boss_camera_native(CPUState *cpu,const NativeBossMotion *d,const NativeBossCamera *c,
                              uint32_t bank[BOSS_CAMERA_FIELDS],uint64_t *cycles) {
    if(!boss_camera_identity(c))return 0;
    CPUState saved=*cpu;
    int charged=0;uint64_t n=0;
    if(c->select2){
        const uint32_t region=psx_mod_call_guest_uncharged_counted(cpu,c->select,c->select_return,d->position,c->mask1,0,0,100000u,&charged,&n);
        if(charged||!n){*cpu=saved;return 0;}*cycles+=n;
        psx_mod_write_word(c->gp+(c->level==13u?0x880u:0x770u),region);
        *cpu=saved;n=0;
        (void)psx_mod_call_guest_uncharged_counted(cpu,c->select2,c->select2_return,d->position,c->mask2,c->gp+(c->level==13u?0x25cu:0x258u),0,100000u,&charged,&n);
        if(charged||!n){*cpu=saved;return 0;}*cycles+=n;
        /* The normal frame also takes the native authored camera override
         * when active. Only the exact original override source is read. */
        const int32_t override=(int32_t)psx_mod_read_word(c->level==13u?0x80070b50u:0x80065c6cu);
        if(override>=0&&override<64)psx_mod_write_word(c->gp+(c->level==13u?0x25cu:0x258u),(uint32_t)override);
        *cpu=saved;n=0;
        (void)psx_mod_call_guest_uncharged_counted(cpu,c->follow,c->follow_return,0,0,0,0,100000u,&charged,&n);
        *cpu=saved;if(charged||!n)return 0;*cycles+=n;
    }else{
        (void)psx_mod_call_guest_uncharged_counted(cpu,c->select,c->select_return,0,0,0,0,100000u,&charged,&n);
        *cpu=saved;if(charged||!n)return 0;*cycles+=n;
        /* Gladiator's original follow is an inline frame span. The existing
         * uncharged guest span runner follows its original trig calls. */
        PsxCycleFreeze freeze;
        if(!psx_cycle_uncharged_begin(&freeze,100000u))return 0;
        const int ran=dirty_ram_run_span(cpu,c->follow,c->follow_return,4096u);
        *cycles+=psx_cycle_uncharged_counted();
        const int uncharged=psx_cycle_uncharged_end(&freeze);
        *cpu=saved;if(!ran||!uncharged)return 0;
    }
    const uint32_t dist=psx_mod_read_word(c->gp+c->distance);
    if(!dist||dist>65535u)return 0;
    for(unsigned i=0;i<3u;++i){const int32_t n=(int32_t)psx_mod_read_word(c->origin+i*4u);if(n<-1000000||n>1000000)return 0;}
    boss_camera_capture(c,bank);
    return 1;
}
#endif
