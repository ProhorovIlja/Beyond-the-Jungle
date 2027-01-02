/* Accept only the original Kryll encounter's Fire Djinn contact delta.
 * Its native world/script evaluation remains canonical, once per tick. */
#define KRYLL_ENEMY_BASE 0x8007d7d4u
#define KRYLL_ENEMY_BYTES 92u
#define KRYLL_ENEMY_LIMIT 10u
typedef struct {uint32_t count,active[KRYLL_ENEMY_LIMIT],hits[KRYLL_ENEMY_LIMIT],cool[KRYLL_ENEMY_LIMIT],cool_after[KRYLL_ENEMY_LIMIT];unsigned hit[KRYLL_ENEMY_LIMIT],valid;} NativeKryllContact;
static NativeKryllContact kryll_contact_begin(unsigned level){
    NativeKryllContact c={0};
    if(level!=13u||!identity(0x8002d58cu,"8e2fe782ea5f5d8712e4b753052d2fcbe21c68380e65bc27cf4249f01a06b670")||
       !identity(0x8002d860u,"afceb0e560888b5f2037ce1172df783460fcd1ba500e7dd2303aeaa16687f1ac"))return c;
    c.count=psx_mod_read_word(KRYLL_GP+0x16cu);
    if(c.count>KRYLL_ENEMY_LIMIT){c.count=0;return c;}
    c.valid=1;
    for(unsigned i=0;i<c.count;++i){
        const uint32_t a=KRYLL_ENEMY_BASE+i*KRYLL_ENEMY_BYTES;
        if(psx_mod_read_byte(a)!=0u)continue;
        c.active[i]=psx_mod_read_word(a+0x48u);
        c.hits[i]=psx_mod_read_word(a+0x54u);c.cool[i]=psx_mod_read_half(a+0x58u);
    }
    return c;
}
static void kryll_contact_capture(NativeKryllContact *c){
    if(!c->valid)return;
    for(unsigned i=0;i<c->count;++i){
        if(!c->active[i])continue;
        const uint32_t a=KRYLL_ENEMY_BASE+i*KRYLL_ENEMY_BYTES;
        const uint32_t h=psx_mod_read_word(a+0x54u);c->cool_after[i]=psx_mod_read_half(a+0x58u);
        if(h==c->hits[i])continue;
        if(c->cool[i]||h!=c->hits[i]+1u||psx_mod_read_half(a+0x58u)!=7u){c->valid=0;return;}
        c->hit[i]=1;
    }
}
static int kryll_contact_commit(const NativeKryllContact *c,unsigned source_primary_dead){
    if(!c->valid)return !c->count;
    for(unsigned i=0;i<c->count;++i)if(c->hit[i]){
        const uint32_t a=KRYLL_ENEMY_BASE+i*KRYLL_ENEMY_BYTES;
        if(psx_mod_read_word(a+0x48u)!=c->active[i]||psx_mod_read_word(a+0x54u)!=c->hits[i]||
           psx_mod_read_half(a+0x58u)!=c->cool[i])return 0;
    }
    for(unsigned i=0;i<c->count;++i)if(c->hit[i]){
        const uint32_t a=KRYLL_ENEMY_BASE+i*KRYLL_ENEMY_BYTES;
        psx_mod_write_word(a+0x54u,c->hits[i]+1u);psx_mod_write_half(a+0x58u,7u);
        if(trace())fprintf(stderr,"BTJ_KRYLL_DJINN_HIT tick=%u index=%u hits=%u/%u\n",psx_netplay_sim_tick(),i,c->hits[i],c->hits[i]+1u);
    }
    /* The canonical actor normally owns the source timer decrement. If
     * it is waiting dead, accept the surviving seat's exact source update,
     * without a second enemy/world simulation. */
    if(source_primary_dead)for(unsigned i=0;i<c->count;++i)if(c->active[i]&&!c->hit[i]&&c->cool[i]&&c->cool_after[i]==c->cool[i]-1u){
        const uint32_t a=KRYLL_ENEMY_BASE+i*KRYLL_ENEMY_BYTES;
        if(psx_mod_read_half(a+0x58u)==c->cool[i])psx_mod_write_half(a+0x58u,c->cool_after[i]);
    }
    return 1;
}
#ifdef BTJ_COOP_TEST_KRYLL_GUN_FIXTURE
/* Controlled placement inside the authentic contact routine; the native
 * attack, type, cooldown, distance, hit tally and script all remain original. */
static unsigned kryll_djinn_fixture,kryll_djinn_placed;
static uint32_t kryll_djinn_old[3],kryll_djinn_point,kryll_djinn_point_old[3];
static void kryll_djinn_gate(CPUState *cpu,uint32_t pc){
    if(cpu&&native_projection_probe_active&&kryll_djinn_fixture&&trace())fprintf(stderr,"BTJ_KRYLL_DJINN_GATE tick=%u pc=%08x offset=%u mode=%u stage=%u\n",psx_netplay_sim_tick(),pc,cpu->gpr[16],psx_mod_read_word(KRYLL_GP+0x370u),psx_mod_read_word(0x8006e968u));
    if(!cpu||!native_projection_probe_active||!kryll_djinn_fixture||cpu->gpr[28]!=KRYLL_GP||
       cpu->gpr[16]!=0u||psx_mod_read_word(0x8006e968u)!=0u)return;
    const uint32_t mode=psx_mod_read_word(KRYLL_GP+0x370u);
    const uint32_t src[3]={cpu->gpr[18],cpu->gpr[19],cpu->gpr[17]};
    if(src[0]!=KRYLL_ENEMY_BASE+0x14u||src[1]!=KRYLL_ENEMY_BASE+0x18u||src[2]!=KRYLL_ENEMY_BASE+0x1cu||
       cpu->gpr[22]!=0x8005f580u||cpu->gpr[23]!=0x8005fd80u)return;
    if(mode!=11u&&mode!=14u&&mode!=18u&&mode!=20u)return;
    if(pc==0x8002d74cu&&!kryll_djinn_placed&&identity(pc,"63a774c9119ef4aa81a869b14aa8d67d4dcd5eb61a1c34f0d93360408a53044a")){
        for(unsigned k=0;k<3;++k){kryll_djinn_old[k]=psx_mod_read_word(0x8005fd80u+4u*k);
            psx_mod_write_word(0x8005fd80u+4u*k,psx_mod_read_word(src[k]));}
        kryll_djinn_placed=1;
    }else if(pc==0x8002d7d8u&&kryll_djinn_placed&&identity(pc,"e48601d85ce8581447830950ae71d1d901c5f8423c88ba035f95e46ffbbbd940")){
        const uint32_t node=psx_mod_read_word(0x8007d7c4u);
        if(node<private_heap||node>private_end-NODE_BYTES)return;
        const uint32_t meta=psx_mod_read_word(node+0x48u);
        if(!ram(meta,8u)&&!(meta>=private_heap&&meta<=private_end-8u))return;
        const uint32_t point=psx_mod_read_word(meta+4u);
        if(!ram(point,16u)&&!(point>=private_heap&&point<=private_end-16u))return;
        if(trace())fprintf(stderr,"BTJ_KRYLL_DJINN_POINT tick=%u node=%08x meta=%08x point=%08x xyz=%d/%d/%d\n",psx_netplay_sim_tick(),node,meta,point,(int32_t)psx_mod_read_word(point+4u),(int32_t)psx_mod_read_word(point+8u),(int32_t)psx_mod_read_word(point+12u));
        kryll_djinn_point=point;
        for(unsigned k=0;k<3;++k){
            kryll_djinn_point_old[k]=psx_mod_read_word(point+4u+4u*k);
            psx_mod_write_word(point+4u+4u*k,psx_mod_read_word(src[k])-psx_mod_read_word(0x8005f580u+4u*k));
        }
        if(trace())fprintf(stderr,"BTJ_KRYLL_DJINN_PLACE tick=%u mode=%u\n",psx_netplay_sim_tick(),mode);
    }
}
#endif
