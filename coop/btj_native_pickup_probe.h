/* Native pickup-loop actor selection proof. No replay of the region loop,
 * no synthetic grant, no mutation of the original root or camera. Native
 * instructions still perform the distance, visibility, eligibility, effect,
 * and grant decisions. Only the contact input pointer is projected.
 * This initial Level01 fixture qualifies stock/life targets in an already
 * visited original region. Remote visibility/region union is a later gate. */
#define NP_SELECTED 0x1070u
#define NP_GRANTED 0x1074u
#define NP_GRANTS 0x1078u
#define NP_PROXY 0x1080u
#define NP_BEFORE_STOCK 0x10d0u
#define NP_BEFORE_P2 0x10d4u
#define NP_BEFORE_SHARED 0x10d8u
#define NP_WITNESS_TICK 0x10dcu
#define NP_COMPLETE 0x10e0u
#define NP_AFTER_TICK 0x10e4u
#define NP_PROBE_TICK 0x10e8u
#define NP_TEST_PLACED 0x10ecu
#define NP_COMMIT_COUNT 0x10f0u
#define NP_WITNESSED 0x1200u
_Static_assert(NP_WITNESSED+PICKUP_REGIONS*PICKUP_SLOTS<=ARENA_BYTES,"native per-slot witness ledger bounds");
#define NP_TEST_ID (30u*32u+2u)
_Static_assert(NP_PROXY+NODE_BYTES<=NP_BEFORE_STOCK&&NP_AFTER_TICK+4u<=CONTEXT_BANK,"native pickup probe arena");
#define NP_CONTACT 0x80045060u

static int native_pickup_loop_id(CPUState *cpu,unsigned *id) {
    if(!cpu||cpu->gpr[28]!=GP||!private_storage||!psx_netplay_active()||
       psx_mod_read_word(GP+0x804u)!=1u||psx_mod_read_word(GP+0x258u)!=UINT32_MAX||
       !psx_mod_read_word(private_storage+CONTEXT_STEPS)||psx_mod_read_word(private_storage+P2_PICKUP_INIT)!=1u||
       cpu->gpr[21]<PICKUP_STATE||cpu->gpr[21]>=PICKUP_STATE+PICKUP_REGIONS*PICKUP_SLOTS)return 0;
    const unsigned i=cpu->gpr[21]-PICKUP_STATE;
    if(i%PICKUP_SLOTS>=psx_mod_read_byte(PICKUP_COUNT+i/PICKUP_SLOTS)||
       cpu->gpr[22]!=PICKUP_TIMER+i*2u||
       cpu->gpr[17]!=(psx_mod_read_byte(PICKUP_TYPE+i)&127u)||
       psx_mod_read_byte(PICKUP_STATE+i)!=0u||psx_mod_read_byte(private_storage+P2_PICKUP_LEDGER+i))return 0;
    if(!pickup_units(i)&&!pickup_is_life(i)
#ifdef BTJ_COOP_TEST_NATIVE_WORLD_ONLY
       &&(psx_mod_read_byte(PICKUP_TYPE+i)&127u)!=1u
#endif
       )return 0;
    *id=i;return 1;
}
static uint64_t native_pickup_metric(uint32_t x,uint32_t y,uint32_t z,uint32_t pos) {
    const int64_t dx=(int64_t)(int32_t)x-(int32_t)psx_mod_read_word(pos),
        dy=(int64_t)(int32_t)y-(int32_t)psx_mod_read_word(pos+4u),
        dz=(int64_t)(int32_t)z-(int32_t)psx_mod_read_word(pos+8u);
    /* Selection only; the original function applies the actual radius,
     * frustum and action gates. Clamp malformed coordinate differences. */
    if(dx<-100000||dx>100000||dy<-100000||dy>100000||dz<-100000||dz>100000)return UINT64_MAX;
    return (uint64_t)(dx*dx+dy*dy+dz*dz);
}
static void native_pickup_contact(CPUState *cpu,uint32_t address) {
    const uint32_t s=private_storage;
    if(!s||native_projection_probe_active)return;
    psx_mod_write_word(s+NP_SELECTED,0u);
    unsigned id;
#ifdef BTJ_COOP_TEST_NATIVE_BATCH_ONLY
    const uint32_t step=psx_mod_read_word(s+CONTEXT_STEPS),now=psx_netplay_sim_tick();
    if(step&&step<=CONTEXT_LIMIT&&(psx_mod_read_word(s+NP_PROBE_TICK)!=now||cpu->gpr[21]==PICKUP_STATE+NP_TEST_ID)) {
        psx_mod_write_word(s+NP_PROBE_TICK,now);
        unsigned observed=0;int slotok=native_pickup_loop_id(cpu,&observed);
        fprintf(stderr,"BTJ_NATIVE_PICKUP_PROBE tick=%u step=%u stateptr=%08x timerptr=%08x type=%u slotok=%d id=%u offset=%u root=%08x targetstate=%u targettimer=%u base=%d anim=%d\n",
          now,step,cpu->gpr[21],cpu->gpr[22],cpu->gpr[17],slotok,observed,cpu->gpr[16],cpu->gpr[4],
          psx_mod_read_byte(PICKUP_STATE+NP_TEST_ID),psx_mod_read_half(PICKUP_TIMER+NP_TEST_ID*2u),
          (int32_t)psx_mod_read_word(s+P2_VERTICAL_BASE),(int32_t)psx_mod_read_word(s+P2_ANIM_Y));
    }
#endif
    if(address!=NP_CONTACT||!identity(NP_CONTACT,"3de2f434ab0a58b07b80efc8c112598ed67f9ae778ccb9c1416f401ba6953bd3")||
       !identity(0x80045050u,pickup_contact_sha)||!native_pickup_loop_id(cpu,&id)||
       cpu->gpr[16]!=id*16u||!psx_mod_read_word(s+P2_HEALTH))return;
    const uint32_t p1=psx_mod_read_word(ROOT_SLOT),p2=psx_mod_read_word(s);
    if(cpu->gpr[4]!=p1||!ram(p1,NODE_BYTES)||p2<private_heap||p2>private_end-NODE_BYTES)return;
    const uint32_t pos=PICKUP_POS+id*16u,origin=psx_mod_read_word(0x8010f57cu);
    const uint32_t x=psx_mod_read_word(p2+24u),z=psx_mod_read_word(p2+32u),
       y=psx_mod_read_word(s+P2_VERTICAL_BASE)+psx_mod_read_word(s+P2_ANIM_Y);
    const uint64_t d1=native_pickup_metric(psx_mod_read_word(p1+24u),psx_mod_read_word(p1+28u)+origin,psx_mod_read_word(p1+32u),pos),
        d2=native_pickup_metric(x,y,z,pos);
#ifdef BTJ_COOP_TEST_NATIVE_BATCH_ONLY
    if(id==NP_TEST_ID&&trace())fprintf(stderr,"BTJ_NATIVE_PICKUP_METRIC tick=%u id=%u d1=%llu d2=%llu xyz=%d/%d/%d original_y=%d\n",psx_netplay_sim_tick(),id,(unsigned long long)d1,(unsigned long long)d2,(int32_t)x,(int32_t)y,(int32_t)z,(int32_t)psx_mod_read_word(pos+4u));
#endif
    if(d2>=d1)return; /* ties retain original actor; native contact still decides */
    const uint32_t proxy=s+NP_PROXY;
    psx_mod_write_word(proxy+24u,x);psx_mod_write_word(proxy+28u,y-origin);psx_mod_write_word(proxy+32u,z);
    cpu->gpr[4]=proxy; /* original next lw uses this selected native root input */
    psx_mod_write_word(s+NP_SELECTED,id+1u);
    if(d2<=PICKUP_RADIUS2&&trace())fprintf(stderr,"BTJ_NATIVE_PICKUP_CONTACT tick=%u id=%u d1=%llu d2=%llu xyz=%d/%d/%d action=%u\n",
       psx_netplay_sim_tick(),id,(unsigned long long)d1,(unsigned long long)d2,(int32_t)x,(int32_t)y,(int32_t)z,psx_mod_read_word(s+P2_POSE_STATE));
}
static void native_pickup_action(CPUState *cpu,uint32_t address) {
    unsigned id;const uint32_t s=private_storage;
    if(!native_pickup_loop_id(cpu,&id)||psx_mod_read_word(s+NP_SELECTED)!=id+1u)return;
    const char *sha=address==0x80045814u?"b9395a86ca049dc22637dd5bbdfb04846d3de22eac4f9c01cde073fd2af1f612":
        address==0x80045970u?"5f509cb14c46c6d3166fac4e90c402d706bba1e4d716a5e402578a7b38324e68":
        address==0x80045accu?"e01575fdccf1fbaf770c44903aaee9fce48bed4f97aadcf5e0c7c8f80b8a0e5e":NULL;
    if(sha&&identity(address,sha))cpu->gpr[3]=psx_mod_read_word(s+P2_POSE_STATE);
}
static void native_pickup_witness(CPUState *cpu,uint32_t address) {
    unsigned id;const uint32_t s=private_storage;
    if(!native_pickup_loop_id(cpu,&id)||psx_mod_read_word(s+NP_SELECTED)!=id+1u)return;
    const char *sha=address==0x80045920u?pickup_one_sha:address==0x80045a7cu?pickup_five_sha:
        address==0x80045bd8u?pickup_life_sha:NULL;
    if(!sha||!identity(address,sha))return;
    if(psx_mod_read_byte(s+NP_WITNESSED+id)) {
#ifdef BTJ_COOP_NATIVE_INTEGRATED
        psx_mod_write_word(s+INTEGRATED_STATUS,2u);fprintf(stderr,"BTJ_NATIVE_INTEGRATED_REJECT reason=duplicate native grant witness id=%u\n",id);
#else
        fprintf(stderr,"BTJ_FIXTURE_FAIL stage=62 reason=duplicate native grant witness id=%u\n",id);
#endif
        return;
    }
    if(!psx_mod_read_word(s+NP_GRANTED))psx_mod_write_word(s+NP_GRANTED,id+1u);
    psx_mod_write_byte(s+NP_WITNESSED+id,1u);
    psx_mod_write_word(s+NP_GRANTS,psx_mod_read_word(s+NP_GRANTS)+1u);
    psx_mod_write_word(s+NP_BEFORE_STOCK,psx_mod_read_word(GP+0x380u));
    psx_mod_write_word(s+NP_BEFORE_P2,psx_mod_read_word(s+P2_CRYSTAL_BALANCE));
    psx_mod_write_word(s+NP_BEFORE_SHARED,psx_mod_read_word(s+P2_SHARED_CRYSTAL_UNITS));
    psx_mod_write_word(s+NP_WITNESS_TICK,psx_netplay_sim_tick());
    fprintf(stderr,"BTJ_NATIVE_PICKUP_WITNESS tick=%u id=%u pc=%08x state=%u timer=%u p1=%u p2=%u shared=%u\n",
       psx_netplay_sim_tick(),id,address,psx_mod_read_byte(PICKUP_STATE+id),psx_mod_read_half(PICKUP_TIMER+2u*id),
       psx_mod_read_word(s+NP_BEFORE_STOCK),psx_mod_read_word(s+NP_BEFORE_P2),psx_mod_read_word(s+NP_BEFORE_SHARED));
}
#ifdef BTJ_COOP_TEST_NATIVE_BATCH_ONLY
static void native_batch_place(uint32_t tick) {
    const uint32_t s=private_storage;
    if(psx_mod_read_word(s+CONTEXT_STEPS)!=24u||psx_mod_read_word(s+NP_GRANTED)||psx_mod_read_word(s+NP_TEST_PLACED))return;
    const unsigned id=NP_TEST_ID;const uint32_t pos=PICKUP_POS+id*16u,root=psx_mod_read_word(s);
    if(!pickup_units(id)||psx_mod_read_byte(PICKUP_STATE+id)!=0u||root<private_heap||root>private_end-NODE_BYTES) {
        fprintf(stderr,"BTJ_FIXTURE_FAIL stage=62 reason=original selected item unavailable\n");return;
    }
    const uint32_t x=psx_mod_read_word(pos),y=psx_mod_read_word(pos+4u),z=psx_mod_read_word(pos+8u);
    const uint32_t base=y-psx_mod_read_word(s+P2_ANIM_Y);
    psx_mod_write_word(root+24u,x);psx_mod_write_word(root+28u,y);psx_mod_write_word(root+32u,z);
    psx_mod_write_word(s+P2_VERTICAL_BASE,base);
    for(unsigned i=0;i<CONTEXT_FIELD_COUNT;++i)if(personal_fields[i].address==GP+0x290u)psx_mod_write_word(s+CONTEXT_BANK+i*4u,base);
    psx_mod_write_word(s+NP_TEST_PLACED,1u);
    fprintf(stderr,"BTJ_NATIVE_BATCH_PLACE tick=%u after_step=24 id=%u xyz=%d/%d/%d state=0\n",tick,id,(int32_t)x,(int32_t)y,(int32_t)z);
}
#endif
static int native_pickup_commit(unsigned id,uint32_t tick) {
    const uint32_t s=private_storage;
    if(id>=PICKUP_REGIONS*PICKUP_SLOTS||psx_mod_read_byte(s+NP_WITNESSED+id)!=1u||
       psx_mod_read_byte(PICKUP_STATE+id)!=2u||psx_mod_read_half(PICKUP_TIMER+2u*id)!=100u||
       psx_mod_read_byte(s+P2_PICKUP_LEDGER+id)!=3u||(!pickup_units(id)&&!pickup_is_life(id)))return 0;
    psx_mod_write_byte(s+NP_WITNESSED+id,2u);
    const uint32_t count=psx_mod_read_word(s+NP_COMMIT_COUNT)+1u;
    psx_mod_write_word(s+NP_COMMIT_COUNT,count);psx_mod_write_word(s+NP_AFTER_TICK,tick);
    fprintf(stderr,"BTJ_NATIVE_PICKUP_COMMIT tick=%u id=%u state=2 timer=100 ledger=3 p1=%u p2=%u shared=%u count=%u p1lives=%u p2lives=%u sharedlife=%u\n",
       tick,id,psx_mod_read_word(GP+0x380u),psx_mod_read_word(s+P2_CRYSTAL_BALANCE),psx_mod_read_word(s+P2_SHARED_CRYSTAL_UNITS),count,
       psx_mod_read_byte(GP+0x27cu),psx_mod_read_word(s+P2_LIVES),psx_mod_read_word(s+P2_SHARED_LIFE_PICKUPS));
    return 1;
}
static void native_pickup_after(uint32_t tick) {
    const uint32_t s=private_storage,n=psx_mod_read_word(s+NP_GRANTS),committed=psx_mod_read_word(s+NP_COMMIT_COUNT);
    if(psx_mod_read_word(s+NP_COMPLETE))return;
    if(n!=committed) {
        psx_mod_write_word(s+NP_COMPLETE,2u);
#ifdef BTJ_COOP_NATIVE_INTEGRATED
        psx_mod_write_word(s+INTEGRATED_STATUS,2u);fprintf(stderr,"BTJ_NATIVE_INTEGRATED_REJECT reason=native per-slot witness/commit mismatch %u/%u\n",n,committed);
#else
        fprintf(stderr,"BTJ_FIXTURE_FAIL stage=62 reason=native per-slot witness/commit mismatch %u/%u\n",n,committed);
#endif
        return;
    }
#ifdef BTJ_COOP_NATIVE_INTEGRATED
    (void)tick;return;
#else
    if(psx_mod_read_word(s+CONTEXT_STEPS)!=CONTEXT_LIMIT)return;
    if(!n) {
        psx_mod_write_word(s+NP_COMPLETE,2u);
        fprintf(stderr,"BTJ_FIXTURE_FAIL stage=62 reason=original pickup never granted in batch\n");return;
    }
    if(tick-psx_mod_read_word(s+NP_AFTER_TICK)<9u)return;
    unsigned counted=0;
    for(unsigned id=0;id<PICKUP_REGIONS*PICKUP_SLOTS;++id) {
        const unsigned f=psx_mod_read_byte(s+NP_WITNESSED+id);
        if(!f)continue;
        if(f!=2u||psx_mod_read_byte(PICKUP_STATE+id)!=2u||psx_mod_read_byte(s+P2_PICKUP_LEDGER+id)!=3u) {
            fprintf(stderr,"BTJ_FIXTURE_FAIL stage=62 reason=native per-slot world persistence id=%u\n",id);
            psx_mod_write_word(s+NP_COMPLETE,2u);return;
        }
        ++counted;
    }
    if(counted!=n) {
        fprintf(stderr,"BTJ_FIXTURE_FAIL stage=62 reason=native distinct slot count\n");psx_mod_write_word(s+NP_COMPLETE,2u);return;
    }
#ifdef BTJ_COOP_TEST_NATIVE_WORLD_ONLY
    if(!psx_mod_read_word(s+CP_COMMITTED)||!psx_mod_read_word(s+CP_RESPAWN_DONE)||
       psx_mod_read_word(s+CP_REGION_ERROR)||!psx_mod_read_word(s+CP_REGION_PASSES)||
       psx_mod_read_word(s+CP_REGION_PASSES)!=psx_mod_read_word(s+CP_REGION_RESTORES)) {
        fprintf(stderr,"BTJ_FIXTURE_FAIL stage=63 reason=checkpoint/respawn/region gate\n");psx_mod_write_word(s+NP_COMPLETE,2u);return;
    }
    psx_mod_write_word(s+NP_COMPLETE,1u);
    fprintf(stderr,"BTJ_FIXTURE_PASS stage=63 tick=%u native_grants=%u distinct_slots=%u cp=%u respawn=1 region_passes=%u region_restores=%u\nBTJ_FIXTURE_COMPLETE\n",
       tick,n,counted,psx_mod_read_word(s+P2_CHECKPOINT_ID)-1u,psx_mod_read_word(s+CP_REGION_PASSES),psx_mod_read_word(s+CP_REGION_RESTORES));
#else
    psx_mod_write_word(s+NP_COMPLETE,1u);
    fprintf(stderr,"BTJ_FIXTURE_PASS stage=62 tick=%u native_grants=%u distinct_slots=%u state=2 ledger=3\nBTJ_FIXTURE_COMPLETE\n",tick,n,counted);
#endif
#endif
}
