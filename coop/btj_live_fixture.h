/* Included ONLY in a separately compiled BTJ_COOP_TEST_FIXTURE build.
 * Deterministic two-peer scenario using original resident objects. Never
 * distribute that executable as normal co-op; distinct compatibility ID.
 * Seed actor coordinates and HP, not item grants, score or native states. */
#define FIX_STAGE 0xde0u
#define FIX_P1_HP_BASELINE 0xde4u
#define FIX_FAILED 0xde8u
#define FIX_CP_PREP 0xdecu
#define FIX_DEATH_SEEDED 0xdf0u
#define FIX_BOOT_ID 0xdf4u
#define FIX_START_TICK 0xdf8u
#define FIX_ARMED 0xdfcu
_Static_assert(FIX_ARMED+4u<=ARENA_BYTES,"fixture arena overlap");
static int fixture_fail(unsigned stage,const char *reason) {
    psx_mod_write_word(private_storage+FIX_FAILED,1u);
    fprintf(stderr,"BTJ_FIXTURE_FAIL stage=%u reason=%s\n",stage,reason);
    return 0;
}
static int fixture_place(CPUState *cpu,uint32_t pos,int32_t offset_y) {
    const uint32_t s=private_storage,root=psx_mod_read_word(s);
    const uint32_t x=psx_mod_read_word(pos),z=psx_mod_read_word(pos+8u);
    uint32_t reg;
    unsigned tx,tz;
    if(!terrain_region(x,z,&reg,&tx,&tz)||root<private_heap||root>private_end-NODE_BYTES||
       psx_mod_read_word(s+P2_GROUND_VALID)!=1u||psx_mod_read_word(s+P2_GROUND_SAMPLE_OK)!=1u)return 0;
    /* Diagnostic position seed only. The next ordinary POSE_APPLY edge
     * samples original ground; do not make a nested terrain call from
     * the original pickup/render phase, where the guard rejected v11a. */
    psx_mod_write_word(root+0x18u,x);
    psx_mod_write_word(root+0x1cu,psx_mod_read_word(pos+4u)+(uint32_t)offset_y);
    psx_mod_write_word(root+0x20u,z);
    psx_mod_write_word(s+P2_SPAWN_X,x);psx_mod_write_word(s+P2_SPAWN_Z,z);
    psx_mod_write_word(s+P2_POSE_STATE,P2_IDLE_STATE);
    (void)cpu;return 1;
}
/* Only diagnostic output. This observes the real checkpoint guards, even
 * when the normal pickup callback returns before fixture_after. */
static void fixture_checkpoint_probe(CPUState *cpu,uint32_t tick,const char *phase) {
    const uint32_t s=private_storage;
    if(psx_mod_read_word(s+FIX_STAGE)!=6u)return;
    const unsigned selected=psx_mod_read_word(s+FIX_CP_PREP);
    if(!selected||selected>PICKUP_REGIONS*PICKUP_SLOTS)return;
    const unsigned id=selected-1u;
    const uint32_t root=psx_mod_read_word(s),pos=PICKUP_POS+id*16u;
    if(root<private_heap||root>private_end-NODE_BYTES)return;
    const unsigned step=psx_mod_read_word(GP+0x804u);
    fprintf(stderr,"BTJ_FIXTURE_CP phase=%s tick=%u slot=%u/%u type=%u state=%u timer=%u contact=%d guard=%d floor=%u/%u y=%d/%d/%d action=%u hp=%u p1block=%u mode=%08x step=%u gate=%d ra=%08x pose=%u begin=%u end=%u\n",
       phase,(unsigned)tick,id/32u,id%32u,psx_mod_read_byte(PICKUP_TYPE+id),
       psx_mod_read_byte(PICKUP_STATE+id),
       psx_mod_read_byte(PICKUP_TIMER+2u*id)|((unsigned)psx_mod_read_byte(PICKUP_TIMER+2u*id+1u)<<8),
       pickup_contact(root,id),checkpoint_ready(),
       (unsigned)psx_mod_read_word(s+P2_GROUND_VALID),(unsigned)psx_mod_read_word(s+P2_GROUND_SAMPLE_OK),
       (int32_t)psx_mod_read_word(root+0x1cu),(int32_t)psx_mod_read_word(pos+4u),(int32_t)psx_mod_read_word(s+P2_GROUND_Y),
       (unsigned)psx_mod_read_word(s+P2_POSE_STATE),(unsigned)psx_mod_read_word(s+P2_HEALTH),
       (unsigned)psx_mod_read_word(GP+0x2ccu),psx_mod_read_word(GP+0x258u),step,
       pickup_gate(cpu,tick),cpu->gpr[31],
       (unsigned)psx_mod_read_word(s+P2_POSE_TICK),(unsigned)psx_mod_read_word(s+P2_PICKUP_BEGIN_TICK),
       (unsigned)psx_mod_read_word(s+P2_PICKUP_END_TICK));
}
static unsigned fixture_hp1(void) {return (unsigned)terrain_s16(GP+0x2bcu);}
static void fixture_seed_hp1(unsigned hp) {
    psx_mod_write_byte(GP+0x2bcu,(uint8_t)hp);
    psx_mod_write_byte(GP+0x2bdu,(uint8_t)(hp>>8));
}
/* P1's original mechanic is explicitly called on an owned one-station
 * region at a canonical pickup-loop edge. Its natural world callbacks
 * are otherwise unchanged. The fixture temporarily places P1 at the
 * actual station, then restores body position. Native code performs
 * the actual HP/stock change; the fixture never supplies the grant. */
static int fixture_native_regen_p1(CPUState *cpu,uint32_t pos) {
    const uint32_t root=psx_mod_read_word(ROOT_SLOT);
    if(!ram(root,NODE_BYTES)||psx_mod_read_byte(MECHANIC_COUNT+24u)!=1u||
       psx_mod_read_byte(MECHANIC_TYPE+24u*32u)!=1u||!regen_census()||
       !identity(0x80042988u,regen_table_sha)||!identity(0x80043e94u,regen_use_sha))return 0;
    uint32_t coord[3];for(unsigned k=0;k<3;++k)coord[k]=psx_mod_read_word(root+0x18u+4u*k);
    psx_mod_write_word(root+0x18u,psx_mod_read_word(pos));
    psx_mod_write_word(root+0x1cu,psx_mod_read_word(pos+4u)-psx_mod_read_word(0x80073948u));
    psx_mod_write_word(root+0x20u,psx_mod_read_word(pos+8u));
    uint32_t data[32],ctrl[32];memcpy(data,cpu->gte_data,sizeof data);memcpy(ctrl,cpu->gte_ctrl,sizeof ctrl);
    int charged=0;
    (void)psx_mod_call_guest_uncharged(cpu,0x80042948u,cpu->gpr[31],24u,0,0,0,3000000u,&charged);
    memcpy(cpu->gte_data,data,sizeof data);memcpy(cpu->gte_ctrl,ctrl,sizeof ctrl);
    for(unsigned k=0;k<3;++k)psx_mod_write_word(root+0x18u+4u*k,coord[k]);
    return !charged;
}
#ifdef BTJ_COOP_TEST_COMBAT_ONLY
#define FIX_ENEMY_SEEN 0xe40u
#define FIX_ENEMY_WORLD 0xe44u
#define FIX_ATTACK_READY 0xe50u
#define FIX_KILL_BASELINE 0xe54u
#define FIX_ENEMY_P1_HEALTH 0xe58u
#define FIX_ENEMY_TARGET (30u*16u)
#ifdef BTJ_COOP_TEST_P1_RESPAWN
#define FIX_P1_CP_PREP 0xe80u
#define FIX_P1_DEATH_SEED 0xe84u
#define FIX_P1_P2_X 0xe88u
#define FIX_P1_P2_Z 0xe8cu
#define FIX_P1_P2_HP 0xe90u
#define FIX_P1_P2_LIVES 0xe94u
#define FIX_P1_STOCK 0xe98u
#define FIX_P1_ENEMY_STATE 0xe9cu
#define FIX_P1_LIVES_BASE 0xea0u
#define FIX_P1_CRYSTAL (30u*32u+2u)
#define FIX_P1_CHECKPOINT (25u*32u)
_Static_assert(FIX_P1_LIVES_BASE+4u<=ARENA_BYTES,"P1 fixture arena");
#endif

_Static_assert(FIX_ENEMY_P1_HEALTH+4u<=ARENA_BYTES,"combat fixture arena");
static void fixture_combat_observe(CPUState *cpu,uint32_t tick) {
    const uint32_t s=private_storage,st=psx_mod_read_word(s+FIX_STAGE);
    if((st!=8u&&st!=9u)||cpu->gpr[19]!=30u||cpu->gpr[20]!=0u||
       psx_mod_read_byte(ENEMY_TYPE+FIX_ENEMY_TARGET)!=2u)return;
    const uint32_t center=psx_mod_read_word(ENEMY_CENTER_PTR);
    if(!ram(center,12u)||psx_mod_read_byte(ENEMY_STATE+FIX_ENEMY_TARGET*2u)>=0x22u)return;
    for(unsigned k=0;k<3;++k)psx_mod_write_word(s+FIX_ENEMY_WORLD+k*4u,
        psx_mod_read_word(center+k*4u)+psx_mod_read_word(0x80073944u+k*4u));
    psx_mod_write_word(s+FIX_ENEMY_SEEN,1u);
    unsigned id=0;uint32_t ptr=0;
    const int guard=combat_context(cpu,tick,&id,&ptr);
    fprintf(stderr,"BTJ_FIXTURE_ENEMY tick=%u stage=%u state=%u guard=%d draw=%u hp=%u action=%u frame=%u center=%d/%d/%d bodydist=%u attackdist=%u hurtlen=%u p1hp=%u\n",
       (unsigned)tick,st,psx_mod_read_byte(ENEMY_STATE+FIX_ENEMY_TARGET*2u),guard,
       (unsigned)psx_mod_read_word(s+P2_COMBAT_VALID),(unsigned)psx_mod_read_word(s+P2_HEALTH),
       (unsigned)psx_mod_read_word(s+P2_POSE_STATE),(unsigned)psx_mod_read_word(s+P2_POSE_FRAME),
       (int32_t)psx_mod_read_word(s+FIX_ENEMY_WORLD),(int32_t)psx_mod_read_word(s+FIX_ENEMY_WORLD+4u),
       (int32_t)psx_mod_read_word(s+FIX_ENEMY_WORLD+8u),guard?combat_distance(ptr,0u):UINT32_MAX,
       guard?combat_distance(ptr,0xb0u):UINT32_MAX,action_clip_length(P2_HURT_STATE),fixture_hp1());
}
/* Test-only placement of the real actor root, never enemy HP/state/score or
 * body output. Native body renderer produces the actual contact anchors. */
static void fixture_combat_draw(uint32_t tick) {
    const uint32_t s=private_storage,st=psx_mod_read_word(s+FIX_STAGE);
    if((st!=8u&&st!=9u)||!psx_mod_read_word(s+FIX_ENEMY_SEEN)||
       psx_mod_read_word(s+P2_COMBAT_VALID)!=1u)return;
    const uint32_t root=psx_mod_read_word(s);
    if(root<private_heap||root>private_end-NODE_BYTES)return;
    const int attack=st==9u&&p2_melee_active();
    const unsigned anchor=attack?0xb0u:0u;
    /* Use the actual preceding pose's native anchor offset relative to its
     * root. In stage9 remain outside contact until an actual square input
     * drives a melee pose. No forced action state or synthetic hitbox. */
    uint32_t xyz[3];
    for(unsigned k=0;k<3;++k) {
        const int64_t local=(int32_t)psx_mod_read_word(s+P2_OUTPUT_OFFSET+anchor+k*4u);
        const int64_t origin=(int32_t)psx_mod_read_word(s+P2_COMBAT_ORIGIN+k*4u);
        const int64_t oldroot=(int32_t)psx_mod_read_word(s+P2_COMBAT_ROOT+k*4u);
        const int64_t offset=local+origin-oldroot;
        if(offset < -2048 || offset > 2048)return;
        xyz[k]=(uint32_t)((int64_t)(int32_t)psx_mod_read_word(s+FIX_ENEMY_WORLD+k*4u)-offset);
    }
    if(st==9u&&!attack)xyz[0]-=1200u;
    uint32_t reg;unsigned tx,tz;
    if(!terrain_region(xyz[0],xyz[2],&reg,&tx,&tz))return;
    for(unsigned k=0;k<3;++k)psx_mod_write_word(root+0x18u+k*4u,xyz[k]);
    psx_mod_write_word(s+P2_SPAWN_X,xyz[0]);psx_mod_write_word(s+P2_SPAWN_Z,xyz[2]);
    (void)tick;
}
static void fixture_combat_before(uint32_t tick) {
    const uint32_t s=private_storage,st=psx_mod_read_word(s+FIX_STAGE);
    if(psx_mod_read_word(s+FIX_FAILED))return;
#ifdef BTJ_COOP_TEST_P1_RESPAWN
    if(st>=13u)return;
    if(st==10u) {
        if(psx_mod_read_word(s+P2_POSE_STATE)!=P2_IDLE_STATE)return;
        if(!fixture_place(NULL,PICKUP_POS+FIX_P1_CHECKPOINT*16u,
             psx_mod_read_word(s+FIX_P1_CP_PREP)?0:1000)) {
            fixture_fail(st,"original checkpoint placement");return;
        }
        psx_mod_write_word(s+FIX_P1_CP_PREP,1u);return;
    }
    if(st==11u) {
        if(!fixture_place(NULL,PICKUP_POS+FIX_P1_CRYSTAL*16u,0)){
            fixture_fail(st,"original crystal placement");return;
        }
        return;
    }
    if(st==12u) {
        if(psx_mod_read_word(s+FIX_P1_DEATH_SEED))return;
        const uint32_t root=psx_mod_read_word(s);
        if(psx_mod_read_word(s+P1_CP_VALID)!=1u||psx_mod_read_word(s+P1_IDLE_VALID)!=1u||
           fixture_hp1()!=255u||psx_mod_read_word(s+P2_HEALTH)!=231u||
           psx_mod_read_byte(ENEMY_STATE+FIX_ENEMY_TARGET*2u)!=0x22u) {
            fixture_fail(st,"P1 death fixture prerequisite");return;
        }
        psx_mod_write_word(s+FIX_P1_P2_X,psx_mod_read_word(root+0x18u));
        psx_mod_write_word(s+FIX_P1_P2_Z,psx_mod_read_word(root+0x20u));
        psx_mod_write_word(s+FIX_P1_P2_HP,psx_mod_read_word(s+P2_HEALTH));
        psx_mod_write_word(s+FIX_P1_P2_LIVES,psx_mod_read_word(s+P2_LIVES));
        psx_mod_write_word(s+FIX_P1_STOCK,psx_mod_read_word(s+P2_CRYSTAL_BALANCE));
        psx_mod_write_word(s+FIX_P1_ENEMY_STATE,psx_mod_read_byte(ENEMY_STATE+FIX_ENEMY_TARGET*2u));
        psx_mod_write_word(s+FIX_P1_LIVES_BASE,psx_mod_read_byte(GP+0x27cu));
        /* Seed only the personal HP; let original HUD/death control flow
         * generate its real death flag and enter the production gate. */
        fixture_seed_hp1(0u);
        psx_mod_write_word(s+FIX_P1_DEATH_SEED,1u);
        fprintf(stderr,"BTJ_FIXTURE_P1_DEATH_SEED tick=%u hp=0 p2hp=%u p2lives=%u checkpoint=%u\n",
            (unsigned)tick,(unsigned)psx_mod_read_word(s+P2_HEALTH),
            (unsigned)psx_mod_read_word(s+P2_LIVES),(unsigned)psx_mod_read_word(s+P2_CHECKPOINT_ID));
        return;
    }
#else
    if(st==10u)return;
#endif
    if(!st) {
        const uint32_t first=psx_mod_read_word(s+FIX_START_TICK);
        if(!first){psx_mod_write_word(s+FIX_START_TICK,tick);return;}
        if(tick-first<24u)return;
        if(psx_mod_read_byte(ENEMY_COUNT+30u)<1u||
           psx_mod_read_byte(ENEMY_TYPE+FIX_ENEMY_TARGET)!=2u) {
            fixture_fail(8u,"original type2 enemy missing");return;
        }
        const uint32_t p1=psx_mod_read_word(ROOT_SLOT);
        if(!ram(p1,NODE_BYTES)){fixture_fail(8u,"P1 position guard");return;}
        const uint32_t x=psx_mod_read_word(ENEMY_POS+FIX_ENEMY_TARGET*16u),
                       z=psx_mod_read_word(ENEMY_POS+FIX_ENEMY_TARGET*16u+8u);
        /* Move P1 within the original region/dispatch range, away from the
         * enemy's body contact radius. No P1 attack input. */
        psx_mod_write_word(p1+0x18u,x-3000u);psx_mod_write_word(p1+0x20u,z);
        psx_mod_write_word(s+FIX_ENEMY_P1_HEALTH,fixture_hp1());
        psx_mod_write_word(s+FIX_KILL_BASELINE,psx_mod_read_byte(GP+0x7c0u));
        psx_mod_write_word(s+FIX_STAGE,8u);
        fprintf(stderr,"BTJ_FIXTURE_ENEMY_START tick=%u original=%d/%d p1=%d/%d\n",
             (unsigned)tick,(int32_t)x,(int32_t)z,(int32_t)(x-3000u),(int32_t)z);
    }
}
static void fixture_combat_after(uint32_t tick) {
    const uint32_t s=private_storage,st=psx_mod_read_word(s+FIX_STAGE);
    if(psx_mod_read_word(s+FIX_FAILED))return;
    const unsigned hits=psx_mod_read_word(s+P2_COMBAT_HITS),kills=psx_mod_read_word(s+P2_COMBAT_KILLS);
    if(st==8u&&hits) {
        if(hits!=1u||psx_mod_read_word(s+P2_HEALTH)!=231u||
           fixture_hp1()!=psx_mod_read_word(s+FIX_ENEMY_P1_HEALTH)){
            fixture_fail(st,"personal enemy damage");return;
        }
        fprintf(stderr,"BTJ_FIXTURE_PASS stage=8 tick=%u hp=%u/%u hits=%u\n",
             (unsigned)tick,fixture_hp1(),(unsigned)psx_mod_read_word(s+P2_HEALTH),hits);
        psx_mod_write_word(s+FIX_STAGE,9u);
    } else if(st==9u) {
        if(kills) {
            if(kills!=1u||hits!=1u||psx_mod_read_byte(ENEMY_STATE+FIX_ENEMY_TARGET*2u)!=0x22u||
               psx_mod_read_byte(GP+0x7c0u)!=(uint8_t)(psx_mod_read_word(s+FIX_KILL_BASELINE)+1u)||
               fixture_hp1()!=psx_mod_read_word(s+FIX_ENEMY_P1_HEALTH)){
                fixture_fail(st,"native shared kill or score");return;
            }
            fprintf(stderr,"BTJ_FIXTURE_PASS stage=9 tick=%u hp=%u/%u kills=%u scorecounter=%u\n",
               (unsigned)tick,fixture_hp1(),(unsigned)psx_mod_read_word(s+P2_HEALTH),kills,
               psx_mod_read_byte(GP+0x7c0u));
            psx_mod_write_word(s+FIX_STAGE,10u);
#ifndef BTJ_COOP_TEST_P1_RESPAWN
            fprintf(stderr,"BTJ_FIXTURE_COMPLETE\n");
#endif
        } else if(!psx_mod_read_word(s+FIX_ATTACK_READY)&&psx_mod_read_word(s+P2_POSE_STATE)==P2_IDLE_STATE) {
            psx_mod_write_word(s+FIX_ATTACK_READY,1u);
            fprintf(stderr,"BTJ_FIXTURE_ATTACK_READY tick=%u\n",(unsigned)tick);
        }
    }
#ifdef BTJ_COOP_TEST_P1_RESPAWN
    else if(st==10u&&psx_mod_read_word(s+P2_CHECKPOINT_ID)==FIX_P1_CHECKPOINT+1u) {
        fprintf(stderr,"BTJ_FIXTURE_PASS stage=10 tick=%u checkpoint=%u\n",
             (unsigned)tick,(unsigned)psx_mod_read_word(s+P2_CHECKPOINT_ID));
        psx_mod_write_word(s+FIX_STAGE,11u);
    } else if(st==11u&&psx_mod_read_byte(PICKUP_STATE+FIX_P1_CRYSTAL)==2u) {
        if(psx_mod_read_word(s+P2_CRYSTAL_BALANCE)!=1u||psx_mod_read_word(GP+0x380u)!=1u||
           psx_mod_read_word(s+P2_SHARED_CRYSTAL_UNITS)!=1u){fixture_fail(st,"common crystal grant");return;}
        fprintf(stderr,"BTJ_FIXTURE_PASS stage=11 tick=%u stock=1/1 shared=1\n",(unsigned)tick);
        psx_mod_write_word(s+FIX_STAGE,12u);
    } else if(st==12u&&psx_mod_read_word(s+P1_RESPAWNS)) {
        const uint32_t p1=psx_mod_read_word(ROOT_SLOT),p2=psx_mod_read_word(s);
        if(psx_mod_read_word(s+P1_RESPAWNS)!=1u||fixture_hp1()!=255u||
           psx_mod_read_byte(GP+0x27cu)+1u!=psx_mod_read_word(s+FIX_P1_LIVES_BASE)||
           psx_mod_read_word(p1+0x18u)!=psx_mod_read_word(NATIVE_CHECKPOINT)||
           psx_mod_read_word(p1+0x20u)!=psx_mod_read_word(NATIVE_CHECKPOINT+8u)||
           psx_mod_read_word(p2+0x18u)!=psx_mod_read_word(s+FIX_P1_P2_X)||
           psx_mod_read_word(p2+0x20u)!=psx_mod_read_word(s+FIX_P1_P2_Z)||
           psx_mod_read_word(s+P2_HEALTH)!=psx_mod_read_word(s+FIX_P1_P2_HP)||
           psx_mod_read_word(s+P2_LIVES)!=psx_mod_read_word(s+FIX_P1_P2_LIVES)||
           psx_mod_read_word(s+P2_CRYSTAL_BALANCE)!=psx_mod_read_word(s+FIX_P1_STOCK)||
           psx_mod_read_word(GP+0x380u)!=1u||psx_mod_read_word(s+P2_SHARED_CRYSTAL_UNITS)!=1u||
           psx_mod_read_byte(PICKUP_STATE+FIX_P1_CRYSTAL)!=2u||
           psx_mod_read_byte(GP+0x7c0u)!=(uint8_t)(psx_mod_read_word(s+FIX_KILL_BASELINE)+1u)||
           psx_mod_read_byte(ENEMY_STATE+FIX_ENEMY_TARGET*2u)!=psx_mod_read_word(s+FIX_P1_ENEMY_STATE)) {
            fixture_fail(st,"P1 respawn or shared world preservation");return;
        }
        fprintf(stderr,"BTJ_FIXTURE_PASS stage=12 tick=%u hp=%u/%u lives=%u/%u respawns=1 killed=1 stock=1/1 checkpoint=%u\n",
             (unsigned)tick,fixture_hp1(),(unsigned)psx_mod_read_word(s+P2_HEALTH),psx_mod_read_byte(GP+0x27cu),
             (unsigned)psx_mod_read_word(s+P2_LIVES),(unsigned)psx_mod_read_word(s+P2_CHECKPOINT_ID));
        psx_mod_write_word(s+FIX_STAGE,13u);fprintf(stderr,"BTJ_FIXTURE_COMPLETE\n");
    }
#endif
}
#endif
#ifdef BTJ_COOP_TEST_TRAP_ONLY
#ifdef BTJ_COOP_TEST_REMOTE_MOVING_ONLY
#ifdef BTJ_COOP_TEST_SHARED_MOVING_ONLY
#define FIX_TRAP_TARGET (30u*32u)
#else
#define FIX_TRAP_TARGET (25u*32u)
#endif
#define FIX_MOVE_BASE 0xfc0u
#define FIX_MOVE_RESTORE_BASE 0xfc4u
#define FIX_MOVE_PHASE 0xfc8u
#define FIX_MOVE_X 0xfccu
#define FIX_MOVE_Z 0xfd0u
#define FIX_MOVE_P1_X 0xfd4u
#define FIX_MOVE_P1_Z 0xfd8u
#define FIX_MOVE_PHASE_CHANGED 0xfdcu
#define FIX_MOVE_P1_LIVES 0xfe0u
#define FIX_MOVE_P2_LIVES 0xfe4u
#ifdef BTJ_COOP_TEST_REMOTE_SWEPT_ONLY
#define FIX_SWEEP_BASE 0xf80u
#define FIX_SWEEP_STEP 0xf84u
#define FIX_SWEEP_NX 0xf88u
#define FIX_SWEEP_NZ 0xf8cu
#else
#define FIX_MOVE_REL_X 0xf80u
#define FIX_MOVE_REL_Z 0xf84u
#endif
_Static_assert(FIX_MOVE_P2_LIVES+4u<=ARENA_BYTES,"moving fixture bounds");
#else
#define FIX_TRAP_TARGET (30u*32u)
#endif
#define FIX_TRAP_SEEN 0xec0u
#define FIX_TRAP_CENTER 0xec4u
#define FIX_TRAP_P1_HP 0xed0u
#define FIX_TRAP_P2_HP 0xed4u
#define FIX_TRAP_HIT_BASE 0xed8u
#define FIX_TRAP_OBSERVE_TICK 0xedcu
_Static_assert(FIX_TRAP_OBSERVE_TICK+4u<=ARENA_BYTES,"trap fixture bounds");
#ifdef BTJ_COOP_TEST_REMOTE_SWEPT_ONLY
#ifdef BTJ_COOP_TEST_DUAL_MOVING_ONLY
static void fixture_dual_moving_begin(uint32_t tick) {
    const uint32_t s=private_storage,p2=enemy_target_root(tick),p1=psx_mod_read_word(ROOT_SLOT);
    if(psx_mod_read_word(s+FIX_STAGE)!=13u||psx_mod_read_word(s+FIX_FAILED)||!p2||!ram(p1,NODE_BYTES))return;
    if(fixture_hp1()!=255u||psx_mod_read_word(s+P2_HEALTH)!=255u){
        fprintf(stderr,"BTJ_FIXTURE_DUAL_EARLY tick=%u p1hp=%u p2hp=%u prev=%d/%d\n",tick,fixture_hp1(),
            (unsigned)psx_mod_read_word(s+P2_HEALTH),(int32_t)psx_mod_read_word(0x800b3afcu),(int32_t)psx_mod_read_word(0x800b3b04u));
        fixture_fail(13u,"damage before simultaneous native contact");return;}
    uint64_t visited;unsigned count;
    if(!native_region_mask(&visited,&count)||!(visited&(UINT64_C(1)<<(FIX_TRAP_TARGET/32u))))return;
    /* Diagnostic placement of the original actor, AFTER its native
     * previous-position capture. Never write previous-position globals,
     * HP, native trap state or any collision result. */
    const uint32_t x=psx_mod_read_word(p2+0x18u),y=psx_mod_read_word(p2+0x1cu),z=psx_mod_read_word(p2+0x20u);
    psx_mod_write_word(p1+0x18u,x);psx_mod_write_word(p1+0x1cu,y-psx_mod_read_word(0x80073948u));psx_mod_write_word(p1+0x20u,z);
    fprintf(stderr,"BTJ_FIXTURE_DUAL_MOVING_BEGIN tick=%u p1prev=%d/%d current=%d/%d/%d p2=%d/%d p1hp=%u p2hp=%u\n",
       tick,(int32_t)psx_mod_read_word(0x800b3afcu),(int32_t)psx_mod_read_word(0x800b3b04u),
       (int32_t)x,(int32_t)y,(int32_t)z,(int32_t)psx_mod_read_word(s+P2_PREVIOUS_X),(int32_t)psx_mod_read_word(s+P2_PREVIOUS_Z),
       fixture_hp1(),(unsigned)psx_mod_read_word(s+P2_HEALTH));
}
#endif
static void fixture_sweep_observe(uint32_t tick,unsigned id,uint32_t a,uint32_t b,uint32_t x,uint32_t y,uint32_t z) {
    const uint32_t s=private_storage,p1=psx_mod_read_word(ROOT_SLOT),p2=enemy_target_root(tick);
    if(id!=FIX_TRAP_TARGET||psx_mod_read_word(s+FIX_STAGE)!=13u||!p2||
#ifdef BTJ_COOP_TEST_DUAL_MOVING_ONLY
       remote_region_active(id/32u)||psx_mod_read_word(s+P2_LOCAL_MECH_TAG)||
       horizontal_distance(p1,x,z)>799999u||fixture_hp1()!=255u||
#else
       !remote_region_active(id/32u)||horizontal_distance(p1,x,z)<=65000000u||
#endif
       psx_mod_read_word(s+FIX_FAILED)||psx_mod_read_word(s+P2_TRAP_HITS)!=psx_mod_read_word(s+FIX_TRAP_HIT_BASE))return;
    const int32_t ax=(int16_t)a,az=(int16_t)(a>>16),bx=(int16_t)b,bz=(int16_t)(b>>16);
    const int32_t dx=bx-ax,dz=bz-az,ad_x=dx<0?-dx:dx,ad_z=dz<0?-dz:dz,scale=ad_x>ad_z?ad_x:ad_z;
    if(scale<32||scale>2048)return;
    const uint32_t cx=(x&~0x3fffu)+(uint32_t)((ax+bx)/2+8192),
        cz=(z&~0x3fffu)+(uint32_t)((az+bz)/2+8192);
    if(!psx_mod_read_word(s+FIX_TRAP_SEEN)) {
        const int64_t side=trap_cross(trap_local_point(psx_mod_read_word(p2+0x18u),psx_mod_read_word(p2+0x20u)),a,b);
        const int sign=side<0?-1:1;
        const int32_t nx=sign*(-dz*300/scale),nz=sign*(dx*300/scale);
        psx_mod_write_word(s+FIX_SWEEP_NX,(uint32_t)nx);psx_mod_write_word(s+FIX_SWEEP_NZ,(uint32_t)nz);
        psx_mod_write_word(s+FIX_TRAP_OBSERVE_TICK,tick);
        psx_mod_write_word(s+FIX_TRAP_P1_HP,fixture_hp1());psx_mod_write_word(s+FIX_TRAP_P2_HP,psx_mod_read_word(s+P2_HEALTH));
        fprintf(stderr,
#ifdef BTJ_COOP_TEST_DUAL_MOVING_ONLY
             "BTJ_FIXTURE_DUAL_SWEPT_LINE tick=%u region=%u slot=%u a=%08x b=%08x mid=%d/%d/%d normal=%d/%d p1dist=%u\n",
#else
             "BTJ_FIXTURE_REMOTE_SWEPT_LINE tick=%u region=%u slot=%u a=%08x b=%08x mid=%d/%d/%d normal=%d/%d p1dist=%u\n",
#endif
             tick,id/32u,id%32u,a,b,(int32_t)cx,(int32_t)y,(int32_t)cz,nx,nz,horizontal_distance(p1,x,z));
    }
    psx_mod_write_word(s+FIX_TRAP_CENTER,cx);psx_mod_write_word(s+FIX_TRAP_CENTER+4u,y);
    psx_mod_write_word(s+FIX_TRAP_CENTER+8u,cz);psx_mod_write_word(s+FIX_TRAP_SEEN,1u);
}
#endif
static void fixture_trap_observe(uint32_t tick,unsigned id,const uint32_t v[4],uint32_t x,uint32_t z) {
#ifdef BTJ_COOP_TEST_REMOTE_SWEPT_ONLY
    (void)tick;(void)id;(void)v;(void)x;(void)z;return; /* only swept observation arms this fixture */
#endif
    const uint32_t s=private_storage;
    if(id!=FIX_TRAP_TARGET||psx_mod_read_word(s+FIX_STAGE)!=13u||
       psx_mod_read_word(s+FIX_FAILED)||psx_mod_read_word(s+P2_TRAP_HITS)>psx_mod_read_word(s+FIX_TRAP_HIT_BASE))return;
    const uint32_t p1=psx_mod_read_word(ROOT_SLOT);
    #ifdef BTJ_COOP_TEST_REMOTE_MOVING_ONLY
#ifdef BTJ_COOP_TEST_SHARED_MOVING_ONLY
    if(remote_region_active(id/32u)||psx_mod_read_word(s+P2_LOCAL_MECH_TAG)!=id+1u||
       psx_mod_read_word(s+P2_LOCAL_MECH_TICK)!=tick||horizontal_distance(p1,x,z)<=799999u)return;
#else
    if(!remote_region_active(id/32u)||psx_mod_read_word(s+P2_REMOTE_ACTIVE)!=2u||
       horizontal_distance(p1,x,z)<=65000000u)return;
#endif
    const uint32_t root=enemy_target_root(tick);
    if(!root)return;
    if(!psx_mod_read_word(s+FIX_TRAP_SEEN)&&
       trap_inside(trap_local_point(psx_mod_read_word(root+0x18u),psx_mod_read_word(root+0x20u)),v))return;
#else
    if(trap_inside(trap_local_point(psx_mod_read_word(p1+0x18u),psx_mod_read_word(p1+0x20u)),v))return;
#endif
    int64_t xx=0,zz=0;
    for(unsigned k=0;k<4;++k){xx+=(int16_t)v[k];zz+=(int16_t)(v[k]>>16);}
    const uint32_t cx=(x&~0x3fffu)+(uint32_t)(xx/4+8192),
                   cz=(z&~0x3fffu)+(uint32_t)(zz/4+8192);
    if(!trap_inside(trap_local_point(cx,cz),v))return;
    const uint32_t cy=psx_mod_read_word(MECHANIC_POS+id*16u+4u);
    if(!psx_mod_read_word(s+FIX_TRAP_SEEN)) {
        psx_mod_write_word(s+FIX_TRAP_OBSERVE_TICK,tick);
        psx_mod_write_word(s+FIX_TRAP_P1_HP,fixture_hp1());
        psx_mod_write_word(s+FIX_TRAP_P2_HP,psx_mod_read_word(s+P2_HEALTH));
#ifdef BTJ_COOP_TEST_REMOTE_MOVING_ONLY
#ifdef BTJ_COOP_TEST_SHARED_MOVING_ONLY
        fprintf(stderr,"BTJ_FIXTURE_SHARED_MOVING_POLYGON tick=%u region=%u slot=%u p1dist=%u local=1 outside=1\n",
             tick,id/32u,id%32u,horizontal_distance(p1,x,z));
#else
        fprintf(stderr,"BTJ_FIXTURE_REMOTE_MOVING_POLYGON tick=%u region=%u slot=%u p1dist=%u remote=1 outside=1\n",
             tick,id/32u,id%32u,horizontal_distance(p1,x,z));
#endif
#endif
        fprintf(stderr,"BTJ_FIXTURE_TRAP_POLYGON tick=%u region=%u slot=%u center=%d/%d/%d p1hp=%u p2hp=%u\n",
             tick,id/32u,id%32u,(int32_t)cx,(int32_t)cy,(int32_t)cz,fixture_hp1(),
             (unsigned)psx_mod_read_word(s+P2_HEALTH));
    }
    psx_mod_write_word(s+FIX_TRAP_CENTER,cx);psx_mod_write_word(s+FIX_TRAP_CENTER+4u,cy);
    psx_mod_write_word(s+FIX_TRAP_CENTER+8u,cz);psx_mod_write_word(s+FIX_TRAP_SEEN,1u);
#if defined(BTJ_COOP_TEST_REMOTE_MOVING_ONLY) && !defined(BTJ_COOP_TEST_REMOTE_SWEPT_ONLY)
    /* Observe the geometry's actual offset relative to its pre-move
     * position. The mechanism may advance a phase before the next
     * draw; translate the observed centroid by that native movement. */
    psx_mod_write_word(s+FIX_MOVE_REL_X,cx-x);psx_mod_write_word(s+FIX_MOVE_REL_Z,cz-z);
#endif
}
static void fixture_trap_draw(uint32_t tick) {
    const uint32_t s=private_storage,root=psx_mod_read_word(s);
    if(psx_mod_read_word(s+FIX_STAGE)!=13u||
       psx_mod_read_word(s+P2_TRAP_HITS)!=psx_mod_read_word(s+FIX_TRAP_HIT_BASE))return;
#ifdef BTJ_COOP_TEST_REMOTE_MOVING_ONLY
    if(!psx_mod_read_word(s+FIX_TRAP_SEEN)) {
        /* Observe the actual moving quad from outside while remaining
         * inside its native radius and height gates. Do the placement
         * at draw, before the authoritative contact root is captured. */
        const uint32_t pos=MECHANIC_POS+FIX_TRAP_TARGET*16u;
        const uint32_t x=psx_mod_read_word(pos)+600u,z=psx_mod_read_word(pos+8u)
#ifdef BTJ_COOP_TEST_REMOTE_SWEPT_ONLY
            +200u
#endif
            ;
        uint32_t region;unsigned tx,tz;
        if(!terrain_region(x,z,&region,&tx,&tz))return;
        psx_mod_write_word(root+0x18u,x);psx_mod_write_word(root+0x1cu,psx_mod_read_word(pos+4u));
        psx_mod_write_word(root+0x20u,z);psx_mod_write_word(s+P2_SPAWN_X,x);psx_mod_write_word(s+P2_SPAWN_Z,z);
        return;
    }
#else
    if(!psx_mod_read_word(s+FIX_TRAP_SEEN))return;
#endif
    uint32_t x=psx_mod_read_word(s+FIX_TRAP_CENTER),y=psx_mod_read_word(s+FIX_TRAP_CENTER+4u),
        z=psx_mod_read_word(s+FIX_TRAP_CENTER+8u);
    /* Outside first, then the actual transformed polygon centroid. The
     * production hook sees the previous native renderer's real actor root. */
#ifdef BTJ_COOP_TEST_REMOTE_SWEPT_ONLY
    const uint32_t step=psx_mod_read_word(s+FIX_SWEEP_STEP),nx=psx_mod_read_word(s+FIX_SWEEP_NX),nz=psx_mod_read_word(s+FIX_SWEEP_NZ);
    if(step&1u){x-=nx;z-=nz;}else{x+=nx;z+=nz;}
    psx_mod_write_word(s+FIX_SWEEP_STEP,step+1u);
    fprintf(stderr,"BTJ_FIXTURE_REMOTE_SWEPT_PLACEMENT tick=%u step=%u x=%d y=%d z=%d\n",tick,step,(int32_t)x,(int32_t)y,(int32_t)z);
#elif defined(BTJ_COOP_TEST_REMOTE_MOVING_ONLY)
    const uint32_t pos=MECHANIC_POS+FIX_TRAP_TARGET*16u;
    x=psx_mod_read_word(pos)+psx_mod_read_word(s+FIX_MOVE_REL_X);
    y=psx_mod_read_word(pos+4u);z=psx_mod_read_word(pos+8u)+psx_mod_read_word(s+FIX_MOVE_REL_Z);
    if(tick-psx_mod_read_word(s+FIX_TRAP_OBSERVE_TICK)<4u)x-=1800u;
#else
    if(tick-psx_mod_read_word(s+FIX_TRAP_OBSERVE_TICK)<4u)x-=1500u;
#endif
    uint32_t region;unsigned tx,tz;
    if(!terrain_region(x,z,&region,&tx,&tz))return;
    psx_mod_write_word(root+0x18u,x);psx_mod_write_word(root+0x1cu,y);psx_mod_write_word(root+0x20u,z);
    psx_mod_write_word(s+P2_SPAWN_X,x);psx_mod_write_word(s+P2_SPAWN_Z,z);
}
static void fixture_trap_before(uint32_t tick) {
    const uint32_t s=private_storage,st=psx_mod_read_word(s+FIX_STAGE);
    if(psx_mod_read_word(s+FIX_FAILED)||st==14u)return;
    if(!st) {
        const uint32_t first=psx_mod_read_word(s+FIX_START_TICK);
        if(!first){psx_mod_write_word(s+FIX_START_TICK,tick);return;}
        if(tick-first<24u)return;
        if(!psx_mod_read_byte(MECHANIC_COUNT+FIX_TRAP_TARGET/32u)||psx_mod_read_byte(MECHANIC_TYPE+FIX_TRAP_TARGET)!=0u||!regen_census()){
            fixture_fail(13u,"original type0 mechanic absent");return;
        }
        psx_mod_write_word(s+FIX_TRAP_HIT_BASE,psx_mod_read_word(s+P2_TRAP_HITS));
#ifdef BTJ_COOP_TEST_REMOTE_MOVING_ONLY
        const uint32_t p1=psx_mod_read_word(ROOT_SLOT),pos=MECHANIC_POS+FIX_TRAP_TARGET*16u;
        uint64_t visited;unsigned count;
        if(!native_region_mask(&visited,&count)||psx_mod_read_word(s+P2_REMOTE_ACTIVE))return;
        const uint32_t d1=horizontal_distance(p1,psx_mod_read_word(pos),psx_mod_read_word(pos+8u));
#ifdef BTJ_COOP_TEST_SHARED_MOVING_ONLY
        uint32_t p1region;unsigned tx,tz;
        if(!(visited&(UINT64_C(1)<<(FIX_TRAP_TARGET/32u)))||d1<=799999u||d1>65000000u||
           !terrain_region(psx_mod_read_word(p1+0x18u),psx_mod_read_word(p1+0x20u),&p1region,&tx,&tz)||
           p1region!=FIX_TRAP_TARGET/32u||!remote_projection_ok(pos)||!fixture_place(NULL,pos,0)){
#else
        if((visited&(UINT64_C(1)<<(FIX_TRAP_TARGET/32u)))||
           d1<=65000000u||!remote_projection_ok(pos)||!fixture_place(NULL,pos,0)){
#endif
            fixture_fail(13u,"remote moving original placement");return;
        }
        /* Seed once, then let the ordinary pose/draw edge publish its
         * exact root. Repeated Y writes at the pickup edge invalidate
         * the combat snapshot and must not be used. */
        const uint32_t root=psx_mod_read_word(s),x=psx_mod_read_word(pos)+800u;
        psx_mod_write_word(root+0x18u,x);psx_mod_write_word(s+P2_SPAWN_X,x);
#ifdef BTJ_COOP_TEST_DUAL_MOVING_ONLY
        /* Initial staging must precede the next native previous-root
         * capture: otherwise first teleport is a real P1 swept path
         * from spawn, not the intended shared short crossing. */
        /* Keep initial P1 entirely outside native contact radius until
         * its original previous-root capture has actually settled. */
        const uint32_t sx=psx_mod_read_word(pos)+1800u,sz=psx_mod_read_word(pos+8u)+200u;
        psx_mod_write_word(p1+0x18u,sx);psx_mod_write_word(p1+0x20u,sz);
        psx_mod_write_word(p1+0x1cu,psx_mod_read_word(pos+4u)-psx_mod_read_word(0x80073948u));
        fprintf(stderr,"BTJ_FIXTURE_DUAL_INITIAL tick=%u x=%d z=%d\n",tick,(int32_t)sx,(int32_t)sz);
#endif
        psx_mod_write_word(s+FIX_MOVE_BASE,psx_mod_read_word(s+P2_REMOTE_MOVING_HITS));
#ifdef BTJ_COOP_TEST_REMOTE_SWEPT_ONLY
        psx_mod_write_word(s+FIX_SWEEP_BASE,psx_mod_read_word(s+P2_SWEPT_HITS));
#endif
        psx_mod_write_word(s+FIX_MOVE_RESTORE_BASE,psx_mod_read_word(s+P2_REMOTE_MECH_RESTORES));
        psx_mod_write_word(s+FIX_MOVE_PHASE,psx_mod_read_byte(0x800c0668u+FIX_TRAP_TARGET));
        psx_mod_write_word(s+FIX_MOVE_X,psx_mod_read_word(pos));
        psx_mod_write_word(s+FIX_MOVE_Z,psx_mod_read_word(pos+8u));
        psx_mod_write_word(s+FIX_MOVE_P1_X,psx_mod_read_word(p1+0x18u));
        psx_mod_write_word(s+FIX_MOVE_P1_Z,psx_mod_read_word(p1+0x20u));
        psx_mod_write_word(s+FIX_MOVE_P1_LIVES,psx_mod_read_byte(GP+0x27cu));
        psx_mod_write_word(s+FIX_MOVE_P2_LIVES,psx_mod_read_word(s+P2_LIVES));
        fprintf(stderr,
#ifdef BTJ_COOP_TEST_SHARED_MOVING_ONLY
             "BTJ_FIXTURE_SHARED_MOVING_START tick=%u mask=%09llx count=%u p1dist=%u phase=%u\n",
#else
             "BTJ_FIXTURE_REMOTE_MOVING_START tick=%u mask=%09llx count=%u p1dist=%u phase=%u\n",
#endif
             tick,(unsigned long long)visited,count,d1,psx_mod_read_byte(0x800c0668u+FIX_TRAP_TARGET));
#endif
        psx_mod_write_word(s+FIX_STAGE,13u);
        fprintf(stderr,"BTJ_FIXTURE_TRAP_START tick=%u\n",tick);
    }
    const uint32_t p1=psx_mod_read_word(ROOT_SLOT),pos=MECHANIC_POS+FIX_TRAP_TARGET*16u;
    if(!ram(p1,NODE_BYTES)){fixture_fail(13u,"P1 root");return;}
#ifdef BTJ_COOP_TEST_REMOTE_MOVING_ONLY
    return; /* never rewrite the root between native draw and contact */
#endif
    psx_mod_write_word(p1+0x18u,psx_mod_read_word(pos)+800u);
    psx_mod_write_word(p1+0x20u,psx_mod_read_word(pos+8u));
    psx_mod_write_word(p1+0x1cu,psx_mod_read_word(pos+4u)-psx_mod_read_word(0x80073948u));
}
static void fixture_trap_after(uint32_t tick) {
    const uint32_t s=private_storage;
    if(psx_mod_read_word(s+FIX_STAGE)!=13u||psx_mod_read_word(s+FIX_FAILED))return;
    const uint32_t hits=psx_mod_read_word(s+P2_TRAP_HITS),baseline=psx_mod_read_word(s+FIX_TRAP_HIT_BASE);
    #ifdef BTJ_COOP_TEST_REMOTE_MOVING_ONLY
    const uint32_t pos=MECHANIC_POS+FIX_TRAP_TARGET*16u;
    if(psx_mod_read_byte(0x800c0668u+FIX_TRAP_TARGET)!=psx_mod_read_word(s+FIX_MOVE_PHASE)&&
       (psx_mod_read_word(pos)!=psx_mod_read_word(s+FIX_MOVE_X)||psx_mod_read_word(pos+8u)!=psx_mod_read_word(s+FIX_MOVE_Z))&&
       !psx_mod_read_word(s+FIX_MOVE_PHASE_CHANGED)) {
        psx_mod_write_word(s+FIX_MOVE_PHASE_CHANGED,1u);
        fprintf(stderr,"BTJ_FIXTURE_REMOTE_MOVING_MOTION tick=%u phase=%u x=%d z=%d\n",tick,
              psx_mod_read_byte(0x800c0668u+FIX_TRAP_TARGET),(int32_t)psx_mod_read_word(pos),(int32_t)psx_mod_read_word(pos+8u));
    }
#endif
    if(hits==baseline)return;
#ifdef BTJ_COOP_TEST_REMOTE_SWEPT_ONLY
    if(psx_mod_read_word(s+P2_SWEPT_HITS)!=psx_mod_read_word(s+FIX_SWEEP_BASE)+1u||
       psx_mod_read_word(s+FIX_SWEEP_STEP)<2u){fixture_fail(13u,"swept-specific contact not proven");return;}
#endif
    const uint32_t hp=psx_mod_read_word(s+FIX_TRAP_P2_HP);
    if(!psx_mod_read_word(s+FIX_TRAP_SEEN)||tick-psx_mod_read_word(s+FIX_TRAP_OBSERVE_TICK)<4u||
       hits!=baseline+1u||hp<=16u||psx_mod_read_word(s+P2_HEALTH)!=hp-16u||
#ifdef BTJ_COOP_TEST_DUAL_MOVING_ONLY
       fixture_hp1()+16u!=psx_mod_read_word(s+FIX_TRAP_P1_HP)){
#else
       fixture_hp1()!=psx_mod_read_word(s+FIX_TRAP_P1_HP)){
#endif
        fixture_fail(13u,"isolated original trap damage or outside-contact rejection");return;
    }
    #ifdef BTJ_COOP_TEST_REMOTE_MOVING_ONLY
    if(!psx_mod_read_word(s+FIX_MOVE_PHASE_CHANGED)||psx_mod_read_word(s+P2_REMOTE_ACTIVE)||
       psx_mod_read_word(s+P2_REMOTE_ERROR)||
#ifdef BTJ_COOP_TEST_SHARED_MOVING_ONLY
       psx_mod_read_word(s+P2_REMOTE_MOVING_HITS)!=psx_mod_read_word(s+FIX_MOVE_BASE)||
       psx_mod_read_word(s+P2_LOCAL_MECH_TAG)||
#else
       psx_mod_read_word(s+P2_REMOTE_MOVING_HITS)!=psx_mod_read_word(s+FIX_MOVE_BASE)+1u||
       psx_mod_read_word(s+P2_REMOTE_MECH_RESTORES)==psx_mod_read_word(s+FIX_MOVE_RESTORE_BASE)||
#endif
       psx_mod_read_byte(GP+0x27cu)!=psx_mod_read_word(s+FIX_MOVE_P1_LIVES)||
       psx_mod_read_word(s+P2_LIVES)!=psx_mod_read_word(s+FIX_MOVE_P2_LIVES)
#ifndef BTJ_COOP_TEST_DUAL_MOVING_ONLY
       ||horizontal_distance(psx_mod_read_word(ROOT_SLOT),psx_mod_read_word(s+FIX_MOVE_P1_X),psx_mod_read_word(s+FIX_MOVE_P1_Z))>16384u
#endif
       ) {
        fixture_fail(13u,"remote movement, isolated lives or exact list restore");return;
    }
#endif
    fprintf(stderr,"BTJ_FIXTURE_PASS stage=13 tick=%u hp=%u/%u hits=%u\n",
         tick,fixture_hp1(),(unsigned)psx_mod_read_word(s+P2_HEALTH),hits-baseline);
    const uint32_t root=psx_mod_read_word(s),x=psx_mod_read_word(root+0x18u)-2000u;
    psx_mod_write_word(root+0x18u,x);psx_mod_write_word(s+P2_SPAWN_X,x);
    psx_mod_write_word(s+FIX_STAGE,14u);fprintf(stderr,"BTJ_FIXTURE_COMPLETE\n");
}
#endif
#ifdef BTJ_COOP_TEST_FATAL_ONLY
#define FIX_FATAL_TARGET (19u*32u)
#define FIX_FATAL_CP (25u*32u)
#define FIX_FATAL_SEEN 0xee0u
#define FIX_FATAL_CENTER 0xee4u
#define FIX_FATAL_ORIENTATION 0xef0u
#define FIX_FATAL_P1_HP 0xef4u
#define FIX_FATAL_P1_LIVES 0xef8u
#define FIX_FATAL_P2_LIVES 0xefcu
#define FIX_FATAL_BASE 0xf00u
#define FIX_FATAL_RESPAWN_BASE 0xf04u
#define FIX_FATAL_OBSERVE_TICK 0xf08u
#define FIX_FATAL_P1_STOCK 0xf0cu
#define FIX_FATAL_P2_STOCK 0xf10u
#define FIX_FATAL_SHARED_STOCK 0xf14u
#define FIX_FATAL_P1_X 0xf18u
#define FIX_FATAL_P1_Z 0xf1cu
#define FIX_REMOTE_MECH_PLACED 0xf80u
#define FIX_REMOTE_MECH_BASE 0xf84u
#define FIX_REMOTE_MECH_RESTORE_BASE 0xf88u
_Static_assert(FIX_FATAL_P1_Z+4u<=ARENA_BYTES,"fatal fixture arena");
static void fixture_fatal_observe(uint32_t tick,unsigned id,unsigned orientation,const uint32_t v[5],uint32_t x,uint32_t y,uint32_t z) {
    const uint32_t s=private_storage;
    if(id!=FIX_FATAL_TARGET||psx_mod_read_word(s+FIX_STAGE)!=16u||psx_mod_read_word(s+FIX_FAILED)||
       psx_mod_read_word(s+P2_FATAL_HITS)!=psx_mod_read_word(s+FIX_FATAL_BASE))return;
    if(psx_mod_read_word(s+FIX_FATAL_SEEN)&&orientation!=psx_mod_read_word(s+FIX_FATAL_ORIENTATION))return;
    const uint32_t p1=psx_mod_read_word(ROOT_SLOT);
#ifdef BTJ_COOP_TEST_REMOTE_MECHANIC_ONLY
    if(psx_mod_read_word(s+P2_REMOTE_ACTIVE)!=2u||!remote_region_active(id/32u)||
       horizontal_distance(p1,x,z)<=65000000u)return;
#else
    if(trap_inside_n(trap_local_point(psx_mod_read_word(p1+0x18u),psx_mod_read_word(p1+0x20u)),v,5u))return;
#endif
    int64_t xx=0,zz=0;
    for(unsigned k=0;k<5;++k){xx+=(int16_t)v[k];zz+=(int16_t)(v[k]>>16);}
    const uint32_t cx=(x&~0x3fffu)+(uint32_t)(xx/5+8192),
                   cz=(z&~0x3fffu)+(uint32_t)(zz/5+8192);
    if(!trap_inside_n(trap_local_point(cx,cz),v,5u))return;
    if(!psx_mod_read_word(s+FIX_FATAL_SEEN)) {
        psx_mod_write_word(s+FIX_FATAL_OBSERVE_TICK,tick);
        psx_mod_write_word(s+FIX_FATAL_ORIENTATION,orientation);
        psx_mod_write_word(s+FIX_FATAL_P1_HP,fixture_hp1());
        psx_mod_write_word(s+FIX_FATAL_P1_LIVES,psx_mod_read_byte(GP+0x27cu));
        psx_mod_write_word(s+FIX_FATAL_P2_LIVES,psx_mod_read_word(s+P2_LIVES));
        psx_mod_write_word(s+FIX_FATAL_P1_STOCK,psx_mod_read_word(GP+0x380u));
        psx_mod_write_word(s+FIX_FATAL_P2_STOCK,psx_mod_read_word(s+P2_CRYSTAL_BALANCE));
        psx_mod_write_word(s+FIX_FATAL_SHARED_STOCK,psx_mod_read_word(s+P2_SHARED_CRYSTAL_UNITS));
#ifdef BTJ_COOP_TEST_REMOTE_MECHANIC_ONLY
        fprintf(stderr,"BTJ_FIXTURE_REMOTE_MECH_POLYGON tick=%u region=%u slot=%u p1dist=%u remote=1\n",
             tick,id/32u,id%32u,horizontal_distance(p1,x,z));
#endif
        fprintf(stderr,"BTJ_FIXTURE_FATAL_POLYGON tick=%u region=%u slot=%u orientation=%u center=%d/%d/%d p1hp=%u p2lives=%u\n",
             tick,id/32u,id%32u,orientation,(int32_t)cx,(int32_t)y,(int32_t)cz,fixture_hp1(),
             (unsigned)psx_mod_read_word(s+P2_LIVES));
    }
    psx_mod_write_word(s+FIX_FATAL_CENTER,cx);psx_mod_write_word(s+FIX_FATAL_CENTER+4u,y);
    psx_mod_write_word(s+FIX_FATAL_CENTER+8u,cz);psx_mod_write_word(s+FIX_FATAL_SEEN,1u);
    psx_mod_write_word(s+FIX_FATAL_P1_X,psx_mod_read_word(p1+0x18u));
    psx_mod_write_word(s+FIX_FATAL_P1_Z,psx_mod_read_word(p1+0x20u));
}
static void fixture_fatal_draw(uint32_t tick) {
    const uint32_t s=private_storage,root=psx_mod_read_word(s);
    if(psx_mod_read_word(s+FIX_STAGE)!=16u||!psx_mod_read_word(s+FIX_FATAL_SEEN)||
       psx_mod_read_word(s+P2_FATAL_HITS)!=psx_mod_read_word(s+FIX_FATAL_BASE))return;
    uint32_t x=psx_mod_read_word(s+FIX_FATAL_CENTER),y=psx_mod_read_word(s+FIX_FATAL_CENTER+4u),
        z=psx_mod_read_word(s+FIX_FATAL_CENTER+8u);
    /* Outside first, then the actual observed original polygon. */
    if(tick-psx_mod_read_word(s+FIX_FATAL_OBSERVE_TICK)<4u)x-=1800u;
    uint32_t region;unsigned tx,tz;
    if(!terrain_region(x,z,&region,&tx,&tz))return;
    psx_mod_write_word(root+0x18u,x);psx_mod_write_word(root+0x1cu,y);psx_mod_write_word(root+0x20u,z);
    psx_mod_write_word(s+P2_SPAWN_X,x);psx_mod_write_word(s+P2_SPAWN_Z,z);
}
static void fixture_fatal_before(uint32_t tick) {
    const uint32_t s=private_storage,st=psx_mod_read_word(s+FIX_STAGE);
    if(psx_mod_read_word(s+FIX_FAILED)||st==17u)return;
    if(!st) {
        const uint32_t first=psx_mod_read_word(s+FIX_START_TICK);
        if(!first){psx_mod_write_word(s+FIX_START_TICK,tick);return;}
        if(tick-first<24u)return;
        if(!psx_mod_read_byte(MECHANIC_COUNT+19u)||psx_mod_read_byte(MECHANIC_TYPE+FIX_FATAL_TARGET)!=2u||!regen_census()){
            fixture_fail(15u,"original type2 mechanic absent");return;
        }
        psx_mod_write_word(s+FIX_STAGE,15u);return;
    }
    if(st==15u) {
        if(psx_mod_read_word(s+P2_POSE_STATE)!=P2_IDLE_STATE)return;
        const unsigned prep=psx_mod_read_word(s+FIX_CP_PREP);
        if(!prep&&psx_mod_read_byte(PICKUP_STATE+FIX_FATAL_CP)!=0u)return;
        if(!fixture_place(NULL,PICKUP_POS+FIX_FATAL_CP*16u,prep?0:1000)){
            fixture_fail(st,"original checkpoint placement");return;
        }
        psx_mod_write_word(s+FIX_CP_PREP,1u);return;
    }
    if(st!=16u||psx_mod_read_word(s+P2_FATAL_HITS)!=psx_mod_read_word(s+FIX_FATAL_BASE))return;
    const uint32_t p1=psx_mod_read_word(ROOT_SLOT),pos=MECHANIC_POS+FIX_FATAL_TARGET*16u;
    if(!ram(p1,NODE_BYTES)){fixture_fail(st,"P1 root");return;}
#ifdef BTJ_COOP_TEST_REMOTE_MECHANIC_ONLY
    /* P1 stays at original start; only P2 is placed near the real pit.
     * The remote region must be absent from the actual original list. */
    if(!psx_mod_read_word(s+FIX_REMOTE_MECH_PLACED)) {
        uint64_t visited;unsigned count;
        if(!native_region_mask(&visited,&count)||psx_mod_read_word(s+P2_REMOTE_ACTIVE))return;
        if((visited&(UINT64_C(1)<<19))||
           horizontal_distance(p1,psx_mod_read_word(pos),psx_mod_read_word(pos+8u))<=65000000u||
           !remote_projection_ok(pos)){
            fixture_fail(st,"remote original pit not outside P1 active region");return;
        }
        if(!fixture_place(NULL,pos,0)){fixture_fail(st,"actual remote pit placement");return;}
        const uint32_t root=psx_mod_read_word(s),x=psx_mod_read_word(pos)+1100u;
        psx_mod_write_word(root+0x18u,x);psx_mod_write_word(s+P2_SPAWN_X,x);
        psx_mod_write_word(s+FIX_REMOTE_MECH_PLACED,1u);
        fprintf(stderr,"BTJ_FIXTURE_REMOTE_MECH_START tick=%u originalmask=%09llx count=%u p1dist=%u\n",
            tick,(unsigned long long)visited,count,horizontal_distance(p1,psx_mod_read_word(pos),psx_mod_read_word(pos+8u)));
    }
    return;
#endif
    /* Keep P1 in native broadphase, outside the actual five-point pit. */
    psx_mod_write_word(p1+0x18u,psx_mod_read_word(pos)+1100u);
    psx_mod_write_word(p1+0x20u,psx_mod_read_word(pos+8u));
    psx_mod_write_word(p1+0x1cu,psx_mod_read_word(pos+4u)-psx_mod_read_word(0x80073948u));
}
static void fixture_fatal_after(uint32_t tick) {
    const uint32_t s=private_storage,st=psx_mod_read_word(s+FIX_STAGE);
    if(psx_mod_read_word(s+FIX_FAILED))return;
    if(st==15u&&psx_mod_read_word(s+P2_CHECKPOINT_ID)==FIX_FATAL_CP+1u) {
        fprintf(stderr,"BTJ_FIXTURE_PASS stage=15 tick=%u checkpoint=%u\n",tick,FIX_FATAL_CP+1u);
        psx_mod_write_word(s+FIX_FATAL_BASE,psx_mod_read_word(s+P2_FATAL_HITS));
        psx_mod_write_word(s+FIX_FATAL_RESPAWN_BASE,psx_mod_read_word(s+P2_RESPAWNS));
#ifdef BTJ_COOP_TEST_REMOTE_MECHANIC_ONLY
        psx_mod_write_word(s+FIX_REMOTE_MECH_BASE,psx_mod_read_word(s+P2_REMOTE_MECH_FATAL));
        psx_mod_write_word(s+FIX_REMOTE_MECH_RESTORE_BASE,psx_mod_read_word(s+P2_REMOTE_MECH_RESTORES));
#endif
        psx_mod_write_word(s+FIX_STAGE,16u);return;
    }
    if(st!=16u)return;
    const uint32_t hits=psx_mod_read_word(s+P2_FATAL_HITS),baseline=psx_mod_read_word(s+FIX_FATAL_BASE);
    if(hits==baseline)return;
    if(!psx_mod_read_word(s+FIX_FATAL_SEEN)||hits!=baseline+1u||
       psx_mod_read_word(s+P2_FATAL_TICK)-psx_mod_read_word(s+FIX_FATAL_OBSERVE_TICK)<4u||
       psx_mod_read_word(s+P2_FATAL_LAST_ID)!=FIX_FATAL_TARGET+1u||
       fixture_hp1()!=psx_mod_read_word(s+FIX_FATAL_P1_HP)||
       psx_mod_read_byte(GP+0x27cu)!=psx_mod_read_word(s+FIX_FATAL_P1_LIVES)||
       psx_mod_read_byte(GP+0x280u)||psx_mod_read_word(s+P2_CHECKPOINT_ID)!=FIX_FATAL_CP+1u){
        fixture_fail(st,"fatal trap did not isolate P2 or preserve checkpoint");return;
    }
    if(psx_mod_read_word(s+P2_RESPAWNS)==psx_mod_read_word(s+FIX_FATAL_RESPAWN_BASE))return;
#ifdef BTJ_COOP_TEST_REMOTE_MECHANIC_ONLY
    if(psx_mod_read_word(s+P2_REMOTE_ACTIVE)||psx_mod_read_word(s+P2_REMOTE_ERROR)||
       psx_mod_read_word(s+P2_REMOTE_MECH_FATAL)!=psx_mod_read_word(s+FIX_REMOTE_MECH_BASE)+1u||
       psx_mod_read_word(s+P2_REMOTE_MECH_RESTORES)==psx_mod_read_word(s+FIX_REMOTE_MECH_RESTORE_BASE)){
        fixture_fail(st,"actual remote fatal and original list restore");return;
    }
#endif
    const uint32_t root=psx_mod_read_word(s);
    if(psx_mod_read_word(s+P2_RESPAWNS)!=psx_mod_read_word(s+FIX_FATAL_RESPAWN_BASE)+1u||
       psx_mod_read_word(s+P2_HEALTH)!=255u||
       psx_mod_read_word(s+P2_LIVES)+1u!=psx_mod_read_word(s+FIX_FATAL_P2_LIVES)||
       psx_mod_read_word(root+0x18u)!=psx_mod_read_word(NATIVE_CHECKPOINT)||
       psx_mod_read_word(root+0x20u)!=psx_mod_read_word(NATIVE_CHECKPOINT+8u)||
       psx_mod_read_word(GP+0x380u)!=psx_mod_read_word(s+FIX_FATAL_P1_STOCK)||
       psx_mod_read_word(s+P2_CRYSTAL_BALANCE)!=psx_mod_read_word(s+FIX_FATAL_P2_STOCK)||
       psx_mod_read_word(s+P2_SHARED_CRYSTAL_UNITS)!=psx_mod_read_word(s+FIX_FATAL_SHARED_STOCK)||
       horizontal_distance(psx_mod_read_word(ROOT_SLOT),psx_mod_read_word(s+FIX_FATAL_P1_X),
                           psx_mod_read_word(s+FIX_FATAL_P1_Z))>16384u){
        fixture_fail(st,"personal respawn, stock or exact checkpoint");return;
    }
    fprintf(stderr,"BTJ_FIXTURE_PASS stage=16 tick=%u hp=%u/255 lives=%u/%u checkpoint=%u fatal=1 respawns=1\n",
        tick,fixture_hp1(),psx_mod_read_byte(GP+0x27cu),(unsigned)psx_mod_read_word(s+P2_LIVES),
        (unsigned)psx_mod_read_word(s+P2_CHECKPOINT_ID));
    psx_mod_write_word(s+FIX_STAGE,17u);fprintf(stderr,"BTJ_FIXTURE_COMPLETE\n");
}
#endif
#ifdef BTJ_COOP_TEST_REMOTE_ONLY
#define FIX_REMOTE_TARGET 0xf80u
#define FIX_REMOTE_WORLD 0xf84u
#define FIX_REMOTE_SEEN 0xf90u
#define FIX_REMOTE_ATTACK_READY 0xf94u
#define FIX_REMOTE_P1_HP 0xf98u
#define FIX_REMOTE_P1_LIVES 0xf9cu
#define FIX_REMOTE_SCORE 0xfa0u
#define FIX_REMOTE_P2_HP 0xfa4u
#define FIX_REMOTE_HIT_BASE 0xfa8u
#define FIX_REMOTE_KILL_BASE 0xfacu
#define FIX_REMOTE_DISTANCE 0xfb0u
#define FIX_REMOTE_RESTORE_BASE 0xfb4u
#define FIX_REMOTE_P1_MOVED 0xfb8u
_Static_assert(FIX_REMOTE_P1_MOVED+4u<=ARENA_BYTES,"remote fixture arena");
static void fixture_remote_observe(CPUState *cpu,uint32_t tick) {
    const uint32_t s=private_storage,st=psx_mod_read_word(s+FIX_STAGE),target=psx_mod_read_word(s+FIX_REMOTE_TARGET);
    if((st!=18u&&st!=19u)||!target||!remote_region_active(cpu->gpr[19])||
       cpu->gpr[19]*16u+cpu->gpr[20]!=target-1u)return;
    unsigned id;uint32_t center;
    if(!combat_context(cpu,tick,&id,&center)||id!=target-1u)return;
    for(unsigned k=0;k<3;++k)psx_mod_write_word(s+FIX_REMOTE_WORLD+k*4u,
         psx_mod_read_word(center+k*4u)+psx_mod_read_word(0x80073944u+k*4u));
    if(!psx_mod_read_word(s+FIX_REMOTE_SEEN))
        fprintf(stderr,"BTJ_FIXTURE_REMOTE_OBSERVED tick=%u region=%u slot=%u p1dist=%u\n",
             tick,id/16u,id%16u,(unsigned)psx_mod_read_word(s+FIX_REMOTE_DISTANCE));
    psx_mod_write_word(s+FIX_REMOTE_SEEN,1u);
}
static void fixture_remote_draw(uint32_t tick) {
    const uint32_t s=private_storage,st=psx_mod_read_word(s+FIX_STAGE),root=psx_mod_read_word(s);
    if((st!=18u&&st!=19u)||!psx_mod_read_word(s+FIX_REMOTE_SEEN)||
       psx_mod_read_word(s+P2_COMBAT_VALID)!=1u||root<private_heap||root>private_end-NODE_BYTES)return;
    const int attack=st==19u&&p2_melee_active();
    const unsigned anchor=attack?0xb0u:0u;
    uint32_t xyz[3];
    for(unsigned k=0;k<3;++k) {
        const int64_t local=(int32_t)psx_mod_read_word(s+P2_OUTPUT_OFFSET+anchor+k*4u),
          origin=(int32_t)psx_mod_read_word(s+P2_COMBAT_ORIGIN+k*4u),
          oldroot=(int32_t)psx_mod_read_word(s+P2_COMBAT_ROOT+k*4u),offset=local+origin-oldroot;
        if(offset<-2048||offset>2048)return;
        xyz[k]=(uint32_t)((int64_t)(int32_t)psx_mod_read_word(s+FIX_REMOTE_WORLD+k*4u)-offset);
    }
    if(st==19u&&!attack)xyz[0]-=1200u;
    uint32_t region;unsigned tx,tz;
    if(!terrain_region(xyz[0],xyz[2],&region,&tx,&tz))return;
    for(unsigned k=0;k<3;++k)psx_mod_write_word(root+0x18u+4u*k,xyz[k]);
    psx_mod_write_word(s+P2_SPAWN_X,xyz[0]);psx_mod_write_word(s+P2_SPAWN_Z,xyz[2]);(void)tick;
}
static void fixture_remote_before(uint32_t tick) {
    const uint32_t s=private_storage,st=psx_mod_read_word(s+FIX_STAGE);
    if(st||psx_mod_read_word(s+FIX_FAILED))return;
    const uint32_t first=psx_mod_read_word(s+FIX_START_TICK);
    if(!first){psx_mod_write_word(s+FIX_START_TICK,tick);return;}
    if(tick-first<24u)return;
    const uint32_t p1=psx_mod_read_word(ROOT_SLOT);
    uint64_t visited;unsigned count;
    if(!ram(p1,NODE_BYTES)||!native_region_mask(&visited,&count)||psx_mod_read_word(s+P2_REMOTE_ACTIVE))return;
    /* Choose a REAL initially alive enemy from an ORIGINAL unvisited
     * region, outside P1's original broadphase and inside safe projection.
     * Nearest such candidate reduces needless diagnostic travel. */
    unsigned id=UINT32_MAX;uint32_t best=UINT32_MAX;
    for(unsigned r=0;r<36u;++r)if(!(visited&(UINT64_C(1)<<r))) {
        const unsigned n=psx_mod_read_byte(ENEMY_COUNT+r);
        if(n>16u)return;
        for(unsigned j=0;j<n;++j)if(type2_live(r,j)) {
            const unsigned k=r*16u+j;const uint32_t pos=ENEMY_POS+k*16u;
            const uint32_t d=horizontal_distance(p1,psx_mod_read_word(pos),psx_mod_read_word(pos+8u));
            if(d>44999999u&&d<best&&remote_projection_ok(pos)){best=d;id=k;}
        }
    }
    if(id==UINT32_MAX) {
        if(!psx_mod_read_word(s+FIX_REMOTE_P1_MOVED)) {
            const uint32_t pos=PICKUP_POS+(25u*32u)*16u;
            psx_mod_write_word(p1+0x18u,psx_mod_read_word(pos)+1000u);
            psx_mod_write_word(p1+0x20u,psx_mod_read_word(pos+8u));
            psx_mod_write_word(s+FIX_REMOTE_P1_MOVED,1u);
            fprintf(stderr,"BTJ_FIXTURE_REMOTE_REPOSITION_P1 tick=%u\n",tick);
        }
        return;
    }
    if(!fixture_place(NULL,ENEMY_POS+id*16u,0)){fixture_fail(18u,"actual remote enemy placement");return;}
    psx_mod_write_word(s+FIX_REMOTE_TARGET,id+1u);psx_mod_write_word(s+FIX_REMOTE_DISTANCE,best);
    psx_mod_write_word(s+FIX_REMOTE_P1_HP,fixture_hp1());psx_mod_write_word(s+FIX_REMOTE_P1_LIVES,psx_mod_read_byte(GP+0x27cu));
    psx_mod_write_word(s+FIX_REMOTE_P2_HP,psx_mod_read_word(s+P2_HEALTH));
    psx_mod_write_word(s+FIX_REMOTE_SCORE,psx_mod_read_byte(GP+0x7c0u));
    psx_mod_write_word(s+FIX_REMOTE_HIT_BASE,psx_mod_read_word(s+P2_REMOTE_DAMAGE));
    psx_mod_write_word(s+FIX_REMOTE_KILL_BASE,psx_mod_read_word(s+P2_REMOTE_KILLS));
    psx_mod_write_word(s+FIX_REMOTE_RESTORE_BASE,psx_mod_read_word(s+P2_REMOTE_RESTORES));
    psx_mod_write_word(s+FIX_STAGE,18u);
    fprintf(stderr,"BTJ_FIXTURE_REMOTE_START tick=%u region=%u slot=%u p1dist=%u originalmask=%09llx count=%u\n",
        tick,id/16u,id%16u,best,(unsigned long long)visited,count);
}
static void fixture_remote_after(uint32_t tick) {
    const uint32_t s=private_storage,st=psx_mod_read_word(s+FIX_STAGE);
    if((st!=18u&&st!=19u)||psx_mod_read_word(s+FIX_FAILED))return;
    if(psx_mod_read_word(s+P2_REMOTE_ACTIVE)||psx_mod_read_word(s+P2_REMOTE_ERROR)){
        fixture_fail(st,"original region list not restored");return;
    }
    const unsigned id=psx_mod_read_word(s+FIX_REMOTE_TARGET)-1u;
    const unsigned hits=psx_mod_read_word(s+P2_REMOTE_DAMAGE)-psx_mod_read_word(s+FIX_REMOTE_HIT_BASE),
                   kills=psx_mod_read_word(s+P2_REMOTE_KILLS)-psx_mod_read_word(s+FIX_REMOTE_KILL_BASE);
    if(st==18u&&hits) {
        if(!psx_mod_read_word(s+FIX_REMOTE_SEEN)||hits!=1u||kills||
           psx_mod_read_word(s+FIX_REMOTE_P2_HP)<=24u||
           psx_mod_read_word(s+P2_HEALTH)!=psx_mod_read_word(s+FIX_REMOTE_P2_HP)-24u||
           fixture_hp1()!=psx_mod_read_word(s+FIX_REMOTE_P1_HP)||
           psx_mod_read_byte(GP+0x27cu)!=psx_mod_read_word(s+FIX_REMOTE_P1_LIVES)||
           psx_mod_read_word(s+P2_REMOTE_RESTORES)==psx_mod_read_word(s+FIX_REMOTE_RESTORE_BASE)){
            fixture_fail(st,"remote personal damage or region restore");return;
        }
        fprintf(stderr,"BTJ_FIXTURE_PASS stage=18 tick=%u hp=%u/%u region=%u slot=%u remote=1\n",
            tick,fixture_hp1(),(unsigned)psx_mod_read_word(s+P2_HEALTH),id/16u,id%16u);
        psx_mod_write_word(s+FIX_STAGE,19u);
    } else if(st==19u) {
        if(kills) {
            if(kills!=1u||hits!=1u||psx_mod_read_byte(ENEMY_STATE+id*2u)!=0x22u||
               psx_mod_read_byte(GP+0x7c0u)!=(uint8_t)(psx_mod_read_word(s+FIX_REMOTE_SCORE)+1u)||
               fixture_hp1()!=psx_mod_read_word(s+FIX_REMOTE_P1_HP)||
               psx_mod_read_byte(GP+0x27cu)!=psx_mod_read_word(s+FIX_REMOTE_P1_LIVES)){
                fixture_fail(st,"remote original shared kill or score");return;
            }
            fprintf(stderr,"BTJ_FIXTURE_PASS stage=19 tick=%u region=%u slot=%u remote=1 scorecounter=%u\n",
                tick,id/16u,id%16u,psx_mod_read_byte(GP+0x7c0u));
            psx_mod_write_word(s+FIX_STAGE,20u);fprintf(stderr,"BTJ_FIXTURE_COMPLETE\n");
        } else if(!psx_mod_read_word(s+FIX_REMOTE_ATTACK_READY)&&psx_mod_read_word(s+P2_POSE_STATE)==P2_IDLE_STATE) {
            psx_mod_write_word(s+FIX_REMOTE_ATTACK_READY,1u);
            fprintf(stderr,"BTJ_FIXTURE_ATTACK_READY tick=%u\n",tick);
        }
    }
}
#endif
#ifdef BTJ_COOP_TEST_REGION_ONLY
#define FIX_REGION_X 0xe40u
#define FIX_REGION_Z 0xe44u
#define FIX_REGION_Y 0xe48u
#define FIX_REGION_P1_X 0xe4cu
#define FIX_REGION_P1_Z 0xe50u
#define FIX_REGION_HP1 0xe54u
#define FIX_REGION_HP2 0xe58u
#define FIX_REGION_LIVES1 0xe80u
#define FIX_REGION_LIVES2 0xe84u
#define FIX_REGION_CAMERA_P1 0xe88u
#define FIX_REGION_CAMERA_P2 0xe8cu
#define FIX_REGION_CROSSED_X 0xe90u
#ifdef BTJ_COOP_TEST_VIEW_ONLY
#define FIX_VIEW_PICKUP_SELECTED 0xed0u
#define FIX_VIEW_PICKUP_AT 0xe94u
#define FIX_VIEW_PICKUP_STOCK1 0xe98u
#define FIX_VIEW_PICKUP_STOCK2 0xe9cu
#define FIX_VIEW_PICKUP_SHARED 0xea0u
#endif

static int fixture_region_anchor(uint32_t s,uint32_t tick,unsigned r) {
    uint32_t region=0;unsigned tx=0,tz=0;
    return psx_mod_read_word(s+P2_COMBAT_VALID)==1u&&
          tick-psx_mod_read_word(s+P2_COMBAT_DRAW)<=6u&&
          terrain_region(psx_mod_read_word(s+P2_COMBAT_ROOT),psx_mod_read_word(s+P2_COMBAT_ROOT+8u),&region,&tx,&tz)&&region==r;
}
#if defined(BTJ_COOP_TEST_ANIMATED_VIEW_ONLY) || defined(BTJ_COOP_TEST_PLATFORM_SUPPORT_ONLY)
#define FIX_ANIM_AT 0xe94u
#define FIX_ANIM_TYPE0 (25u*16u)
#define FIX_ANIM_TYPE1 (14u*16u)
#ifdef BTJ_COOP_TEST_ANIMATED_VIEW_ONLY
static int fixture_animated_place(CPUState *cpu,unsigned id,unsigned type,uint32_t tick) {
    const uint32_t s=private_storage,p1=psx_mod_read_word(ROOT_SLOT),p2=psx_mod_read_word(s),pos=ENEMY_POS+id*16u;
    if(!ram(p1,NODE_BYTES)||p2<private_heap||p2>private_end-NODE_BYTES||id/16u>=36u||id%16u>=psx_mod_read_byte(ENEMY_COUNT+id/16u)||psx_mod_read_byte(ENEMY_TYPE+id)!=type)return 0;
    const uint32_t ex=psx_mod_read_word(pos),ez=psx_mod_read_word(pos+8u);
    const int32_t offsets[][2]={{-1000,-750},{-750,-750},{500,-750},{750,-750},{0,1800},{0,-1800},{-1800,0},{1800,0},{-1200,-1200},{1200,1200},{-1000,0},{1000,0},{0,-1000},{0,1000}};
    uint32_t xx=0,zz=0,yy=0,region=0;unsigned tx=0,tz=0;int found=0;
    for(unsigned k=0;k<sizeof offsets/sizeof offsets[0];++k) {
        const uint32_t x=ex+(uint32_t)offsets[k][0],z=ez+(uint32_t)offsets[k][1];uint32_t y=0,rr=0;int32_t attr=0;CameraTarget cam;
        if(!terrain_region(x,z,&rr,&tx,&tz)||rr!=id/16u||!native_ground_height(cpu,x,z,&y)||!native_ground_attribute(cpu,x,z,&attr)||attr>=P2_SURFACE_NORMAL_LIMIT||!camera_target(x,z,&cam)||(cam.slot!=UINT32_MAX&&cam.type!=0u))continue;
        xx=x;zz=z;yy=y;region=rr;found=1;break;
    }
    if(!found)return 0;
    const uint32_t ox=psx_mod_read_word(0x80073944u),oy=psx_mod_read_word(0x80073948u),oz=psx_mod_read_word(0x8007394cu),anim=psx_mod_read_word(GP+0x288u);
    const uint32_t before[3]={psx_mod_read_word(p1+24u)-ox,psx_mod_read_word(p1+28u),psx_mod_read_word(p1+32u)-oz};
    const uint32_t after[3]={xx-ox,yy+anim-oy,zz-oz};
    /* Diagnostic place only: actual original floor, preserve HP/lives,
     * translate the original player anchors along with its root. Let
     * native camera, region and AI passes settle/execute normally. */
    for(unsigned i=0;i<BODY_PARTS;++i)for(unsigned k=0;k<3;++k) {
        const uint32_t a=DRAW_OUTPUT+i*16u+k*4u;psx_mod_write_word(a,psx_mod_read_word(a)+after[k]-before[k]);
    }
    psx_mod_write_word(p1+24u,xx);psx_mod_write_word(p1+28u,yy+anim-oy);psx_mod_write_word(p1+32u,zz);
    psx_mod_write_word(GP+0x290u,yy);psx_mod_write_word(GP+0x298u,region);
    psx_mod_write_word(p2+24u,xx);psx_mod_write_word(p2+28u,yy+psx_mod_read_word(s+P2_ANIM_Y));psx_mod_write_word(p2+32u,zz);
    psx_mod_write_word(s+P2_SPAWN_X,xx);psx_mod_write_word(s+P2_SPAWN_Z,zz);psx_mod_write_word(s+P2_GROUND_Y,yy);psx_mod_write_word(s+P2_VERTICAL_BASE,yy);
    psx_mod_write_word(s+P2_POSE_STATE,P2_IDLE_STATE);psx_mod_write_word(s+P2_POSE_FRAME,0);psx_mod_write_word(s+P2_VIEW_VALID,0);
    psx_mod_write_word(s+P2_COMBAT_VALID,0);psx_mod_write_word(s+P2_PREVIOUS_TICK,0);psx_mod_write_word(s+FIX_ANIM_AT,tick);
    fprintf(stderr,"BTJ_FIXTURE_ANIM_PLACE tick=%u id=%u type=%u x=%d z=%d floor=%d region=%u\n",tick,id,type,(int32_t)xx,(int32_t)zz,(int32_t)yy,region);return 1;
}
static void fixture_animated_observe(CPUState *cpu,uint32_t tick,int ground) {
    const uint32_t s=private_storage,p1=psx_mod_read_word(ROOT_SLOT),p2=psx_mod_read_word(s),st=psx_mod_read_word(s+FIX_STAGE);
    if(psx_mod_read_word(s+FIX_FAILED)||st>=44u||!ground||psx_mod_read_word(s+P2_PICKUP_INIT)!=1u)return;
    if(!st) {
        const uint32_t first=psx_mod_read_word(s+FIX_START_TICK);if(!first){psx_mod_write_word(s+FIX_START_TICK,tick);return;}
        if(tick-first<24u)return;
        if(!fixture_animated_place(cpu,FIX_ANIM_TYPE0,0u,tick)){fixture_fail(40u,"no actual type0 near-ground/camera placement");return;}
        psx_mod_write_word(s+FIX_STAGE,40u);return;
    }
    const unsigned id=st<42u?FIX_ANIM_TYPE0:FIX_ANIM_TYPE1,type=st<42u?0u:1u;
    const uint32_t pos=ENEMY_POS+id*16u,dt=tick-psx_mod_read_word(s+FIX_ANIM_AT);
    if(st==40u||st==42u) {
        uint64_t visited=0;unsigned count=0;
        if(dt>=90u&&native_region_mask(&visited,&count)&&(visited&(UINT64_C(1)<<(id/16u)))&&psx_mod_read_word(s+P2_VIEW_VALID)&&
           horizontal_distance(p1,psx_mod_read_word(pos),psx_mod_read_word(pos+8u))<=44999999u&&horizontal_distance(p2,psx_mod_read_word(pos),psx_mod_read_word(pos+8u))<=44999999u) {
            fprintf(stderr,"BTJ_FIXTURE_PASS stage=%u tick=%u id=%u type=%u region=%u hp=%u/%u\n",st,tick,id,type,id/16u,fixture_hp1(),psx_mod_read_word(s+P2_HEALTH));
            psx_mod_write_word(s+FIX_STAGE,st+1u);psx_mod_write_word(s+FIX_ANIM_AT,tick);return;
        }
        if(dt>240u)fixture_fail(st,"native P1 region or P2 camera did not settle");return;
    }
    if(dt<60u)return;
    fprintf(stderr,"BTJ_FIXTURE_PASS stage=%u tick=%u id=%u type=%u hp=%u/%u\n",st,tick,id,type,fixture_hp1(),psx_mod_read_word(s+P2_HEALTH));
    if(st==41u){if(!fixture_animated_place(cpu,FIX_ANIM_TYPE1,1u,tick)){fixture_fail(42u,"no actual type1 near-ground/camera placement");return;}psx_mod_write_word(s+FIX_STAGE,42u);}
    else {psx_mod_write_word(s+FIX_STAGE,44u);fprintf(stderr,"BTJ_FIXTURE_COMPLETE\n");}
}
#endif
#endif
#ifdef BTJ_COOP_TEST_PLATFORM_SUPPORT_ONLY
static void fixture_platform_support_observe(CPUState *cpu,uint32_t tick,int ground) {
#ifdef BTJ_COOP_TEST_PLATFORM_JUMP_ONLY
    platform_jump_fixture_observe(cpu,tick,ground);return;
#endif
#ifdef BTJ_COOP_TEST_PLATFORM_MODE5_ONLY
    platform_effect_fixture_observe(cpu,tick,ground);return;
#endif
    const uint32_t s=private_storage,st=psx_mod_read_word(s+FIX_STAGE);
    if(psx_mod_read_word(s+FIX_FAILED)||st>=PLATFORM_REMOTE_STAGE+1u||psx_mod_read_word(s+P2_PICKUP_INIT)!=1u)return;
    if(!st) {
        const uint32_t first=psx_mod_read_word(s+FIX_START_TICK);
        if(!first){psx_mod_write_word(s+FIX_START_TICK,tick);return;}
        if(!ground||tick-first<24u)return;
        if(!platform_support_test_near(cpu,tick)){fixture_fail(45u,"no actual near-platform ground placement");return;}
        psx_mod_write_word(s+FIX_STAGE,45u);return;
    }
    if(st==45u) {
        const uint32_t dt=tick-psx_mod_read_word(s+FIX_ANIM_AT);uint64_t visited=0;unsigned count=0;
        if(dt<90u)return;
        const uint32_t target=psx_mod_read_word(s+P2_PLATFORM_FIX_TARGET);
        if(!target||target>36u*32u){fixture_fail(45u,"invalid actual platform target");return;}
        if(!native_region_mask(&visited,&count)||!(visited&(UINT64_C(1)<<((target-1u)/32u)))) {
            if(dt>240u)fixture_fail(45u,"native platform region did not settle");return;
        }
#if defined(BTJ_COOP_TEST_PLATFORM_FALL_ONLY) || defined(BTJ_COOP_TEST_PLATFORM_MODE3_ONLY)
        const int both=1;
#else
        const int both=0;
#endif
        if(!platform_support_test_place(cpu,tick,both)){fixture_fail(45u,"native platform support polygon unavailable");return;}
        fprintf(stderr,"BTJ_FIXTURE_PASS stage=45 tick=%u actual_platform=%u\n",tick,psx_mod_read_word(s+P2_PLATFORM_FIX_TARGET)-1u);
        psx_mod_write_word(s+FIX_STAGE,46u);return;
    }
    const uint32_t start=psx_mod_read_word(s+P2_PLATFORM_FIX_START),target=psx_mod_read_word(s+P2_PLATFORM_FIX_TARGET);
#ifdef BTJ_COOP_TEST_PLATFORM_MODE3_ONLY
    if(st==46u) {
        const uint32_t p1=psx_mod_read_word(ROOT_SLOT),p2=psx_mod_read_word(s);
        const uint32_t phase=psx_mod_read_byte(0x800a2c50u+target-1u),f1=psx_mod_read_byte(GP+0x798u);
        const uint32_t f2=psx_mod_read_word(s+P2_PLATFORM_SUPPORT_TICK)==tick&&psx_mod_read_word(s+P2_PLATFORM_SUPPORT_ID)==target;
        const uint32_t st1=psx_mod_read_word(GP+0x1d0u),st2=psx_mod_read_word(s+P2_POSE_STATE);
        const uint32_t n1=psx_mod_read_word(GP+0x2b8u),n2=psx_mod_read_word(s+P2_FALL_STEPS);
        const int32_t b1=(int32_t)psx_mod_read_word(GP+0x290u),b2=(int32_t)psx_mod_read_word(s+P2_VERTICAL_BASE);
        const int32_t x1=(int32_t)psx_mod_read_word(p1+24u),x2=(int32_t)psx_mod_read_word(p2+24u);
        const int32_t z1=(int32_t)psx_mod_read_word(p1+32u),z2=(int32_t)psx_mod_read_word(p2+32u);
        fprintf(stderr,"BTJ_FIXTURE_PLATFORM_FALL tick=%u phase=%u support=%u/%u state=%u/%u base=%d/%d steps=%u/%u x=%d/%d z=%d/%d floor=%d hp=%u/%u\n",
          tick,phase,f1,f2,st1,st2,b1,b2,n1,n2,x1,x2,z1,z2,(int32_t)psx_mod_read_word(s+P2_GROUND_Y),fixture_hp1(),psx_mod_read_word(s+P2_HEALTH));
        const uint32_t previous=psx_mod_read_word(s+P2_PLATFORM_FIX_REF_PHASE);
        if(phase!=(previous+1u)%128u||!f1||!f2||b1!=b2||x1!=x2||z1!=z2||n1||n2) {
            fixture_fail(46u,"actual native mode3 reference support or phase differs");return;
        }
        psx_mod_write_word(s+P2_PLATFORM_FIX_REF_PHASE,phase);
        count_target(P2_PLATFORM_FIX_REF_COUNT);
        if(previous==127u&&phase==0u)count_target(P2_PLATFORM_FIX_REF_WRAP);
        if(psx_mod_read_word(s+P2_PLATFORM_FIX_REF_COUNT)==128u&&psx_mod_read_word(s+P2_PLATFORM_FIX_REF_WRAP)==1u) {
            if(!platform_support_test_place(cpu,tick,0)){fixture_fail(46u,"original safe P1 spawn unavailable after reference");return;}
            fprintf(stderr,"BTJ_FIXTURE_PASS stage=46 tick=%u id=%u reference=128 wrap=1\n",tick,target-1u);
            psx_mod_write_word(s+FIX_STAGE,47u);return;
        }
        if(tick-start>480u)fixture_fail(46u,"native mode3 reference timeout");
        return;
    }
#endif
#ifdef BTJ_COOP_TEST_PLATFORM_FALL_ONLY
    const uint32_t p1=psx_mod_read_word(ROOT_SLOT),p2=psx_mod_read_word(s);
    const uint32_t phase=psx_mod_read_byte(0x800a2c50u+target-1u),f1=psx_mod_read_byte(GP+0x798u);
    const uint32_t f2=psx_mod_read_word(s+P2_PLATFORM_SUPPORT_TICK)==tick&&psx_mod_read_word(s+P2_PLATFORM_SUPPORT_ID)==target;
    const uint32_t st1=psx_mod_read_word(GP+0x1d0u),st2=psx_mod_read_word(s+P2_POSE_STATE);
    const uint32_t n1=psx_mod_read_word(GP+0x2b8u),n2=psx_mod_read_word(s+P2_FALL_STEPS);
    const int32_t b1=(int32_t)psx_mod_read_word(GP+0x290u),b2=(int32_t)psx_mod_read_word(s+P2_VERTICAL_BASE);
    if(f1&&f2&&st1==P2_IDLE_STATE&&st2==P2_IDLE_STATE&&b1==b2)count_target(P2_PLATFORM_FIX_P1_SEEN);
    fprintf(stderr,"BTJ_FIXTURE_PLATFORM_FALL tick=%u phase=%u support=%u/%u state=%u/%u base=%d/%d steps=%u/%u x=%d/%d z=%d/%d floor=%d hp=%u/%u\n",
      tick,phase,f1,f2,st1,st2,b1,b2,n1,n2,(int32_t)psx_mod_read_word(p1+24u),(int32_t)psx_mod_read_word(p2+24u),
      (int32_t)psx_mod_read_word(p1+32u),(int32_t)psx_mod_read_word(p2+32u),(int32_t)psx_mod_read_word(s+P2_GROUND_Y),fixture_hp1(),psx_mod_read_word(s+P2_HEALTH));
    if(psx_mod_read_word(s+P2_PLATFORM_FIX_P1_SEEN)>=3u&&!f1&&!f2&&st1==P2_FALL_LEDGE&&st2==P2_FALL_LEDGE&&b1==b2&&n1==n2&&n1>0u) {
        if(!psx_mod_read_word(s+P2_PLATFORM_FIX_LOSS_TICK))psx_mod_write_word(s+P2_PLATFORM_FIX_LOSS_TICK,tick);
        count_target(P2_PLATFORM_FIX_FALL_COUNT);
        if(psx_mod_read_word(s+P2_PLATFORM_FIX_FALL_COUNT)>=6u) {
            fprintf(stderr,"BTJ_FIXTURE_PASS stage=46 tick=%u id=%u reference_support=%u matched_fall=%u base=%d steps=%u hp=%u/%u\n",
              tick,target-1u,psx_mod_read_word(s+P2_PLATFORM_FIX_P1_SEEN),psx_mod_read_word(s+P2_PLATFORM_FIX_FALL_COUNT),b2,n2,fixture_hp1(),psx_mod_read_word(s+P2_HEALTH));
            psx_mod_write_word(s+FIX_STAGE,47u);fprintf(stderr,"BTJ_FIXTURE_COMPLETE\n");return;
        }
    }
    if(tick-start>280u)fixture_fail(46u,"native P1 reference and P2 support loss not matched");
#else
    if(psx_mod_read_word(s+P2_PLATFORM_FIX_TRACK_COUNT)>=128u&&psx_mod_read_word(s+P2_PLATFORM_FIX_WRAP_COUNT)>=1u&&
       psx_mod_read_word(s+P2_PLATFORM_SUPPORT_COUNT)>=128u&&psx_mod_read_word(s+P2_PLATFORM_MOVE_COUNT)>=2u&&
       psx_mod_read_word(s+P2_PLATFORM_SUPPORT_TICK)==tick&&psx_mod_read_word(s+P2_PLATFORM_SUPPORT_ID)==target&&
       psx_mod_read_word(s+P2_GROUND_Y)==psx_mod_read_word(s+P2_PLATFORM_SUPPORT_Y)) {
        fprintf(stderr,"BTJ_FIXTURE_PASS stage=%u tick=%u id=%u support=%u moving=%u remote=%u track=%u wrap=%u floor=%d hp=%u/%u\n",PLATFORM_REMOTE_STAGE,tick,target-1u,
          psx_mod_read_word(s+P2_PLATFORM_SUPPORT_COUNT),psx_mod_read_word(s+P2_PLATFORM_MOVE_COUNT),psx_mod_read_word(s+P2_PLATFORM_REMOTE_COUNT),
          psx_mod_read_word(s+P2_PLATFORM_FIX_TRACK_COUNT),psx_mod_read_word(s+P2_PLATFORM_FIX_WRAP_COUNT),
          (int32_t)psx_mod_read_word(s+P2_GROUND_Y),fixture_hp1(),psx_mod_read_word(s+P2_HEALTH));
        psx_mod_write_word(s+FIX_STAGE,PLATFORM_REMOTE_STAGE+1u);fprintf(stderr,"BTJ_FIXTURE_COMPLETE\n");return;
    }
    if(tick-start>480u)fixture_fail(PLATFORM_REMOTE_STAGE,"native 128-phase platform cycle or continuous support not matched");
#endif
}
#endif
static void fixture_region_observe(CPUState *cpu,uint32_t tick,uint32_t x,uint32_t z,uint32_t state,
                                    int ground,int32_t attribute,unsigned reject) {
    const uint32_t s=private_storage,p1=psx_mod_read_word(ROOT_SLOT),p2=psx_mod_read_word(s);
    unsigned st=psx_mod_read_word(s+FIX_STAGE);
#ifdef BTJ_COOP_TEST_PLATFORM_SUPPORT_ONLY
    fixture_platform_support_observe(cpu,tick,ground);return;
#elif defined(BTJ_COOP_TEST_ANIMATED_VIEW_ONLY)
    fixture_animated_observe(cpu,tick,ground);return;
#endif
    if(psx_mod_read_word(s+FIX_FAILED)||psx_mod_read_word(s+P2_PICKUP_INIT)!=1u||!ground)return;
#ifdef BTJ_COOP_TEST_VIEW_ONLY
    if(st>=35u)return;
    if(st==33u) {
        if(tick-psx_mod_read_word(s+FIX_VIEW_PICKUP_AT)<12u)return;
        const uint32_t held=psx_mod_read_word(s+P2_HELD);
        if((held&0x800fu)!=0x8005u)return;
        const unsigned id=(held>>4)&0x7ffu,r=id/PICKUP_SLOTS,j=id%PICKUP_SLOTS;
        if(r>=PICKUP_REGIONS||j>=psx_mod_read_byte(PICKUP_COUNT+r)||psx_mod_read_byte(PICKUP_STATE+id)!=0u||!pickup_units(id)) {
            fixture_fail(st,"selected original pickup not active or not collectible stock");return;
        }
        psx_mod_write_word(s+FIX_VIEW_PICKUP_SELECTED,id+1u);
        psx_mod_write_word(s+FIX_VIEW_PICKUP_STOCK1,psx_mod_read_word(GP+0x380u));
        psx_mod_write_word(s+FIX_VIEW_PICKUP_STOCK2,psx_mod_read_word(s+P2_CRYSTAL_BALANCE));
        psx_mod_write_word(s+FIX_VIEW_PICKUP_SHARED,psx_mod_read_word(s+P2_SHARED_CRYSTAL_UNITS));
        if(!fixture_place(cpu,PICKUP_POS+id*16u,0)) {fixture_fail(st,"original pickup test placement");return;}
        psx_mod_write_word(s+FIX_STAGE,34u);fprintf(stderr,"BTJ_FIXTURE_VIEW_PICKUP_SELECTED tick=%u id=%u units=%u\n",tick,id,pickup_units(id));return;
    }
    if(st==34u) {
        const unsigned id=psx_mod_read_word(s+FIX_VIEW_PICKUP_SELECTED)-1u,units=pickup_units(id);
        if(psx_mod_read_byte(PICKUP_STATE+id)!=2u)return;
        if(!units||psx_mod_read_word(GP+0x380u)!=psx_mod_read_word(s+FIX_VIEW_PICKUP_STOCK1)+units||
           psx_mod_read_word(s+P2_CRYSTAL_BALANCE)!=psx_mod_read_word(s+FIX_VIEW_PICKUP_STOCK2)+units||
           psx_mod_read_word(s+P2_SHARED_CRYSTAL_UNITS)!=psx_mod_read_word(s+FIX_VIEW_PICKUP_SHARED)+units) {
            fixture_fail(st,"original shared pickup grant mismatch");return;
        }
        fprintf(stderr,"BTJ_FIXTURE_PASS stage=33 tick=%u pickup=%u state=2 stock=%u/%u shared=%u\n",tick,id,psx_mod_read_word(GP+0x380u),psx_mod_read_word(s+P2_CRYSTAL_BALANCE),psx_mod_read_word(s+P2_SHARED_CRYSTAL_UNITS));
        psx_mod_write_word(s+FIX_STAGE,35u);fprintf(stderr,"BTJ_FIXTURE_COMPLETE\n");return;
    }
#else
    if(st==33u)return;
#endif
    if(!st) {
        const uint32_t first=psx_mod_read_word(s+FIX_START_TICK);
        if(!first){psx_mod_write_word(s+FIX_START_TICK,tick);return;}
        if(tick-first<24u)return;
        uint32_t heading=0;
        if(!native_heading(0x1000u,psx_mod_read_word(GP+0x740u),&heading)||heading!=0x400u||
           !psx_mod_read_word(s+P2_CAMERA_CENSUS)) {
            fixture_fail(30u,"original camera census or route heading not verified");return;
        }
        /* Candidate points from the owned GROUND.BIN and CAMERA.BIN.
         * Verify the actual resident floors/normals all the way across
         * the region boundary, and the original camera trigger. */
        static const int32_t pts[][2]={{-33480,33800},{-33480,34048},{-33480,33688}};
        uint32_t sx=0,sz=0,sy=0;int found=0;
        for(unsigned n=0;n<sizeof pts/sizeof pts[0]&&!found;++n) {
            uint32_t px=(uint32_t)pts[n][0],pz=(uint32_t)pts[n][1],y=0,prev=0;
            int32_t at=0;CameraTarget a,b;int valid=1;
            if(camera_target(px,pz,&a)!=2||a.region!=30u||a.slot!=1u||a.distance==psx_mod_read_word(GP+0x150u)||
               camera_target(px+1260u,pz,&b)!=1||b.region!=31u||b.slot!=UINT32_MAX||
               !native_ground_height(cpu,px,pz,&y)||!native_ground_attribute(cpu,px,pz,&at)||at>=P2_SURFACE_NORMAL_LIMIT)continue;
            prev=y;
            for(unsigned k=1;k<=15u;++k) {
                uint32_t yy=0;int32_t aa=0;
                if(!native_ground_height(cpu,px+k*90u,pz,&yy)||!native_ground_attribute(cpu,px+k*90u,pz,&aa)||
                   aa>=P2_SURFACE_NORMAL_LIMIT||(int64_t)(int32_t)yy-(int32_t)prev>128||
                   (int64_t)(int32_t)prev-(int32_t)yy>128) {valid=0;break;}
                prev=yy;
            }
            if(valid){sx=px;sz=pz;sy=y;found=1;
              psx_mod_write_word(s+FIX_REGION_CAMERA_P2,a.distance);
              fprintf(stderr,"BTJ_FIXTURE_REGION_ROUTE tick=%u x=%d z=%d floor=%d from=%u to=%u camera=%u/%u/%u p1camera=%u\n",
                 tick,(int32_t)sx,(int32_t)sz,(int32_t)sy,a.region,b.region,a.slot,a.yaw,a.distance,psx_mod_read_word(GP+0x150u));}
        }
        if(!found){fixture_fail(30u,"no qualified original region/camera route");return;}
        psx_mod_write_word(s+FIX_REGION_X,sx);psx_mod_write_word(s+FIX_REGION_Z,sz);psx_mod_write_word(s+FIX_REGION_Y,sy);
        psx_mod_write_word(s+FIX_REGION_P1_X,psx_mod_read_word(p1+0x18u));psx_mod_write_word(s+FIX_REGION_P1_Z,psx_mod_read_word(p1+0x20u));
        psx_mod_write_word(s+FIX_REGION_HP1,fixture_hp1());psx_mod_write_word(s+FIX_REGION_HP2,psx_mod_read_word(s+P2_HEALTH));
        psx_mod_write_word(s+FIX_REGION_LIVES1,psx_mod_read_byte(GP+0x27cu));psx_mod_write_word(s+FIX_REGION_LIVES2,psx_mod_read_word(s+P2_LIVES));
        psx_mod_write_word(s+FIX_REGION_CAMERA_P1,psx_mod_read_word(GP+0x150u));
        psx_mod_write_word(p2+0x18u,sx);psx_mod_write_word(p2+0x20u,sz);
        psx_mod_write_word(s+FIX_STAGE,29u);return;
    }
    const uint32_t sx=psx_mod_read_word(s+FIX_REGION_X),sz=psx_mod_read_word(s+FIX_REGION_Z);
    uint32_t r=0,pr=0;unsigned tx=0,tz=0;
    if(!terrain_region(x,z,&r,&tx,&tz)||
       !terrain_region(psx_mod_read_word(p1+0x18u),psx_mod_read_word(p1+0x20u),&pr,&tx,&tz)||pr!=30u||
       fixture_hp1()!=psx_mod_read_word(s+FIX_REGION_HP1)||psx_mod_read_word(s+P2_HEALTH)!=psx_mod_read_word(s+FIX_REGION_HP2)||
       psx_mod_read_byte(GP+0x27cu)<psx_mod_read_word(s+FIX_REGION_LIVES1)||psx_mod_read_word(s+P2_LIVES)<psx_mod_read_word(s+FIX_REGION_LIVES2)||
       horizontal_distance(p1,psx_mod_read_word(s+FIX_REGION_P1_X),psx_mod_read_word(s+FIX_REGION_P1_Z))>16384u||
       psx_mod_read_word(GP+0x150u)!=psx_mod_read_word(s+FIX_REGION_CAMERA_P1)||is_air(state)) {
        fixture_fail(st,"region route changed P1 location/camera or personal health/lives");return;
    }
    const uint32_t target=psx_mod_read_word(s+FIX_REGION_CAMERA_P2);
    if(st==29u) {
        if(x==sx&&z==sz&&state==P2_IDLE_STATE&&psx_mod_read_word(s+P2_CAMERA_REGION)==30u&&
           psx_mod_read_word(s+P2_CAMERA_SLOT)==1u&&psx_mod_read_word(s+P2_CAMERA_VALID)==1u&&
           psx_mod_read_word(s+P2_CAMERA_DISTANCE)==target) {
            fprintf(stderr,"BTJ_FIXTURE_PASS stage=30 tick=%u x=%d z=%d p2region=30 p1region=30 target=%u p1target=%u\n",
                  tick,(int32_t)x,(int32_t)z,target,psx_mod_read_word(GP+0x150u));
            psx_mod_write_word(s+FIX_STAGE,30u);
            fprintf(stderr,"BTJ_FIXTURE_REGION_READY tick=%u\n",tick);
        }
        return;
    }
    if(reject||((r!=30u&&r!=31u))||psx_mod_read_word(s+P2_CAMERA_REGION)!=r||
       psx_mod_read_word(s+P2_CAMERA_DISTANCE)!=target||psx_mod_read_word(s+P2_CAMERA_VALID)!=1u) {
        fixture_fail(st,"native region traversal or camera target rejected");return;
    }
    if(st==30u&&r==31u&&(int32_t)x> -32300&&fixture_region_anchor(s,tick,31u)) {
        if(psx_mod_read_word(s+P2_CAMERA_SLOT)!=UINT32_MAX||attribute>=P2_SURFACE_NORMAL_LIMIT) {
            fixture_fail(st,"camera target should persist in region31 with no trigger");return;
        }
        psx_mod_write_word(s+FIX_REGION_CROSSED_X,x);
        fprintf(stderr,"BTJ_FIXTURE_PASS stage=31 tick=%u x=%d z=%d p2region=31 p1region=30 target=%u bodyanchor=1 hp=%u/%u\n",
            tick,(int32_t)x,(int32_t)z,target,fixture_hp1(),psx_mod_read_word(s+P2_HEALTH));
        psx_mod_write_word(s+FIX_STAGE,31u);return;
    }
    if(st==31u&&r==30u&&(int32_t)x<=-33000&&fixture_region_anchor(s,tick,30u)&&psx_mod_read_word(s+P2_CAMERA_SLOT)==1u) {
        fprintf(stderr,"BTJ_FIXTURE_PASS stage=32 tick=%u x=%d z=%d p2region=30 p1region=30 target=%u bodyanchor=1 hp=%u/%u\n",
            tick,(int32_t)x,(int32_t)z,target,fixture_hp1(),psx_mod_read_word(s+P2_HEALTH));
        psx_mod_write_word(s+FIX_STAGE,33u);
#ifdef BTJ_COOP_TEST_VIEW_ONLY
        psx_mod_write_word(s+FIX_VIEW_PICKUP_AT,tick);
#else
        fprintf(stderr,"BTJ_FIXTURE_COMPLETE\n");
#endif
    }
}
#endif
#ifdef BTJ_COOP_TEST_LEDGE_ONLY
#define FIX_LEDGE_X 0xe40u
#define FIX_LEDGE_Z 0xe44u
#define FIX_LEDGE_Y 0xe48u
#define FIX_LEDGE_P1_X 0xe4cu
#define FIX_LEDGE_P1_Z 0xe50u
#define FIX_LEDGE_HP1 0xe54u
#define FIX_LEDGE_HP2 0xe58u
#define FIX_LEDGE_LIVES1 0xe80u
#define FIX_LEDGE_LIVES2 0xe84u
static void fixture_ledge_observe(CPUState *cpu,uint32_t tick,uint32_t x,uint32_t z,uint32_t state,
                                  int ground,int32_t attribute,unsigned reject,unsigned rollback,uint32_t mask) {
    const uint32_t s=private_storage,p1=psx_mod_read_word(ROOT_SLOT),p2=psx_mod_read_word(s);
    unsigned st=psx_mod_read_word(s+FIX_STAGE);
    if(psx_mod_read_word(s+FIX_FAILED)||st==29u||psx_mod_read_word(s+P2_PICKUP_INIT)!=1u||!ground)return;
    if(!st) {
        const uint32_t first=psx_mod_read_word(s+FIX_START_TICK);
        if(!first){psx_mod_write_word(s+FIX_START_TICK,tick);return;}
        if(tick-first<24u)return;
        uint32_t heading=0;
        if(!native_heading(0x3000u,psx_mod_read_word(GP+0x740u),&heading)||heading!=0x200u) {
            fixture_fail(27u,"native diagonal heading for ledge route");return;
        }
        /* Candidate points from privately owned Level01 terrain grid.
         * Verify actual resident native surface and projected descent. */
        static const int32_t pts[][2]={{-23040,26128},{-22976,26192},{-23104,26064},{-23168,26000}};
        uint32_t sx=0,sz=0,sy=0;int found=0;
        for(unsigned n=0;n<sizeof pts/sizeof pts[0]&&!found;++n) {
            const uint32_t px=(uint32_t)pts[n][0],pz=(uint32_t)pts[n][1];
            uint32_t y=0,yy=0;int32_t at=0,aa=0;
            if(traversal_candidate(px,pz,px,pz)||!native_ground_height(cpu,px,pz,&y)||
               !native_ground_attribute(cpu,px,pz,&at)||at>=P2_SURFACE_NORMAL_LIMIT||
               !native_ground_height(cpu,px+63u,pz-64u,&yy)||!native_ground_attribute(cpu,px+63u,pz-64u,&aa)||
               (int64_t)(int32_t)yy-(int32_t)y<=128)continue;
            sx=px;sz=pz;sy=y;found=1;
            fprintf(stderr,"BTJ_FIXTURE_LEDGE_ROUTE tick=%u x=%d z=%d startfloor=%d firstfloor=%d firstattr=%d clip=%u\n",
                 tick,(int32_t)sx,(int32_t)sz,(int32_t)sy,(int32_t)yy,aa,action_clip_length(P2_FALL_LEDGE));
        }
        if(!found){fixture_fail(27u,"no original native ledge start among audited points");return;}
        psx_mod_write_word(s+FIX_LEDGE_X,sx);psx_mod_write_word(s+FIX_LEDGE_Z,sz);psx_mod_write_word(s+FIX_LEDGE_Y,sy);
        psx_mod_write_word(s+FIX_LEDGE_P1_X,psx_mod_read_word(p1+0x18u));psx_mod_write_word(s+FIX_LEDGE_P1_Z,psx_mod_read_word(p1+0x20u));
        psx_mod_write_word(s+FIX_LEDGE_HP1,fixture_hp1());psx_mod_write_word(s+FIX_LEDGE_HP2,psx_mod_read_word(s+P2_HEALTH));
        psx_mod_write_word(s+FIX_LEDGE_LIVES1,psx_mod_read_byte(GP+0x27cu));psx_mod_write_word(s+FIX_LEDGE_LIVES2,psx_mod_read_word(s+P2_LIVES));
        psx_mod_write_word(p2+0x18u,sx);psx_mod_write_word(p2+0x20u,sz);
        psx_mod_write_word(s+FIX_STAGE,26u);return;
    }
    const uint32_t sx=psx_mod_read_word(s+FIX_LEDGE_X),sz=psx_mod_read_word(s+FIX_LEDGE_Z);
    const int32_t initial=(int32_t)psx_mod_read_word(s+FIX_LEDGE_Y),floor=(int32_t)psx_mod_read_word(s+P2_GROUND_Y),
                  base=(int32_t)psx_mod_read_word(s+P2_VERTICAL_BASE);
    if(fixture_hp1()!=psx_mod_read_word(s+FIX_LEDGE_HP1)||psx_mod_read_word(s+P2_HEALTH)!=psx_mod_read_word(s+FIX_LEDGE_HP2)||
       psx_mod_read_byte(GP+0x27cu)!=psx_mod_read_word(s+FIX_LEDGE_LIVES1)||psx_mod_read_word(s+P2_LIVES)!=psx_mod_read_word(s+FIX_LEDGE_LIVES2)||
       horizontal_distance(p1,psx_mod_read_word(s+FIX_LEDGE_P1_X),psx_mod_read_word(s+FIX_LEDGE_P1_Z))>16384u||rollback||is_jump(state)) {
        fixture_fail(st,"ledge route changed personal state, jumped or rolled back");return;
    }
    if(st==26u) {
        if(x==sx&&z==sz&&floor==initial&&state==P2_IDLE_STATE) {
            psx_mod_write_word(s+FIX_STAGE,27u);
            fprintf(stderr,"BTJ_FIXTURE_LEDGE_READY tick=%u x=%d z=%d floor=%d\n",tick,(int32_t)x,(int32_t)z,floor);
        }
        return;
    }
    if(st==27u&&state==P2_FALL_LEDGE) {
        if(reject||floor-initial<=128||base!=initial+5||psx_mod_read_word(s+P2_FALL_STEPS)!=1u||
           (mask&0x40u)||x==sx||z==sz) {
            fixture_fail(st,"automatic fall entry did not preserve original upper base");return;
        }
        fprintf(stderr,"BTJ_FIXTURE_PASS stage=27 tick=%u x=%d z=%d base=%d floor=%d attr=%d\n",tick,(int32_t)x,(int32_t)z,base,floor,attribute);
        psx_mod_write_word(s+FIX_STAGE,28u);st=28u;
    }
    if(st==28u&&is_land(state)) {
        if(reject||floor-initial<=128||base!=floor||attribute>=P2_SURFACE_NORMAL_LIMIT||
           psx_mod_read_word(s+P2_FALL_STEPS)||horizontal_distance(p2,sx,sz)<200u*200u) {
            fixture_fail(st,"no natural lower native landing after ledge drop");return;
        }
        fprintf(stderr,"BTJ_FIXTURE_PASS stage=28 tick=%u x=%d z=%d base=%d floor=%d drop=%d attr=%d hp=%u/%u\n",
             tick,(int32_t)x,(int32_t)z,base,floor,floor-initial,attribute,fixture_hp1(),(unsigned)psx_mod_read_word(s+P2_HEALTH));
        psx_mod_write_word(s+FIX_STAGE,29u);fprintf(stderr,"BTJ_FIXTURE_COMPLETE\n");
    }
}
#endif
#ifdef BTJ_COOP_TEST_AIR_TRAVERSAL_ONLY
#define FIX_AIR_X 0xe40u
#define FIX_AIR_Z 0xe44u
#define FIX_AIR_Y 0xe48u
#define FIX_AIR_P1_X 0xe4cu
#define FIX_AIR_P1_Z 0xe50u
#define FIX_AIR_P1_HP 0xe54u
#define FIX_AIR_P2_HP 0xe58u
#define FIX_AIR_P1_LIVES 0xe80u
#define FIX_AIR_P2_LIVES 0xe84u
#define FIX_AIR_JUMPED 0xe88u
#define FIX_AIR_FELL 0xe8cu
#define FIX_AIR_STEEP 0xe90u
#define FIX_AIR_GROUND_CHANGED 0xe94u
static void fixture_air_observe(CPUState *cpu,uint32_t tick,uint32_t x,uint32_t z,uint32_t state,
                                int ground,int32_t attribute,unsigned reject,unsigned rollback,uint32_t mask) {
    const uint32_t s=private_storage,p1=psx_mod_read_word(ROOT_SLOT),p2=psx_mod_read_word(s);
    unsigned st=psx_mod_read_word(s+FIX_STAGE);
    if(psx_mod_read_word(s+FIX_FAILED)||st==26u||psx_mod_read_word(s+P2_PICKUP_INIT)!=1u||!ground)return;
    if(!st) {
        const uint32_t first=psx_mod_read_word(s+FIX_START_TICK);
        if(!first){psx_mod_write_word(s+FIX_START_TICK,tick);return;}
        if(tick-first<24u)return;
        uint32_t heading=0;
        if(!native_heading(0x1000u,psx_mod_read_word(GP+0x740u),&heading)||heading!=0x400u){
            fixture_fail(24u,"original camera heading for native slope route");return;
        }
        /* Candidate coordinates were selected from the owned original
         * GROUND.BIN triangles, then independently query actual native
         * resident terrain to verify the start, steep section and landing. */
        static const int32_t pts[][2]={{-46020,39016},{-36300,39528},{-36210,39656},{-36030,39784},{-36390,39400}};
        uint32_t sx=0,sz=0,sy=0;int found=0;
        for(unsigned n=0;n<sizeof pts/sizeof pts[0]&&!found;++n) {
            uint32_t y=0,ey=0;int32_t at=0;int steep=0,valid=1;
            const uint32_t px=(uint32_t)pts[n][0],pz=(uint32_t)pts[n][1];
            if(!native_ground_height(cpu,px,pz,&y)||!native_ground_attribute(cpu,px,pz,&at)||at>=P2_SURFACE_NORMAL_LIMIT)continue;
            for(unsigned k=1;k<=18u;++k) {
                uint32_t yy=0;int32_t aa=0;
                if(!native_ground_height(cpu,px+k*90u,pz,&yy)||!native_ground_attribute(cpu,px+k*90u,pz,&aa)||
                   (int32_t)yy<(int32_t)y||(k>=13u&&(aa>=P2_SURFACE_NORMAL_LIMIT||(int64_t)(int32_t)yy-(int32_t)y<128))) {valid=0;break;}
                if(aa>=P2_SURFACE_NORMAL_LIMIT)steep=1;
                ey=yy;
            }
            if(valid&&steep){sx=px;sz=pz;sy=y;found=1;
                fprintf(stderr,"BTJ_FIXTURE_AIR_ROUTE tick=%u x=%d z=%d startfloor=%d endfloor=%d\n",
                    tick,(int32_t)sx,(int32_t)sz,(int32_t)sy,(int32_t)ey);}
        }
        if(!found){fixture_fail(24u,"no actual native lower landing route among audited terrain points");return;}
        psx_mod_write_word(s+FIX_AIR_X,sx);psx_mod_write_word(s+FIX_AIR_Z,sz);psx_mod_write_word(s+FIX_AIR_Y,sy);
        psx_mod_write_word(s+FIX_AIR_P1_X,psx_mod_read_word(p1+0x18u));psx_mod_write_word(s+FIX_AIR_P1_Z,psx_mod_read_word(p1+0x20u));
        psx_mod_write_word(s+FIX_AIR_P1_HP,fixture_hp1());psx_mod_write_word(s+FIX_AIR_P2_HP,psx_mod_read_word(s+P2_HEALTH));
        psx_mod_write_word(s+FIX_AIR_P1_LIVES,psx_mod_read_byte(GP+0x27cu));psx_mod_write_word(s+FIX_AIR_P2_LIVES,psx_mod_read_word(s+P2_LIVES));
        /* One diagnostic starting position only; wait for its normal
         * actual terrain/pose sample before sending any jump input. */
        psx_mod_write_word(p2+0x18u,sx);psx_mod_write_word(p2+0x20u,sz);
        psx_mod_write_word(s+P2_SPAWN_X,sx);psx_mod_write_word(s+P2_SPAWN_Z,sz);
        psx_mod_write_word(s+FIX_STAGE,23u);return;
    }
    const uint32_t startx=psx_mod_read_word(s+FIX_AIR_X),startz=psx_mod_read_word(s+FIX_AIR_Z);
    const int32_t startfloor=(int32_t)psx_mod_read_word(s+FIX_AIR_Y),floor=(int32_t)psx_mod_read_word(s+P2_GROUND_Y),
                  base=(int32_t)psx_mod_read_word(s+P2_VERTICAL_BASE);
    if(fixture_hp1()!=psx_mod_read_word(s+FIX_AIR_P1_HP)||psx_mod_read_word(s+P2_HEALTH)!=psx_mod_read_word(s+FIX_AIR_P2_HP)||
       psx_mod_read_byte(GP+0x27cu)!=psx_mod_read_word(s+FIX_AIR_P1_LIVES)||psx_mod_read_word(s+P2_LIVES)!=psx_mod_read_word(s+FIX_AIR_P2_LIVES)||
       horizontal_distance(p1,psx_mod_read_word(s+FIX_AIR_P1_X),psx_mod_read_word(s+FIX_AIR_P1_Z))>16384u||rollback) {
        fixture_fail(st,"air route changed P1, personal health/lives or rolled back");return;
    }
    if(st==23u) {
        if(x==startx&&z==startz&&floor==startfloor&&state==P2_IDLE_STATE) {
            psx_mod_write_word(s+FIX_STAGE,24u);
            fprintf(stderr,"BTJ_FIXTURE_AIR_READY tick=%u x=%d z=%d floor=%d\n",tick,(int32_t)x,(int32_t)z,floor);
        }
        return;
    }
    if(is_jump(state)) {
        if(base!=startfloor){fixture_fail(st,"takeoff base followed lower terrain");return;}
        psx_mod_write_word(s+FIX_AIR_JUMPED,1u);
    }
    if(is_fall(state))psx_mod_write_word(s+FIX_AIR_FELL,1u);
    if(is_air(state)&&!reject&&attribute>=P2_SURFACE_NORMAL_LIMIT&&attribute!=INT32_MAX&&base<=floor&&x!=startx)
        psx_mod_write_word(s+FIX_AIR_STEEP,1u);
    if(is_air(state)&&floor!=startfloor)psx_mod_write_word(s+FIX_AIR_GROUND_CHANGED,1u);
    if(st==24u&&psx_mod_read_word(s+FIX_AIR_JUMPED)&&psx_mod_read_word(s+FIX_AIR_STEEP)&&psx_mod_read_word(s+FIX_AIR_GROUND_CHANGED)) {
        fprintf(stderr,"BTJ_FIXTURE_PASS stage=24 tick=%u x=%d z=%d base=%d floor=%d attr=%d\n",
             tick,(int32_t)x,(int32_t)z,base,floor,attribute);
        psx_mod_write_word(s+FIX_STAGE,25u);st=25u;
    }
    if(st==25u&&is_land(state)&&psx_mod_read_word(s+FIX_AIR_FELL)) {
        if(floor-startfloor<128||base!=floor||attribute>=P2_SURFACE_NORMAL_LIMIT||horizontal_distance(p2,startx,startz)<900u*900u) {
            fixture_fail(st,"no lower native safe landing");return;
        }
        fprintf(stderr,"BTJ_FIXTURE_PASS stage=25 tick=%u x=%d z=%d base=%d floor=%d drop=%d attr=%d hp=%u/%u\n",
             tick,(int32_t)x,(int32_t)z,base,floor,floor-startfloor,attribute,fixture_hp1(),(unsigned)psx_mod_read_word(s+P2_HEALTH));
        psx_mod_write_word(s+FIX_STAGE,26u);fprintf(stderr,"BTJ_FIXTURE_COMPLETE\n");
    }
    (void)mask;
}
#endif
#ifdef BTJ_COOP_TEST_TRAVERSAL_ONLY
#define FIX_ROUTE_X 0xe40u
#define FIX_ROUTE_Z 0xe44u
#define FIX_ROUTE_P1_X 0xe48u
#define FIX_ROUTE_P1_Z 0xe4cu
#define FIX_ROUTE_TILE 0xe50u
#define FIX_ROUTE_MOVES 0xe54u
#define FIX_ROUTE_TILES 0xe58u
#define FIX_ROUTE_BLOCKS 0xe80u
#define FIX_ROUTE_BLOCK_X 0xe84u
#define FIX_ROUTE_BLOCK_Z 0xe88u
#define FIX_ROUTE_P1_HP 0xe8cu
#define FIX_ROUTE_P2_HP 0xe90u
#define FIX_ROUTE_P1_LIVES 0xe94u
#define FIX_ROUTE_P2_LIVES 0xe98u
/* Observational only: no position, HP, input or world state writes. */
static void fixture_traverse_observe(uint32_t tick,uint32_t x0,uint32_t z0,uint32_t x,uint32_t z,
                                     int ground,int32_t attribute,unsigned reject,uint32_t mask) {
    const uint32_t s=private_storage,p1=psx_mod_read_word(ROOT_SLOT),p2=psx_mod_read_word(s);
    unsigned st=psx_mod_read_word(s+FIX_STAGE);
    if(psx_mod_read_word(s+FIX_FAILED)||st==23u||psx_mod_read_word(s+P2_PICKUP_INIT)!=1u||!ground)return;
    uint32_t region;unsigned tx,tz;
    if(!terrain_region(x,z,&region,&tx,&tz))return;
    const uint32_t tile=region*256u+tx*16u+tz;
    if(!st) {
        const uint32_t first=psx_mod_read_word(s+FIX_START_TICK);
        if(!first){psx_mod_write_word(s+FIX_START_TICK,tick);return;}
        if(tick-first<24u)return;
        psx_mod_write_word(s+FIX_ROUTE_X,x);psx_mod_write_word(s+FIX_ROUTE_Z,z);
        psx_mod_write_word(s+FIX_ROUTE_P1_X,psx_mod_read_word(p1+0x18u));
        psx_mod_write_word(s+FIX_ROUTE_P1_Z,psx_mod_read_word(p1+0x20u));
        psx_mod_write_word(s+FIX_ROUTE_TILE,tile);
        psx_mod_write_word(s+FIX_ROUTE_P1_HP,fixture_hp1());psx_mod_write_word(s+FIX_ROUTE_P2_HP,psx_mod_read_word(s+P2_HEALTH));
        psx_mod_write_word(s+FIX_ROUTE_P1_LIVES,psx_mod_read_byte(GP+0x27cu));psx_mod_write_word(s+FIX_ROUTE_P2_LIVES,psx_mod_read_word(s+P2_LIVES));
        psx_mod_write_word(s+FIX_STAGE,20u);
        fprintf(stderr,"BTJ_FIXTURE_TRAVERSE_READY tick=%u x=%d z=%d region=%u tile=%u/%u\n",tick,(int32_t)x,(int32_t)z,region,tx,tz);
        return;
    }
    if(fixture_hp1()!=psx_mod_read_word(s+FIX_ROUTE_P1_HP)||psx_mod_read_word(s+P2_HEALTH)!=psx_mod_read_word(s+FIX_ROUTE_P2_HP)||
       psx_mod_read_byte(GP+0x27cu)<psx_mod_read_word(s+FIX_ROUTE_P1_LIVES)||psx_mod_read_word(s+P2_LIVES)<psx_mod_read_word(s+FIX_ROUTE_P2_LIVES)||
       horizontal_distance(p1,psx_mod_read_word(s+FIX_ROUTE_P1_X),psx_mod_read_word(s+FIX_ROUTE_P1_Z))>16384u) {
        fixture_fail(st,"native P1 position/health or life loss during route");return;
    }
    const int moved=x!=x0||z!=z0;
    if(moved) {
        if(reject||attribute>=P2_SURFACE_NORMAL_LIMIT){fixture_fail(st,"unqualified surface movement");return;}
        psx_mod_write_word(s+FIX_ROUTE_MOVES,psx_mod_read_word(s+FIX_ROUTE_MOVES)+1u);
        if(tile!=psx_mod_read_word(s+FIX_ROUTE_TILE)) {
            psx_mod_write_word(s+FIX_ROUTE_TILES,psx_mod_read_word(s+FIX_ROUTE_TILES)+1u);
            psx_mod_write_word(s+FIX_ROUTE_TILE,tile);
        }
    }
    const uint32_t distance=horizontal_distance(p2,psx_mod_read_word(s+FIX_ROUTE_X),psx_mod_read_word(s+FIX_ROUTE_Z));
    if(st==20u&&distance>=1600u*1600u&&psx_mod_read_word(s+FIX_ROUTE_TILES)&&psx_mod_read_word(s+FIX_ROUTE_MOVES)>12u) {
        fprintf(stderr,"BTJ_FIXTURE_PASS stage=20 tick=%u distance2=%u moves=%u tilechanges=%u x=%d z=%d attr=%d\n",
             tick,distance,(unsigned)psx_mod_read_word(s+FIX_ROUTE_MOVES),(unsigned)psx_mod_read_word(s+FIX_ROUTE_TILES),(int32_t)x,(int32_t)z,attribute);
        psx_mod_write_word(s+FIX_STAGE,21u);return;
    }
    if(st==21u) {
        if(mask&0x1000u) {
            if(!moved&&(reject==P2_MOVE_REJECT_HEIGHT||reject==P2_MOVE_REJECT_SLOPE)) {
                const uint32_t n=psx_mod_read_word(s+FIX_ROUTE_BLOCKS)+1u;
                psx_mod_write_word(s+FIX_ROUTE_BLOCKS,n);
                if(n>=3u) {
                    psx_mod_write_word(s+FIX_ROUTE_BLOCK_X,x);psx_mod_write_word(s+FIX_ROUTE_BLOCK_Z,z);
                    fprintf(stderr,"BTJ_FIXTURE_PASS stage=21 tick=%u blocked=%u reason=%u attr=%d x=%d z=%d hp=%u/%u\n",
                         tick,n,reject,attribute,(int32_t)x,(int32_t)z,fixture_hp1(),(unsigned)psx_mod_read_word(s+P2_HEALTH));
                    psx_mod_write_word(s+FIX_STAGE,22u);
                }
            } else if(moved)psx_mod_write_word(s+FIX_ROUTE_BLOCKS,0u);
        }
        return;
    }
    if(st==22u&&(mask&0x4000u)&&moved) {
        const uint32_t back=horizontal_distance(p2,psx_mod_read_word(s+FIX_ROUTE_BLOCK_X),psx_mod_read_word(s+FIX_ROUTE_BLOCK_Z));
        const int64_t bx=(int64_t)(int32_t)psx_mod_read_word(s+FIX_ROUTE_BLOCK_X)-(int32_t)psx_mod_read_word(s+FIX_ROUTE_X),
                      bz=(int64_t)(int32_t)psx_mod_read_word(s+FIX_ROUTE_BLOCK_Z)-(int32_t)psx_mod_read_word(s+FIX_ROUTE_Z);
        if(back>=500u*500u&&distance<(uint64_t)(bx*bx+bz*bz)) {
            fprintf(stderr,"BTJ_FIXTURE_PASS stage=22 tick=%u reverse2=%u distance2=%u moves=%u hp=%u/%u\n",
                 tick,back,distance,(unsigned)psx_mod_read_word(s+FIX_ROUTE_MOVES),fixture_hp1(),(unsigned)psx_mod_read_word(s+P2_HEALTH));
            psx_mod_write_word(s+FIX_STAGE,23u);fprintf(stderr,"BTJ_FIXTURE_COMPLETE\n");
        }
    }
}
#endif
static void btj_fixture_before(CPUState *cpu,uint32_t tick) {
#ifdef BTJ_COOP_TEST_NATIVE_CONTEXT_ONLY
    (void)cpu;(void)tick;return;
#endif
#if defined(BTJ_COOP_TEST_TRAVERSAL_ONLY) || defined(BTJ_COOP_TEST_AIR_TRAVERSAL_ONLY) || defined(BTJ_COOP_TEST_LEDGE_ONLY) || defined(BTJ_COOP_TEST_REGION_ONLY)
    (void)cpu;(void)tick;return;
#endif
#ifdef BTJ_COOP_TEST_REMOTE_ONLY
    fixture_remote_before(tick);(void)cpu;return;
#endif
#ifdef BTJ_COOP_TEST_FATAL_ONLY
    fixture_fatal_before(tick);(void)cpu;return;
#endif
#ifdef BTJ_COOP_TEST_TRAP_ONLY
    fixture_trap_before(tick);(void)cpu;return;
#endif
#ifdef BTJ_COOP_TEST_COMBAT_ONLY
    fixture_combat_before(tick);(void)cpu;return;
#endif
    const uint32_t s=private_storage,st=psx_mod_read_word(s+FIX_STAGE);
    if(psx_mod_read_word(s+FIX_FAILED)||st>=8u)return;
    psx_mod_write_word(s+FIX_ARMED,0u);
#ifdef BTJ_COOP_TEST_CHECKPOINT_ONLY
    if(st==0u) {
        const unsigned first=psx_mod_read_word(s+FIX_START_TICK);
        if(!first){psx_mod_write_word(s+FIX_START_TICK,tick);return;}
        if(tick-first<24u)return;
        psx_mod_write_word(s+FIX_STAGE,6u);
        return;
    }
#endif
    if(st==0u) {
        const uint32_t first=psx_mod_read_word(s+FIX_START_TICK);
        if(!first){psx_mod_write_word(s+FIX_START_TICK,tick);return;}
        if(tick-first<24u)return; /* allow actual native level initialization */
        unsigned id=UINT32_MAX;
        /* Prefer the real early shoe if available; otherwise any actual
         * resident type4 with state0. Never manufacture availability. */
        const unsigned prefer[]={30u*32u+11u,24u*32u+4u,14u*32u+2u,13u*32u};
        for(unsigned j=0;j<sizeof prefer/sizeof prefer[0];++j) {
            unsigned k=prefer[j];
            if(pickup_is_life(k)&&psx_mod_read_byte(PICKUP_STATE+k)==0u){id=k;break;}
        }
        if(id==UINT32_MAX) {
            if(tick-first>180u) {
                fprintf(stderr,"BTJ_FIXTURE_BOOT_STATE %u/%u/%u/%u\n",
                  psx_mod_read_byte(PICKUP_STATE+prefer[0]),psx_mod_read_byte(PICKUP_STATE+prefer[1]),
                  psx_mod_read_byte(PICKUP_STATE+prefer[2]),psx_mod_read_byte(PICKUP_STATE+prefer[3]));
                fixture_fail(st,"no available original boot");
            }
            return;
        }
        if(!fixture_place(cpu,PICKUP_POS+id*16u,id==prefer[0]?100:0)){
            fixture_fail(st,"position seed guard");return;
        }
        psx_mod_write_word(s+FIX_BOOT_ID,id+1u);
    } else if(st<3u) {
        const unsigned id=30u*32u+(st==1u?2u:1u);
        if(psx_mod_read_byte(PICKUP_STATE+id)!=0u){fixture_fail(st,"original crystal unavailable");return;}
        if(!fixture_place(cpu,PICKUP_POS+id*16u,0)){fixture_fail(st,"crystal position seed");return;}
    } else if(st==3u||st==4u) {
        /* Station already has a nearby crystal; use Y offset to isolate
         * healing from pickup, as the original station checks XZ only. */
        if(!fixture_place(cpu,MECHANIC_POS+(24u*32u)*16u,-400)){
            fixture_fail(st,"original pillar seed");return;
        }
        if(st==3u) {
            psx_mod_write_word(s+P2_HEALTH,239u);fixture_seed_hp1(239u);
            psx_mod_write_word(s+FIX_P1_HP_BASELINE,239u);
            psx_mod_write_word(s+FIX_STAGE,4u);
        }
    } else if(st==5u) {
        /* Isolate P2 from the adjacent unconsumed crystal at the pillar. */
        if(!fixture_place(cpu,PICKUP_POS+(30u*32u+2u)*16u,0)){
            fixture_fail(st,"P2 away from original pillar");return;
        }
        /* P2 has already used its own resource, P1 now uses its own. */
        if((psx_mod_read_word(GP+0x2e8u)&3u)==0u&&fixture_hp1()<255u)
            if(!fixture_native_regen_p1(cpu,MECHANIC_POS+(24u*32u)*16u)){
                fixture_fail(st,"native P1 mechanic call");return;
            }
    } else if(st==6u) {
        unsigned prep=psx_mod_read_word(s+FIX_CP_PREP);
        const unsigned prefer[]={25u*32u,19u*32u,19u*32u+1u,13u*32u+8u};
        unsigned id=prep?prep-1u:UINT32_MAX;
        if(!prep) {
            for(unsigned k=0;k<sizeof prefer/sizeof prefer[0];++k) {
                unsigned i=prefer[k];
                if((psx_mod_read_byte(PICKUP_TYPE+i)&0x7fu)==1u&&
                   psx_mod_read_byte(PICKUP_STATE+i)==0u){id=i;break;}
            }
            if(id==UINT32_MAX) {
                unsigned timers[4];
                for(unsigned k=0;k<4u;++k)timers[k]=psx_mod_read_byte(PICKUP_TIMER+2u*prefer[k])|
                    ((unsigned)psx_mod_read_byte(PICKUP_TIMER+2u*prefer[k]+1u)<<8);
                fprintf(stderr,"BTJ_FIXTURE_CP_UNAVAILABLE %u/%u/%u/%u timer=%u/%u/%u/%u regions=%u\n",
                    psx_mod_read_byte(PICKUP_STATE+prefer[0]),psx_mod_read_byte(PICKUP_STATE+prefer[1]),
                    psx_mod_read_byte(PICKUP_STATE+prefer[2]),psx_mod_read_byte(PICKUP_STATE+prefer[3]),
                    timers[0],timers[1],timers[2],timers[3],psx_mod_read_byte(GP+0x21du));
                return;
            }
        }
        /* First position seed is outside pickup Y-radius. Wait for one
         * ordinary original pose/terrain sample at the destination. */
        if(!fixture_place(cpu,PICKUP_POS+id*16u,prep?0:1000)){
            fixture_fail(st,"original checkpoint seed");return;
        }
        if(!prep)psx_mod_write_word(s+FIX_CP_PREP,id+1u);
        fixture_checkpoint_probe(cpu,tick,"pre");
    } else if(st==7u&&!psx_mod_read_word(s+FIX_DEATH_SEEDED)) {
#ifdef BTJ_COOP_TEST_CHECKPOINT_ONLY
        const unsigned id=30u*32u+11u;
#else
        const unsigned id=psx_mod_read_word(s+FIX_BOOT_ID)-1u;
#endif
        if(!fixture_place(cpu,PICKUP_POS+id*16u,100)){
            fixture_fail(st,"seed damage away from checkpoint");return;
        }
        psx_mod_write_word(s+P2_HEALTH,0u);
        psx_mod_write_word(s+FIX_DEATH_SEEDED,1u);
    }
    psx_mod_write_word(s+FIX_ARMED,1u);
    (void)tick;
}
static void btj_fixture_after(CPUState *cpu,uint32_t tick) {
#ifdef BTJ_COOP_TEST_NATIVE_CONTEXT_ONLY
    (void)cpu;(void)tick;return;
#endif
#if defined(BTJ_COOP_TEST_TRAVERSAL_ONLY) || defined(BTJ_COOP_TEST_AIR_TRAVERSAL_ONLY) || defined(BTJ_COOP_TEST_LEDGE_ONLY) || defined(BTJ_COOP_TEST_REGION_ONLY)
    (void)cpu;(void)tick;return;
#endif
#ifdef BTJ_COOP_TEST_REMOTE_ONLY
    fixture_remote_after(tick);(void)cpu;return;
#endif
#ifdef BTJ_COOP_TEST_FATAL_ONLY
    fixture_fatal_after(tick);(void)cpu;return;
#endif
#ifdef BTJ_COOP_TEST_TRAP_ONLY
    fixture_trap_after(tick);(void)cpu;return;
#endif
#ifdef BTJ_COOP_TEST_COMBAT_ONLY
    fixture_combat_after(tick);(void)cpu;return;
#endif
    const uint32_t s=private_storage,st=psx_mod_read_word(s+FIX_STAGE);
    if(psx_mod_read_word(s+FIX_FAILED)||st>=8u||!psx_mod_read_word(s+FIX_ARMED))return;
    const unsigned p1l=psx_mod_read_byte(GP+0x27cu),p2l=psx_mod_read_word(s+P2_LIVES);
    const unsigned p1c=psx_mod_read_word(GP+0x380u),p2c=psx_mod_read_word(s+P2_CRYSTAL_BALANCE);
    const unsigned hp1=fixture_hp1(),hp2=psx_mod_read_word(s+P2_HEALTH);
    if(st==0u) {
        if(p1l!=6u||p2l!=6u||!psx_mod_read_word(s+FIX_BOOT_ID)||psx_mod_read_byte(PICKUP_STATE+psx_mod_read_word(s+FIX_BOOT_ID)-1u)!=2u){
            fixture_fail(st,"original boot grant");return;
        }
    } else if(st==1u||st==2u) {
        if(p1c!=st||p2c!=st||psx_mod_read_word(s+P2_SHARED_CRYSTAL_UNITS)!=st){
            fixture_fail(st,"original crystal grant");return;
        }
    } else if(st==4u) {
        if(p1c!=2u||hp1!=psx_mod_read_word(s+FIX_P1_HP_BASELINE)){
            fixture_fail(st,"P2 regeneration changed P1");return;
        }
        if(hp2<255u)return;
        if(p2c||psx_mod_read_word(s+P2_CRYSTAL_SPENT)!=2u){
            fixture_fail(st,"P2 regeneration debit");return;
        }
    } else if(st==5u) {
        if(hp2!=255u||p2c){fixture_fail(st,"P1 regeneration changed P2");return;}
        if(hp1<255u)return;
        if(p1c){fixture_fail(st,"P1 regeneration debit");return;}
    } else if(st==6u) {
        if(psx_mod_read_word(s+P2_CHECKPOINT_ID)==0u)return;
        const unsigned selected=psx_mod_read_word(s+FIX_CP_PREP);
        if(!selected||psx_mod_read_word(s+P2_CHECKPOINT_ID)!=selected||
           psx_mod_read_byte(PICKUP_STATE+selected-1u)!=1u){
            fixture_fail(st,"canonical checkpoint activation");return;
        }
    } else if(st==7u) {
        if(!psx_mod_read_word(s+P2_RESPAWNS))return;
        const uint32_t root=psx_mod_read_word(s);
#ifdef BTJ_COOP_TEST_CHECKPOINT_ONLY
        const unsigned initial_lives=5u;
#else
        const unsigned initial_lives=6u;
#endif
        if(hp2!=255u||p2l!=initial_lives-1u||p1l!=initial_lives||psx_mod_read_word(s+P2_RESPAWNS)!=1u||
           psx_mod_read_word(root+0x18u)!=psx_mod_read_word(NATIVE_CHECKPOINT)||
           psx_mod_read_word(root+0x20u)!=psx_mod_read_word(NATIVE_CHECKPOINT+8u)){
            fixture_fail(st,"independent checkpoint respawn");return;
        }
    }
    fprintf(stderr,"BTJ_FIXTURE_PASS stage=%u tick=%u hp=%u/%u crystals=%u/%u lives=%u/%u collected=%u checkpoint=%u respawns=%u\n",
         st,(unsigned)tick,hp1,hp2,p1c,p2c,p1l,p2l,
         (unsigned)psx_mod_read_word(s+P2_SHARED_CRYSTAL_UNITS),
         (unsigned)psx_mod_read_word(s+P2_CHECKPOINT_ID),(unsigned)psx_mod_read_word(s+P2_RESPAWNS));
    psx_mod_write_word(s+FIX_STAGE,st+1u);
    if(st==7u)fprintf(stderr,"BTJ_FIXTURE_COMPLETE\n");
    (void)cpu;
}
