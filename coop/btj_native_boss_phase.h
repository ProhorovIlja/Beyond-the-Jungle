/* A source-witnessed P2 crank action advances the one original world.
 * Execute its original phase routine once in canonical state. The original
 * actor-local fields, stack and CPU are protected by the same native scope.
 * Refuse speculative phase changes or a simultaneous P1 action at that crank. */
#include "btj_native_boss_phase_contract.h"
static int boss_commit_phase(CPUState *cpu,const NativeBossController *control,
        const NativeBossMotion *d,uint32_t phase,uint32_t code,uint32_t last,
        uint32_t tx,uint32_t tz) {
    if(phase<1u||phase>4u||psx_mod_read_word(d->gp+0x138u)!=phase)return 0;
    const NativeBossPhase *p=&native_boss_phases[phase-1u];
    if(p->phase!=phase||p->tile_x!=tx||p->tile_z!=tz||!identity(p->entry,p->entry_sha)||!identity(p->call,p->call_sha))return 0;
    const uint32_t conf=psx_mod_read_word(d->gp+0xcu);
    if(!ram(conf,0x1acu))return 0;
    /* If both hold the original action in the same source tile, let the
     * canonical P1 contact path run normally. No second shared transition. */
    if((cpu->gpr[4]&psx_mod_read_half(conf+0x1aau))&&
       psx_mod_read_word(d->gp+0x790u)==tx&&psx_mod_read_word(d->gp+0x794u)==tz)return 0;
    const uint32_t bytes=g_psx_ram_mask+1u,sp=cpu->gpr[29];
    if(!ram(sp,0x100u)||sp<0x80004000u)return 0;
    uint8_t *before=malloc(bytes);if(!before)return 0;
    memcpy(before,g_psx_ram,bytes);
    uint32_t scratch[256],local[60],ext[ARENA_BYTES/4u],nodes[BODY_PARTS],p1body[BODY_PARTS][NODE_BYTES/4u];
    for(unsigned i=0;i<256u;++i)scratch[i]=psx_mod_read_word(0x1f800000u+i*4u);
    for(unsigned i=0;i<ARENA_BYTES/4u;++i)ext[i]=psx_mod_read_word(private_storage+i*4u);
    for(unsigned i=0;i<d->count;++i)local[i]=psx_mod_read_word(d->bank[i]);
    const uint32_t root=psx_mod_read_word(control->root),action=psx_mod_read_word(d->gp+0x300u);
    for(unsigned i=0;i<BODY_PARTS;++i){
        nodes[i]=psx_mod_read_word(control->table+i*4u);
        if(!ram(nodes[i],NODE_BYTES)){free(before);return 0;}
        for(unsigned j=0;j<NODE_BYTES/4u;++j)p1body[i][j]=psx_mod_read_word(nodes[i]+j*4u);
    }
    const uint32_t p1hp=psx_mod_read_word(d->gp+0x294u),p1x=psx_mod_read_word(root+24u),p1z=psx_mod_read_word(root+32u);
    /* Source first branch stores phase code before its native helper, the
     * other branches after it; original fourth branch writes last beforehand. */
    if(phase==1u)psx_mod_write_word(d->gp+0x13cu,code);
    if(phase==4u)psx_mod_write_word(d->gp+0x194u,last);
    probe_saved_cpu=*cpu;probe_blocked_reads=probe_blocked_writes=0;
    probe_private_start=private_storage&0x1fffffffu;probe_private_end=probe_private_start+ARENA_BYTES;
    probe_gpu_start=probe_gpu_end=0;
    native_projection_probe_active=1;
    cpu->read_word=probe_read_word;cpu->read_half=probe_read_half;cpu->read_byte=probe_read_byte;
    cpu->write_word=probe_write_word;cpu->write_half=probe_write_half;cpu->write_byte=probe_write_byte;
    uint64_t cycles=0;int charged=0;
    (void)psx_mod_call_guest_uncharged_counted(cpu,p->entry,p->ret,0u,0u,0u,0u,1000000u,&charged,&cycles);
    if(phase!=1u)psx_mod_write_word(d->gp+0x13cu,code);
    *cpu=probe_saved_cpu;native_projection_probe_active=0;
    const uint32_t after=psx_mod_read_word(d->gp+0x138u),world_count=psx_mod_read_word(d->gp+0x168u);
    const int root_ok=psx_mod_read_word(control->root)==root;
    int body_ok=root_ok;
    for(unsigned i=0;i<BODY_PARTS;++i){
        if(psx_mod_read_word(control->table+i*4u)!=nodes[i])body_ok=0;
        for(unsigned j=0;j<NODE_BYTES/4u;++j)
            if(psx_mod_read_word(nodes[i]+j*4u)!=p1body[i][j])body_ok=0;
    }
    /* Restore only real personal state and temporary guest stack/scratch.
     * All other actual native shared writes remain canonical on success. */
    for(unsigned i=0;i<d->count;++i)psx_mod_write_word(d->bank[i],local[i]);
    psx_mod_write_word(d->gp+0x300u,action);
    const uint32_t low=(sp-0x4000u)&0x1fffffu,high=(sp+0x100u)&0x1fffffu;
    for(uint32_t a=low;a<high;a+=4u)if(memcmp(before+a,g_psx_ram+a,4u)){
        uint32_t v;memcpy(&v,before+a,4u);psx_mod_write_word(0x80000000u+a,v);
    }
    for(unsigned i=0;i<256u;++i)if(psx_mod_read_word(0x1f800000u+i*4u)!=scratch[i])psx_mod_write_word(0x1f800000u+i*4u,scratch[i]);
    int personal=body_ok&&psx_mod_read_word(d->gp+0x294u)==p1hp;
    for(unsigned i=0;i<d->count;++i)if(psx_mod_read_word(d->bank[i])!=local[i])personal=0;
    for(unsigned i=0;i<ARENA_BYTES/4u;++i)if(psx_mod_read_word(private_storage+i*4u)!=ext[i]){
        psx_mod_write_word(private_storage+i*4u,ext[i]);personal=0;
    }
    const int ok=after==phase+1u&&world_count==phase&&personal&&!charged&&cycles&&!probe_blocked_reads&&!probe_blocked_writes;
    if(!ok)for(uint32_t a=0;a<bytes;a+=4u)if(memcmp(before+a,g_psx_ram+a,4u)){
        uint32_t v;memcpy(&v,before+a,4u);psx_mod_write_word(0x80000000u+a,v);
    }
    free(before);
    if(trace())fprintf(stderr,"BTJ_BOSS_VALVE_COMMIT tick=%u phase=%u/%u valve_count=%u p1hp=%u/%u p1=%d/%d/%d/%d body=%d blocked=%u/%u charged=%d cycles=%llu ok=%d\n",
       psx_netplay_sim_tick(),phase,psx_mod_read_word(d->gp+0x138u),psx_mod_read_word(d->gp+0x168u),p1hp,psx_mod_read_word(d->gp+0x294u),
       (int32_t)p1x,(int32_t)p1z,(int32_t)psx_mod_read_word(root+24u),(int32_t)psx_mod_read_word(root+32u),body_ok,
       probe_blocked_reads,probe_blocked_writes,charged,(unsigned long long)cycles,ok);
    return ok;
}
