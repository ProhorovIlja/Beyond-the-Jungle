/* Developer harness of the actual title hook using locally owned Level 01 EXE
 * and HARRY.PFT bytes only. No copyrighted input bytes are part of this test.
 * Stubs are a memory boundary, not a PS1 emulator or gameplay proof. */
#include <assert.h>
#include "btj_native_ingress.c"

static uint8_t ram_image[0x200000], expansion[ARENA_BYTES], dma_arena[GPU_BLOCK*GPU_BLOCKS];
static unsigned allocation_count, call_count, private_ok, pose_calls, pose_ok, pose_changed, motion_calls, dma_allocs, draw_calls;
static int corrupt_draw;
static unsigned ground_calls,pause_edges,attr_calls;
static uint32_t steep_attr_from=UINT32_MAX,steep_attr_until=UINT32_MAX;
static int mock_air_route;
static int corrupt_ground;
static uint32_t steep_from=UINT32_MAX;
static int32_t mock_ground_offset=256;
static uint32_t respawn_x,respawn_z,respawn_region;
static int mock_respawn_ground;
static int online=0;
static uint32_t sim_tick=10;
static uint16_t buttons=0xbfff;
static PSXModActivationCallback reset_cb;
static PSXModFunctionEntryCallback ctor_cb, update_cb, pose_cb, draw_cb, pickup_begin_cb, pickup_end_cb;
static PSXModFunctionEntryCallback attack_gate_cb,attack_compare_cb,kill_store_cb,damage_gate_cb,p1_death_cb;
static PSXModFunctionEntryCallback region_compare_cb,target_distance_cb,charge_x_cb,charge_y_cb,charge_z_cb;
static PSXModFunctionEntryCallback trap_cb;
static PSXModFunctionEntryCallback fatal_cb[4];
static PSXModFunctionEntryCallback remote_begin_cb,remote_end_cb;
static PSXModFunctionEntryCallback mech_begin_cb,mech_end_cb,mech_aux1_cb,mech_aux2_cb,mech_range_cb,mech_tail_cb;
static PSXModFunctionEntryCallback move_sweep_cb,move_pose_cb,move_tail_cb,move_sweep_tail_cb;
static PSXModFunctionEntryCallback swept_pose_cb,swept_old_cb,swept_new_cb,swept_contact_cb;
static PSXModFunctionEntryCallback dual_swept_cb;
static const PSXModNetplayProfile *profile;
static unsigned ctor_count, update_count, p2_count, pressed_count, rejects;
static unsigned registration;

int psx_mod_register_activation_plugin(const char *id, PSXModActivationCallback cb) {
    assert(!strcmp(id,ID) && cb);++registration;return 1;
}
int psx_mod_register_session_reset_plugin(const char *id,PSXModActivationCallback cb){
    assert(!strcmp(id,ID)&&cb);reset_cb=cb;++registration;return 1;
}
uint32_t psx_netplay_sim_tick(void){return sim_tick;}
int psx_game_register_netplay_function_entry(uint32_t address, PSXModFunctionEntryCallback cb) {
    if(address==OBJECT_CTOR) ctor_cb=cb;
    else if(address==ACTOR_UPDATE) update_cb=cb;
    else if(address==POSE_APPLY) pose_cb=cb;
    else if(address==BODY_DRAW)draw_cb=cb;
    else if(address==PICKUP_NATIVE_BEGIN)pickup_begin_cb=cb;
    else if(address==PICKUP_NATIVE_END)pickup_end_cb=cb;
    else return 0;
    ++registration;return 1;
}
int psx_game_register_netplay_instruction(uint32_t address,uint32_t expected,PSXModFunctionEntryCallback cb) {
    if(address==ENEMY_ATTACK_GATE&&expected==0x14620008u)attack_gate_cb=cb;
    else if(address==ENEMY_ATTACK_COMPARE&&expected==0x0050102au)attack_compare_cb=cb;
    else if(address==ENEMY_KILL_STORE&&expected==0xa4620000u)kill_store_cb=cb;
    else if(address==ENEMY_DAMAGE_GATE&&expected==0x8faa0038u)damage_gate_cb=cb;
    else if(address==ENEMY_REGION_COMPARE&&expected==0x0062182au)region_compare_cb=cb;
    else if(address==ENEMY_TARGET_DISTANCE&&expected==0x8c830018u)target_distance_cb=cb;
    else if(address==ENEMY_CHARGE_X&&expected==0x8ca30018u)charge_x_cb=cb;
    else if(address==ENEMY_CHARGE_Y&&expected==0x00641823u)charge_y_cb=cb;
    else if(address==ENEMY_CHARGE_Z&&expected==0xa4430000u)charge_z_cb=cb;
    else if(address==TRAP_POLYGON_GATE&&expected==0x1fc00009u)trap_cb=cb;
    else if(address==FATAL_GATE_0&&expected==0x1fc0000bu)fatal_cb[0]=cb;
    else if(address==FATAL_GATE_1&&expected==0x1fc0000bu)fatal_cb[1]=cb;
    else if(address==FATAL_GATE_2&&expected==0x1fc0000bu)fatal_cb[2]=cb;
    else if(address==FATAL_GATE_3&&expected==0x1fc0000bu)fatal_cb[3]=cb;
    else if(address==REMOTE_REGION_BEGIN&&expected==0x9384021du)remote_begin_cb=cb;
    else if(address==REMOTE_REGION_END&&expected==0x8f8205dcu)remote_end_cb=cb;
    else if(address==REMOTE_MECH_BEGIN&&expected==0x9382021du)mech_begin_cb=cb;
    else if(address==REMOTE_MECH_END&&expected==0x8f8301d0u)mech_end_cb=cb;
    else if(address==REMOTE_MECH_AUX1&&expected==0x27bdfd10u)mech_aux1_cb=cb;
    else if(address==REMOTE_MECH_AUX2&&expected==0x27bdfd38u)mech_aux2_cb=cb;
    else if(address==REMOTE_MECH_RANGE&&expected==0x00a8282au)mech_range_cb=cb;
    else if(address==REMOTE_MECH_FATAL_TAIL&&expected==0x14400022u)mech_tail_cb=cb;
    else if(address==REMOTE_MOVE_SWEPT_GATE&&expected==0x10400138u)move_sweep_cb=cb;
    else if(address==REMOTE_MOVE_POSE_GATE&&expected==0x10620514u)move_pose_cb=cb;
    else if(address==REMOTE_MOVE_TAIL&&expected==0x10430043u)move_tail_cb=cb;
    else if(address==REMOTE_MOVE_SWEPT_TAIL&&expected==0x104b0044u)move_sweep_tail_cb=cb;
    else if(address==SWEEP_POSE_GATE&&expected==0x104b0134u)swept_pose_cb=cb;
    else if(address==SWEEP_OLD_GATE&&expected==0x0c0182cbu)swept_old_cb=cb;
    else if(address==SWEEP_NEW_GATE&&expected==0x0c0182cbu)swept_new_cb=cb;
    else if(address==SWEEP_CONTACT_GATE&&expected==0x04410048u)swept_contact_cb=cb;
    else if(address==SWEEP_DUAL_DECISION&&expected==0x03d21026u)dual_swept_cb=cb;
    else if(address==P1_DEATH_GATE&&expected==0x10400065u)p1_death_cb=cb;
    else return 0;
    ++registration;return cb!=NULL;
}
int psx_mod_register_netplay_profile(const PSXModNetplayProfile *p) {
    profile=p;++registration;return 1;
}
uint8_t psx_mod_read_byte(uint32_t a) {
    if(a>=0x9f000000u && a<0x9f000000u+ARENA_BYTES)return expansion[a-0x9f000000u];
    if(a>=GPU_BASE_MIN&&a<GPU_BASE_MIN+sizeof dma_arena)return dma_arena[a-GPU_BASE_MIN];
    assert(a>=0x80000000u && a<0x80200000u);
    return ram_image[a-0x80000000u];
}
uint32_t psx_mod_read_word(uint32_t a) {
    uint32_t v=0;
    for(unsigned i=0;i<4;i++)v|=(uint32_t)psx_mod_read_byte(a+i)<<(8*i);
    return v;
}
int psx_netplay_actor_pad_for_port(int port,PsxNetPad *out) {
    assert(port==1 && out);
    if(!online)return 0;
    *out=(PsxNetPad){buttons,0x80,0x80,0x80,0x80,0,1};return 1;
}
void psx_mod_counter_add(const char *name,uint32_t d) {
    if(!strcmp(name,"btj.ingress.harry_constructor"))ctor_count+=d;
    else if(!strcmp(name,"btj.ingress.harry_update"))update_count+=d;
    else if(!strcmp(name,"btj.ingress.p2_actor_row"))p2_count+=d;
    else if(!strcmp(name,"btj.ingress.p2_actor_pressed"))pressed_count+=d;
    else if(!strcmp(name,"btj.ingress.p2_native_ctor_ok"))private_ok+=d;
    else if(!strcmp(name,"btj.ingress.p2_pose_isolated"))pose_ok+=d;
    else if(!strcmp(name,"btj.ingress.p2_pose_changed"))pose_changed+=d;
    else if(!strcmp(name,"btj.ingress.shared_pause_edge"))pause_edges+=d;
    else if(strstr(name,"reject")) rejects+=d;
}
static void put(uint32_t addr,uint32_t v) {
    uint8_t *dest;
    if(addr>=0x9f000000u && addr<=0x9f000000u+ARENA_BYTES-4u)dest=expansion+addr-0x9f000000u;
    else if(addr>=GPU_BASE_MIN&&addr<=GPU_BASE_MIN+sizeof dma_arena-4u)dest=dma_arena+addr-GPU_BASE_MIN;
    else {assert(addr>=0x80000000 && addr<=0x801ffffc);dest=ram_image+addr-0x80000000u;}
    for(unsigned i=0;i<4;i++)dest[i]=(uint8_t)(v>>(i*8));
}
int psx_netplay_active(void){return online;}
void psx_mod_write_word(uint32_t addr,uint32_t v){put(addr,v);}
void psx_mod_write_byte(uint32_t addr,uint8_t v){
    uint32_t shift=(addr&3u)*8u,base=addr&~3u;
    put(base,(psx_mod_read_word(base)&~(0xffu<<shift))|((uint32_t)v<<shift));
}
uint32_t psx_mod_alloc_guest_memory(uint32_t size,uint32_t alignment){
    assert(size==ARENA_BYTES && alignment==16);++allocation_count;return 0x9f000000u;
}
uint32_t psx_mod_alloc_gpu_dma_memory(uint32_t size,uint32_t alignment){
    assert(size==sizeof dma_arena&&alignment==16);++dma_allocs;return GPU_BASE_MIN;
}
uint32_t psx_mod_call_guest_uncharged(CPUState *c,uint32_t fn,uint32_t ra,
                          uint32_t a0,uint32_t a1,uint32_t a2,uint32_t a3,
                          uint32_t budget,int *charged) {
    if(fn==GROUND_HEIGHT) {
        ++ground_calls;
        if(mock_respawn_ground) {
            assert(ra==0x80032e98u&&a0==respawn_region&&a1==respawn_x&&a2==respawn_z&&a3==0);
            *charged=0;return 0x1000u;
        }
        assert(ra==0x80032e98u&&a0==28u&&a1>=0x5000u&&a1<0x5800u&&a2==0x6000u&&a3==0);
        assert(budget==200000u);
        c->gte_data[0]=0x12345678u;c->gte_ctrl[7]=0x2468u;
        if(corrupt_ground)put(GP+0x154u,psx_mod_read_word(GP+0x154u)+1);
        *charged=0;return 0x1000u+(a1-0x5000u)/4u+(a1>=steep_from?(uint32_t)mock_ground_offset:0u);
    }
    if(fn==GROUND_ATTRIBUTE) {
        ++attr_calls;
        assert(ra==0x80032e98u&&a0==28u&&a1>=0x5000u&&a1<0x5800u&&a2==0x6000u&&a3==0);
        assert(budget==200000u);c->gte_data[0]=0x1234;c->gte_ctrl[7]=0x2468;
        *charged=0;return a1>=steep_attr_from&&a1<steep_attr_until?(uint32_t)(int32_t)-3000:(uint32_t)(int32_t)-4096;
    }
    if(fn==P2_NATIVE_SIN||fn==P2_NATIVE_COS) {
        assert(ra==0x80032e98u&&a0<=0xfffu&&a1==0&&a2==0&&a3==0);
        *charged=0;return fn==P2_NATIVE_SIN?4096u:0;
    }
    if(fn==BODY_DRAW) {
        ++draw_calls;assert(ra==DRAW_CALL+8&&a0==psx_mod_read_word(private_storage)&&a1==DRAW_MATRIX&&a2==DRAW_OT_BASE);
        assert(a3==0x1000u-(psx_mod_read_word(private_storage+P2_HEADING)&0xfffu)&&budget==2000000u);
        assert(psx_mod_read_word(c->gpr[29]+16u)==private_storage+P2_OUTPUT_OFFSET);
        assert(psx_mod_read_word(a0+0x1cu)==
          psx_mod_read_word(private_storage+P2_VERTICAL_BASE)+psx_mod_read_word(private_storage+P2_ANIM_Y)-psx_mod_read_word(0x80073948u));
        assert(psx_mod_read_word(a0+0x1cu)!=psx_mod_read_word(0x800a001cu));
        const uint32_t base=psx_mod_read_word(GP+0x7dcu);
        assert(base==GPU_BASE_MIN);
        const uint32_t old=psx_mod_read_word(a2+4u);
        put(base,0x09000000u|(corrupt_draw?0x008f0000u:(old&0xffffffu)));
        for(unsigned j=4;j<40;j+=4)put(base+j,0x12345678u);
        put(a2+4u,(old&0xff000000u)|(base&0xffffffu));
        put(GP+0x7dcu,base+40);put(GP+0x48cu,0x1234);
        put(private_storage+P2_OUTPUT_OFFSET,0x01000000u);
        c->gte_data[0]=0x12345678u;*charged=0;return 1;
    }
    if(fn==POSE_APPLY) {
        assert(a0==0x9f000010u && a3==0);
        const uint32_t node=psx_mod_read_word(a0);
        if(ra==0x8001f5ecu) {
            ++pose_calls;assert(a1==0x80119000u);put(node+0x10,0x1234);
        } else {
            ++motion_calls;assert(ra==0x80032e98u);
            if(a1>=0x8011a000u) {
                unsigned state=(a1-0x8011a000u)/0x100u;
                unsigned index=((a1-0x8011a000u)%0x100u)/8u;
                assert(action_clip_length(state)&&index<action_clip_length(state));
                put(node+0x10,a2);*charged=0;
                if(state==P2_JUMP_STAND||state==P2_JUMP_FORWARD){
                    if(state==P2_JUMP_FORWARD&&mock_air_route)put(node+0x18u,psx_mod_read_word(node+0x18u)+90u);
                    return (uint32_t)(-400-(int)index*50);
                }
                if(is_fall(state))return (uint32_t)-420;
                return (uint32_t)-383;
            }
            assert(a1==0x80119100u||a1==0x80119108u||a1==0x80119200u||a1==0x80119208u);
            if(a1>=0x80119200u) {put(node+0x18,psx_mod_read_word(node+0x18)+100u);}
            put(node+0x10,a2);
        }
        *charged=0;return ra==0x80032e98u?0xfffffff0u:0;
    }
    ++call_count;assert(fn==OBJECT_CTOR && ra==0x8001f1b0u && a3==0 && budget==200000u);
    assert(a0==0x9f000000u && a1==a0+4u && a2==a0+16u);
    assert(psx_mod_read_word(a1)==0x80118000u);
    const uint32_t heap=psx_mod_read_word(GP);
    assert(heap==a0+128u && psx_mod_read_word(GP+4u)==heap);
    const uint32_t count=psx_mod_read_word(c->gpr[29]+16u);
    assert(count==a0+8u);
    /* Mock the native call's contract, not its implementation or behavior.
     * Each resulting node points into the separate private arena. */
    for(unsigned i=0;i<15;++i){put(a2+4*i,heap+i*0x4c);put(heap+i*0x4c,i);}
    put(a0,heap);put(count,15);put(GP+4u,heap+1424);*charged=0;return 1;
}
static size_t read_file(const char *path,uint8_t *dest,size_t cap,size_t skip) {
    FILE *f=fopen(path,"rb");assert(f);
    assert(!fseek(f,(long)skip,SEEK_SET));
    size_t n=fread(dest,1,cap,f);
    assert(feof(f));fclose(f);return n;
}
int main(int argc,char **argv) {
    if(argc!=5&&argc!=6&&argc!=7&&argc!=8){fprintf(stderr,"usage: %s <owned Level01 EXE> <owned HARRY.PFT> <owned POWERUP.BIN> <owned MECHANIC.BIN> [owned GROUND.BIN [owned MONSTER.BIN [owned CAMERA.BIN]]]\n",argv[0]);return 2;}
    assert(registration==41 && ctor_cb && update_cb && pose_cb && draw_cb && pickup_begin_cb && pickup_end_cb && attack_gate_cb && attack_compare_cb && kill_store_cb && damage_gate_cb && p1_death_cb && region_compare_cb && target_distance_cb && charge_x_cb && charge_y_cb && charge_z_cb && trap_cb && fatal_cb[0] && fatal_cb[1] && fatal_cb[2] && fatal_cb[3] && remote_begin_cb && remote_end_cb && mech_begin_cb && mech_end_cb && mech_aux1_cb && mech_aux2_cb && mech_range_cb && mech_tail_cb && move_sweep_cb && move_pose_cb && move_tail_cb && move_sweep_tail_cb && swept_pose_cb && swept_old_cb && swept_new_cb && swept_contact_cb && dual_swept_cb && reset_cb && profile);
    assert(profile->min_players==2 && profile->max_players==2);
    assert(!profile->rollback_supported && !profile->savestates_supported && profile->state_digest);
    assert(!strcmp(profile->compatibility_id,"btj-native-coop-context-v45"));
    reset_cb();assert(profile->state_digest()==0);
    /* Actual immutable original overlay and template; synthetic actor pointers. */
    assert(read_file(argv[1],ram_image+0x18000,0x70000,2048)==0x64800);
    assert(read_file(argv[2],ram_image+0x118000,2048,0)==1132);
    assert(identity(OBJECT_CTOR,ctor_sha) && identity(ACTOR_UPDATE,update_sha));
    assert(p2_history_identity());
    assert(native_forward_steer_identity()&&native_idle_variants_identity()&&native_forward_landing_identity()&&native_walk_drop_identity());
    int32_t entry=0;
    assert(psx_mod_read_byte(0x800739bcu+P2_DIRECTION_STATE)==2u);
    assert(!platform_walk_drop_start(P2_DIRECTION_STATE,2,32,288,&entry));
    assert(platform_walk_drop_start(P2_DIRECTION_STATE,2,32,289,&entry)&&entry==37);
    assert(!platform_walk_drop_start(P2_DIRECTION_STATE,0,32,289,&entry));
    assert(fall_motion_applies(1,1,0)&&!fall_motion_applies(1,0,1)&&fall_motion_applies(0,0,1));
    assert(!fall_motion_applies(0,0,0));
    assert(native_idle_variant(0)&&native_idle_variant(3)&&!native_idle_variant(1)&&!native_idle_variant(49));
    ram_image[0x226bcu]^=1u;assert(!p2_history_identity());ram_image[0x226bcu]^=1u;
    assert(p2_history_identity());
    CPUState cpu={0};cpu.gpr[28]=GP;
    cpu.gpr[4]=ROOT_SLOT;cpu.gpr[5]=0x801ffc00;cpu.gpr[6]=0x800c6874;cpu.gpr[29]=0x801ffd00;
    put(cpu.gpr[5],0x80118000);put(cpu.gpr[29]+16,0x8007c2b4);
    put(ROOT_SLOT,0x800a0000);put(0x800a0018,0x5000);put(0x800a0020,0x6000);
    uint8_t before[32],after[32];psx_sha256_compute(ram_image,sizeof ram_image,before);
    ctor_cb(&cpu,OBJECT_CTOR);online=1;update_cb(&cpu,ACTOR_UPDATE);online=0;
    assert(ctor_count==1 && update_count==1 && p2_count==1 && pressed_count==1 && rejects==0);
    psx_sha256_compute(ram_image,sizeof ram_image,after);assert(!memcmp(before,after,32));
    cpu.gpr[28]=0;update_cb(&cpu,ACTOR_UPDATE);assert(rejects==1 && update_count==1);
    cpu.gpr[28]=GP;ram_image[UPDATE_CALL-0x80000000]^=1;
    update_cb(&cpu,ACTOR_UPDATE);assert(rejects==2 && update_count==1);
    ram_image[UPDATE_CALL-0x80000000]^=1;
    put(ROOT_SLOT,0x1f801040);update_cb(&cpu,ACTOR_UPDATE);assert(rejects==3 && update_count==1);
    printf("BTJ native hook verified: owned overlay anchors, ctor/update, raw P2 row, no guest writes, three guard rejections\n");
    /* Offline without explicit opt-in stays untouched. Then qualify the
     * isolated call in offline dev mode, using a mocked guest call. */
    put(ROOT_SLOT,0x800a0000);put(GP,0x80090000);put(GP+4,0x80091000);
    cpu.gpr[31]=0x8001f1b0;put(cpu.gpr[29]+16,0x8007c2b4);
    unsetenv("BTJ_COOP_ALLOCATE_P2");online=0;
    ctor_cb(&cpu,OBJECT_CTOR);assert(call_count==0 && allocation_count==0);
    setenv("BTJ_COOP_ALLOCATE_P2","1",1);psx_sha256_compute(ram_image,sizeof ram_image,before);
    ctor_cb(&cpu,OBJECT_CTOR);
    psx_sha256_compute(ram_image,sizeof ram_image,after);
    assert(call_count==1 && allocation_count==1 && private_ok==1);
    assert(!memcmp(before,after,32));
    ctor_cb(&cpu,OBJECT_CTOR);assert(call_count==1); /* bounded one-shot */
    puts("BTJ private offline allocation boundary verified (mocked guest call): original memory restored, separate table, opt-in only");
    /* Actual frame routine and initialization-call bytes, synthetic frame and
     * independent tree pointers. A stub stands in for original pose execution. */
    assert(identity(POSE_APPLY,pose_sha) && identity(0x8001f5d4u,pose_init_sha));
    for(unsigned i=0;i<BODY_PARTS;i++){put(P1_TABLE+4*i,0x800a0000+i*NODE_BYTES);put(0x800a0000+i*NODE_BYTES,i);}
    cpu.gpr[4]=P1_TABLE;cpu.gpr[5]=0x80119000;cpu.gpr[6]=0;cpu.gpr[7]=0;cpu.gpr[31]=0x8001f5ec;
    put(0x80119000,1);put(0x80119004,0x80119008);
    put(0x80119008,0);put(0x8011900c,0x7fff0000);
    pose_cb(&cpu,POSE_APPLY);assert(pose_calls==0 && rejects==4);
    put(0x8011900c,0);online=1;
    pose_cb(&cpu,POSE_APPLY);assert(pose_calls==0);
    online=0;psx_sha256_compute(ram_image,sizeof ram_image,before);
    pose_cb(&cpu,POSE_APPLY);psx_sha256_compute(ram_image,sizeof ram_image,after);
    assert(pose_calls==1 && pose_ok==1 && pose_changed==1 && !memcmp(before,after,32));
    pose_cb(&cpu,POSE_APPLY);assert(pose_calls==1);
    puts("BTJ private pose boundary verified (mocked guest call): independent table, P1 unchanged, invalid index rejected, offline only");
    /* Fresh deterministic online session; environmental opt-in is absent.
     * Reset hook retires host mirrors while framework resets arena memory. */
    reset_cb();memset(expansion,0,sizeof expansion);assert(profile->state_digest()==0);
    unsetenv("BTJ_COOP_ALLOCATE_P2");online=1;sim_tick=10;
    cpu.gpr[4]=ROOT_SLOT;cpu.gpr[5]=0x801ffc00;cpu.gpr[6]=P1_TABLE;cpu.gpr[7]=0;cpu.gpr[31]=0x8001f1b0;
    psx_sha256_compute(ram_image,sizeof ram_image,before);
    ctor_cb(&cpu,OBJECT_CTOR);
    psx_sha256_compute(ram_image,sizeof ram_image,after);
    assert(call_count==2 && allocation_count==2 && private_ok==2 && !memcmp(before,after,32));
    const uint32_t first=profile->state_digest();assert(first!=0 && generation==1);
    ctor_cb(&cpu,OBJECT_CTOR);assert(call_count==2 && profile->state_digest()==first);
    buttons=0xbfff;update_cb(&cpu,ACTOR_UPDATE);
    assert(psx_mod_read_word(private_storage+P2_HELD)==0x4000 && psx_mod_read_word(private_storage+P2_PRESSED)==0x4000);
    const uint32_t press=profile->state_digest();assert(press!=first);
    buttons=0xffff;update_cb(&cpu,ACTOR_UPDATE);assert(profile->state_digest()==press); /* same tick */
    ++sim_tick;update_cb(&cpu,ACTOR_UPDATE);
    assert(psx_mod_read_word(private_storage+P2_HELD)==0 && psx_mod_read_word(private_storage+P2_PRESSED)==0);
    assert(profile->state_digest()!=press);
    ++sim_tick;buttons=0xdfff;update_cb(&cpu,ACTOR_UPDATE);
    assert(psx_mod_read_word(private_storage+P2_HELD)==0x2000 && psx_mod_read_word(private_storage+P2_PRESSED)==0x2000);
    ++sim_tick;update_cb(&cpu,ACTOR_UPDATE);
    assert(psx_mod_read_word(private_storage+P2_HELD)==0x2000 && psx_mod_read_word(private_storage+P2_PRESSED)==0);
    /* Actual native pause consumer's reviewed branch conditions. Mock the
     * surrounding guest, test the actual bridge only (not the game toggle). */
    cpu.gpr[31]=UPDATE_CALL+8u;
    put(GP+0x108u,NATIVE_START);put(GP+0x258u,UINT32_MAX);
    put(GP+0x704u,0x20u);buttons=0xfff7u;++sim_tick;update_cb(&cpu,ACTOR_UPDATE);
    assert(psx_mod_read_word(GP+0x704u)==0x820u&&pause_edges==1);
    put(GP+0x704u,0x20u);update_cb(&cpu,ACTOR_UPDATE);
    assert(psx_mod_read_word(GP+0x704u)==0x20u&&pause_edges==1);
    ++sim_tick;update_cb(&cpu,ACTOR_UPDATE);assert(pause_edges==1);
    buttons=0xffffu;++sim_tick;update_cb(&cpu,ACTOR_UPDATE);
    put(GP+0x704u,NATIVE_START);buttons=0xfff7u;++sim_tick;update_cb(&cpu,ACTOR_UPDATE);
    assert(psx_mod_read_word(GP+0x704u)==NATIVE_START&&pause_edges==2);
    buttons=0xffffu;++sim_tick;update_cb(&cpu,ACTOR_UPDATE);
    put(GP+0x258u,1u);put(GP+0x704u,0);buttons=0xfff7u;++sim_tick;update_cb(&cpu,ACTOR_UPDATE);
    assert(psx_mod_read_word(GP+0x704u)==0&&pause_edges==2);
    put(GP+0x258u,UINT32_MAX);buttons=0xffffu;++sim_tick;update_cb(&cpu,ACTOR_UPDATE);
    put(GP+0x108u,0x400u);buttons=0xfff7u;++sim_tick;update_cb(&cpu,ACTOR_UPDATE);assert(pause_edges==2);
    put(GP+0x108u,NATIVE_START);buttons=0xffffu;++sim_tick;update_cb(&cpu,ACTOR_UPDATE);
    cpu.gpr[31]=0;buttons=0xfff7u;++sim_tick;update_cb(&cpu,ACTOR_UPDATE);assert(pause_edges==2);
    cpu.gpr[31]=0x8001f1b0u;
    puts("BTJ native pause-edge bridge verified: P2 press/release, held, same tick, simultaneous Starts, non-gameplay and call-site guards");
    /* Later recognized construction reuses the same arena, clears input and
     * advances generation; no allocation leak on Level 01 reload. */
    ++sim_tick;ctor_cb(&cpu,OBJECT_CTOR);
    assert(call_count==3 && allocation_count==2 && generation==2);
    assert(psx_mod_read_word(private_storage+P2_HELD)==0 && psx_mod_read_word(private_storage+P2_TICK)==UINT32_MAX);
    reset_cb();memset(expansion,0,sizeof expansion);assert(profile->state_digest()==0);
    sim_tick=10;setenv("BTJ_COOP_ALLOCATE_P2","1",1); /* different local setting */
    ctor_cb(&cpu,OBJECT_CTOR);
    assert(call_count==4 && allocation_count==3 && profile->state_digest()==first);
    reset_cb();assert(profile->state_digest()==0);
    puts("BTJ online actor boundary verified (mocked guest call): deterministic creation, tick edges, state digest, arena reuse and reset");
    assert(native_mask(0x1010u)==0x1010u && native_mask(0x2040u)==0x4020u && native_mask(0x0080u)==0x8000u);
    uint32_t angle=0;
    assert(native_heading(0x1000,0x380,&angle)&&angle==0xb80);
    assert(native_heading(0x8000,0x380,&angle)&&angle==0xf80);
    assert(native_heading(0x3000,0x380,&angle)&&angle==0x980);
    assert(!native_heading(0x5000,0x380,&angle));
    assert(movement_camera_yaw(3072,1024,1,3)==1024);
    assert(movement_camera_yaw(3072,1024,1,7)==3072);
    assert(movement_camera_yaw(3072,1024,0,3)==3072);
    assert(identity(0x80032e80u,pose_update_sha));
    /* Synthetic original-frame descriptors at runtime addresses; the mock
     * only proves the call routing and bounding, not native motion. */
    reset_cb();memset(expansion,0,sizeof expansion);sim_tick=10;online=1;
    put(ROOT_SLOT,0x800a0000);put(0x800a0018,0x5000);put(0x800a0020,0x6000);
    cpu.gpr[4]=ROOT_SLOT;cpu.gpr[5]=0x801ffc00;cpu.gpr[6]=P1_TABLE;cpu.gpr[7]=0;cpu.gpr[31]=0x8001f1b0;
    ctor_cb(&cpu,OBJECT_CTOR);
    put(ANIM_LENGTH_TABLE,2);put(ANIM_LENGTH_TABLE+8*4,2);
    put(ANIM_FRAME_TABLE,0x80119100);put(ANIM_FRAME_TABLE+8*4,0x80119200);
    for(unsigned i=0;i<2;++i){
        put(0x80119100+8*i,1);put(0x80119104+8*i,0x80119300);
        put(0x80119200+8*i,1);put(0x80119204+8*i,0x80119300);
    }
    put(0x80119300,0);put(0x80119304,0);
    put(GP+0x804,1);put(GP+0x740,0x380);
    assert(identity(GROUND_HEIGHT,ground_height_sha)&&identity(GROUND_TRIANGLE_TEST,ground_triangle_sha)&&identity(0x80033508u,ground_caller_sha));
    uint32_t region=0;unsigned tx=0,tz=0;
    assert(terrain_region(0x5000,0x6000,&region,&tx,&tz)&&region==28&&tx==4&&tz==8);
    assert(!terrain_region(49152,0,&region,&tx,&tz)&&!terrain_region((uint32_t)-49153,0,&region,&tx,&tz));
    const uint32_t a=GROUND_VERTICES+28u*GROUND_REGION_STRIDE+(8u*17u+4u)*8u;
    put(a,0);put(a+4,0);put(a+8,1024);put(a+12,0);
    put(a+136,0);put(a+140,1024);put(a+144,1024);put(a+148,1024);
    put(a+16,2048);put(a+20,0);put(a+152,2048);put(a+156,1024);
    /* Both diagonal orientations, then a degenerate cell. */
    const uint32_t tile=GROUND_FLAGS+28u*256u+4u*16u+8u;
    put(tile,0x80);assert(terrain_tile_safe(0x5000,0x6000,&region));
    put(tile,0);assert(terrain_tile_safe(0x5000,0x6000,&region));
    put(a+144,0);put(a+148,1024);assert(!terrain_tile_safe(0x5000,0x6000,&region));
    put(a+144,1024);assert(terrain_tile_safe(0x5000,0x6000,&region));
    cpu.gpr[4]=P1_TABLE;cpu.gpr[5]=0x80119100;cpu.gpr[31]=0x80032e98;
    // Idles, motion direction up, stale tick, then backwards, and bound.
    buttons=0xffff;update_cb(&cpu,ACTOR_UPDATE);
    put(0x80119304,0x7fff0000u);
    const uint32_t rejected_digest=profile->state_digest();
    pose_cb(&cpu,POSE_APPLY);
    assert(motion_calls==0&&psx_mod_read_word(private_storage+P2_READY)==0&&profile->state_digest()==rejected_digest);
    put(0x80119304,0);
    cpu.gte_data[0]=0x99u;cpu.gte_ctrl[7]=0x88u;put(GP+0x154u,3u);
    pose_cb(&cpu,POSE_APPLY);assert(motion_calls==1);
    const uint32_t root=psx_mod_read_word(private_storage);
    assert(psx_mod_read_word(root+0x18)==0x5000 && psx_mod_read_word(private_storage+P2_READY)==1);
    assert(ground_calls==1&&psx_mod_read_word(private_storage+P2_GROUND_VALID)==1&&
      psx_mod_read_word(private_storage+P2_GROUND_Y)==0x1000u&&psx_mod_read_word(root+0x1cu)==0xff0u);
    assert(cpu.gte_data[0]==0x99u&&cpu.gte_ctrl[7]==0x88u&&psx_mod_read_word(GP+0x154u)==3u);
    ++sim_tick;buttons=0xffef;update_cb(&cpu,ACTOR_UPDATE);
    psx_sha256_compute(ram_image,sizeof ram_image,before);
    pose_cb(&cpu,POSE_APPLY);
    psx_sha256_compute(ram_image,sizeof ram_image,after);
    assert(motion_calls==2 && !memcmp(before,after,32));
    assert(psx_mod_read_word(root+0x18)==0x5064 && psx_mod_read_word(private_storage+P2_POSE_STATE)==8);
    assert(psx_mod_read_word(private_storage+P2_NATIVE_HELD)==0x1000);
    assert(psx_mod_read_word(private_storage+P2_HEADING)==0xb80);
    assert(psx_mod_read_word(private_storage+P2_GROUND_Y)==0x1019u&&
           psx_mod_read_word(root+0x1cu)==0x1009u&&ground_calls==2);
    pose_cb(&cpu,POSE_APPLY);assert(motion_calls==2);
    /* A paused native step freezes P2 even when P2 holds a movement button. */
    ++sim_tick;put(GP+0x804u,0);update_cb(&cpu,ACTOR_UPDATE);
    const uint32_t frozen=profile->state_digest();
    pose_cb(&cpu,POSE_APPLY);assert(motion_calls==2&&profile->state_digest()==frozen);
    put(GP+0x804u,1);
    for(unsigned i=0;i<10;++i){++sim_tick;update_cb(&cpu,ACTOR_UPDATE);pose_cb(&cpu,POSE_APPLY);}
    assert(motion_calls==12 && psx_mod_read_word(root+0x18)>0x5400&&attr_calls>=11);
    assert(psx_mod_read_word(ROOT_SLOT)==0x800a0000 && psx_mod_read_word(0x800a0018)==0x5000);
    ++sim_tick;pose_cb(&cpu,POSE_APPLY);assert(motion_calls==12);
    /* Native diagnostic increment rejects the query and restores GP/GTE. */
    uint32_t floor;
    corrupt_ground=1;assert(!native_ground_height(&cpu,0x5000u,0x6000u,&floor));
    corrupt_ground=0;assert(psx_mod_read_word(GP+0x154u)==3&&cpu.gte_data[0]==0x99u);
    /* Return to the first synthetic cell for isolated invalid tile testing. */
    put(root+0x18u,0x5000u);buttons=0xffffu;++sim_tick;update_cb(&cpu,ACTOR_UPDATE);pose_cb(&cpu,POSE_APPLY);
    buttons=0xffefu;
    const uint32_t oldx=psx_mod_read_word(root+0x18u);
    put(a+144,0);++sim_tick;update_cb(&cpu,ACTOR_UPDATE);pose_cb(&cpu,POSE_APPLY);
    assert(psx_mod_read_word(root+0x18u)==oldx&&psx_mod_read_word(private_storage+P2_GROUND_SAMPLE_OK)==0&&psx_mod_read_word(private_storage+P2_GROUND_VALID)==1);
    put(a+144,1024);++sim_tick;update_cb(&cpu,ACTOR_UPDATE);pose_cb(&cpu,POSE_APPLY);
    assert(psx_mod_read_word(private_storage+P2_GROUND_VALID)==1);
    puts("BTJ original ground call boundary verified: own X/Z,Y+pose, guards, paused freeze, GP/GTE restore, invalid surface clamps");
    puts("BTJ original root-motion boundary verified (mocked guest call): native mask, heading, independent frame, tick dedup, P1 integrity, terrain-qualified movement beyond the old spawn bound");
    assert(identity(BODY_DRAW,draw_sha)&&identity(0x80021cf4u,draw_call_sha)&&identity(MESH_DRAW,mesh_sha));
    /* Conservative terrain gate: a valid interpolation that suddenly
     * differs by >128 native units must not teleport P2 up/down a step. */
    put(root+0x18u,0x5000u);buttons=0xffffu;++sim_tick;update_cb(&cpu,ACTOR_UPDATE);pose_cb(&cpu,POSE_APPLY);
    steep_from=0x5001u;buttons=0xffefu;++sim_tick;update_cb(&cpu,ACTOR_UPDATE);pose_cb(&cpu,POSE_APPLY);
    assert(psx_mod_read_word(root+0x18u)==0x5000u&&psx_mod_read_word(private_storage+P2_GROUND_Y)==0x1000u);
    steep_from=UINT32_MAX;
    steep_attr_from=0x5001u;++sim_tick;update_cb(&cpu,ACTOR_UPDATE);pose_cb(&cpu,POSE_APPLY);
    assert(psx_mod_read_word(root+0x18u)==0x5000u&&psx_mod_read_word(private_storage+P2_GROUND_Y)==0x1000u);
    steep_attr_from=UINT32_MAX;
    int32_t attribute=0;assert(native_ground_attribute(&cpu,0x5000u,0x6000u,&attribute)&&attribute==-4096);
    assert(cpu.gte_data[0]==0x99u&&cpu.gte_ctrl[7]==0x88u&&psx_mod_read_word(GP+0x154u)==3u);
    assert(traversal_candidate(0x5000u,0x6000u,0x5600u,0x6000u)==P2_MOVE_REJECT_STEP);
    assert(traversal_candidate(29990u,0u,30010u,0u)==P2_MOVE_REJECT_PROJECTION);
    puts("BTJ v24 native per-update movement, slope and projection guards, no cumulative spawn envelope (mocked guest)");
    /* Actual original action identities and synthetic frame descriptors.
     * Stub verifies routing/phase arithmetic; the guest pose is mocked. */
    put(GP+0xdcu,0x40u);put(GP+0xe8u,0x80u);
    assert(native_actions_ready());
    put(GP+0xdcu,0x20u);assert(!native_actions_ready());put(GP+0xdcu,0x40u);
    ram_image[0x8002fb64u-0x80000000u]^=1;assert(!native_actions_ready());ram_image[0x8002fb64u-0x80000000u]^=1;
    assert(native_actions_ready());
    put(ANIM_LENGTH_TABLE+P2_FALL_LEDGE*4u,9u);
    for(unsigned st=0;st<=P2_ATTACK_MOVING;++st) {
        const unsigned n=action_clip_length(st);
        if(!n)continue;
        const uint32_t base=0x8011a000u+st*0x100u;
        put(ANIM_LENGTH_TABLE+st*4u,n);put(ANIM_FRAME_TABLE+st*4u,base);
        for(unsigned j=0;j<n;++j){put(base+j*8u,1);put(base+j*8u+4u,0x80119300u);}
    }
    assert(frame_for(P2_JUMP_STAND,10,NULL));
    put(ANIM_LENGTH_TABLE+P2_JUMP_STAND*4u,16);assert(!frame_for(P2_JUMP_STAND,10,NULL));
    put(ANIM_LENGTH_TABLE+P2_JUMP_STAND*4u,17);
    /* Stand still first: move from directional clip to idle, then press Cross. */
    buttons=0xffffu;++sim_tick;update_cb(&cpu,ACTOR_UPDATE);pose_cb(&cpu,POSE_APPLY);
    const uint32_t static_x=psx_mod_read_word(root+0x18u),floor0=psx_mod_read_word(private_storage+P2_GROUND_Y);
    buttons=0xbfffu;++sim_tick;update_cb(&cpu,ACTOR_UPDATE);pose_cb(&cpu,POSE_APPLY);
    assert(psx_mod_read_word(private_storage+P2_POSE_STATE)==P2_JUMP_STAND);
    assert(psx_mod_read_word(private_storage+P2_POSE_FRAME)==1);
    /* Held Cross cannot start over; exactly 11 takeoff frames. */
    for(unsigned j=1;j<11;++j){++sim_tick;update_cb(&cpu,ACTOR_UPDATE);pose_cb(&cpu,POSE_APPLY);}
    assert(psx_mod_read_word(private_storage+P2_POSE_STATE)==P2_JUMP_STAND&&psx_mod_read_word(private_storage+P2_POSE_FRAME)==11);
    ++sim_tick;update_cb(&cpu,ACTOR_UPDATE);pose_cb(&cpu,POSE_APPLY);
    assert(psx_mod_read_word(private_storage+P2_POSE_STATE)==P2_FALL_STAND);
    assert(psx_mod_read_word(private_storage+P2_VERTICAL_BASE)==floor0-638u);
    assert(psx_mod_read_word(root+0x1cu)==floor0-638u-420u);
    /* A paused mid-air tick must not change base, pose or fall counter. */
    put(GP+0x804u,0);++sim_tick;update_cb(&cpu,ACTOR_UPDATE);
    const uint32_t air_pause=profile->state_digest();pose_cb(&cpu,POSE_APPLY);assert(profile->state_digest()==air_pause);
    put(GP+0x804u,1);
    ++sim_tick;update_cb(&cpu,ACTOR_UPDATE);pose_cb(&cpu,POSE_APPLY);
    assert(psx_mod_read_word(private_storage+P2_FALL_STEPS)==2&&psx_mod_read_word(private_storage+P2_VERTICAL_BASE)==floor0-618u);
    for(unsigned j=0;j<5;++j){++sim_tick;update_cb(&cpu,ACTOR_UPDATE);pose_cb(&cpu,POSE_APPLY);}
    assert(psx_mod_read_word(private_storage+P2_POSE_STATE)==P2_LAND_STAND&&psx_mod_read_word(private_storage+P2_VERTICAL_BASE)==floor0);
    assert(psx_mod_read_word(private_storage+P2_POSE_FRAME)==2u); /* P1 reference first rendered frame 1 */
    for(unsigned j=0;j<5;++j){++sim_tick;update_cb(&cpu,ACTOR_UPDATE);pose_cb(&cpu,POSE_APPLY);}
    assert(psx_mod_read_word(private_storage+P2_POSE_STATE)==P2_IDLE_STATE);
    assert(psx_mod_read_word(root+0x18u)==static_x);
    /* Native Square attack uses one original clip, one edge; no hit events. */
    buttons=0xffffu;++sim_tick;update_cb(&cpu,ACTOR_UPDATE);pose_cb(&cpu,POSE_APPLY);
    buttons=0x7fffu;++sim_tick;update_cb(&cpu,ACTOR_UPDATE);pose_cb(&cpu,POSE_APPLY);
    assert(psx_mod_read_word(private_storage+P2_POSE_STATE)==P2_ATTACK_STAND);
    for(unsigned j=0;j<12;++j){++sim_tick;update_cb(&cpu,ACTOR_UPDATE);pose_cb(&cpu,POSE_APPLY);}
    assert(psx_mod_read_word(private_storage+P2_POSE_STATE)==P2_IDLE_STATE);
    ActionStep j=action_step(P2_DIRECTION_STATE,3,0x400,0x400,1,0x40,1,32,32,0);
    assert(j.state==P2_JUMP_FORWARD&&j.index==0);
    j=action_step(P2_JUMP_FORWARD,9,0x400,0x400,1,0,1,32,32,0);
    assert(j.state==P2_FALL_FORWARD&&j.base==-378&&j.fall_steps==1);
    j=action_step(P2_FALL_FORWARD,4,0x400,0x400,1,0,1,31,32,5);
    assert(j.state==P2_LAND_MOVING&&j.base==32);
    assert(shift12(-1)==-1&&shift12(-368640)==-90&&shift12(368640)==90);
    uint32_t xx=0x5000u,zz=0x6000u;assert(native_fall_travel(&cpu,0x400u,&xx,&zz)&&xx==0x505au&&zz==0x6000u);
    puts("BTJ v7 original action boundary verified: standing jump and gravity landing, pause in air, held-edge attack, directional phase and native travel routing");
    /* Actual native helper contracts with synthetic lower-surface route:
     * takeoff base stays fixed while terrain samples change, then use
     * independent gravity and land on the newly sampled lower floor. */
    put(root+0x18u,0x5000u);buttons=0xffffu;++sim_tick;update_cb(&cpu,ACTOR_UPDATE);pose_cb(&cpu,POSE_APPLY);
    const uint32_t air_floor=psx_mod_read_word(private_storage+P2_GROUND_Y);
    mock_air_route=1;steep_from=0x5001u;steep_attr_from=0x5001u;steep_attr_until=0x5300u;
    buttons=0xbfefu;++sim_tick;update_cb(&cpu,ACTOR_UPDATE);pose_cb(&cpu,POSE_APPLY);
    assert(psx_mod_read_word(private_storage+P2_POSE_STATE)==P2_JUMP_FORWARD&&psx_mod_read_word(root+0x18u)==0x505au&&
           psx_mod_read_word(private_storage+P2_VERTICAL_BASE)==air_floor&&psx_mod_read_word(private_storage+P2_GROUND_Y)>air_floor&&
           psx_mod_read_word(private_storage+P2_AIR_SAFE_VALID)==1u);
    buttons=0xffefu;
    for(unsigned i=1;i<9u;++i){++sim_tick;update_cb(&cpu,ACTOR_UPDATE);pose_cb(&cpu,POSE_APPLY);
        assert(psx_mod_read_word(private_storage+P2_VERTICAL_BASE)==air_floor);}
    ++sim_tick;update_cb(&cpu,ACTOR_UPDATE);pose_cb(&cpu,POSE_APPLY);
    assert(psx_mod_read_word(private_storage+P2_POSE_STATE)==P2_FALL_FORWARD&&psx_mod_read_word(private_storage+P2_VERTICAL_BASE)==air_floor-410u);
    buttons=0xffffu;
    for(unsigned i=0;i<16u&&!is_land(psx_mod_read_word(private_storage+P2_POSE_STATE));++i){++sim_tick;update_cb(&cpu,ACTOR_UPDATE);pose_cb(&cpu,POSE_APPLY);}
    assert(is_land(psx_mod_read_word(private_storage+P2_POSE_STATE))&&psx_mod_read_word(root+0x18u)>0x5400u&&
           psx_mod_read_word(private_storage+P2_VERTICAL_BASE)==psx_mod_read_word(private_storage+P2_GROUND_Y)&&
           psx_mod_read_word(private_storage+P2_GROUND_Y)>air_floor+128u&&!psx_mod_read_word(private_storage+P2_AIR_SAFE_VALID));
    mock_air_route=0;steep_from=steep_attr_from=steep_attr_until=UINT32_MAX;
    for(unsigned i=0;i<10u;++i){++sim_tick;update_cb(&cpu,ACTOR_UPDATE);pose_cb(&cpu,POSE_APPLY);}
    put(root+0x18u,0x5000u);++sim_tick;update_cb(&cpu,ACTOR_UPDATE);pose_cb(&cpu,POSE_APPLY);
    /* Unsafe landing on a still-steep triangle returns to the
     * verified takeoff anchor, without changing P1/HP/lives. */
    mock_air_route=1;steep_from=0x5001u;steep_attr_from=0x5001u;steep_attr_until=UINT32_MAX;
    buttons=0xbfefu;++sim_tick;update_cb(&cpu,ACTOR_UPDATE);pose_cb(&cpu,POSE_APPLY);
    buttons=0xffefu;
    for(unsigned i=0;i<30u&&!is_land(psx_mod_read_word(private_storage+P2_POSE_STATE));++i){++sim_tick;update_cb(&cpu,ACTOR_UPDATE);pose_cb(&cpu,POSE_APPLY);}
    assert(is_land(psx_mod_read_word(private_storage+P2_POSE_STATE))&&psx_mod_read_word(root+0x18u)==0x5000u&&
           psx_mod_read_word(private_storage+P2_VERTICAL_BASE)==air_floor&&!psx_mod_read_word(private_storage+P2_AIR_SAFE_VALID));
    mock_air_route=0;steep_from=steep_attr_from=steep_attr_until=UINT32_MAX;buttons=0xffffu;
    for(unsigned i=0;i<10u;++i){++sim_tick;update_cb(&cpu,ACTOR_UPDATE);pose_cb(&cpu,POSE_APPLY);}
    puts("BTJ v25 independent takeoff base, actual candidate lower floor, airborne steep traversal, private landing clamp and unsafe landing fallback (geometry/native call mocked)");
    assert(native_ledge_ready());
    /* Equality is not a ledge; an upward wall also remains rejected. */
    put(root+0x18u,0x5000u);++sim_tick;update_cb(&cpu,ACTOR_UPDATE);pose_cb(&cpu,POSE_APPLY);
    steep_from=0x5001u;mock_ground_offset=103;
    buttons=0xffefu;++sim_tick;update_cb(&cpu,ACTOR_UPDATE);pose_cb(&cpu,POSE_APPLY);
    assert(psx_mod_read_word(private_storage+P2_POSE_STATE)==P2_DIRECTION_STATE&&
           psx_mod_read_word(root+0x18u)==0x5064u&&
           psx_mod_read_word(private_storage+P2_GROUND_Y)==0x1080u);
    buttons=0xffffu;put(root+0x18u,0x5000u);++sim_tick;update_cb(&cpu,ACTOR_UPDATE);pose_cb(&cpu,POSE_APPLY);
    mock_ground_offset=-300;
    buttons=0xffefu;++sim_tick;update_cb(&cpu,ACTOR_UPDATE);pose_cb(&cpu,POSE_APPLY);
    assert(psx_mod_read_word(root+0x18u)==0x5000u&&psx_mod_read_word(private_storage+P2_POSE_STATE)==P2_DIRECTION_STATE);
    buttons=0xffffu;steep_from=UINT32_MAX;mock_ground_offset=256;
    put(root+0x18u,0x5000u);++sim_tick;update_cb(&cpu,ACTOR_UPDATE);pose_cb(&cpu,POSE_APPLY);
    const uint32_t ledge_floor=psx_mod_read_word(private_storage+P2_GROUND_Y);
    steep_from=0x5001u;
    buttons=0xffefu;++sim_tick;update_cb(&cpu,ACTOR_UPDATE);pose_cb(&cpu,POSE_APPLY);
    assert(psx_mod_read_word(private_storage+P2_POSE_STATE)==P2_FALL_LEDGE&&
           psx_mod_read_word(private_storage+P2_VERTICAL_BASE)==ledge_floor+5u&&
           psx_mod_read_word(private_storage+P2_FALL_STEPS)==1u&&
           psx_mod_read_word(private_storage+P2_POSE_FRAME)==0u&&
           psx_mod_read_word(private_storage+P2_LEDGE_DX)==93u);
    buttons=0xffffu;
    for(unsigned i=0;i<16u&&!is_land(psx_mod_read_word(private_storage+P2_POSE_STATE));++i){
        ++sim_tick;update_cb(&cpu,ACTOR_UPDATE);pose_cb(&cpu,POSE_APPLY);
    }
    assert(is_land(psx_mod_read_word(private_storage+P2_POSE_STATE))&&
           psx_mod_read_word(private_storage+P2_VERTICAL_BASE)==psx_mod_read_word(private_storage+P2_GROUND_Y)&&
           psx_mod_read_word(private_storage+P2_VERTICAL_BASE)>ledge_floor+128u&&
           !psx_mod_read_word(private_storage+P2_LEDGE_DX)&&!psx_mod_read_word(private_storage+P2_AIR_SAFE_VALID));
    steep_from=UINT32_MAX;
    for(unsigned i=0;i<10u;++i){++sim_tick;update_cb(&cpu,ACTOR_UPDATE);pose_cb(&cpu,POSE_APPLY);}
    puts("BTJ v26 automatic private ledge fall, native threshold, first-step gravity, independent drift and landing (mocked guest calls)");

    /* Synthetic resident model pointers and a 15-node tree. The actual
     * stock mesh renderer is NOT executed by this harness. */
    const uint32_t model=0x80119400u,list=0x80119500u;
    put(model+0x10u,list);put(list,0x609u);put(list+24u,0xffffu);
    for(unsigned i=0;i<BODY_PARTS;i++) {
        const uint32_t n=psx_mod_read_word(private_table+4*i),o=psx_mod_read_word(P1_TABLE+4*i);
        const uint32_t kids=private_heap+BODY_PARTS*NODE_BYTES+8*i;
        put(n+8u,model);put(o+8u,model);put(n+0x38u,kids);
        put(kids,i+1<BODY_PARTS?psx_mod_read_word(private_table+4*(i+1)):0);put(kids+4u,0);
    }
    uint32_t budget=0;assert(draw_body_budget(&budget)&&budget==BODY_PARTS*40u);
    const uint32_t kids0=psx_mod_read_word(psx_mod_read_word(private_table)+0x38u);
    const uint32_t child0=psx_mod_read_word(kids0);
    put(kids0,psx_mod_read_word(private_table));assert(!draw_body_budget(&budget));
    put(kids0,child0);assert(draw_body_budget(&budget));
    const uint32_t model0=psx_mod_read_word(psx_mod_read_word(private_table)+8u);
    put(psx_mod_read_word(private_table)+8u,0x1f801000u);assert(!draw_body_budget(&budget));
    put(psx_mod_read_word(private_table)+8u,model0);assert(draw_body_budget(&budget));
    cpu.gpr[4]=psx_mod_read_word(ROOT_SLOT);cpu.gpr[5]=DRAW_MATRIX;cpu.gpr[6]=DRAW_OT_BASE;
    cpu.gpr[31]=DRAW_CALL+8;put(cpu.gpr[29]+16u,DRAW_OUTPUT);
    put(cpu.gpr[29]+20u,0);put(cpu.gpr[29]+24u,0);put(cpu.gpr[29]+28u,0);
    put(GP+0x148,0);put(GP+0x7dc,0x80150000u);put(GP+0x48c,0x42u);
    put(DRAW_OT_BASE+4u,0x00ffffffu);
    cpu.gte_data[0]=0x77;
    put(0x80073944u,0x20u);put(0x80073948u,0x100u);put(0x8007394cu,0x40u);put(0x800a001cu,0xabcdefu);
    const uint32_t render_world_x=psx_mod_read_word(root+0x18u),render_world_y=psx_mod_read_word(root+0x1cu),render_world_z=psx_mod_read_word(root+0x20u);
    draw_cb(&cpu,BODY_DRAW);
    assert(draw_calls==1&&dma_allocs==1&&gpu_used[0]==40&&psx_mod_read_word(DRAW_OT_BASE+4u)==0x00800000u);
    assert(psx_mod_read_word(root+0x18u)==render_world_x&&psx_mod_read_word(root+0x1cu)==render_world_y&&psx_mod_read_word(root+0x20u)==render_world_z);
    assert(psx_mod_read_word(GP+0x7dcu)==0x80150000u&&psx_mod_read_word(GP+0x48c)==0x42u&&
           psx_mod_read_word(cpu.gpr[29]+16u)==DRAW_OUTPUT&&cpu.gte_data[0]==0x77);
    const uint32_t digest1=profile->state_digest();assert(digest1);
    uint32_t old_ot[OT_BYTES/4u]={0};old_ot[1]=0x00ffffffu;
    unsigned linked=0;assert(validate_gpu_links(DRAW_OT_BASE,old_ot,GPU_BASE_MIN,40,&linked)&&linked==1);
    put(DRAW_OT_BASE+8u,0x00800000u);old_ot[2]=0x00ffffffu;
    assert(!validate_gpu_links(DRAW_OT_BASE,old_ot,GPU_BASE_MIN,40,&linked)); /* same packet twice */
    put(DRAW_OT_BASE+8u,0);
    old_ot[2]=0;
    put(GPU_BASE_MIN,0x0affffffu);assert(!validate_gpu_links(DRAW_OT_BASE,old_ot,GPU_BASE_MIN,40,&linked));
    put(GPU_BASE_MIN,0x09ffffffu);
    assert(profile->state_digest()==digest1);
    draw_cb(&cpu,BODY_DRAW);assert(draw_calls==1&&profile->state_digest()==digest1);
    ++sim_tick;online=0;draw_cb(&cpu,BODY_DRAW);assert(draw_calls==1);online=1;
    corrupt_draw=1;put(DRAW_OT_BASE+4u,0x00ffffffu);
    draw_cb(&cpu,BODY_DRAW);assert(draw_calls==2&&gpu_used[0]==0&&psx_mod_read_word(DRAW_OT_BASE+4u)==0x00ffffffu);
    puts("BTJ v5 original draw boundary verified (mocked guest call): private DMA packets, original cursor/GTE restored, OT rollback, phase deduplication");
    /* Actual owned POWERUP group structure loaded into mocked runtime tables.
     * No copyrighted data embedded. Exact item IDs and positions are derived
     * from the local asset, not fabricated. */
    uint8_t powerup[36u*772u+1u];
    assert(read_file(argv[3],powerup,sizeof powerup,0)==36u*772u);
    for(unsigned r=0;r<PICKUP_REGIONS;++r) {
        const uint8_t *b=powerup+r*772u;const unsigned count=b[768];
        psx_mod_write_byte(PICKUP_COUNT+r,(uint8_t)count);
        for(unsigned j=0;j<count;++j) {
            unsigned id=r*PICKUP_SLOTS+j;
            psx_mod_write_byte(PICKUP_TYPE+id,b[64+j]);
            psx_mod_write_byte(PICKUP_STATE+id,b[736+j]);
            psx_mod_write_byte(PICKUP_TIMER+id*2u,b[672+j*2u]);
            psx_mod_write_byte(PICKUP_TIMER+id*2u+1u,b[673+j*2u]);
            for(unsigned k=0;k<16;++k)psx_mod_write_byte(PICKUP_POS+id*16u+k,b[96+j*16u+k]);
        }
    }
    assert(pickup_census());
    uint8_t mechanic[36u*772u+1u];
    assert(read_file(argv[4],mechanic,sizeof mechanic,0)==36u*772u);
    for(unsigned r=0;r<PICKUP_REGIONS;++r) {
        const uint8_t *b=mechanic+r*772u;const unsigned count=b[768];
        psx_mod_write_byte(MECHANIC_COUNT+r,(uint8_t)count);
        for(unsigned j=0;j<count;++j) {
            unsigned id=r*PICKUP_SLOTS+j;
            psx_mod_write_byte(MECHANIC_TYPE+id,b[64+j]);
            for(unsigned k=0;k<16;++k)psx_mod_write_byte(MECHANIC_POS+id*16u+k,b[96+j*16u+k]);
        }
    }
    assert(regen_census());
    const unsigned one=30u*32u+2u,five=30u*32u+16u,life=30u*32u+11u,life2=24u*32u+4u;
    assert(pickup_units(one)==1&&pickup_units(five)==5&&pickup_is_life(life)&&pickup_is_life(life2));
    const uint32_t campaign=0x80160000u;
    put(GP+0x18u,campaign);put(campaign,1000);put(campaign+0x1a0u,3u<<16);
    put(GP+0x380u,0);psx_mod_write_byte(GP+0x27cu,5);put(GP+0x258u,UINT32_MAX);put(GP+0x804u,1);
    put(private_storage+P2_GROUND_SAMPLE_OK,1);put(private_storage+P2_GROUND_VALID,1);
    put(private_storage+P2_POSE_STATE,P2_IDLE_STATE);
    /* One actual native pickup, both stocks immediately, no extra base score. */
    for(unsigned k=0;k<3;++k)put(root+0x18u+k*4u,psx_mod_read_word(PICKUP_POS+one*16u+k*4u));
    assert(pickup_contact(root,one));
    put(root+0x18u,psx_mod_read_word(root+0x18u)+283u);assert(!pickup_contact(root,one));
    put(root+0x18u,psx_mod_read_word(PICKUP_POS+one*16u));
    ++sim_tick;put(private_storage+P2_POSE_TICK,sim_tick);cpu.gpr[4]=30;cpu.gpr[31]=0x80021fe8u;
    pickup_begin_cb(&cpu,PICKUP_NATIVE_BEGIN);assert(psx_mod_read_word(private_storage+P2_PICKUP_INIT)==1u);
    ++sim_tick;
    cpu.gpr[4]=0;cpu.gpr[31]=0x80022004u;pickup_end_cb(&cpu,PICKUP_NATIVE_END);
    assert(psx_mod_read_word(private_storage+P2_CRYSTAL_BALANCE)==1u&&psx_mod_read_word(campaign)==1000u);
    assert(psx_mod_read_word(GP+0x380u)==1&&psx_mod_read_byte(PICKUP_STATE+one)==2);
    assert(psx_mod_read_byte(PICKUP_TIMER+one*2u)==100&&psx_mod_read_byte(PICKUP_TIMER+one*2u+1u)==0);
    assert(psx_mod_read_byte(private_storage+P2_PICKUP_LEDGER+one)==3u);
    assert(psx_mod_read_word(private_storage+P2_HEALTH)==255u&&psx_mod_read_word(private_storage+P2_LIVES)==5u);
    assert(psx_mod_read_word(private_storage+P2_CONTINUES)==3u);
    const uint32_t grant_digest=profile->state_digest();pickup_end_cb(&cpu,PICKUP_NATIVE_END);
    assert(profile->state_digest()==grant_digest);
    /* An observed original native P2 grant must never run the old P2
     * emulated grant tail. P1's original stock already changed. */
    {
        const uint32_t s=private_storage;
        const uint32_t before_p1=psx_mod_read_word(GP+0x380u);
        const uint32_t before_p2=psx_mod_read_word(s+P2_CRYSTAL_BALANCE);
        const uint32_t before_total=psx_mod_read_word(s+P2_SHARED_CRYSTAL_UNITS);
        psx_mod_write_byte(s+P2_PICKUP_LEDGER+one,0u);
        psx_mod_write_byte(PICKUP_STATE+one,0u);
        assert(!pickup_grant(one,PICKUP_P2_NATIVE,sim_tick));
        psx_mod_write_byte(PICKUP_STATE+one,2u);
        assert(pickup_grant(one,PICKUP_P2_NATIVE,sim_tick));
        assert(psx_mod_read_word(GP+0x380u)==before_p1&&psx_mod_read_word(s+P2_CRYSTAL_BALANCE)==before_p2+1u&&
               psx_mod_read_word(s+P2_SHARED_CRYSTAL_UNITS)==before_total+1u);
        assert(pickup_grant(one,PICKUP_P2_NATIVE,sim_tick));
        assert(psx_mod_read_word(GP+0x380u)==before_p1&&psx_mod_read_word(s+P2_CRYSTAL_BALANCE)==before_p2+1u);
        put(s+P2_CRYSTAL_BALANCE,before_p2);put(s+P2_SHARED_CRYSTAL_UNITS,before_total);
        puts("BTJ v47 original-P2 observation does not double native grant");
    }
    /* Both walking onto that same consumed slot in a later step must not
     * award either again. Spend one P2 unit independently before next item. */
    ++sim_tick;put(private_storage+P2_POSE_TICK,sim_tick);cpu.gpr[4]=30;cpu.gpr[31]=0x80021fe8u;
    pickup_begin_cb(&cpu,PICKUP_NATIVE_BEGIN);
    cpu.gpr[4]=0;cpu.gpr[31]=0x80022004u;pickup_end_cb(&cpu,PICKUP_NATIVE_END);
    assert(psx_mod_read_word(GP+0x380u)==1&&psx_mod_read_word(private_storage+P2_CRYSTAL_BALANCE)==1);
    /* Genuine original region14/slot0 energy pillar, under a mocked
     * damage/contact fixture (NOT a real gameplay traversal). P2 spends
     * its own earned crystal; P1 keeps both its health and resource. */
    const unsigned station=14u*32u;
    assert(psx_mod_read_byte(MECHANIC_TYPE+station)==1);
    for(unsigned k=0;k<3;++k)put(root+0x18u+k*4u,psx_mod_read_word(MECHANIC_POS+station*16u+k*4u));
    put(private_storage+P2_HEALTH,240);
    put(GP+0x2bcu,100);
    put(GP+0x2e8u,1); /* off-cadence */
    ++sim_tick;put(private_storage+P2_POSE_TICK,sim_tick);cpu.gpr[4]=24;cpu.gpr[31]=0x80021fe8u;
    pickup_begin_cb(&cpu,PICKUP_NATIVE_BEGIN);
    assert(psx_mod_read_word(private_storage+P2_HEALTH)==240&&psx_mod_read_word(private_storage+P2_CRYSTAL_BALANCE)==1);
    cpu.gpr[4]=0;cpu.gpr[31]=0x80022004u;pickup_end_cb(&cpu,PICKUP_NATIVE_END);
    put(GP+0x2e8u,4);
    ++sim_tick;put(private_storage+P2_POSE_TICK,sim_tick);cpu.gpr[4]=24;cpu.gpr[31]=0x80021fe8u;
    pickup_begin_cb(&cpu,PICKUP_NATIVE_BEGIN);
    assert(psx_mod_read_word(private_storage+P2_HEALTH)==248&&psx_mod_read_word(private_storage+P2_CRYSTAL_BALANCE)==0);
    assert(psx_mod_read_word(GP+0x380u)==1&&terrain_s16(GP+0x2bcu)==100);
    assert(psx_mod_read_word(private_storage+P2_CRYSTAL_SPENT)==1);
    pickup_begin_cb(&cpu,PICKUP_NATIVE_BEGIN); /* same generation dedup */
    assert(psx_mod_read_word(private_storage+P2_HEALTH)==248);
    cpu.gpr[4]=0;cpu.gpr[31]=0x80022004u;pickup_end_cb(&cpu,PICKUP_NATIVE_END);
    ++sim_tick;put(private_storage+P2_POSE_TICK,sim_tick);cpu.gpr[4]=24;cpu.gpr[31]=0x80021fe8u;
    pickup_begin_cb(&cpu,PICKUP_NATIVE_BEGIN); /* empty P2, P1 still has 1 */
    assert(psx_mod_read_word(private_storage+P2_HEALTH)==248&&psx_mod_read_word(GP+0x380u)==1);
    cpu.gpr[4]=0;cpu.gpr[31]=0x80022004u;pickup_end_cb(&cpu,PICKUP_NATIVE_END);
    /* P1 collects +5 while P2 also contacts it on the same step. P1 and P2
     * receive the grant once, with unequal former balances preserved. */
    for(unsigned k=0;k<3;++k)put(root+0x18u+k*4u,psx_mod_read_word(PICKUP_POS+five*16u+k*4u));
    ++sim_tick;put(private_storage+P2_POSE_TICK,sim_tick);cpu.gpr[4]=30;cpu.gpr[31]=0x80021fe8u;
    pickup_begin_cb(&cpu,PICKUP_NATIVE_BEGIN);
    put(GP+0x380u,6);psx_mod_write_byte(PICKUP_STATE+five,2);
    cpu.gpr[4]=0;cpu.gpr[31]=0x80022004u;pickup_end_cb(&cpu,PICKUP_NATIVE_END);
    assert(psx_mod_read_word(private_storage+P2_SHARED_CRYSTAL_UNITS)==6&&psx_mod_read_word(private_storage+P2_CRYSTAL_BALANCE)==5);
    assert(psx_mod_read_word(campaign)==1000&&psx_mod_read_word(GP+0x380u)==6);
    assert(psx_mod_read_byte(private_storage+P2_PICKUP_LEDGER+five)==3u);
    /* Second genuine pillar, test boundary, cap, duplicate, P1 spend
     * earlier in the actual game phase without debit from P2's balance. */
    const unsigned station2=24u*32u;
    for(unsigned k=0;k<3;++k)put(root+0x18u+k*4u,psx_mod_read_word(MECHANIC_POS+station2*16u+k*4u));
    put(root+0x18u,psx_mod_read_word(root+0x18u)+256u);
    /* Original pillar uses XZ only; keep airborne Y separate from the nearby crystal slot. */
    put(root+0x1cu,psx_mod_read_word(root+0x1cu)-400u);
    put(GP+0x2e8u,8);
    ++sim_tick;put(private_storage+P2_POSE_TICK,sim_tick);cpu.gpr[4]=14;cpu.gpr[31]=0x80021fe8u;
    pickup_begin_cb(&cpu,PICKUP_NATIVE_BEGIN);
    assert(psx_mod_read_word(private_storage+P2_HEALTH)==248&&psx_mod_read_word(private_storage+P2_CRYSTAL_BALANCE)==5);
    cpu.gpr[4]=0;cpu.gpr[31]=0x80022004u;pickup_end_cb(&cpu,PICKUP_NATIVE_END);
    put(root+0x18u,psx_mod_read_word(MECHANIC_POS+station2*16u));
    put(GP+0x380u,5); /* mock P1 original earlier mechanic pass spent one */
    ++sim_tick;put(private_storage+P2_POSE_TICK,sim_tick);cpu.gpr[4]=14;cpu.gpr[31]=0x80021fe8u;
    pickup_begin_cb(&cpu,PICKUP_NATIVE_BEGIN);
    assert(psx_mod_read_word(private_storage+P2_HEALTH)==255&&psx_mod_read_word(private_storage+P2_CRYSTAL_BALANCE)==4);
    assert(psx_mod_read_word(GP+0x380u)==5&&psx_mod_read_word(private_storage+P2_SHARED_CRYSTAL_UNITS)==6);
    cpu.gpr[4]=0;cpu.gpr[31]=0x80022004u;pickup_end_cb(&cpu,PICKUP_NATIVE_END);
    ++sim_tick;put(private_storage+P2_POSE_TICK,sim_tick);cpu.gpr[4]=14;cpu.gpr[31]=0x80021fe8u;
    pickup_begin_cb(&cpu,PICKUP_NATIVE_BEGIN);
    assert(psx_mod_read_word(private_storage+P2_CRYSTAL_BALANCE)==4); /* full HP */
    cpu.gpr[4]=0;cpu.gpr[31]=0x80022004u;pickup_end_cb(&cpu,PICKUP_NATIVE_END);
    /* Wrong resident mechanic census, dead actor and paused native step
     * must never debit a real personal resource. */
    put(private_storage+P2_HEALTH,200);
    psx_mod_write_byte(MECHANIC_TYPE+station2,0);
    ++sim_tick;put(private_storage+P2_POSE_TICK,sim_tick);cpu.gpr[4]=24;cpu.gpr[31]=0x80021fe8u;
    pickup_begin_cb(&cpu,PICKUP_NATIVE_BEGIN);
    assert(psx_mod_read_word(private_storage+P2_HEALTH)==200&&psx_mod_read_word(private_storage+P2_CRYSTAL_BALANCE)==4);
    cpu.gpr[4]=0;cpu.gpr[31]=0x80022004u;pickup_end_cb(&cpu,PICKUP_NATIVE_END);
    psx_mod_write_byte(MECHANIC_TYPE+station2,1);
    put(private_storage+P2_HEALTH,0);
    ++sim_tick;put(private_storage+P2_POSE_TICK,sim_tick);cpu.gpr[4]=24;cpu.gpr[31]=0x80021fe8u;
    pickup_begin_cb(&cpu,PICKUP_NATIVE_BEGIN);
    assert(psx_mod_read_word(private_storage+P2_HEALTH)==0&&psx_mod_read_word(private_storage+P2_CRYSTAL_BALANCE)==4);
    cpu.gpr[4]=0;cpu.gpr[31]=0x80022004u;pickup_end_cb(&cpu,PICKUP_NATIVE_END);
    put(private_storage+P2_HEALTH,200);put(GP+0x804u,0);
    ++sim_tick;put(private_storage+P2_POSE_TICK,sim_tick);cpu.gpr[4]=24;cpu.gpr[31]=0x80021fe8u;
    pickup_begin_cb(&cpu,PICKUP_NATIVE_BEGIN);
    assert(psx_mod_read_word(private_storage+P2_HEALTH)==200&&psx_mod_read_word(private_storage+P2_CRYSTAL_BALANCE)==4);
    put(GP+0x804u,1);put(private_storage+P2_HEALTH,255);

    /* Actual type4 grant, P2 contacts while P1 is at cap. Per-seat life
     * increments saturate separately; neither campaign continues changes. */
    psx_mod_write_byte(GP+0x27cu,99);put(private_storage+P2_LIVES,2);
    for(unsigned k=0;k<3;++k)put(root+0x18u+k*4u,psx_mod_read_word(PICKUP_POS+life*16u+k*4u));
    ++sim_tick;put(private_storage+P2_POSE_TICK,sim_tick);cpu.gpr[4]=30;cpu.gpr[31]=0x80021fe8u;
    pickup_begin_cb(&cpu,PICKUP_NATIVE_BEGIN);cpu.gpr[4]=0;cpu.gpr[31]=0x80022004u;pickup_end_cb(&cpu,PICKUP_NATIVE_END);
    assert(psx_mod_read_byte(PICKUP_STATE+life)==2&&psx_mod_read_byte(GP+0x27cu)==99);
    assert(psx_mod_read_word(private_storage+P2_LIVES)==3&&psx_mod_read_word(private_storage+P2_SHARED_LIFE_PICKUPS)==1);
    assert(psx_mod_read_word(private_storage+P2_CONTINUES)==3&&psx_mod_read_word(campaign+0x1a0u)==3u<<16);
    /* P1 collects a second life while capped, P2 has no valid floor, still +1. */
    put(private_storage+P2_GROUND_VALID,0);
    ++sim_tick;put(private_storage+P2_POSE_TICK,sim_tick);cpu.gpr[4]=24;cpu.gpr[31]=0x80021fe8u;
    pickup_begin_cb(&cpu,PICKUP_NATIVE_BEGIN);psx_mod_write_byte(PICKUP_STATE+life2,2);
    cpu.gpr[4]=0;cpu.gpr[31]=0x80022004u;pickup_end_cb(&cpu,PICKUP_NATIVE_END);
    assert(psx_mod_read_word(private_storage+P2_LIVES)==4&&psx_mod_read_word(private_storage+P2_SHARED_LIFE_PICKUPS)==2);
    put(private_storage+P2_GROUND_VALID,1);
    /* Real placed type1 checkpoint, native state/cooldown and original
     * canonical position fields. Verify both collecting directions using
     * actual original slot IDs, only the P1 transition is mocked. */
    const unsigned cp2=25u*32u,cp1=19u*32u;
    assert((psx_mod_read_byte(PICKUP_TYPE+cp2)&0x7f)==1&&(psx_mod_read_byte(PICKUP_TYPE+cp1)&0x7f)==1);
    for(unsigned k=0;k<3;++k)put(root+0x18u+k*4u,psx_mod_read_word(PICKUP_POS+cp2*16u+k*4u));
    put(private_storage+P2_GROUND_Y,0x1000u);
    ++sim_tick;put(private_storage+P2_POSE_TICK,sim_tick);cpu.gpr[4]=25;cpu.gpr[31]=0x80021fe8u;
    pickup_begin_cb(&cpu,PICKUP_NATIVE_BEGIN);
    cpu.gpr[4]=0;cpu.gpr[31]=0x80022004u;pickup_end_cb(&cpu,PICKUP_NATIVE_END);
    assert(psx_mod_read_word(private_storage+P2_CHECKPOINT_ID)==cp2+1&&psx_mod_read_byte(PICKUP_STATE+cp2)==1&&psx_mod_read_byte(PICKUP_TIMER+cp2*2u)==128);
    assert(psx_mod_read_word(NATIVE_CHECKPOINT)==psx_mod_read_word(PICKUP_POS+cp2*16u)&&psx_mod_read_word(NATIVE_CHECKPOINT+8u)==psx_mod_read_word(PICKUP_POS+cp2*16u+8u));
    /* The original file includes one initial cooldown checkpoint. Do not
     * make it available in the harness, unlike the former zero-state seed. */
    const unsigned unavailable_cp=13u*32u+8u;
    assert((psx_mod_read_byte(PICKUP_TYPE+unavailable_cp)&0x7fu)==1u);
    assert(psx_mod_read_byte(PICKUP_STATE+unavailable_cp)==1u&&
           psx_mod_read_byte(PICKUP_TIMER+unavailable_cp*2u)==1u);
    for(unsigned k=0;k<3;++k)put(root+0x18u+k*4u,psx_mod_read_word(PICKUP_POS+unavailable_cp*16u+k*4u));
    assert(pickup_contact(root,unavailable_cp));checkpoint_p2(unavailable_cp,root,sim_tick);
    assert(psx_mod_read_word(private_storage+P2_CHECKPOINT_ID)==cp2+1&&
           psx_mod_read_byte(PICKUP_STATE+unavailable_cp)==1u&&psx_mod_read_byte(PICKUP_TIMER+unavailable_cp*2u)==1u);
    /* Native P1 region list owns its own countdown. The remote shared
     * type1 countdown runs only once at the normal admitted post-edge. */
    psx_mod_write_byte(GP+0x21du,1);psx_mod_write_byte(0x800888d8u,25u);
    put(GP+0x804u,0);checkpoint_remote_cooldowns(sim_tick);
    assert(psx_mod_read_byte(PICKUP_STATE+unavailable_cp)==1u);
    put(GP+0x804u,1);
    psx_mod_write_byte(GP+0x21du,2);psx_mod_write_byte(0x800888d9u,25u);
    checkpoint_remote_cooldowns(sim_tick); /* duplicate region fail closed */
    assert(psx_mod_read_byte(PICKUP_STATE+unavailable_cp)==1u);
    psx_mod_write_byte(GP+0x21du,1);
    /* Move P2 away, give a two-step cooldown to verify the post-hook
     * admits one decrement per distinct pose, not per repeated call. */
    for(unsigned k=0;k<3;++k)put(root+0x18u+k*4u,psx_mod_read_word(PICKUP_POS+cp2*16u+k*4u));
    psx_mod_write_byte(PICKUP_TIMER+unavailable_cp*2u,2u);
    ++sim_tick;put(private_storage+P2_POSE_TICK,sim_tick);cpu.gpr[4]=25;cpu.gpr[31]=0x80021fe8u;
    pickup_begin_cb(&cpu,PICKUP_NATIVE_BEGIN);
    cpu.gpr[4]=0;cpu.gpr[31]=0x80022004u;pickup_end_cb(&cpu,PICKUP_NATIVE_END);
    assert(psx_mod_read_byte(PICKUP_STATE+unavailable_cp)==1u&&psx_mod_read_byte(PICKUP_TIMER+unavailable_cp*2u)==1u);
    pickup_end_cb(&cpu,PICKUP_NATIVE_END);
    assert(psx_mod_read_byte(PICKUP_TIMER+unavailable_cp*2u)==1u);
    ++sim_tick;put(private_storage+P2_POSE_TICK,sim_tick);cpu.gpr[4]=25;cpu.gpr[31]=0x80021fe8u;
    pickup_begin_cb(&cpu,PICKUP_NATIVE_BEGIN);
    cpu.gpr[4]=0;cpu.gpr[31]=0x80022004u;pickup_end_cb(&cpu,PICKUP_NATIVE_END);
    assert(psx_mod_read_byte(PICKUP_STATE+unavailable_cp)==0u&&
           psx_mod_read_byte(PICKUP_TIMER+unavailable_cp*2u)==0u);
    assert(psx_mod_read_byte(PICKUP_STATE+cp2)==1u&&psx_mod_read_byte(PICKUP_TIMER+cp2*2u)==128u);
    /* No change to a non-checkpoint state1 item. */
    assert(psx_mod_read_byte(PICKUP_STATE+13u*32u)==1u&&psx_mod_read_byte(PICKUP_TIMER+2u*13u*32u)==1u);
    psx_mod_write_byte(GP+0x21du,0); /* remaining P1 passes are mocked */
    ++sim_tick;put(private_storage+P2_POSE_TICK,sim_tick);cpu.gpr[4]=19;cpu.gpr[31]=0x80021fe8u;
    pickup_begin_cb(&cpu,PICKUP_NATIVE_BEGIN);
    for(unsigned k=0;k<3;++k)put(NATIVE_CHECKPOINT+k*4u,psx_mod_read_word(PICKUP_POS+cp1*16u+k*4u));
    psx_mod_write_byte(PICKUP_STATE+cp1,1u);psx_mod_write_byte(PICKUP_TIMER+cp1*2u,128u);
    cpu.gpr[4]=0;cpu.gpr[31]=0x80022004u;pickup_end_cb(&cpu,PICKUP_NATIVE_END);
    assert(psx_mod_read_word(private_storage+P2_CHECKPOINT_ID)==cp1+1);
    /* Native height-call mock with qualified nondegenerate tile at actual
     * latest checkpoint XZ. Only the dead actor is reset/debited. */
    respawn_x=psx_mod_read_word(NATIVE_CHECKPOINT);respawn_z=psx_mod_read_word(NATIVE_CHECKPOINT+8u);
    unsigned rx,rz;assert(terrain_region(respawn_x,respawn_z,&respawn_region,&rx,&rz));
    if(argc>=6) {
        static uint8_t ground[36u*4880u+1u];
        assert(read_file(argv[5],ground,sizeof ground,0)==36u*4880u);
        for(unsigned r=0;r<36u;++r) {
            const uint8_t *b=ground+r*4880u;
            for(unsigned k=0;k<GROUND_REGION_STRIDE;++k)
                psx_mod_write_byte(GROUND_VERTICES+r*GROUND_REGION_STRIDE+k,b[k]);
            for(unsigned k=0;k<256u;++k)
                psx_mod_write_byte(GROUND_FLAGS+r*256u+k,b[GROUND_REGION_STRIDE+k]);
        }
        const unsigned checkpoints[]={13u*32u+8u,19u*32u,19u*32u+1u,25u*32u};
        for(unsigned k=0;k<sizeof checkpoints/sizeof checkpoints[0];++k) {
            const unsigned id=checkpoints[k]; uint32_t region=0;
            const uint32_t p=PICKUP_POS+id*16u;
            assert(terrain_tile_safe(psx_mod_read_word(p),psx_mod_read_word(p+8u),&region));
            assert(region==id/PICKUP_SLOTS);
        }
        puts("BTJ original terrain guard accepted all four placed checkpoint tiles");
    } else {
        const uint32_t cell=GROUND_VERTICES+respawn_region*GROUND_REGION_STRIDE+(rz*17u+rx)*8u;
        put(cell,0);put(cell+4,0);put(cell+8,1024);put(cell+12,0);
        put(cell+136,0);put(cell+140,1024);put(cell+144,1024);put(cell+148,1024);
        psx_mod_write_byte(GROUND_FLAGS+respawn_region*256u+rx*16u+rz,0);
    }
    assert(terrain_tile_safe(respawn_x,respawn_z,&respawn_region));
    put(private_storage+P2_HEALTH,0u);mock_respawn_ground=1;
    const unsigned p1l=psx_mod_read_byte(GP+0x27cu),p2stock=psx_mod_read_word(private_storage+P2_CRYSTAL_BALANCE);
    const uint32_t p1stock=psx_mod_read_word(GP+0x380u);
    ++sim_tick;put(private_storage+P2_POSE_TICK,sim_tick);cpu.gpr[4]=19;cpu.gpr[31]=0x80021fe8u;
    cpu.gpr[31]=0x80032e98u;respawn_p2(&cpu,sim_tick);mock_respawn_ground=0;
    cpu.gpr[31]=0x80021fe8u;pickup_begin_cb(&cpu,PICKUP_NATIVE_BEGIN);
    assert(psx_mod_read_word(private_storage+P2_HEALTH)==255&&psx_mod_read_word(private_storage+P2_LIVES)==3&&psx_mod_read_word(private_storage+P2_RESPAWNS)==1);
    assert(psx_mod_read_word(root+0x18u)==respawn_x&&psx_mod_read_word(root+0x20u)==respawn_z);
    assert(psx_mod_read_word(private_storage+P2_CRYSTAL_BALANCE)==p2stock&&psx_mod_read_word(GP+0x380u)==p1stock&&psx_mod_read_byte(GP+0x27cu)==p1l);
    cpu.gpr[4]=0;cpu.gpr[31]=0x80022004u;pickup_end_cb(&cpu,PICKUP_NATIVE_END);
    put(private_storage+P2_LIVES,1);put(private_storage+P2_HEALTH,0);
    ++sim_tick;put(private_storage+P2_POSE_TICK,sim_tick);cpu.gpr[4]=19;cpu.gpr[31]=0x80021fe8u;
    cpu.gpr[31]=0x80032e98u;respawn_p2(&cpu,sim_tick);cpu.gpr[31]=0x80021fe8u;
    pickup_begin_cb(&cpu,PICKUP_NATIVE_BEGIN);
    assert(psx_mod_read_word(private_storage+P2_LIVES)==0&&psx_mod_read_word(private_storage+P2_DEATH_HANDLED)==1&&psx_mod_read_word(private_storage+P2_HEALTH)==0);
    cpu.gpr[4]=0;cpu.gpr[31]=0x80022004u;pickup_end_cb(&cpu,PICKUP_NATIVE_END);
    put(private_storage+P2_LIVES,3);put(private_storage+P2_HEALTH,255);put(private_storage+P2_DEATH_HANDLED,0);
    /* Paused cycle must not admit any new pickup. Unexpected stock mutation
     * disables the bridge rather than claiming/reconciling guessed points. */
    ++sim_tick;put(private_storage+P2_POSE_TICK,sim_tick);put(GP+0x804u,0);
    cpu.gpr[4]=30;cpu.gpr[31]=0x80021fe8u;pickup_begin_cb(&cpu,PICKUP_NATIVE_BEGIN);
    assert(psx_mod_read_word(private_storage+P2_PICKUP_BEGIN_TICK)!=sim_tick);
    put(GP+0x804u,1);pickup_begin_cb(&cpu,PICKUP_NATIVE_BEGIN);put(GP+0x380u,psx_mod_read_word(GP+0x380u)+1u);
    cpu.gpr[4]=0;cpu.gpr[31]=0x80022004u;pickup_end_cb(&cpu,PICKUP_NATIVE_END);
    assert(psx_mod_read_word(private_storage+P2_PICKUP_INIT)==2u&&psx_mod_read_word(campaign)==1000);
    puts("BTJ v12 native checkpoint and independent respawn boundary: prior pickup/regen, original checkpoint IDs and cooldown, P1/P2 directions, personal life debit and last-life wait, no P1 stock/HP mutation, pause, mismatch reject");
    /* Actual type2 contact hooks, using the owned original code identities,
     * native state/region/slot and explicit mocked renderer anchors. */
    const unsigned enemy=30u*16u;
    const uint32_t enemy_state=ENEMY_STATE+2u*enemy,enemy_ptr=0x80150000u;
    uint32_t enemy_xyz[3]={(uint32_t)-33162,(uint32_t)-896,36658u};
    if(argc>=7) {
        uint8_t monster[36u*484u+1u];
        assert(read_file(argv[6],monster,sizeof monster,0)==36u*484u);
        const uint8_t *b=monster+30u*484u;
        assert(b[480]==1u&&b[336]==2u);
        for(unsigned k=0;k<3;++k)enemy_xyz[k]=(uint32_t)b[32u+4u*k]|
            ((uint32_t)b[33u+4u*k]<<8)|((uint32_t)b[34u+4u*k]<<16)|((uint32_t)b[35u+4u*k]<<24);
    }
    put(private_storage+P2_PICKUP_INIT,1u);put(private_storage+P2_HEALTH,255u);
    put(private_storage+P2_POSE_STATE,P2_IDLE_STATE);put(private_storage+P2_POSE_FRAME,0);
    put(private_storage+P2_COMBAT_VALID,1u);put(private_storage+P2_COMBAT_DRAW,sim_tick);
    put(private_storage+P2_COMBAT_POSE,psx_mod_read_word(private_storage+P2_POSE_TICK));
    psx_mod_write_byte(ENEMY_COUNT+30u,1u);psx_mod_write_byte(ENEMY_TYPE+enemy,2u);
    psx_mod_write_byte(enemy_state,0u);psx_mod_write_byte(enemy_state+1u,0x88u);
    put(ENEMY_CENTER_PTR,enemy_ptr);
    const uint32_t hurtbase=0x8011da00u;
    put(ANIM_LENGTH_TABLE+P2_HURT_STATE*4u,4u);put(ANIM_FRAME_TABLE+P2_HURT_STATE*4u,hurtbase);
    for(unsigned k=0;k<4;++k){put(hurtbase+k*8u,1u);put(hurtbase+k*8u+4u,0x80119300u);}
    for(unsigned k=0;k<3;++k) {
        put(root+0x18u+k*4u,enemy_xyz[k]);
        put(private_storage+P2_COMBAT_ROOT+k*4u,enemy_xyz[k]);
        put(private_storage+P2_COMBAT_ORIGIN+k*4u,0u);put(0x80073944u+k*4u,0u);
        put(private_storage+P2_OUTPUT_OFFSET+k*4u,enemy_xyz[k]);
        put(private_storage+P2_OUTPUT_OFFSET+0xb0u+k*4u,enemy_xyz[k]);
        put(enemy_ptr+k*4u,enemy_xyz[k]);put(ENEMY_POS+enemy*16u+k*4u,enemy_xyz[k]);
    }
    put(GP+0x2bcu,255u);put(GP+0x1d0u,0u);put(GP+0x1ccu,0u);
    cpu.gpr[19]=30u;cpu.gpr[20]=0u;cpu.gpr[21]=enemy_state;
    put(cpu.gpr[29]+0x8cu,0x8003fdccu);
    unsigned selected=0;uint32_t center=0;
    assert(combat_context(&cpu,sim_tick,&selected,&center)&&selected==enemy&&center==enemy_ptr);
    /* Test the original live type2 broad-phase and native movement target
     * registers before testing contact. Tie goes to the original P1. */
    const uint32_t first_root=psx_mod_read_word(ROOT_SLOT),sp=cpu.gpr[29],old_first_x=psx_mod_read_word(first_root+0x18u),old_first_z=psx_mod_read_word(first_root+0x20u);
    put(private_storage+P2_GROUND_VALID,1u);
    put(first_root+0x18u,enemy_xyz[0]-8000u);put(first_root+0x20u,enemy_xyz[2]);
    put(sp+0x20u,0x800213bcu);
    cpu.gpr[17]=30u;cpu.gpr[16]=0u;cpu.gpr[19]=ENEMY_TYPE+enemy;
    cpu.gpr[18]=0x800a0cd0u+enemy*4u;cpu.gpr[5]=first_root;cpu.gpr[2]=64000000u;
    region_compare_cb(&cpu,ENEMY_REGION_COMPARE);
    assert(cpu.gpr[2]==0u&&psx_mod_read_word(private_storage+P2_ENEMY_DISPATCH)==1u);
    assert(psx_mod_read_word(first_root+0x18u)==enemy_xyz[0]-8000u);
    cpu.gpr[2]=64000000u;put(GP+0x804u,0u);
    region_compare_cb(&cpu,ENEMY_REGION_COMPARE);assert(cpu.gpr[2]==64000000u);
    put(GP+0x804u,1u);psx_mod_write_byte(ENEMY_TYPE+enemy,1u);
    region_compare_cb(&cpu,ENEMY_REGION_COMPARE);assert(cpu.gpr[2]==64000000u);
    psx_mod_write_byte(ENEMY_TYPE+enemy,2u);
    put(sp+0x20u,enemy_xyz[0]+100u);put(sp+0x28u,enemy_xyz[2]+200u);
    cpu.gpr[19]=30u;cpu.gpr[20]=0u;cpu.gpr[21]=enemy_state;
    cpu.gpr[4]=first_root;target_distance_cb(&cpu,ENEMY_TARGET_DISTANCE);
    assert(cpu.gpr[4]==root&&psx_mod_read_word(private_storage+P2_ENEMY_TARGETS)==1u);
    cpu.gpr[5]=first_root;charge_x_cb(&cpu,ENEMY_CHARGE_X);assert(cpu.gpr[5]==root);
    put(0x80073948u,512u);put(0x8008c9f4u,enemy_xyz[1]-512u-80u);
    cpu.gpr[3]=enemy_xyz[1];charge_y_cb(&cpu,ENEMY_CHARGE_Y);
    assert(cpu.gpr[3]==enemy_xyz[1]-512u);
    /* Native halfword stores are intercepted only by this harness. */
    write_u16(0x800b2d24u+enemy*2u,(uint16_t)-25);
    write_u16(0x800b31a4u+enemy*2u,20u);
    cpu.gpr[2]=0x800b3624u+enemy*2u;cpu.gpr[3]=(uint32_t)-50;
    charge_z_cb(&cpu,ENEMY_CHARGE_Z);
    assert(psx_mod_read_word(private_storage+P2_ENEMY_CHARGES)==1u);
    put(first_root+0x18u,enemy_xyz[0]);put(first_root+0x20u,enemy_xyz[2]);
    cpu.gpr[4]=first_root;target_distance_cb(&cpu,ENEMY_TARGET_DISTANCE);assert(cpu.gpr[4]==first_root);
    cpu.gpr[5]=first_root;charge_x_cb(&cpu,ENEMY_CHARGE_X);assert(cpu.gpr[5]==first_root);
    put(first_root+0x18u,enemy_xyz[0]-8000u);put(private_storage+P2_COMBAT_DRAW,sim_tick-7u);
    cpu.gpr[4]=first_root;target_distance_cb(&cpu,ENEMY_TARGET_DISTANCE);assert(cpu.gpr[4]==first_root);
    put(private_storage+P2_COMBAT_DRAW,sim_tick);put(0x80073948u,0u);put(first_root+0x18u,old_first_x);put(first_root+0x20u,old_first_z);
    puts("BTJ v15 type2 dual-player targeting: original distance and charge vector, exact tie/P1 precedence, pause/stale/other-type rejection (native stores mocked)");
    put(private_storage+P2_OUTPUT_OFFSET,enemy_xyz[0]+300u);
    damage_gate_cb(&cpu,ENEMY_DAMAGE_GATE);assert(psx_mod_read_word(private_storage+P2_HEALTH)==255u);
    put(private_storage+P2_OUTPUT_OFFSET,enemy_xyz[0]);
    put(GP+0x804u,0u);damage_gate_cb(&cpu,ENEMY_DAMAGE_GATE);
    assert(psx_mod_read_word(private_storage+P2_HEALTH)==255u);
    put(GP+0x804u,1u);put(private_storage+P2_COMBAT_DRAW,sim_tick-7u);
    damage_gate_cb(&cpu,ENEMY_DAMAGE_GATE);assert(psx_mod_read_word(private_storage+P2_HEALTH)==255u);
    put(private_storage+P2_COMBAT_DRAW,sim_tick);
    damage_gate_cb(&cpu,ENEMY_DAMAGE_GATE);
    assert(psx_mod_read_word(private_storage+P2_HEALTH)==231u&&terrain_s16(GP+0x2bcu)==255&&
           psx_mod_read_word(private_storage+P2_POSE_STATE)==P2_HURT_STATE&&psx_mod_read_byte(enemy_state)==0x1du);
    damage_gate_cb(&cpu,ENEMY_DAMAGE_GATE);assert(psx_mod_read_word(private_storage+P2_HEALTH)==231u);
    /* Actual attack-state comparison branches; test native store callback
     * only, the real original kill writes happen in the live test. */
    put(private_storage+P2_POSE_STATE,P2_ATTACK_STAND);put(private_storage+P2_POSE_FRAME,1u);
    cpu.gpr[3]=0u;attack_gate_cb(&cpu,ENEMY_ATTACK_GATE);assert(cpu.gpr[3]==7u&&psx_mod_read_word(GP+0x1d0u)==0u);
    cpu.gpr[16]=900000u;attack_compare_cb(&cpu,ENEMY_ATTACK_COMPARE);assert(cpu.gpr[16]==0u);
    cpu.gpr[3]=enemy_state;cpu.gpr[2]=0x8822u;kill_store_cb(&cpu,ENEMY_KILL_STORE);
    assert(psx_mod_read_word(private_storage+P2_COMBAT_KILLS)==1u);
    kill_store_cb(&cpu,ENEMY_KILL_STORE);assert(psx_mod_read_word(private_storage+P2_COMBAT_KILLS)==1u);
    psx_mod_write_byte(enemy_state,0x22u);damage_gate_cb(&cpu,ENEMY_DAMAGE_GATE);
    assert(psx_mod_read_word(private_storage+P2_HEALTH)==231u);
    /* P1 valid hit retains canonical priority, P2 never debits its HP. */
    psx_mod_write_byte(enemy_state,0x1du);put(GP+0x1d0u,12u);put(GP+0x1ccu,1u);
    cpu.gpr[3]=12u;attack_gate_cb(&cpu,ENEMY_ATTACK_GATE);assert(cpu.gpr[3]==12u);
    cpu.gpr[16]=100u;attack_compare_cb(&cpu,ENEMY_ATTACK_COMPARE);
    assert(cpu.gpr[16]==100u&&!psx_mod_read_word(private_storage+P2_COMBAT_PENDING));
    put(private_storage+P2_HEALTH,10u);put(private_storage+P2_POSE_STATE,P2_IDLE_STATE);
    damage_gate_cb(&cpu,ENEMY_DAMAGE_GATE);assert(psx_mod_read_word(private_storage+P2_HEALTH)==0u&&terrain_s16(GP+0x2bcu)==255);
    puts("BTJ v13 native type2 contact hook: owned identities, separate 24 HP/hurt gate, lethal clamp, native original kill branch selection, no duplicate,P1 precedence (guest execution mocked)");
    /* The original P1 native death edge must not enter the world reset.
     * Use the actual placed checkpoint, real terrain guard and a mocked
     * previous original model table. Verify both private state and native
     * world data remain unchanged except for the first actor. */
    const uint32_t p1root=psx_mod_read_word(ROOT_SLOT);
    const uint32_t cp_x=psx_mod_read_word(NATIVE_CHECKPOINT),cp_z=psx_mod_read_word(NATIVE_CHECKPOINT+8u);
    set_p1_checkpoint_cache(cp_x,0x1000u,cp_z);
    assert(psx_mod_read_word(private_storage+P1_CP_VALID)==1u);
    put(private_storage+P1_IDLE_VALID,1u);put(private_storage+P1_IDLE_Y,(uint32_t)-383);
    put(private_storage+P2_HEALTH,231u);put(private_storage+P2_POSE_STATE,P2_IDLE_STATE);
    put(GP+0x194u,0);put(GP+0x16cu,0);put(GP+0x258u,UINT32_MAX);put(GP+0x804u,1);
    put(GP+0x2bcu,0);put(GP+0x2c4u,0);psx_mod_write_byte(GP+0x27cu,5u);psx_mod_write_byte(GP+0x280u,1u);
    const uint32_t oldp1[3]={0x5000u,(uint32_t)-383,0x6000u};
    for(unsigned k=0;k<3;++k){put(0x80073944u+k*4u,0u);put(p1root+0x18u+k*4u,oldp1[k]);}
    for(unsigned i=0;i<BODY_PARTS;++i)for(unsigned k=0;k<3;++k)
        put(DRAW_OUTPUT+i*16u+k*4u,oldp1[k]+(i?12u*i:0u));
    const uint32_t saved_p2x=psx_mod_read_word(root+0x18u),saved_p2z=psx_mod_read_word(root+0x20u);
    const uint32_t saved_p2lives=psx_mod_read_word(private_storage+P2_LIVES);
    const uint32_t saved_stock=psx_mod_read_word(private_storage+P2_CRYSTAL_BALANCE);
    const uint32_t saved_shared=psx_mod_read_word(private_storage+P2_SHARED_CRYSTAL_UNITS);
    const uint32_t saved_p1stock=psx_mod_read_word(GP+0x380u);
    psx_mod_write_byte(enemy_state,0x22u);
    const uint32_t saved_pickup=psx_mod_read_byte(PICKUP_STATE+one);
    cpu.gpr[2]=1u;
    put(DRAW_OUTPUT,oldp1[0]+1u);p1_death_cb(&cpu,P1_DEATH_GATE);
    assert(cpu.gpr[2]==1u&&psx_mod_read_byte(GP+0x27cu)==5u);
    put(DRAW_OUTPUT,oldp1[0]);put(GP+0x804u,0);
    p1_death_cb(&cpu,P1_DEATH_GATE);assert(cpu.gpr[2]==1u);
    put(GP+0x804u,1);psx_mod_write_byte(GP+0x27cu,1u);
    p1_death_cb(&cpu,P1_DEATH_GATE);assert(cpu.gpr[2]==1u&&psx_mod_read_byte(GP+0x27cu)==1u);
    psx_mod_write_byte(GP+0x27cu,5u);
    p1_death_cb(&cpu,P1_DEATH_GATE);
    assert(cpu.gpr[2]==0u&&psx_mod_read_word(private_storage+P1_RESPAWNS)==1u);
    assert(terrain_s16(GP+0x2bcu)==255&&psx_mod_read_byte(GP+0x27cu)==4u&&
           psx_mod_read_byte(GP+0x280u)==0u&&psx_mod_read_word(p1root+0x18u)==cp_x&&
           psx_mod_read_word(p1root+0x20u)==cp_z);
    assert(psx_mod_read_word(DRAW_OUTPUT)==cp_x&&psx_mod_read_word(DRAW_OUTPUT+8u)==cp_z&&
           psx_mod_read_word(DRAW_OUTPUT+0xb0u)==cp_x+132u);
    assert(psx_mod_read_word(root+0x18u)==saved_p2x&&psx_mod_read_word(root+0x20u)==saved_p2z&&
           psx_mod_read_word(private_storage+P2_HEALTH)==231u&&
           psx_mod_read_word(private_storage+P2_LIVES)==saved_p2lives&&
           psx_mod_read_word(private_storage+P2_CRYSTAL_BALANCE)==saved_stock&&
           psx_mod_read_word(private_storage+P2_SHARED_CRYSTAL_UNITS)==saved_shared&&
           psx_mod_read_word(GP+0x380u)==saved_p1stock&&
           psx_mod_read_byte(PICKUP_STATE+one)==saved_pickup&&psx_mod_read_byte(enemy_state)==0x22u);
    p1_death_cb(&cpu,P1_DEATH_GATE);
    assert(psx_mod_read_byte(GP+0x27cu)==4u&&psx_mod_read_word(private_storage+P1_RESPAWNS)==1u);
    puts("BTJ v14 P1 isolated native death edge: one life, actual checkpoint, translated anchors, P2 state and common world preserved; stale/paused/last life rejected (mocked guest)");
    /* Actual native mechanic table and exact hook identity; native model
     * transformation/GTE output is mocked here, tested live separately. */
    const unsigned tid=30u*32u;
    assert(regen_census()&&psx_mod_read_byte(MECHANIC_TYPE+tid)==0u);
    const uint32_t trapx=psx_mod_read_word(MECHANIC_POS+tid*16u),
       trapy=psx_mod_read_word(MECHANIC_POS+tid*16u+4u),trapz=psx_mod_read_word(MECHANIC_POS+tid*16u+8u);
    const uint32_t tsp=0x801ff800u;
    cpu.gpr[29]=tsp;cpu.gpr[22]=0u;
    put(tsp+0x354u,0x80021048u);put(tsp+0x298u,30u);put(tsp+0x2a0u,0u);
    put(tsp+0x280u,trapx);put(tsp+0x284u,trapy);put(tsp+0x288u,trapz);
    const uint32_t vertices[4]={trap_local_point(trapx-100u,trapz-100u),trap_local_point(trapx+100u,trapz-100u),
                              trap_local_point(trapx+100u,trapz+100u),trap_local_point(trapx-100u,trapz+100u)};
    const uint32_t pp=trap_local_point(trapx+800u,trapz);
    const unsigned offsets[4]={0x228u,0x230u,0x238u,0x240u},regs[4]={30u,18u,17u,2u};
    for(unsigned k=0;k<4;++k){put(tsp+offsets[k],vertices[k]);cpu.gpr[regs[k]]=(uint32_t)trap_cross(pp,vertices[k],vertices[(k+1)%4]);}
    assert(trap_inside(trap_local_point(trapx,trapz),vertices)&&!trap_inside(pp,vertices));
    const uint32_t degenerate[4]={vertices[0],vertices[0],vertices[0],vertices[0]};
    assert(!trap_inside(vertices[0],degenerate));
    put(tsp+0x248u,pp);put(p1root+0x18u,trapx+800u);put(p1root+0x20u,trapz);
    put(private_storage+P2_PICKUP_INIT,1u);put(private_storage+P2_HEALTH,255u);
    put(private_storage+P2_GROUND_VALID,1u);put(private_storage+P2_COMBAT_VALID,1u);
    put(private_storage+P2_COMBAT_DRAW,sim_tick);put(private_storage+P2_COMBAT_POSE,psx_mod_read_word(private_storage+P2_POSE_TICK));
    put(private_storage+P2_POSE_STATE,P2_IDLE_STATE);
    put(root+0x18u,trapx+200u);put(root+0x1cu,trapy);put(root+0x20u,trapz);
    put(private_storage+P2_COMBAT_ROOT,trapx+200u);put(private_storage+P2_COMBAT_ROOT+4u,trapy);put(private_storage+P2_COMBAT_ROOT+8u,trapz);
    put(ANIM_LENGTH_TABLE+P2_TRAP_HURT_STATE*4u,4u);put(ANIM_FRAME_TABLE+P2_TRAP_HURT_STATE*4u,hurtbase);
    trap_cb(&cpu,TRAP_POLYGON_GATE);assert(psx_mod_read_word(private_storage+P2_HEALTH)==255u);
    put(root+0x18u,trapx);put(private_storage+P2_COMBAT_ROOT,trapx);
    put(root+0x1cu,trapy-390u);put(private_storage+P2_COMBAT_ROOT+4u,trapy-390u);
    trap_cb(&cpu,TRAP_POLYGON_GATE);assert(psx_mod_read_word(private_storage+P2_HEALTH)==255u);
    put(root+0x1cu,trapy);put(private_storage+P2_COMBAT_ROOT+4u,trapy);
    cpu.gpr[30]^=1u;trap_cb(&cpu,TRAP_POLYGON_GATE);assert(psx_mod_read_word(private_storage+P2_HEALTH)==255u);cpu.gpr[30]^=1u;
    put(GP+0x804u,0u);trap_cb(&cpu,TRAP_POLYGON_GATE);assert(psx_mod_read_word(private_storage+P2_HEALTH)==255u);put(GP+0x804u,1u);
    trap_cb(&cpu,TRAP_POLYGON_GATE);
    assert(psx_mod_read_word(private_storage+P2_HEALTH)==239u&&terrain_s16(GP+0x2bcu)==255&&
           psx_mod_read_word(private_storage+P2_POSE_STATE)==P2_TRAP_HURT_STATE&&psx_mod_read_word(private_storage+P2_TRAP_HITS)==1u);
    trap_cb(&cpu,TRAP_POLYGON_GATE);assert(psx_mod_read_word(private_storage+P2_HEALTH)==239u);
    put(private_storage+P2_POSE_STATE,P2_IDLE_STATE);put(private_storage+P2_HEALTH,5u);
    trap_cb(&cpu,TRAP_POLYGON_GATE);assert(!psx_mod_read_word(private_storage+P2_HEALTH)&&terrain_s16(GP+0x2bcu)==255);
    puts("BTJ v16 actual mechanic table/identity, original polygon orientation, individual 16HP and clip57; outside/height/pause/native-result mismatch and hurt-repeat rejection (geometry mocked)");
    /* Actual type2 table, exact original phase/branch identities, but
     * synthetic 5-point geometry for native stack boundary unit checks. */
    const unsigned fid=19u*32u;
    assert(regen_census()&&psx_mod_read_byte(MECHANIC_TYPE+fid)==2u);
    const uint32_t fx=psx_mod_read_word(MECHANIC_POS+fid*16u),
       fy=psx_mod_read_word(MECHANIC_POS+fid*16u+4u),fz=psx_mod_read_word(MECHANIC_POS+fid*16u+8u);
    const uint32_t poly[5]={trap_local_point(fx-100u,fz-100u),trap_local_point(fx+100u,fz-100u),
        trap_local_point(fx+100u,fz+50u),trap_local_point(fx,fz+100u),trap_local_point(fx-100u,fz+50u)};
    const uint32_t fp1=trap_local_point(fx+1100u,fz);
    const unsigned fregs[5]={30u,18u,17u,16u,2u},fpcs[4]={FATAL_GATE_0,FATAL_GATE_1,FATAL_GATE_2,FATAL_GATE_3};
    cpu.gpr[22]=2u;put(tsp+0x298u,19u);put(tsp+0x2a0u,0u);
    put(tsp+0x310u,MECHANIC_PHASE+fid);psx_mod_write_byte(MECHANIC_PHASE+fid,1u);
    put(tsp+0x250u,fp1);put(p1root+0x18u,fx+1100u);put(p1root+0x20u,fz);
    for(unsigned k=0;k<5;++k){put(tsp+0x228u+8u*k,poly[k]);cpu.gpr[fregs[k]]=(uint32_t)trap_cross(fp1,poly[k],poly[(k+1)%5]);}
    assert(trap_inside_n(trap_local_point(fx,fz),poly,5u)&&!trap_inside_n(fp1,poly,5u));
    put(root+0x18u,fx);put(root+0x1cu,fy);put(root+0x20u,fz);
    put(private_storage+P2_COMBAT_ROOT,fx);put(private_storage+P2_COMBAT_ROOT+4u,fy);put(private_storage+P2_COMBAT_ROOT+8u,fz);
    put(private_storage+P2_HEALTH,255u);put(private_storage+P2_LIVES,5u);
    put(private_storage+P2_DEATH_HANDLED,0u);put(private_storage+P2_FALL_STEPS,0u);
    put(private_storage+P2_POSE_STATE,P2_IDLE_STATE);
    fatal_cb[0](&cpu,FATAL_GATE_0);assert(psx_mod_read_word(private_storage+P2_HEALTH)==255u);
    psx_mod_write_byte(MECHANIC_PHASE+fid,0u);
    put(private_storage+P2_POSE_STATE,P2_JUMP_STAND);fatal_cb[0](&cpu,FATAL_GATE_0);
    assert(psx_mod_read_word(private_storage+P2_HEALTH)==255u);put(private_storage+P2_POSE_STATE,P2_IDLE_STATE);
    put(root+0x18u,fx+250u);put(private_storage+P2_COMBAT_ROOT,fx+250u);
    fatal_cb[0](&cpu,FATAL_GATE_0);assert(psx_mod_read_word(private_storage+P2_HEALTH)==255u);
    put(root+0x18u,fx);put(private_storage+P2_COMBAT_ROOT,fx);
    cpu.gpr[2]^=1u;fatal_cb[0](&cpu,FATAL_GATE_0);assert(psx_mod_read_word(private_storage+P2_HEALTH)==255u);cpu.gpr[2]^=1u;
    put(GP+0x804u,0u);fatal_cb[0](&cpu,FATAL_GATE_0);assert(psx_mod_read_word(private_storage+P2_HEALTH)==255u);put(GP+0x804u,1u);
    for(unsigned k=0;k<4;++k) {
        put(private_storage+P2_HEALTH,255u);
        fatal_cb[k](&cpu,fpcs[k]);assert(!psx_mod_read_word(private_storage+P2_HEALTH)&&
               psx_mod_read_word(private_storage+P2_FATAL_HITS)==k+1u&&
               psx_mod_read_word(private_storage+P2_FATAL_LAST_ID)==fid+1u&&
               psx_mod_read_word(private_storage+P2_LIVES)==5u&&terrain_s16(GP+0x2bcu)==255&&
               psx_mod_read_byte(GP+0x27cu)==4u&&!psx_mod_read_byte(GP+0x280u));
        fatal_cb[k](&cpu,fpcs[k]);assert(psx_mod_read_word(private_storage+P2_FATAL_HITS)==k+1u);
    }
    puts("BTJ v17 fatal type2 polygons: all four native identities, phase/airborne/edge/pause/mismatch gate, one personal death request without P1 or duplicate debit (geometry mocked)");
    /* Actual type2 placement in a synthetic unvisited native region
     * list. Check the real guarded list/dispatch/register callbacks,
     * including dead native slot progress, without executing guest AI. */
    put(private_storage+P2_HEALTH,255u);put(private_storage+P2_GROUND_VALID,1u);
    put(private_storage+P2_COMBAT_VALID,1u);put(private_storage+P2_COMBAT_DRAW,sim_tick);
    put(private_storage+P2_COMBAT_POSE,psx_mod_read_word(private_storage+P2_POSE_TICK));
    for(unsigned k=0;k<3;++k){put(root+0x18u+4u*k,enemy_xyz[k]);put(private_storage+P2_COMBAT_ROOT+4u*k,enemy_xyz[k]);
                             put(0x80073944u+4u*k,enemy_xyz[k]-1000u);put(ENEMY_POS+enemy*16u+4u*k,enemy_xyz[k]);}
    put(p1root+0x18u,enemy_xyz[0]-10000u);put(p1root+0x20u,enemy_xyz[2]);
    psx_mod_write_byte(ENEMY_COUNT+30u,2u);psx_mod_write_byte(ENEMY_TYPE+enemy,2u);
    psx_mod_write_byte(ENEMY_TYPE+enemy+1u,0u);
    psx_mod_write_byte(enemy_state,0x22u); /* native dead slot continues */
    psx_mod_write_byte(REGION_COUNT,2u);
    uint8_t list_before[36];for(unsigned k=0;k<36u;++k){list_before[k]=(uint8_t)(k<2u?k:100u+k);psx_mod_write_byte(REGION_LIST+k,list_before[k]);}
    remote_begin_cb(&cpu,REMOTE_REGION_BEGIN);
    assert(psx_mod_read_byte(REGION_COUNT)==3u&&psx_mod_read_byte(REGION_LIST+2u)==30u&&remote_region_active(30u));
    remote_begin_cb(&cpu,REMOTE_REGION_BEGIN);
    assert(psx_mod_read_byte(REGION_COUNT)==3u&&psx_mod_read_word(private_storage+P2_REMOTE_PASSES)==1u);
    cpu.gpr[29]=tsp;put(tsp+0x20u,0x800213bcu);cpu.gpr[17]=30u;cpu.gpr[16]=0u;cpu.gpr[19]=ENEMY_TYPE+enemy;
    cpu.gpr[18]=0x800a0cd0u+enemy*4u;cpu.gpr[5]=p1root;cpu.gpr[2]=100000000u;
    region_compare_cb(&cpu,ENEMY_REGION_COMPARE);assert(cpu.gpr[2]==0u&&psx_mod_read_word(private_storage+P2_REMOTE_DISPATCH)==1u);
    cpu.gpr[16]=1u;cpu.gpr[19]=ENEMY_TYPE+enemy+1u;cpu.gpr[18]+=4u;cpu.gpr[2]=0u;
    region_compare_cb(&cpu,ENEMY_REGION_COMPARE);assert(cpu.gpr[2]==45000000u);
    remote_end_cb(&cpu,REMOTE_REGION_END);
    assert(psx_mod_read_byte(REGION_COUNT)==2u&&!remote_region_active(30u)&&psx_mod_read_word(private_storage+P2_REMOTE_RESTORES)==1u);
    for(unsigned k=0;k<36u;++k)assert(psx_mod_read_byte(REGION_LIST+k)==list_before[k]);
    psx_mod_write_byte(REGION_LIST+1u,30u);remote_begin_cb(&cpu,REMOTE_REGION_BEGIN);
    assert(psx_mod_read_byte(REGION_COUNT)==2u&&!remote_region_active(30u));
    psx_mod_write_byte(REGION_LIST+1u,0u);remote_begin_cb(&cpu,REMOTE_REGION_BEGIN);
    assert(psx_mod_read_byte(REGION_COUNT)==2u);psx_mod_write_byte(REGION_LIST+1u,1u);
    put(GP+0x804u,0u);remote_begin_cb(&cpu,REMOTE_REGION_BEGIN);assert(psx_mod_read_byte(REGION_COUNT)==2u);
    put(GP+0x804u,1u);put(0x80073944u,enemy_xyz[0]+30001u);
    remote_begin_cb(&cpu,REMOTE_REGION_BEGIN);assert(psx_mod_read_byte(REGION_COUNT)==2u);
    put(0x80073944u,enemy_xyz[0]-1000u);
    remote_begin_cb(&cpu,REMOTE_REGION_BEGIN);assert(psx_mod_read_byte(REGION_COUNT)==3u);
    psx_mod_write_byte(REGION_LIST+2u,29u);remote_end_cb(&cpu,REMOTE_REGION_END);
    assert(psx_mod_read_word(private_storage+P2_REMOTE_ERROR)==1u&&psx_mod_read_byte(REGION_COUNT)==2u);
    for(unsigned k=0;k<36u;++k)assert(psx_mod_read_byte(REGION_LIST+k)==list_before[k]);
    remote_begin_cb(&cpu,REMOTE_REGION_BEGIN);assert(psx_mod_read_byte(REGION_COUNT)==2u);
    puts("BTJ v18 native region union: actual type2 placement, exact native count/list restore, existing/duplicate/paused/projection rejection, remote non-type2 skip and persistent error gate (guest AI mocked)");
    /* Separate native mechanism pass, real original type2 placement.
     * P1 deliberately wraps to the same region-local polygon coordinates
     * despite being one whole region distant; only P2 may die. */
    put(private_storage+P2_REMOTE_ERROR,0u);put(private_storage+P2_HEALTH,255u);
    put(private_storage+P2_LIVES,5u);put(private_storage+P2_POSE_STATE,P2_IDLE_STATE);
    put(private_storage+P2_DEATH_HANDLED,0u);put(private_storage+P2_FALL_STEPS,0u);
    for(unsigned k=0;k<3;++k){const uint32_t coord=psx_mod_read_word(MECHANIC_POS+fid*16u+4u*k);
        put(root+0x18u+4u*k,coord);put(private_storage+P2_COMBAT_ROOT+4u*k,coord);put(0x80073944u+4u*k,coord-1000u);}
    put(p1root+0x18u,fx+16384u);put(p1root+0x20u,fz);
    const uint32_t alias=trap_local_point(fx+16384u,fz);
    assert(alias==trap_local_point(fx,fz)&&trap_inside_n(alias,poly,5u));
    mech_begin_cb(&cpu,REMOTE_MECH_BEGIN);
    assert(psx_mod_read_word(private_storage+P2_REMOTE_ACTIVE)==2u&&remote_region_active(19u)&&
           psx_mod_read_byte(REGION_COUNT)==3u&&psx_mod_read_byte(REGION_LIST+2u)==19u);
    cpu.gpr[29]=tsp;cpu.gpr[22]=2u;put(tsp+0x354u,0x80021048u);
    put(tsp+0x298u,19u);put(tsp+0x2a0u,0u);put(tsp+0x310u,MECHANIC_PHASE+fid);
    cpu.gpr[8]=268435456u;mech_range_cb(&cpu,REMOTE_MECH_RANGE);assert(cpu.gpr[8]==0u);
    put(tsp+0x2a0u,1u);cpu.gpr[22]=0u;cpu.gpr[8]=0u;mech_range_cb(&cpu,REMOTE_MECH_RANGE);
    assert(cpu.gpr[8]==65000001u);put(tsp+0x2a0u,0u);cpu.gpr[22]=2u;
    cpu.gpr[16]=REGION_LIST+2u;cpu.gpr[4]=19u;cpu.gpr[31]=0x80021054u;mech_aux1_cb(&cpu,REMOTE_MECH_AUX1);assert(cpu.gpr[4]==36u);
    cpu.gpr[4]=19u;cpu.gpr[16]=REGION_LIST+3u;cpu.gpr[31]=0x80021060u;mech_aux2_cb(&cpu,REMOTE_MECH_AUX2);assert(cpu.gpr[4]==36u);
    cpu.gpr[4]=0u;cpu.gpr[16]=REGION_LIST;cpu.gpr[31]=0x80021054u;mech_aux1_cb(&cpu,REMOTE_MECH_AUX1);assert(cpu.gpr[4]==0u);
    put(tsp+0x250u,alias);
    for(unsigned k=0;k<5;++k){put(tsp+0x228u+8u*k,poly[k]);cpu.gpr[fregs[k]]=(uint32_t)trap_cross(alias,poly[k],poly[(k+1)%5]);}
    fatal_cb[0](&cpu,FATAL_GATE_0);
    assert(!psx_mod_read_word(private_storage+P2_HEALTH)&&psx_mod_read_word(private_storage+P2_REMOTE_MECH_FATAL)==1u&&
           cpu.gpr[30]==1u&&cpu.gpr[18]==UINT32_MAX&&terrain_s16(GP+0x2bcu)==255&&
           psx_mod_read_byte(GP+0x27cu)==4u&&!psx_mod_read_byte(GP+0x280u));
    cpu.gpr[2]=0u;mech_tail_cb(&cpu,REMOTE_MECH_FATAL_TAIL);assert(cpu.gpr[2]==1u);
    mech_end_cb(&cpu,REMOTE_MECH_END);
    assert(!psx_mod_read_word(private_storage+P2_REMOTE_ACTIVE)&&psx_mod_read_word(private_storage+P2_REMOTE_MECH_RESTORES)==1u&&
           psx_mod_read_byte(REGION_COUNT)==2u);
    for(unsigned k=0;k<36u;++k)assert(psx_mod_read_byte(REGION_LIST+k)==list_before[k]);
    cpu.gpr[2]=0u;mech_tail_cb(&cpu,REMOTE_MECH_FATAL_TAIL);assert(cpu.gpr[2]==0u);
    puts("BTJ v19 remote mechanic pass: native type2 range expansion, original aux early-return, wrapped P1 polygon alias suppressed, independent P2 fatal request and exact original list restore (geometry mocked)");
    /* Actual type0 slot25/0, with P1 one region away at the same
     * wrapped coordinates. Verify remote-only range, height and pose
     * scratch substitutions and damage guards, no P1 debit. */
    const unsigned mid=25u*32u;
    assert(psx_mod_read_byte(MECHANIC_TYPE+mid)==0u);
    const uint32_t mx=psx_mod_read_word(MECHANIC_POS+mid*16u),
       my=psx_mod_read_word(MECHANIC_POS+mid*16u+4u),mz=psx_mod_read_word(MECHANIC_POS+mid*16u+8u);
    const uint32_t mverts[4]={trap_local_point(mx-100u,mz-100u),trap_local_point(mx+100u,mz-100u),
                    trap_local_point(mx+100u,mz+100u),trap_local_point(mx-100u,mz+100u)};
    const uint32_t mp1=trap_local_point(mx+16384u,mz);
    assert(mp1==trap_local_point(mx,mz)&&trap_inside(mp1,mverts));
    put(private_storage+P2_HEALTH,255u);put(private_storage+P2_POSE_STATE,P2_IDLE_STATE);
    put(private_storage+P2_DEATH_HANDLED,0u);put(private_storage+P2_FALL_STEPS,0u);
    put(root+0x18u,mx);put(root+0x1cu,my+100u);put(root+0x20u,mz);
    put(private_storage+P2_COMBAT_ROOT,mx);put(private_storage+P2_COMBAT_ROOT+4u,my+100u);put(private_storage+P2_COMBAT_ROOT+8u,mz);
    put(0x80073944u,mx-1000u);put(0x80073948u,my-1000u);put(0x8007394cu,mz-1000u);
    put(p1root+0x18u,mx+16384u);put(p1root+0x20u,mz);
    mech_begin_cb(&cpu,REMOTE_MECH_BEGIN);
    assert(remote_region_active(25u)&&psx_mod_read_word(private_storage+P2_REMOTE_ACTIVE)==2u);
    cpu.gpr[22]=0u;put(tsp+0x298u,25u);put(tsp+0x2a0u,0u);put(tsp+0x354u,0x80021048u);
    put(tsp+0x2b0u,0xdeadbeefu);cpu.gpr[8]=268435456u;
    mech_range_cb(&cpu,REMOTE_MECH_RANGE);
    assert(cpu.gpr[8]==0u&&psx_mod_read_word(tsp+0x2b0u)==100u);
    cpu.gpr[2]=1u;move_sweep_cb(&cpu,REMOTE_MOVE_SWEPT_GATE);assert(cpu.gpr[2]==0u);
    cpu.gpr[3]=57u;move_pose_cb(&cpu,REMOTE_MOVE_POSE_GATE);assert(cpu.gpr[3]==0u);
    put(private_storage+P2_POSE_STATE,P2_TRAP_HURT_STATE);
    move_pose_cb(&cpu,REMOTE_MOVE_POSE_GATE);assert(cpu.gpr[3]==57u);
    put(private_storage+P2_POSE_STATE,P2_IDLE_STATE);
    put(tsp+0x280u,mx);put(tsp+0x284u,my);put(tsp+0x288u,mz);put(tsp+0x248u,mp1);
    for(unsigned k=0;k<4;++k){put(tsp+offsets[k],mverts[k]);cpu.gpr[regs[k]]=(uint32_t)trap_cross(mp1,mverts[k],mverts[(k+1u)%4u]);}
    trap_cb(&cpu,TRAP_POLYGON_GATE);
    assert(psx_mod_read_word(private_storage+P2_HEALTH)==239u&&psx_mod_read_word(private_storage+P2_REMOTE_MOVING_HITS)==1u&&
           cpu.gpr[30]==1u&&cpu.gpr[18]==UINT32_MAX&&terrain_s16(GP+0x2bcu)==255);
    cpu.gpr[2]=0u;move_tail_cb(&cpu,REMOTE_MOVE_TAIL);assert(cpu.gpr[2]==57u);
    cpu.gpr[2]=0u;move_sweep_tail_cb(&cpu,REMOTE_MOVE_SWEPT_TAIL);assert(cpu.gpr[2]==57u);
    mech_end_cb(&cpu,REMOTE_MECH_END);
    assert(!psx_mod_read_word(private_storage+P2_REMOTE_ACTIVE)&&!psx_mod_read_word(private_storage+P2_REMOTE_ERROR)&&psx_mod_read_byte(REGION_COUNT)==2u);
    for(unsigned k=0;k<36u;++k)assert(psx_mod_read_byte(REGION_LIST+k)==list_before[k]);
    cpu.gpr[2]=1u;move_sweep_cb(&cpu,REMOTE_MOVE_SWEPT_GATE);assert(cpu.gpr[2]==1u);
    cpu.gpr[3]=57u;move_pose_cb(&cpu,REMOTE_MOVE_POSE_GATE);assert(cpu.gpr[3]==57u);
    cpu.gpr[2]=0u;move_tail_cb(&cpu,REMOTE_MOVE_TAIL);assert(cpu.gpr[2]==0u);
    puts("BTJ v20 remote type0 native scratch height, isolated P2 polygon hit, both P1 damage guards, exact restore and no non-remote mutation (geometry mocked)");
    /* Remote type0 native previous/current NCLIP argument substitution.
     * Synthetic geometry here, exact original data and instruction sites. */
    put(private_storage+P2_HEALTH,255u);put(private_storage+P2_POSE_STATE,P2_IDLE_STATE);
    put(root+0x18u,mx);put(root+0x1cu,my);put(root+0x20u,mz+200u);
    put(private_storage+P2_COMBAT_ROOT,mx);put(private_storage+P2_COMBAT_ROOT+4u,my);put(private_storage+P2_COMBAT_ROOT+8u,mz+200u);
    put(private_storage+P2_COMBAT_DRAW,sim_tick);put(private_storage+P2_COMBAT_VALID,1u);
    put(private_storage+P2_PREVIOUS_X,mx);put(private_storage+P2_PREVIOUS_Z,mz-200u);
    put(private_storage+P2_PREVIOUS_TICK,sim_tick-3u);
    mech_begin_cb(&cpu,REMOTE_MECH_BEGIN);assert(remote_region_active(25u));
    cpu.gpr[22]=0u;put(tsp+0x298u,25u);put(tsp+0x2a0u,0u);
    put(tsp+0x280u,mx);put(tsp+0x284u,my);put(tsp+0x288u,mz);
    const uint32_t oldp=trap_local_point(mx,mz-200u),newp=trap_local_point(mx,mz+200u);
    const uint32_t sa=trap_local_point(mx-100u,mz),sb=trap_local_point(mx+100u,mz);
    put(tsp+0x228u,sa);put(tsp+0x230u,sb);
    cpu.gpr[2]=1u;move_sweep_cb(&cpu,REMOTE_MOVE_SWEPT_GATE);assert(cpu.gpr[2]==1u);
    cpu.gpr[2]=57u;swept_pose_cb(&cpu,SWEEP_POSE_GATE);assert(cpu.gpr[2]==0u);
    swept_old_cb(&cpu,SWEEP_OLD_GATE);assert(cpu.gpr[4]==oldp);
    cpu.gpr[30]=(uint32_t)trap_cross(oldp,sa,sb);
    swept_new_cb(&cpu,SWEEP_NEW_GATE);assert(cpu.gpr[4]==newp&&psx_mod_read_word(tsp+0x240u)==oldp&&psx_mod_read_word(tsp+0x248u)==newp);
    cpu.gpr[18]=(uint32_t)trap_cross(newp,sa,sb);
    cpu.gpr[17]=(uint32_t)trap_cross(oldp,newp,sa);
    cpu.gpr[2]=cpu.gpr[17]^(uint32_t)trap_cross(oldp,newp,sb);
    assert(cpu.gpr[2]&0x80000000u);
    swept_contact_cb(&cpu,SWEEP_CONTACT_GATE);
    assert(cpu.gpr[2]==0u&&psx_mod_read_word(private_storage+P2_HEALTH)==239u&&
           psx_mod_read_word(private_storage+P2_SWEPT_HITS)==1u&&terrain_s16(GP+0x2bcu)==255);
    cpu.gpr[2]=UINT32_MAX;swept_contact_cb(&cpu,SWEEP_CONTACT_GATE);
    assert(cpu.gpr[2]==0u&&psx_mod_read_word(private_storage+P2_HEALTH)==239u);
    put(private_storage+P2_PREVIOUS_TICK,sim_tick-7u);cpu.gpr[2]=1u;
    move_sweep_cb(&cpu,REMOTE_MOVE_SWEPT_GATE);assert(cpu.gpr[2]==0u);
    put(private_storage+P2_PREVIOUS_TICK,sim_tick-3u);put(private_storage+P2_PREVIOUS_X,mx+2000u);cpu.gpr[2]=1u;
    move_sweep_cb(&cpu,REMOTE_MOVE_SWEPT_GATE);assert(cpu.gpr[2]==0u);
    mech_end_cb(&cpu,REMOTE_MECH_END);
    cpu.gpr[4]=0x1234u;swept_old_cb(&cpu,SWEEP_OLD_GATE);assert(cpu.gpr[4]==0x1234u);
    puts("BTJ v21 remote swept: original point arguments, native sign/XOR confirmation, isolated private debit, repeated/stale/teleport/nonremote rejection (geometry mocked)");
    /* Original listed region: preserve P1 when eligible, admit P2
     * independent contact only when P1 native gates reject. */
    psx_mod_write_byte(REGION_COUNT,1u);psx_mod_write_byte(REGION_LIST,25u);
    put(private_storage+P2_HEALTH,255u);put(private_storage+P2_POSE_STATE,P2_IDLE_STATE);
    put(root+0x18u,mx);put(root+0x1cu,my+100u);put(root+0x20u,mz);
    put(private_storage+P2_COMBAT_ROOT,mx);put(private_storage+P2_COMBAT_ROOT+4u,my+100u);put(private_storage+P2_COMBAT_ROOT+8u,mz);
    put(private_storage+P2_COMBAT_DRAW,sim_tick);put(private_storage+P2_COMBAT_VALID,1u);
    put(GP+0x1d0u,0u);put(p1root+0x18u,mx+100u);put(p1root+0x20u,mz);
    put(tsp+0x2b0u,0u);cpu.gpr[8]=10000u;cpu.gpr[22]=0u;
    mech_range_cb(&cpu,REMOTE_MECH_RANGE);
    assert(cpu.gpr[8]==10000u&&psx_mod_read_word(tsp+0x2b0u)==0u&&!local_moving_context(&cpu));
    /* P1 height/hurt independently reject; local scratch may use P2,
     * but neither original P1 global condition is altered. */
    put(tsp+0x2b0u,200u);cpu.gpr[8]=10000u;mech_range_cb(&cpu,REMOTE_MECH_RANGE);
    assert(local_moving_context(&cpu)&&cpu.gpr[8]==0u&&psx_mod_read_word(tsp+0x2b0u)==100u);
    put(tsp+0x2b0u,0u);put(GP+0x1d0u,57u);cpu.gpr[8]=10000u;mech_range_cb(&cpu,REMOTE_MECH_RANGE);
    assert(local_moving_context(&cpu)&&cpu.gpr[8]==0u&&psx_mod_read_word(GP+0x1d0u)==57u);
    put(GP+0x1d0u,0u);put(tsp+0x2b0u,0u);
    put(p1root+0x18u,mx+2000u);cpu.gpr[8]=4000001u;
    mech_range_cb(&cpu,REMOTE_MECH_RANGE);
    assert(cpu.gpr[8]==4000001u&&!local_moving_context(&cpu));
    cpu.gpr[8]=4000000u;mech_range_cb(&cpu,REMOTE_MECH_RANGE);
    assert(cpu.gpr[8]==0u&&psx_mod_read_word(tsp+0x2b0u)==100u&&local_moving_context(&cpu)&&!remote_moving_context(&cpu));
    const uint32_t local_p1=trap_local_point(mx+2000u,mz),remote_hits=psx_mod_read_word(private_storage+P2_REMOTE_MOVING_HITS);
    put(tsp+0x280u,mx);put(tsp+0x284u,my);put(tsp+0x288u,mz);put(tsp+0x248u,local_p1);
    for(unsigned k=0;k<4;++k){put(tsp+offsets[k],mverts[k]);cpu.gpr[regs[k]]=(uint32_t)trap_cross(local_p1,mverts[k],mverts[(k+1u)%4u]);}
    trap_cb(&cpu,TRAP_POLYGON_GATE);
    assert(psx_mod_read_word(private_storage+P2_HEALTH)==239u&&terrain_s16(GP+0x2bcu)==255&&
           psx_mod_read_word(private_storage+P2_REMOTE_MOVING_HITS)==remote_hits&&cpu.gpr[30]==1u&&cpu.gpr[18]==UINT32_MAX);
    cpu.gpr[2]=0u;move_tail_cb(&cpu,REMOTE_MOVE_TAIL);assert(cpu.gpr[2]==57u);
    mech_end_cb(&cpu,REMOTE_MECH_END);assert(!local_moving_context(&cpu)&&!psx_mod_read_word(private_storage+P2_LOCAL_MECH_TAG));
    cpu.gpr[2]=0u;move_tail_cb(&cpu,REMOTE_MOVE_TAIL);assert(cpu.gpr[2]==0u);
    puts("BTJ v22 original listed-region type0 P1 gate preservation, exact native distance rejection, private P2 second-polygon damage and tag cleared without appended-region count (geometry mocked)");
    /* Both actors eligible in the original region: preserve the entire
     * original P1 register path while P2 evaluates the same line. */
    put(private_storage+P2_HEALTH,255u);put(private_storage+P2_POSE_STATE,P2_IDLE_STATE);
    put(root+0x18u,mx);put(root+0x1cu,my);put(root+0x20u,mz+200u);
    put(private_storage+P2_COMBAT_ROOT,mx);put(private_storage+P2_COMBAT_ROOT+4u,my);put(private_storage+P2_COMBAT_ROOT+8u,mz+200u);
    put(private_storage+P2_COMBAT_DRAW,sim_tick);put(private_storage+P2_COMBAT_VALID,1u);
    put(private_storage+P2_PREVIOUS_X,mx);put(private_storage+P2_PREVIOUS_Z,mz-200u);put(private_storage+P2_PREVIOUS_TICK,sim_tick-3u);
    put(p1root+0x18u,mx);put(p1root+0x20u,mz+200u);put(0x800b3afcu,mx);put(0x800b3b04u,mz-200u);
    put(tsp+0x2b0u,0u);cpu.gpr[8]=40000u;put(GP+0x1d0u,0u);
    mech_range_cb(&cpu,REMOTE_MECH_RANGE);assert(cpu.gpr[8]==40000u&&!local_moving_context(&cpu));
    put(tsp+0x228u,sa);put(tsp+0x230u,sb);put(tsp+0x240u,oldp);put(tsp+0x248u,newp);
    const uint32_t previous_hits=psx_mod_read_word(private_storage+P2_SWEPT_HITS);
    cpu.gpr[4]=oldp;swept_old_cb(&cpu,SWEEP_OLD_GATE);assert(cpu.gpr[4]==oldp);
    cpu.gpr[30]=(uint32_t)trap_cross(oldp,sa,sb);cpu.gpr[4]=newp;
    swept_new_cb(&cpu,SWEEP_NEW_GATE);assert(cpu.gpr[4]==newp&&psx_mod_read_word(tsp+0x240u)==oldp&&psx_mod_read_word(tsp+0x248u)==newp);
    cpu.gpr[18]=(uint32_t)trap_cross(newp,sa,sb)^1u;dual_swept_cb(&cpu,SWEEP_DUAL_DECISION);
    assert(psx_mod_read_word(private_storage+P2_HEALTH)==255u);
    cpu.gpr[4]=oldp;swept_old_cb(&cpu,SWEEP_OLD_GATE);cpu.gpr[30]=(uint32_t)trap_cross(oldp,sa,sb);cpu.gpr[4]=newp;
    swept_new_cb(&cpu,SWEEP_NEW_GATE);cpu.gpr[18]=(uint32_t)trap_cross(newp,sa,sb);
    CPUState dual_before=cpu;dual_swept_cb(&cpu,SWEEP_DUAL_DECISION);
    assert(!memcmp(&cpu,&dual_before,sizeof cpu)&&psx_mod_read_word(private_storage+P2_HEALTH)==239u&&
           psx_mod_read_word(private_storage+P2_SWEPT_HITS)==previous_hits+1u&&terrain_s16(GP+0x2bcu)==255);
    dual_swept_cb(&cpu,SWEEP_DUAL_DECISION);assert(psx_mod_read_word(private_storage+P2_HEALTH)==239u);
    put(private_storage+P2_HEALTH,255u);put(private_storage+P2_POSE_STATE,P2_IDLE_STATE);
    put(GP+0x1d0u,57u);cpu.gpr[3]=57u;move_pose_cb(&cpu,REMOTE_MOVE_POSE_GATE);
    assert(cpu.gpr[3]==0u&&psx_mod_read_word(GP+0x1d0u)==57u);
    cpu.gpr[2]=57u;move_tail_cb(&cpu,REMOTE_MOVE_TAIL);assert(cpu.gpr[2]==57u);
    puts("BTJ v23 dual moving sweep: exact native P1 results, independent P2 signs/damage, no CPU/P1 mutation, mismatched/duplicate rejection and mixed earlier P1 hurt gate (geometry mocked)");
    if(argc==8) {
        uint8_t raw[36u*516u+1u];
        assert(read_file(argv[7],raw,sizeof raw,0)==36u*516u);
        for(unsigned r=0;r<36u;++r) {
            const uint8_t *b=raw+r*516u;
            ram_image[CAMERA_COUNT+r-0x80000000u]=b[513];
            memcpy(ram_image+CAMERA_RADIUS+r*128u-0x80000000u,b,128u);
            memcpy(ram_image+CAMERA_POS+r*128u-0x80000000u,b+128u,128u);
            memcpy(ram_image+CAMERA_ANGLES+r*128u-0x80000000u,b+256u,128u);
            memcpy(ram_image+CAMERA_DISTANCE+r*64u-0x80000000u,b+384u,64u);
            memcpy(ram_image+CAMERA_TYPE+r*32u-0x80000000u,b+448u,32u);
            put(REGION_ORIGIN+r*16u,(uint32_t)(((int32_t)(r%6u)-3)*16384+8192));
            put(REGION_ORIGIN+r*16u+8u,(uint32_t)(((int32_t)(r/6u)-3)*16384+8192));
        }
        assert(camera_identity()&&camera_census());
        CameraTarget v;
        assert(camera_target((uint32_t)-33480,33800u,&v)==2&&v.region==30u&&v.slot==1u&&v.type==0u&&v.yaw==3072u&&v.pitch==224u&&v.distance==8700u);
        assert(camera_target((uint32_t)-32220,33800u,&v)==1&&v.region==31u&&v.slot==UINT32_MAX);
        assert(camera_target((uint32_t)-33360,36654u,&v)==1&&v.slot==5u&&v.type==5u);
        assert(camera_target((uint32_t)-41499,36238u,&v)==1&&v.slot==4u&&v.type==6u);
        const uint32_t radius_addr=CAMERA_RADIUS+(30u*32u+1u)*4u,oldrad=psx_mod_read_word(radius_addr);
        put(radius_addr,53348u); /* exact squared distance: strict <, not <= */
        assert(camera_target((uint32_t)-33480,33800u,&v)==1&&v.slot!=1u&&!camera_census());
        put(radius_addr,oldrad);assert(camera_census());
        put(REGION_ORIGIN+30u*16u,0u);
        assert(!camera_target((uint32_t)-33480,33800u,&v));
        put(REGION_ORIGIN+30u*16u,(uint32_t)-40960);
        put(private_storage+P2_CAMERA_CENSUS,0u);
        psx_sha256_compute(ram_image,sizeof ram_image,before);
        p2_camera_target_update(private_storage,sim_tick,(uint32_t)-33480,33800u);
        assert(psx_mod_read_word(private_storage+P2_CAMERA_VALID)==1u&&psx_mod_read_word(private_storage+P2_CAMERA_DISTANCE)==8700u);
        p2_camera_target_update(private_storage,sim_tick+3u,(uint32_t)-32220,33800u);
        assert(psx_mod_read_word(private_storage+P2_CAMERA_REGION)==31u&&psx_mod_read_word(private_storage+P2_CAMERA_SLOT)==UINT32_MAX&&psx_mod_read_word(private_storage+P2_CAMERA_DISTANCE)==8700u);
        p2_camera_target_update(private_storage,sim_tick+6u,(uint32_t)-33360,36654u);
        assert(psx_mod_read_word(private_storage+P2_CAMERA_TYPE)==5u&&psx_mod_read_word(private_storage+P2_CAMERA_DISTANCE)==8700u);
        psx_sha256_compute(ram_image,sizeof ram_image,after);assert(!memcmp(before,after,32));
        puts("BTJ v27 owned camera table census, native strict radius/first-match, region boundary, private target persistence, special trigger isolation and no guest world writes");
        assert(view_identity());
        assert(view_angle_step(4094u,1u)==4095u&&view_angle_step(1u,4094u)==0u&&
               view_angle_step(0u,1024u)==32u&&view_angle_step(1024u,0u)==992u&&
               view_angle_step(0u,4095u)==4095u);
        assert(view_follow_step(0,256)==16&&view_follow_step(0,257)==32&&view_follow_step(0,-257)==-33);
        cpu.gpr[31]=0x80032e98u;
        put(private_storage+P2_VIEW_VALID,0u);
        assert(p2_view_update(&cpu,private_storage,sim_tick,(uint32_t)-33480,33800u,0u));
        assert(psx_mod_read_word(private_storage+P2_VIEW_YAW)==3072u&&
               psx_mod_read_word(private_storage+P2_VIEW_PITCH)==224u&&
               psx_mod_read_word(private_storage+P2_VIEW_DISTANCE)==8700u);
        put(private_storage+P2_CAMERA_DISTANCE,8600u);
        assert(p2_view_update(&cpu,private_storage,sim_tick+3u,(uint32_t)-33000,33800u,0u));
        assert(psx_mod_read_word(private_storage+P2_VIEW_DISTANCE)==8694u&&
               (int32_t)psx_mod_read_word(private_storage+P2_VIEW_CENTER_X)==-33420);
        psx_sha256_compute(ram_image,sizeof ram_image,after);assert(!memcmp(before,after,32));
        puts("BTJ v28 independent native camera interpolation and private origin, shortest-angle and signed rounding, no original guest RAM changes (native trig mocked)");
        PrivateHudValues hud;
        put(private_storage+P2_PICKUP_INIT,1u);put(private_storage+P2_HEALTH,231u);
        put(private_storage+P2_LIVES,4u);put(private_storage+P2_CRYSTAL_BALANCE,6u);
        put(GP+0x2bcu,255u);put(GP+0x380u,12u);
        psx_mod_write_byte(GP+0x27cu,5u);
        assert(private_hud_values(private_storage,&hud)&&hud.hp==231u&&hud.lives==4u&&hud.stock==6u);
        assert(terrain_s16(GP+0x2bcu)==255&&psx_mod_read_byte(GP+0x27cu)==5u&&psx_mod_read_word(GP+0x380u)==12u);
        put(private_storage+P2_HEALTH,256u);assert(!private_hud_values(private_storage,&hud));
        puts("BTJ v29 personal HUD value isolation and invalid-state guard (mocked private state)");
        assert(!static_view_type(0u)&&static_view_type(2u)&&static_view_type(12u)&&!static_view_type(19u)&&static_view_type(24u)&&!static_view_type(25u));
        assert(static_view_distance(0,0,8000,0)&&!static_view_distance(0,0,8100,0));
        assert(!static_view_distance(0,0,6000,6000)&&!static_view_distance(0x80000000u,0,0x7fffffffu,0));
        uint32_t mesh_budget=0;
        const uint32_t fake_model=0x80010000u,fake_list=fake_model+0x20u;
        put(fake_model,3u<<16);put(fake_model+4u,1u);put(fake_model+0x10u,fake_list);
        put(fake_list,0x0304u);put(fake_list+24u,0xffffu);
        assert(static_view_mesh_budget(fake_model,&mesh_budget)&&mesh_budget==40u);
        put(fake_model+0x10u,0x80200000u);assert(!static_view_mesh_budget(fake_model,&mesh_budget));
        puts("BTJ v30 original draw-only dispatch, native planar radius and bounded mesh-budget guard");
        const unsigned pid=31u*32u;const uint32_t node=0x80010100u,kids=0x80010200u;
        psx_mod_write_byte(PICKUP_TYPE+pid,0);psx_mod_write_byte(PICKUP_STATE+pid,0);
        assert(pickup_view_active(pid));psx_mod_write_byte(PICKUP_STATE+pid,2);assert(!pickup_view_active(pid));
        psx_mod_write_byte(PICKUP_STATE+pid,1);assert(!pickup_view_active(pid));
        put(fake_model+0x10u,fake_list);put(node+8u,fake_model);put(node+0x38u,kids);put(kids,0);
        assert(pickup_view_leaf_budget(node,&mesh_budget)&&mesh_budget==40u);
        put(kids,node);assert(!pickup_view_leaf_budget(node,&mesh_budget));
        puts("BTJ v31 canonical consumed/cooldown visibility gate and pickup leaf-model bound");
        /* Original region31/slot0 remains initial state1 if P1 never
         * visits it. Verify only the native timer1 transition near P2. */
        const uint32_t p2root=psx_mod_read_word(private_storage);
        const uint32_t ppos=PICKUP_POS+pid*16u;
        assert(psx_mod_read_byte(PICKUP_COUNT+31u)>0&&pickup_units(pid)==1u);
        const uint32_t before_stock=psx_mod_read_word(private_storage+P2_CRYSTAL_BALANCE),before_shared=psx_mod_read_word(private_storage+P2_SHARED_CRYSTAL_UNITS);
        put(private_storage+P2_HEALTH,255);put(GP+0x804u,1);put(GP+0x258u,UINT32_MAX);put(0x8007c8d0u,1);
        psx_mod_write_byte(PICKUP_STATE+pid,1);write_u16(PICKUP_TIMER+pid*2u,1);
        psx_mod_write_byte(private_storage+P2_PICKUP_LEDGER+pid,0);
        for(unsigned k=0;k<3;++k)put(p2root+0x18u+k*4u,psx_mod_read_word(ppos+k*4u));
        psx_mod_write_byte(REGION_COUNT,1);psx_mod_write_byte(REGION_LIST,31);
        online=1;pickup_remote_initial_ready(p2root,sim_tick);assert(psx_mod_read_byte(PICKUP_STATE+pid)==1);
        psx_mod_write_byte(REGION_LIST,30);put(GP+0x804u,0);pickup_remote_initial_ready(p2root,sim_tick);assert(psx_mod_read_byte(PICKUP_STATE+pid)==1);
        put(GP+0x804u,1);pickup_remote_initial_ready(p2root,sim_tick);
        assert(psx_mod_read_byte(PICKUP_STATE+pid)==0&&terrain_s16(PICKUP_TIMER+2u*pid)==0&&psx_mod_read_word(private_storage+P2_CRYSTAL_BALANCE)==before_stock&&psx_mod_read_word(private_storage+P2_SHARED_CRYSTAL_UNITS)==before_shared);
        psx_mod_write_byte(PICKUP_STATE+pid,2);write_u16(PICKUP_TIMER+2u*pid,1);pickup_remote_initial_ready(p2root,sim_tick);assert(psx_mod_read_byte(PICKUP_STATE+pid)==2);
        online=0;puts("BTJ v32 exact remote initial state transition, original P1-owned region and pause isolation, no grant or revival");
        /* Derive the actual native root from LUI + signed ADDIU, rather
         * than treating the low half as unsigned (different guest page). */
        const uint32_t root_lui=psx_mod_read_word(0x8001c6a4u),root_addiu=psx_mod_read_word(0x8001c6a8u);
        assert((root_lui>>26)==15u&&(root_addiu>>26)==9u);
        assert(((root_lui&0xffffu)<<16)+(uint32_t)(int32_t)(int16_t)root_addiu-24u==ENEMY_VIEW_ROOT);
        const uint32_t wrap0=psx_mod_read_word(0x8001b7d8u),wrap0lo=psx_mod_read_word(0x8001b7dcu),wrap1=psx_mod_read_word(0x8001d158u),wrap1lo=psx_mod_read_word(0x8001d15cu);
        assert((wrap0>>26)==15u&&(wrap0lo>>26)==9u&&(wrap1>>26)==15u&&(wrap1lo>>26)==9u);
        assert(((wrap0&0xffffu)<<16)+(uint32_t)(int32_t)(int16_t)wrap0lo==0x800bd79cu);
        assert(((wrap1&0xffffu)<<16)+(uint32_t)(int32_t)(int16_t)wrap1lo==0x800bd7d4u);
        puts("BTJ v34 exact original animated wrapper actor addresses (signed low halves)");
        const uint32_t plui=psx_mod_read_word(0x80042300u-4u),plo=psx_mod_read_word(0x80042300u);
        assert((plui>>26)==15u&&(plo>>26)==9u&&(((plui&0xffffu)<<16)+(uint32_t)(int32_t)(int16_t)plo)==PLATFORM_VIEW_ROOT);
        for(unsigned r=0;r<36u;++r) {
            const unsigned n=r==18u?9u:(r==24u||r==25u)?4u:0u;
            psx_mod_write_byte(PLATFORM_VIEW_COUNT+r,n);
            for(unsigned j=0;j<n;++j){const unsigned id=r*32u+j;psx_mod_write_byte(PLATFORM_VIEW_TYPE+id,0);write_u16(PLATFORM_VIEW_FLAGS+2u*id,0x9000u);}
        }
        const unsigned plat=25u*32u;const uint32_t ppos2=PLATFORM_VIEW_POS+plat*16u;
        put(ppos2,(uint32_t)-32192);put(ppos2+4u,0);put(ppos2+8u,23040);
        write_u16(PLATFORM_VIEW_ROT+plat*8u+2u,3072);
        PlatformViewSlot pv;uint32_t ph1=0,ph2=0;
        assert(platform_view_slot(25u,0u,&pv)&&pv.x==(uint32_t)-32192&&pv.z==23040u&&pv.rotation[1]==3072u&&pv.flags==0x9000u);
        assert(platform_view_census(&ph1));put(ppos2+8u,23041);assert(platform_view_census(&ph2)&&ph1!=ph2);
        assert(platform_view_distance((uint32_t)-32192,23040,(uint32_t)-32120,18579));
        assert(!platform_view_distance(0,0,6709,0)&&!platform_view_slot(25u,4u,&pv));
        psx_mod_write_byte(PLATFORM_VIEW_TYPE+plat,1);assert(!platform_view_census(&ph2));
        psx_mod_write_byte(PLATFORM_VIEW_TYPE+plat,0);psx_mod_write_byte(PLATFORM_VIEW_COUNT+25u,33);assert(!platform_view_census(&ph2));
        psx_mod_write_byte(PLATFORM_VIEW_COUNT+25u,4);
        puts("BTJ v35 native platform root, live slot fields, radius, exact census/identity and mutation digest");
        assert(platform_index(18,8)==8&&platform_index(24,0)==9&&platform_index(25,3)==16&&platform_index(25,4)==-1);
        assert(platform_contact_y(0,0,P2_IDLE_STATE,0,100)&&!platform_contact_y(0,0,P2_IDLE_STATE,0,101));
        assert(platform_contact_y(0,-50,P2_FALL_STAND,3,0)&&!platform_contact_y(0,-50,P2_FALL_STAND,2,0));
        assert(platform_contact_y(2900,-47,P2_JUMP_STAND,0,-47));
        assert(platform_contact_y(2900,-47,P2_JUMP_FORWARD,0,53));
        assert(!platform_contact_y(2900,-47,P2_JUMP_STAND,0,54));
        assert(!platform_contact_y(2900,-47,P2_JUMP_STAND,1,-47));
        assert(!platform_contact_y(0,10,P2_FALL_STAND,3,0));
        puts("BTJ v42a original takeoff animation base support, strict 101-unit threshold and active fall separation");
        int32_t hist[16]={-10,-9,-6,-5,-1};
        assert(platform_motion_average16(hist)==-2&&platform_motion_fall_drift(-2)==-1);
        hist[0]=10;hist[1]=9;hist[2]=6;hist[3]=5;hist[4]=1;
        assert(platform_motion_average16(hist)==1&&platform_motion_fall_drift(1)==0);
        assert(platform_motion_fall_drift(-3)==-2&&platform_motion_fall_drift(16)==15);
        puts("BTJ v42b original 16-step signed displacement mean and truncated standing fall drift");
        puts("BTJ v36 platform slot mapping and native vertical crossing boundaries");
        const uint32_t br=psx_mod_read_word(0x80041e2cu),mask_delay=psx_mod_read_word(0x80041e30u),mask_next=psx_mod_read_word(0x80041e34u);
        assert((br>>26)==5u&&((br>>16)&31u)==0u&&(br&0xffffu)==2u);
        assert((mask_delay>>26)==12u&&(mask_delay&0xffffu)==63u&&(mask_next>>26)==12u&&(mask_next&0xffffu)==127u);
        assert(platform_phase_value(2u,62u,3u)==65u&&platform_phase_value(3u,63u,1u)==64u);
        assert(platform_phase_value(2u,127u,1u)==0u&&platform_phase_value(5u,63u,1u)==0u);
        assert(platform_phase_value(5u,126u,3u)==1u&&platform_phase_value(2u,1u,UINT32_MAX)==0u);
        puts("BTJ v39a exact original branch delay mask and native 128/64 phase periods");
        const int32_t placed[3]={-33632,-47,21584},prev[3]={0,0,0},next[3]={0,0,0};
        const int32_t old[3]={-33632,-47,21584},bad[3]={-34859,-47,21584},bad_next[3]={4097,0,0};
        assert(platform_wrap_transition(2,127,0,placed,old,prev,next));
        assert(platform_wrap_transition(3,127,0,placed,old,prev,next));
        assert(!platform_wrap_transition(2,127,0,placed,bad,prev,next));
        assert(!platform_wrap_transition(2,127,0,placed,old,prev,bad_next));
        assert(!platform_wrap_transition(2,63,0,placed,old,prev,next));
        assert(!platform_wrap_transition(5,127,0,placed,old,prev,next));
        puts("BTJ v39a reject artificial 63->0 reset for mode2/3");
        assert(platform_wrap_transition(5u,63u,0u,placed,old,prev,next));
        uint16_t duration=0;
        assert(platform_effect_duration(1,1,&duration)&&duration==0);
        assert(platform_effect_duration(12,4,&duration)&&duration==47);
        assert(platform_effect_duration(32768,1,&duration)&&duration==32767);
        assert(!platform_effect_duration(32769,1,&duration)&&!platform_effect_duration(-1,4,&duration)&&!platform_effect_duration(0,4,&duration));
        puts("BTJ v41 native event duration arithmetic and mode5 64-phase wrap");

        int32_t dropbase=0;
        assert(platform_drop_start(P2_IDLE_STATE,-47,2900,&dropbase)&&dropbase==-42);
        assert(!platform_drop_start(P2_IDLE_STATE,0,128,&dropbase));
        assert(platform_drop_start(P2_IDLE_STATE,0,129,&dropbase)&&dropbase==5);
        assert(!platform_drop_start(P2_JUMP_STAND,-47,2900,&dropbase));
        assert(!platform_drop_start(P2_IDLE_STATE,0,-1000,&dropbase));
        puts("BTJ v39 native standing drop threshold and first fall step");



        EnemyViewPose es={0};
        put(kids,0);put(fake_model+8u,0x80011000u);
        assert(enemy_wrapped_position((uint32_t)-32120,16779,(uint32_t)-31920,16579,(uint32_t)-32120,16779));
        assert(!enemy_wrapped_position((uint32_t)-32120,16779,(uint32_t)-31920,16579,(uint32_t)-32121,16779));
        assert(!enemy_wrapped_position((uint32_t)-32120,16779,(uint32_t)-27000,16579,(uint32_t)-32120,16779));
        assert(enemy_view_tree(node,&es)&&es.count==1&&es.budget==40u&&es.nodes[0].addr==node&&es.nodes[0].words[2]==fake_model);
        const uint32_t child=node+0x80u,childlist=kids+0x20u,anchors=kids+0x40u,maps=kids+0x60u;
        put(node+0x3cu,anchors);put(node+0x44u,maps);put(anchors,0);put(maps,0);
        put(child+8u,fake_model);put(child+0x38u,childlist);put(childlist,0);put(kids,child);put(kids+4u,0);
        assert(enemy_view_tree(node,&es)&&es.count==2&&es.budget==80u&&es.nodes[1].addr==child);
        put(kids,node);assert(!enemy_view_tree(node,&es));
        put(kids,child);put(anchors,3);assert(!enemy_view_tree(node,&es));
        puts("BTJ v33 original model tree snapshot, bounded child anchor and cycle rejection");






    }
    reset_cb();assert(!gpu_storage&&profile->state_digest()==0);
    return 0;
}
