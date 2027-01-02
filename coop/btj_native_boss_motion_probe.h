/* Reuse the stock actor projection and uncharged original-code execution.
 * Explicit diagnostic only. The original controller and actor-motion routine
 * execute with the private body and source-derived movement fields. Main RAM,
 * CPU and scratchpad are restored; no boss/world effects are accepted here. */
#include "btj_native_boss_motion_contract.h"
#define BOSS_BANK 0x1100u
#define BOSS_STEPS 0x11f0u
#define BOSS_LAST 0x11f4u
_Static_assert(BOSS_BANK+60u*4u<=BOSS_STEPS&&BOSS_LAST+4u<=0x1200u,"boss movement bank");
static void boss_motion_probe(CPUState *cpu,const NativeBossController *control) {
    if(native_projection_probe_active||!trace()||!g_psx_ram||g_psx_ram_mask!=0x1fffffu)return;
    const unsigned level=control->level;const uint32_t s=private_storage,tick=psx_netplay_sim_tick();
    /* The first original boss is the runtime qualification target. Other
     * source candidates are intentionally refused until their ownership is proven. */
    if(level!=12u||control->entry!=0x8001c808u)return;
    const NativeBossMotion *d=&native_boss_motion[level-12u];
    if(!identity(d->motion,d->entry_sha)||!identity(d->call,d->call_sha)||d->gp!=control->gp)return;
    const uint32_t p1=psx_mod_read_word(control->root),p2=psx_mod_read_word(s);
    if(!ram(p1,NODE_BYTES)||p2<private_heap||p2>private_end-NODE_BYTES||psx_mod_read_word(control->table)!=p1)return;
    const uint32_t steps=psx_mod_read_word(s+BOSS_STEPS);
    if(steps&&psx_mod_read_word(s+BOSS_LAST)==tick)return;
    PsxNetPad second;if(!psx_netplay_actor_pad_for_port(1,&second))return;
    const uint32_t held=(~second.buttons)&0xffffu,old=psx_mod_read_word(s+P2_HELD);
    /* Start the experimental projection only on an actual P2 direction. The
     * original boss introduction and menu state remain entirely canonical. */
    if(!steps&&!(held&0x00f0u))return;
    const uint32_t bytes=g_psx_ram_mask+1u;
    uint8_t *before=malloc(bytes),*projected=malloc(bytes);
    if(!before||!projected){free(before);free(projected);return;}
    uint32_t ext[ARENA_BYTES/4u],scratch[256],p1table[BODY_PARTS],bank[60],body[1424u/4u];
    const unsigned heap_bytes=private_end-private_heap;
    if(!heap_bytes||heap_bytes>sizeof body){free(before);free(projected);return;}
    memcpy(before,g_psx_ram,bytes);
    for(unsigned i=0;i<ARENA_BYTES/4u;++i)ext[i]=psx_mod_read_word(s+i*4u);
    if(!steps&&!campaign_copy_native_body(control->root,control->table,s)){
        for(unsigned i=0;i<ARENA_BYTES/4u;++i)psx_mod_write_word(s+i*4u,ext[i]);
        free(before);free(projected);return;
    }
    for(unsigned i=0;i<256u;++i)scratch[i]=psx_mod_read_word(0x1f800000u+i*4u);
    for(unsigned i=0;i<BODY_PARTS;++i)p1table[i]=psx_mod_read_word(control->table+i*4u);
    psx_mod_write_word(control->root,p2);
    for(unsigned i=0;i<BODY_PARTS;++i)psx_mod_write_word(control->table+i*4u,psx_mod_read_word(private_table+i*4u));
    for(unsigned off=0;off<0xa00u;off+=4u){
        const uint32_t v=psx_mod_read_word(d->gp+off);
        for(unsigned i=0;i<BODY_PARTS;++i)if(v==p1table[i]){psx_mod_write_word(d->gp+off,psx_mod_read_word(private_table+i*4u));break;}
    }
    if(steps)for(unsigned i=0;i<d->count;++i)psx_mod_write_word(d->bank[i],psx_mod_read_word(s+BOSS_BANK+i*4u));
    const uint32_t x=psx_mod_read_word(p2+24u),z=psx_mod_read_word(p2+32u);
    const uint32_t h=native_mask(held)&0xf0ffu,pr=native_mask(held&~old)&0xf0ffu;
    memcpy(projected,g_psx_ram,bytes);
    probe_saved_cpu=*cpu;probe_blocked_reads=probe_blocked_writes=0;
    probe_private_start=s&0x1fffffffu;probe_private_end=probe_private_start+ARENA_BYTES;
    probe_gpu_start=probe_gpu_end=0;native_projection_probe_active=1;
    cpu->read_word=probe_read_word;cpu->read_half=probe_read_half;cpu->read_byte=probe_read_byte;
    cpu->write_word=probe_write_word;cpu->write_half=probe_write_half;cpu->write_byte=probe_write_byte;
    uint64_t control_cycles=0,motion_cycles=0;int charged1=0,charged2=0;
    (void)psx_mod_call_guest_uncharged_counted(cpu,control->entry,control->ret,h,pr,probe_saved_cpu.gpr[6],probe_saved_cpu.gpr[7],1000000u,&charged1,&control_cycles);
    *cpu=probe_saved_cpu;cpu->read_word=probe_read_word;cpu->read_half=probe_read_half;cpu->read_byte=probe_read_byte;
    cpu->write_word=probe_write_word;cpu->write_half=probe_write_half;cpu->write_byte=probe_write_byte;
    (void)psx_mod_call_guest_uncharged_counted(cpu,d->motion,d->ret,0u,0u,0u,0u,1000000u,&charged2,&motion_cycles);
    const uint32_t nx=psx_mod_read_word(p2+24u),nz=psx_mod_read_word(p2+32u);
    const uint32_t state=psx_mod_read_word(d->state),frame=psx_mod_read_word(d->frame);
    const int root_ok=psx_mod_read_word(control->root)==p2&&psx_mod_read_word(control->table)==p2;
    unsigned old_body_words=0,other_words=0;
    for(uint32_t a=0;a<bytes;a+=4u)if(memcmp(projected+a,g_psx_ram+a,4u)){
        ++other_words;const uint32_t addr=0x80000000u+a;
        for(unsigned j=0;j<BODY_PARTS;++j)if(addr>=p1table[j]&&addr<p1table[j]+NODE_BYTES){++old_body_words;break;}
    }
    for(unsigned i=0;i<d->count;++i)bank[i]=psx_mod_read_word(d->bank[i]);
    for(unsigned i=0;i<heap_bytes/4u;++i)body[i]=psx_mod_read_word(private_heap+i*4u);
    *cpu=probe_saved_cpu;native_projection_probe_active=0;
    for(uint32_t a=0;a<bytes;a+=4u)if(memcmp(before+a,g_psx_ram+a,4u)){uint32_t v;memcpy(&v,before+a,4u);psx_mod_write_word(0x80000000u+a,v);}
    int restored=memcmp(before,g_psx_ram,bytes)==0;
    for(unsigned i=0;i<256u;++i){if(psx_mod_read_word(0x1f800000u+i*4u)!=scratch[i])psx_mod_write_word(0x1f800000u+i*4u,scratch[i]);if(psx_mod_read_word(0x1f800000u+i*4u)!=scratch[i])restored=0;}
    for(unsigned i=0;i<ARENA_BYTES/4u;++i){if(psx_mod_read_word(s+i*4u)!=ext[i])psx_mod_write_word(s+i*4u,ext[i]);if(psx_mod_read_word(s+i*4u)!=ext[i])restored=0;}
    free(before);free(projected);
    const int ok=restored&&root_ok&&!old_body_words&&!charged1&&!charged2&&control_cycles&&motion_cycles&&!probe_blocked_reads&&!probe_blocked_writes;
    fprintf(stderr,"BTJ_BOSS_MOTION_PROBE level=%u tick=%u step=%u input=%04x/%04x state=%u frame=%u position=%d/%d delta=%d/%d restored=%d p1body=%u dirty=%u blocked=%u/%u charged=%d/%d cycles=%llu/%llu valid=%d\n",
      level,tick,steps+1u,h,pr,state,frame,(int32_t)nx,(int32_t)nz,(int32_t)(nx-x),(int32_t)(nz-z),restored,old_body_words,other_words,probe_blocked_reads,probe_blocked_writes,charged1,charged2,(unsigned long long)control_cycles,(unsigned long long)motion_cycles,ok);
    if(!ok)return;
    for(unsigned i=0;i<d->count;++i)psx_mod_write_word(s+BOSS_BANK+i*4u,bank[i]);
    for(unsigned i=0;i<heap_bytes/4u;++i)psx_mod_write_word(private_heap+i*4u,body[i]);
    psx_mod_write_word(s+BOSS_STEPS,steps+1u);psx_mod_write_word(s+BOSS_LAST,tick);psx_mod_write_word(s+P2_HELD,held);
}
