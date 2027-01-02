/* A projected actor uses the actual original cannon driver and allocator.
 * Accept only the source-selected projectile slot and the source ammo debit.
 * The canonical world still runs collision, projectile travel, hit count and
 * encounter script once. Never copy a projected boss HP or script phase. */
#define KRYLL_P2_AMMO 0x1340u
#define KRYLL_P2_COOLDOWN 0x1344u
#define KRYLL_PICKUP_RULE 0x1348u
#define KRYLL_PICKUP_OLD 0x134cu
#define KRYLL_PICKUP_ACTIVE 0x1350u
_Static_assert(KRYLL_PICKUP_ACTIVE+4u<=ARENA_BYTES,"Kryll personal stock");
#define KRYLL_GP 0x800678f0u
#define KRYLL_AMMO 0x800708a8u
#define KRYLL_COOLDOWN (KRYLL_GP+0x2e8u)
#define KRYLL_GUN_AXIS 0x8006d5f0u
#define KRYLL_PROJECTILES 0x8006bba8u
#define KRYLL_PROJECTILE_BYTES 60u
#define KRYLL_PROJECTILE_COUNT 15u
typedef struct {
    uint32_t ammo_before,ammo_after,axis_before,axis_after,cooldown_before;
    uint32_t slot,old_record[15],new_record[15];
    uint32_t owner_ammo,owner_cooldown,cooldown_after,leave_before,leave_after;
    unsigned active,geometry,shot,valid,p1_mounted,p1_steering;
} NativeKryllGun;
static int kryll_gun_source(void) {
    return identity(0x8001e48cu,"a21ee336c8b5d31688a41658877fe03d460c8798f76bb221ebfe0e4ca8dd9884")&&
        identity(0x8001e554u,"ee715b0d2ba43ef2c0d7679acb708a3da7e9e132f6999871b90dfadd34140c72")&&
        identity(0x8003cb64u,"c5f384159dc6492a4ae1ead95934b035aa4d93ad4a0702ce22ff3bb17da08a16")&&
        identity(0x80036ec8u,"377cc1f4281b8c420e139150d1262320f28b1f2e7649dec486c5515afd008888")&&
        identity(0x8003ccb8u,"eb81baa08ff3b575687e8831518e12f5561eb9cf5a9482b44e80bcf2d7524cf0");
}
static uint32_t kryll_before_word(const uint8_t *image,uint32_t addr) {
    uint32_t v;memcpy(&v,image+(addr&0x1fffffu),4u);return v;
}
static NativeKryllGun kryll_gun_begin(unsigned level,const uint8_t *canonical,uint32_t s,uint32_t p1_input,uint32_t held,uint32_t pressed) {
    NativeKryllGun g={0};
    if(level!=13u)return g;
    const uint32_t mode=psx_mod_read_word(KRYLL_GP+0x370u);
    /* Source entry uses the cannon's native vertices BEFORE it installs
     * type-5 index 9 at the end of its mount animation. Refresh only
     * the stock geometry when the original authored tile/input permits
     * that mount. Do not assign player mode or synthesize the contact. */
    const uint32_t tile=psx_mod_read_word(KRYLL_GP+0x2d4u),options=psx_mod_read_word(KRYLL_GP+0xb0u);
    const int mount_press=(mode==0u||mode==1u)&&ram(options,0x1acu)&&psx_mod_read_word(0x80070dd0u)&&
        !psx_mod_read_word(KRYLL_GP+0x2c0u)&&(pressed&psx_mod_read_half(options+0x1a8u))&&(pressed&0xf000u)&&
        (((tile==0u||tile==0x3fu)&&(held&0x2000u))||((tile==1u||tile==0x40u)&&(held&0x8000u)))&&
        identity(0x8001dc58u,"60ab3750e1a03612bed868be9436c68fbdf6c4cce395149eca15eedf28038f5b")&&
        identity(0x8001dd68u,"ad45d6ba642d248dc9bff308082c3dd6a1459ec0072ff53cf7d3a265183d575f");
    if((mode==7u||mount_press)&&kryll_gun_source()){
        g.geometry=1u;g.axis_before=psx_mod_read_word(KRYLL_GUN_AXIS);
    }
    if(mode!=7u&&mode!=8u)return g;
    const uint32_t p1=kryll_before_word(canonical,KRYLL_GP+0x370u);
    const uint32_t index=psx_mod_read_word(KRYLL_GP+0x2d0u);
    if(index>=psx_mod_read_word(KRYLL_GP+0x178u)||index>=256u||psx_mod_read_byte(0x8006d1b4u+120u*index)!=5u||!kryll_gun_source())return g;
    g.active=g.geometry=1u;g.p1_mounted=p1==7u||p1==8u||p1==9u;
    g.p1_steering=p1==8u&&(p1_input&0xa000u);
    g.owner_ammo=psx_mod_read_word(KRYLL_AMMO);
    g.owner_cooldown=psx_mod_read_word(KRYLL_COOLDOWN);
    g.ammo_before=psx_mod_read_word(s+KRYLL_P2_AMMO);
    g.cooldown_before=psx_mod_read_word(s+KRYLL_P2_COOLDOWN);
    g.axis_before=psx_mod_read_word(KRYLL_GUN_AXIS);
    g.leave_before=psx_mod_read_word(0x80070b28u);
    /* Temporarily bind the original driver to the actual operating seat's
     * stock, so its native fire/cooldown tests remain authoritative. */
    psx_mod_write_word(KRYLL_AMMO,g.ammo_before);
    psx_mod_write_word(KRYLL_COOLDOWN,g.cooldown_before);return g;
}
/* The original single-player world pass culls mechs outside seat 0's
 * region. Reuse its original type-5 model transformation in the isolated
 * P2 scope before the cannon driver consumes its vertices. The projected
 * packet/world updates are discarded; only the validated shot is shared. */
static int kryll_gun_refresh(CPUState *cpu,NativeKryllGun *g,const uint32_t ret,uint64_t *cycles) {
    if(!g->geometry)return 1;
    if(!identity(0x8002ded8u,"a31d9af3ac4f77d6b4ff8efd8128fa3cb6b10fae0ee1f102438fc7ab5dca972c")||
       !identity(0x8001ce08u,"1b916a3e2b83e349c694c315ef5ee85e4a8ba03f16c84400deaa8155c1b89d48"))return 0;
    int charged=0;
    (void)psx_mod_call_guest_uncharged_counted(cpu,0x8002ded8u,ret,0u,0u,0u,0u,1000000u,&charged,cycles);
    const uint32_t model=psx_mod_read_word(0x8006d63cu);
    if(charged||!*cycles||!ram(model,64u))return 0;
    int valid=1;
    for(unsigned i=0;i<3u;++i){
        const int64_t ref=(int32_t)psx_mod_read_word(0x8006d5f0u+i*4u);
        for(unsigned v=0;v<=3u;++v){
            const int64_t x=(int64_t)(int32_t)psx_mod_read_word(model+16u*v+4u*i)+(int32_t)psx_mod_read_word(0x8005f580u+4u*i);
            if(x-ref < -10000 || x-ref > 10000)valid=0;
        }
    }
    /* No projected mech advancement of the shared rail coordinate. */
    psx_mod_write_word(KRYLL_GUN_AXIS,g->axis_before);
    if(trace())fprintf(stderr,"BTJ_KRYLL_GUN_GEOMETRY tick=%u model=%08x cycles=%llu charged=%d valid=%d\n",
       psx_netplay_sim_tick(),model,(unsigned long long)*cycles,charged,valid);
    return valid;
}
static void kryll_gun_capture(NativeKryllGun *g,const uint8_t *projected) {
    if(!g->active)return;
    g->ammo_after=psx_mod_read_word(KRYLL_AMMO);g->axis_after=psx_mod_read_word(KRYLL_GUN_AXIS);
    g->cooldown_after=psx_mod_read_word(KRYLL_COOLDOWN);g->leave_after=psx_mod_read_word(0x80070b28u);
    unsigned changed=0;
    for(unsigned i=0;i<KRYLL_PROJECTILE_COUNT;++i){
        const uint32_t a=KRYLL_PROJECTILES+i*KRYLL_PROJECTILE_BYTES;
        if(!memcmp(projected+(a&0x1fffffu),g_psx_ram+(a&0x1fffffu),KRYLL_PROJECTILE_BYTES))continue;
        ++changed;g->slot=i;
        for(unsigned j=0;j<15u;++j){
            g->old_record[j]=kryll_before_word(projected,a+4u*j);
            g->new_record[j]=psx_mod_read_word(a+4u*j);
        }
    }
    if(!changed&&g->ammo_before==g->ammo_after){g->valid=1u;return;}
    /* Factory source initializes type/status=0, age=100, owner flag=2,
     * and equal current/previous positions. The debit and timer reset are
     * source witnesses; an unrelated dirty projectile cannot pass. */
    for(unsigned i=4u;i<7u;++i)if((int32_t)g->new_record[i]<-100000||(int32_t)g->new_record[i]>100000)return;
    if(changed!=1u||g->ammo_before==0u||g->ammo_after!=g->ammo_before-1u||
       psx_mod_read_word(KRYLL_COOLDOWN)!=0u||g->new_record[0]!=0u||
       g->new_record[1]!=0x00020064u||
       memcmp(g->new_record+4,g->new_record+8,4u*sizeof(uint32_t)))return;
    g->valid=g->shot=1u;
}
static int kryll_gun_commit(const NativeKryllGun *g,uint32_t s) {
    if(!g->active)return 1;
    int ok=g->valid&&psx_mod_read_word(KRYLL_AMMO)==g->owner_ammo&&
        psx_mod_read_word(KRYLL_GUN_AXIS)==g->axis_before&&
        psx_mod_read_word(KRYLL_COOLDOWN)==g->owner_cooldown;
    const uint32_t a=KRYLL_PROJECTILES+g->slot*KRYLL_PROJECTILE_BYTES;
    if(g->shot)for(unsigned j=0;j<15u;++j)if(psx_mod_read_word(a+4u*j)!=g->old_record[j])ok=0;
    if(ok){
        if(!g->p1_steering)psx_mod_write_word(KRYLL_GUN_AXIS,g->axis_after);
        psx_mod_write_word(s+KRYLL_P2_AMMO,g->ammo_after);
        psx_mod_write_word(s+KRYLL_P2_COOLDOWN,g->cooldown_after+1u);
        if(!g->p1_mounted&&g->leave_before==1u&&g->leave_after==0u)psx_mod_write_word(0x80070b28u,0u);
        if(g->shot){
            for(unsigned j=0;j<15u;++j)psx_mod_write_word(a+4u*j,g->new_record[j]);
            /* Seat 0 retains its original stock and timer. */
        }
    }
    if(trace()&&(g->shot||g->axis_before!=g->axis_after||!ok))
        fprintf(stderr,"BTJ_KRYLL_GUN_COMMIT tick=%u ammo=%u/%u axis=%d/%d shot=%u slot=%u ok=%d\n",
            psx_netplay_sim_tick(),g->ammo_before,psx_mod_read_word(s+KRYLL_P2_AMMO),
            (int32_t)g->axis_before,(int32_t)psx_mod_read_word(KRYLL_GUN_AXIS),g->shot,g->slot,ok);
    if(trace()&&g->shot)fprintf(stderr,"BTJ_KRYLL_STOCK tick=%u p1=%u/%u p2=%u/%u\n",psx_netplay_sim_tick(),g->owner_ammo,psx_mod_read_word(KRYLL_AMMO),g->ammo_before,psx_mod_read_word(s+KRYLL_P2_AMMO));
    return ok;
}
#ifdef BTJ_COOP_TEST_KRYLL_GUN_FIXTURE
/* This qualification hook does not fabricate a projectile or a hit. It
 * runs after the original cannon projectile/status/cooldown tests, at
 * the actual source's per-projectile collision loop. Move an already
 * fired projectile to an existing native body joint for a direct
 * representative collision qualification. */
static void kryll_hit_fixture_gate(CPUState *cpu,uint32_t pc){
    const uint32_t s=private_storage;
    if(!cpu||!s||native_projection_probe_active||psx_mod_local_view_scope()||!psx_netplay_active()||
       psx_mod_read_word(s+P2_CAMPAIGN_LEVEL)!=13u||cpu->gpr[28]!=KRYLL_GP||pc!=0x8002d3d4u||
       !identity(pc,"169bcc41effda98448002d0443fc4fb1392cd14724054d082f6f29fb3b0f121b")||
       !identity(0x8002d500u,"d2e22e0c6d1e7579ea7579a1375b8e5b5c90e505a96d04d15c00b3ddcf969cfc"))return;
    PsxNetPad pad;int active=0;
    for(unsigned i=0;i<2;++i)if(psx_netplay_sim_pad(i,&pad)&&((~pad.buttons)&0xffffu)==0x8003u)active=1;
    if(!active)return;
    const uint32_t off=cpu->gpr[17];
    if(off%KRYLL_PROJECTILE_BYTES||off>=KRYLL_PROJECTILE_COUNT*KRYLL_PROJECTILE_BYTES)return;
    const uint32_t shot=KRYLL_PROJECTILES+off,root=psx_mod_read_word(KRYLL_GP+0x6a8u);
    if(psx_mod_read_half(shot)!=0u||psx_mod_read_half(shot+2u)!=0u||
       !(psx_mod_read_half(shot+6u)&2u)||!ram(root,0x38u))return;
    const uint32_t joints=psx_mod_read_word(root+0x34u);
    if(!ram(joints,13u*16u)||!psx_mod_read_word(0x80070c18u))return;
    for(unsigned i=0;i<13u;++i){
        uint32_t v[3];int valid=1;
        for(unsigned k=0;k<3u;++k){
            const int64_t w=(int32_t)psx_mod_read_word(joints+16u*i+4u*k)+(int32_t)psx_mod_read_word(0x8005f580u+4u*k);
            if(w<-100000||w>100000)valid=0;v[k]=(uint32_t)w;
        }
        if(!valid)continue;
        for(unsigned k=0;k<3u;++k)psx_mod_write_word(shot+16u+4u*k,v[k]);
        if(trace())fprintf(stderr,"BTJ_KRYLL_HIT_FIXTURE tick=%u projectile=%u joint=%u target=%d/%d/%d pre_hits=%u\n",psx_netplay_sim_tick(),off/KRYLL_PROJECTILE_BYTES,i,(int32_t)v[0],(int32_t)v[1],(int32_t)v[2],psx_mod_read_word(0x80070b78u));
        return;
    }
}
#endif
