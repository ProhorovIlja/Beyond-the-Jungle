/* Diagnostic only: a reversible invocation of the actual original actor
 * controller with P2 body/input projected into its native singleton slots.
 * This intentionally persists no actor output. It inventories side effects
 * before defining an audited per-player context for production.
 */
#include "psx_memory.h"
extern uint8_t *g_psx_ram;
#define P2_CONTEXT_PROBE_DONE 0x1068u
_Static_assert(P2_CONTEXT_PROBE_DONE+4u<=ARENA_BYTES,"native context fixture bounds");
static CPUState probe_saved_cpu;
static unsigned probe_blocked_reads,probe_blocked_writes;
static uint32_t probe_private_start,probe_private_end;
static uint32_t probe_gpu_start,probe_gpu_end;
static int probe_address_allowed(uint32_t a,unsigned width,int writing) {
    if(a>=0xc0000000u||!width)return 0;
    const uint32_t p=a&0x1fffffffu;
    if(p<0x00800000u && (p&g_psx_ram_mask)<=g_psx_ram_mask+1u-width)return 1;
    if(p>=0x1f800000u&&p<=0x1f800400u-width)return 1;
    if(p>=probe_private_start&&p<=probe_private_end-width)return 1;
    if(probe_gpu_start&&p>=probe_gpu_start&&p<=probe_gpu_end-width)return 1;
    return !writing&&p>=0x1fc00000u&&p<=0x1fc80000u-width;
}
static uint32_t probe_read_word(uint32_t a) {
    if(probe_address_allowed(a,4u,0))return probe_saved_cpu.read_word(a);
    ++probe_blocked_reads;return 0;
}
static uint16_t probe_read_half(uint32_t a) {
    if(probe_address_allowed(a,2u,0))return probe_saved_cpu.read_half(a);
    ++probe_blocked_reads;return 0;
}
static uint8_t probe_read_byte(uint32_t a) {
    if(probe_address_allowed(a,1u,0))return probe_saved_cpu.read_byte(a);
    ++probe_blocked_reads;return 0;
}
static void probe_write_word(uint32_t a,uint32_t v) {
    if(probe_address_allowed(a,4u,1))probe_saved_cpu.write_word(a,v);
    else ++probe_blocked_writes;
}
static void probe_write_half(uint32_t a,uint16_t v) {
    if(probe_address_allowed(a,2u,1))probe_saved_cpu.write_half(a,v);
    else ++probe_blocked_writes;
}
static void probe_write_byte(uint32_t a,uint8_t v) {
    if(probe_address_allowed(a,1u,1))probe_saved_cpu.write_byte(a,v);
    else ++probe_blocked_writes;
}
#ifdef BTJ_COOP_TEST_NATIVE_PERSISTENT_ONLY
/* Provisional actor-local bank, not a second controller. The field widths
 * come from the original Level01 controller/collider load/store instructions.
 * Shared menu, score, pause, level allocator and world events are not banked.
 * This diagnostic transaction commits only the original private body and
 * the listed actor fields. Shared event routing remains a separate gate. */
#ifdef BTJ_COOP_NATIVE_INTEGRATED
#define CONTEXT_LIMIT UINT32_MAX
#define CONTEXT_INPUT_MASK 0xf0ffu
#elif defined(BTJ_COOP_TEST_NATIVE_WORLD_ONLY)
#define CONTEXT_LIMIT 240u
#define CONTEXT_INPUT_MASK 0xf0ffu
#elif defined(BTJ_COOP_TEST_NATIVE_BATCH_ONLY)
#define CONTEXT_LIMIT 120u
#define CONTEXT_INPUT_MASK 0xf0ffu /* native gameplay bits; shared Start/menu excluded */
#else
#define CONTEXT_LIMIT 24u
#define CONTEXT_INPUT_MASK 0xf0c0u
#endif
#define CONTEXT_BANK 0x1100u
#define CONTEXT_STEPS 0x11d0u
#define CONTEXT_START_TICK 0x11d4u
#ifdef BTJ_COOP_TEST_NATIVE_WORLD_ONLY
#define CP_TARGET (25u*32u)
#define CP_PLACED 0x1700u
#define CP_WITNESSED 0x1704u
#define CP_COMMITTED 0x1708u
#define CP_COMMIT_TICK 0x170cu
#define CP_EXPECT_X 0x1710u
#define CP_EXPECT_Y 0x1714u
#define CP_EXPECT_Z 0x1718u
#define CP_REGION_ACTIVE 0x171cu
#define CP_REGION_COUNT 0x1720u
#define CP_REGION_SAVED 0x1724u
#define CP_REGION_PASSES 0x1748u
#define CP_REGION_RESTORES 0x174cu
#define CP_REGION_ERROR 0x1750u
#define CP_TIMER_BEFORE 0x1754u
#define CP_TIMER_STATE 0x1758u
#define CP_RESPAWN_PENDING 0x175cu
#define CP_RESPAWN_DONE 0x1760u
#define CP_RESPAWN_TICK 0x1764u
#define INTEGRATED_HUD 0x1768u
#define INTEGRATED_STATUS 0x176cu
#define INTEGRATED_P1_INPUT 0x1770u
#define INTEGRATED_RAW_Y 0x1774u
#define INTEGRATED_DEATH_PENDING 0x1778u
#define INTEGRATED_DEATH_LOCK 0x177cu
_Static_assert(CP_RESPAWN_TICK+4u<=ARENA_BYTES,"native world diagnostic arena");
#include "dirty_ram_interp.h"
#include "psx_cycle_freeze.h"
#ifdef BTJ_COOP_NATIVE_INTEGRATED
#include "btj_native_actor_runtime.h"
#include "btj_native_actor_bank.h"
#endif
#endif
#ifdef BTJ_COOP_NATIVE_INTEGRATED
#define CONTEXT_FIELD_COUNT NATIVE_ACTOR_BANK_FIELDS
/* Existing Level01-only pickup/checkpoint adapters use the same bank. */
#define personal_fields (native_actor_banks[0])
#else
typedef struct { uint32_t address; unsigned width; } ContextField;
#define CW(o) {GP+(o),4u}
#define CH(o) {GP+(o),2u}
#define CB(o) {GP+(o),1u}
static const ContextField personal_fields[]={
    CH(0x1b8u),CW(0x1ccu),CW(0x1d0u),CW(0x23cu),CW(0x240u),
    CB(0x27cu),CB(0x27du),CH(0x27eu),CB(0x280u),CW(0x284u),CW(0x288u),
    CW(0x290u),CW(0x298u),CW(0x29cu),CW(0x2a4u),CH(0x2a8u),CH(0x2aau),
    CH(0x2acu),CH(0x2aeu),CH(0x2b0u),CH(0x2b2u),CW(0x2b4u),CW(0x2b8u),
    CH(0x2bcu),CH(0x2c4u),CW(0x520u),CW(0x540u),CW(0x70cu),CB(0x798u),
    CW(0x824u),CW(0x84cu),CW(0x850u),CW(0x85cu),

    {0x80111e7cu,4u},{0x80111e80u,4u},{0x80111e84u,4u}
};
#undef CW
#undef CH
#undef CB
#define CONTEXT_FIELD_COUNT (sizeof personal_fields/sizeof personal_fields[0])
static uint32_t context_get(ContextField f) {
    return f.width==1u?psx_mod_read_byte(f.address):f.width==2u?psx_mod_read_half(f.address):psx_mod_read_word(f.address);
}
static void context_set(ContextField f,uint32_t v) {
    if(f.width==1u)psx_mod_write_byte(f.address,(uint8_t)v);
    else if(f.width==2u)psx_mod_write_half(f.address,(uint16_t)v);
    else psx_mod_write_word(f.address,v);
}
#endif
_Static_assert(CONTEXT_BANK+CONTEXT_FIELD_COUNT*4u<=CONTEXT_STEPS&&CONTEXT_START_TICK+4u<=ARENA_BYTES,"context bank bounds");
#endif
#ifdef BTJ_COOP_TEST_NATIVE_WORLD_ONLY
static int native_cp_span(CPUState *cpu,uint32_t start,uint32_t stop,uint64_t *cycles) {
    PsxCycleFreeze freeze;
    if(!psx_cycle_uncharged_begin(&freeze,100000u))return 0;
    const int ok=dirty_ram_run_span(cpu,start,stop,256u);
    *cycles+=psx_cycle_uncharged_counted();
    const int uncharged=psx_cycle_uncharged_end(&freeze);
    return ok&&uncharged;
}
#endif
#ifndef CONTEXT_INPUT_MASK
#define CONTEXT_INPUT_MASK 0xf0c0u
#endif
static void native_context_probe(CPUState *cpu,uint32_t tick) {
#ifdef BTJ_COOP_NATIVE_INTEGRATED
    const NativeActorRuntimeContract *native=NULL;
    /* The framework entry callback supplies the original actor PC via the
     * registration; some native backends leave CPU.pc on the caller. */
    if(!native){for(unsigned n=0;n<NATIVE_ACTOR_RUNTIME_COUNT;++n){const NativeActorRuntimeContract *d=&native_actor_runtimes[n];if(cpu&&cpu->gpr[28]==d->gp&&cpu->gpr[31]==d->actor_return&&native_actor_runtime_identity(cpu,d)){native=d;break;}}}
    if(!native)return;
#ifndef BTJ_COOP_EXPERIMENTAL_CAMPAIGN
    if(native->level!=1u)return;
#endif
#define CTX_ROOT (native->root)
#define CTX_TABLE (native->table)
#define CTX_GP (native->gp)
#define CTX_CP (native->checkpoint)
#define CTX_RW(k) native_stage_read(native,k)
#define CTX_RH(k) native_stage_read(native,k)
#define CTX_RB(k) native_stage_read(native,k)
#define CTX_WW(k,v) native_stage_write(native,k,v)
#define CTX_WH(k,v) native_stage_write(native,k,v)
#define CTX_WB(k,v) native_stage_write(native,k,v)
#else
#define CTX_ROOT ROOT_SLOT
#define CTX_TABLE P1_TABLE
#define CTX_GP GP
#define CTX_CP NATIVE_CHECKPOINT
#define CTX_RW(k) psx_mod_read_word(GP+(k))
#define CTX_RH(k) psx_mod_read_half(GP+(k))
#define CTX_RB(k) psx_mod_read_byte(GP+(k))
#define CTX_WW(k,v) psx_mod_write_word(GP+(k),v)
#define CTX_WH(k,v) psx_mod_write_half(GP+(k),v)
#define CTX_WB(k,v) psx_mod_write_byte(GP+(k),v)
#endif
    const uint32_t s=private_storage,p1=psx_mod_read_word(CTX_ROOT),p2=psx_mod_read_word(s);
#ifdef BTJ_COOP_TEST_NATIVE_PERSISTENT_ONLY
    const uint32_t steps=s?psx_mod_read_word(s+CONTEXT_STEPS):0;
    if(steps>=CONTEXT_LIMIT)return;
#else
    if(s&&psx_mod_read_word(s+P2_CONTEXT_PROBE_DONE))return;
#endif
    if(!s||native_projection_probe_active||
       psx_mod_read_word(s+P2_READY)!=1u||!ram(p1,NODE_BYTES)||
       p2<private_heap||p2>private_end-NODE_BYTES||psx_mod_read_word(CTX_TABLE)!=p1||
       CTX_RW(0x804u)!=1u||CTX_RW(0x258u)!=UINT32_MAX
#ifndef BTJ_COOP_NATIVE_INTEGRATED
       ||(CTX_RW(0x620u)&CONTEXT_INPUT_MASK)
#else
       ||psx_mod_read_word(s+P2_PICKUP_INIT)!=1u||psx_mod_read_word(s+INTEGRATED_STATUS)==2u
#endif
       )return;
#ifndef BTJ_COOP_NATIVE_INTEGRATED
#ifdef BTJ_COOP_TEST_NATIVE_PERSISTENT_ONLY
    if(!steps)
#endif
    if(CTX_RW(0x1d0u)!=P2_IDLE_STATE||psx_mod_read_word(s+P2_POSE_STATE)!=P2_IDLE_STATE||
       !(psx_mod_read_word(s+P2_NATIVE_PRESSED)&0x40u))return;
#else
    /* Initial original body is constructed and initialized by the shared
     * native spawn edge; never delay for a diagnostic Cross press. */
    if((!psx_mod_read_word(s+P2_HEALTH)||psx_mod_read_word(s+INTEGRATED_DEATH_PENDING))&&psx_mod_read_word(s+P2_LIVES)<=1u) {
        psx_mod_write_word(s+P2_LIVES,0u);psx_mod_write_word(s+INTEGRATED_STATUS,2u);
        fprintf(stderr,"BTJ_NATIVE_INTEGRATED_WAIT tick=%u reason=shared continue policy pending\n",tick);return;
    }
#endif
#ifdef BTJ_COOP_TEST_NATIVE_PERSISTENT_ONLY
#ifndef BTJ_COOP_NATIVE_INTEGRATED
    if(!identity(0x800334a4u,"f64b5be3b3581260ff5be9041cf03d1f38524eb1d1a4a8e0a0e2c5c3ac31409d")||
       !identity(0x800211a0u,"4792826bb55aa99556c9eab86ad0a42ed20958bcc1626cd8e78161b493933736")||
       !identity(0x800335a0u,"76382eece47644b021498314547aea8bba2266c91c0983a925496fde7791cfe8")||
       !identity(GROUND_ATTRIBUTE,ground_attr_sha))return;
#endif
    uint32_t region,context_out[CONTEXT_FIELD_COUNT],body_out[1424u/4u];
    unsigned tx,tz;
    if(private_end-private_heap!=sizeof body_out)return;
    if(!terrain_region(psx_mod_read_word(p2+24u),psx_mod_read_word(p2+32u),&region,&tx,&tz)) {
#ifdef BTJ_COOP_NATIVE_INTEGRATED
        if(psx_mod_read_word(s+P2_HEALTH)&&!psx_mod_read_word(s+INTEGRATED_DEATH_PENDING))return;
        /* The native checkpoint restore supplies a valid region below. */
        region=0u;tx=tz=0u;
#else
        return;
#endif
    }
#endif
    if(!g_psx_ram||g_psx_ram_mask!=0x1fffffu)return;
    const uint32_t bytes=g_psx_ram_mask+1u;
    uint8_t *before=(uint8_t*)malloc(bytes),*projected_ram=(uint8_t*)malloc(bytes);
    if(!before||!projected_ram){free(before);free(projected_ram);return;}
    uint32_t ext[ARENA_BYTES/4u],scratch[256],p1table[BODY_PARTS];
    for(unsigned i=0;i<ARENA_BYTES/4u;++i)ext[i]=psx_mod_read_word(s+i*4u);
    for(unsigned i=0;i<256u;++i)scratch[i]=psx_mod_read_word(0x1f800000u+i*4u);
    for(unsigned i=0;i<BODY_PARTS;++i)p1table[i]=psx_mod_read_word(CTX_TABLE+i*4u);
    memcpy(before,g_psx_ram,bytes);
    probe_saved_cpu=*cpu;probe_blocked_reads=probe_blocked_writes=0;
    probe_private_start=s&0x1fffffffu;probe_private_end=probe_private_start+ARENA_BYTES;
    const uint32_t x=psx_mod_read_word(p2+24u),z=psx_mod_read_word(p2+32u);
    /* Project native actor pointers, personal native fields and confirmed P2
     * input. This first dry-run starts with an actual original idle context,
     * so unclassified original fields are not claimed as private ownership. */
    psx_mod_write_word(CTX_ROOT,p2);
    for(unsigned i=0;i<BODY_PARTS;++i)psx_mod_write_word(CTX_TABLE+i*4u,psx_mod_read_word(private_table+i*4u));
    for(unsigned off=0;off<0x900u;off+=4u) {
        const uint32_t value=psx_mod_read_word(CTX_GP+off);
        for(unsigned i=0;i<BODY_PARTS;++i)if(value==p1table[i]) {
            psx_mod_write_word(CTX_GP+off,psx_mod_read_word(private_table+i*4u));break;
        }
    }
    const uint32_t native_held=psx_mod_read_word(s+P2_NATIVE_HELD),native_pressed=psx_mod_read_word(s+P2_NATIVE_PRESSED);
#ifdef BTJ_COOP_NATIVE_INTEGRATED
    psx_mod_write_word(native->gp+native->held,native_held&CONTEXT_INPUT_MASK);
    psx_mod_write_word(native->gp+native->pressed,native_pressed&CONTEXT_INPUT_MASK);
#else
    CTX_WW(0x620u,native_held&CONTEXT_INPUT_MASK);
    CTX_WW(0x704u,native_pressed&CONTEXT_INPUT_MASK);
#endif
#ifdef BTJ_COOP_TEST_NATIVE_PERSISTENT_ONLY
    if(steps) {
#ifdef BTJ_COOP_NATIVE_INTEGRATED
        for(unsigned i=0;i<CONTEXT_FIELD_COUNT;++i)context_out[i]=psx_mod_read_word(s+CONTEXT_BANK+i*4u);
        native_actor_bank_project(native->level,context_out);
#else
        for(unsigned i=0;i<CONTEXT_FIELD_COUNT;++i)context_set(personal_fields[i],psx_mod_read_word(s+CONTEXT_BANK+i*4u));
#endif
    } else {
#endif
    CTX_WW(0x1d0u,psx_mod_read_word(s+P2_POSE_STATE));
    CTX_WW(0x1ccu,0u);
    CTX_WW(0x284u,psx_mod_read_word(s+P2_HEADING));
    CTX_WW(0x290u,psx_mod_read_word(s+P2_VERTICAL_BASE));
    CTX_WW(0x288u,psx_mod_read_word(s+P2_ANIM_Y));
    CTX_WW(0x2b4u,0u);CTX_WW(0x2b8u,0u);
#ifdef BTJ_COOP_TEST_NATIVE_PERSISTENT_ONLY
        CTX_WB(0x798u,0u); /* initial original ground-only fixture */
        CTX_WH(0x2bcu,(uint16_t)psx_mod_read_word(s+P2_HEALTH));
        CTX_WH(0x2c4u,(uint16_t)psx_mod_read_word(s+P2_HEALTH));
    }
#endif
#ifdef BTJ_COOP_NATIVE_INTEGRATED
    CTX_WW(0x1d0u,psx_mod_read_word(s+P2_POSE_STATE));
    if(steps) {
        CTX_WW(0x1ccu,psx_mod_read_word(s+P2_POSE_FRAME));
        psx_mod_write_word(p2+28u,psx_mod_read_word(s+INTEGRATED_RAW_Y));
    } else {
        const uint32_t y=psx_mod_read_word(p2+28u);
        /* Same original spawn for both; initialize the original two
         * actor-local snapshots, never use P1 history for P2. */
        native_actor_history_init(native,x,y,z);
        CTX_WW(0x270u,0u);
    }
    CTX_WH(0x2bcu,(uint16_t)psx_mod_read_word(s+P2_HEALTH));
    CTX_WH(0x2c4u,(uint16_t)psx_mod_read_word(s+P2_HEALTH));
    CTX_WB(0x27cu,psx_mod_read_word(s+P2_LIVES));
    CTX_WW(0x380u,psx_mod_read_word(s+P2_CRYSTAL_BALANCE));
    CTX_WW(0x2fcu,psx_mod_read_word(s+INTEGRATED_HUD));
    if(psx_mod_read_word(s+P2_VIEW_VALID)&&tick-psx_mod_read_word(s+P2_VIEW_TICK)<=6u) {
        CTX_WW(0x740u,psx_mod_read_word(s+P2_VIEW_YAW));
        CTX_WW(0x744u,psx_mod_read_word(s+P2_VIEW_PITCH));
        CTX_WW(0x150u,psx_mod_read_word(s+P2_VIEW_DISTANCE));
    }
#endif
    memcpy(projected_ram,g_psx_ram,bytes);
    /* Generated original C uses CPU memory callbacks. Unknown device accesses
     * are rejected and inventory-reported in this disposable probe. Native
     * code runs with original fixed GP addresses; no second world tick. */
    native_projection_probe_active=1;
    cpu->read_word=probe_read_word;cpu->read_half=probe_read_half;cpu->read_byte=probe_read_byte;
    cpu->write_word=probe_write_word;cpu->write_half=probe_write_half;cpu->write_byte=probe_write_byte;
    int charged=0;uint64_t cycles=0;
#ifdef BTJ_COOP_TEST_NATIVE_WORLD_ONLY
#ifdef BTJ_COOP_NATIVE_INTEGRATED
    const uint32_t native_death_request=psx_mod_read_word(s+INTEGRATED_DEATH_PENDING);
    const int respawn=!psx_mod_read_word(s+P2_HEALTH)||native_death_request;
#else
    const int respawn=psx_mod_read_word(s+CP_RESPAWN_PENDING)!=0u&&!psx_mod_read_word(s+CP_RESPAWN_DONE);
#endif
    int respawn_ok=1;uint64_t respawn_cycles=0;
    uint32_t respawn_x=0,respawn_y=0,respawn_z=0,respawn_hp=0,respawn_lives=0;
    const unsigned p2_lives_before=psx_mod_read_word(s+P2_LIVES);
#ifdef BTJ_COOP_NATIVE_INTEGRATED
    uint16_t p1_lives_before=0,p1_hp_before=0;
    memcpy(&p1_lives_before,before+((native->gp+native->lives)&g_psx_ram_mask),native->lives_width);
    memcpy(&p1_hp_before,before+((native->gp+native->health)&g_psx_ram_mask),2u);
#else
    const unsigned p1_lives_before=before[(GP+0x27cu)&g_psx_ram_mask];
    uint16_t p1_hp_before;memcpy(&p1_hp_before,before+((GP+0x2bcu)&g_psx_ram_mask),2u);
#endif
    if(respawn) {
        /* Diagnostic death stimulus and away position only. The original
         * life debit, checkpoint copy and HP reset instructions perform
         * the actual restore. No campaign reset, audio or menu replay. */
#ifdef BTJ_COOP_NATIVE_INTEGRATED
        const uint32_t seedx=psx_mod_read_word(p2+24u),seedz=psx_mod_read_word(p2+32u);
#else
        const uint32_t seedx=psx_mod_read_word(s+P2_SPAWN_X),seedz=psx_mod_read_word(s+P2_SPAWN_Z);
        psx_mod_write_word(p2+24u,seedx);psx_mod_write_word(p2+32u,seedz);
#endif
        CTX_WB(0x27cu,p2_lives_before);
#ifdef BTJ_COOP_NATIVE_INTEGRATED
        if(native_death_request) {
            CTX_WB(0x280u,(uint8_t)native_death_request);
            CTX_WH(0x27eu,(uint16_t)psx_mod_read_word(s+INTEGRATED_DEATH_LOCK));
        } else {
            CTX_WH(0x2bcu,0u);CTX_WH(0x2c4u,0u);
            CTX_WB(0x280u,1u);
        }
#else
        CTX_WH(0x2bcu,0u);CTX_WH(0x2c4u,0u);
        CTX_WB(0x280u,1u);
#endif
#ifdef BTJ_COOP_NATIVE_INTEGRATED
        fprintf(stderr,"BTJ_NATIVE_INTEGRATED_DEATH tick=%u hp=%u native_flag=%u lives=%u away=%d/%d checkpoint=%d/%d\n",tick,CTX_RH(0x2bcu),native_death_request,p2_lives_before,(int32_t)seedx,(int32_t)seedz,(int32_t)psx_mod_read_word(CTX_CP),(int32_t)psx_mod_read_word(CTX_CP+8u));
#else
        fprintf(stderr,"BTJ_NATIVE_CP_RESPAWN_SEED tick=%u hp=0 lives=%u away=%d/%d checkpoint=%d/%d\n",tick,p2_lives_before,(int32_t)seedx,(int32_t)seedz,(int32_t)psx_mod_read_word(CTX_CP),(int32_t)psx_mod_read_word(CTX_CP+8u));
#endif
#ifdef BTJ_COOP_NATIVE_INTEGRATED
        const NativeRespawnSpans *native_reset=&native_respawn_spans[native->level-1u];
#endif
        respawn_ok=p2_lives_before>1u&&p2_lives_before<=99u&&
#ifndef BTJ_COOP_NATIVE_INTEGRATED
          (seedx!=psx_mod_read_word(CTX_CP)||seedz!=psx_mod_read_word(CTX_CP+8u))&&
#endif
#ifdef BTJ_COOP_NATIVE_INTEGRATED
          native_actor_life_debit(cpu,native,&respawn_cycles)&&
          native_actor_frame_span(cpu,&native_reset->restore,&respawn_cycles)&&
          native_actor_frame_span(cpu,&native_reset->state,&respawn_cycles);
#else
          identity(0x8002235cu,"8b4c6a4e39286f352343f793c83200d8113512ebd7614db78547b55448f6354d")&&
          identity(0x80022898u,"20abafc28a085060d94e6147d6d54fcf86f8a02e85b3c9a8980fea4d5e7e69c6")&&
          identity(0x80022994u,"96cde90cbf463a2ab276bc9e3d77b198249426523e9c4b8ef4fa9e98f404fb66")&&
          native_cp_span(cpu,0x8002235cu,0x80022378u,&respawn_cycles)&&
          native_cp_span(cpu,0x80022898u,0x80022950u,&respawn_cycles)&&
          native_cp_span(cpu,0x80022994u,0x800229a4u,&respawn_cycles);
#endif
        respawn_x=psx_mod_read_word(p2+24u);respawn_y=psx_mod_read_word(p2+28u);respawn_z=psx_mod_read_word(p2+32u);
        respawn_hp=CTX_RH(0x2bcu);respawn_lives=CTX_RB(0x27cu);
        respawn_ok=respawn_ok&&respawn_x==psx_mod_read_word(CTX_CP)&&respawn_y==psx_mod_read_word(CTX_CP+4u)&&
            respawn_z==psx_mod_read_word(CTX_CP+8u)&&respawn_hp==255u&&respawn_lives+1u==p2_lives_before&&
            CTX_RW(0x1d0u)==0u&&CTX_RW(0x1ccu)==0u;
        /* Return to the regular native frame register context before
         * sampling the original terrain and controller. */
        *cpu=probe_saved_cpu;
        cpu->read_word=probe_read_word;cpu->read_half=probe_read_half;cpu->read_byte=probe_read_byte;
        cpu->write_word=probe_write_word;cpu->write_half=probe_write_half;cpu->write_byte=probe_write_byte;
        int ground_charged=0;uint64_t ground_cycles=0;
#ifdef BTJ_COOP_NATIVE_INTEGRATED
        if(native_reset->ground&&identity(native_reset->ground,native_reset->ground_sha))
            (void)psx_mod_call_guest_uncharged_counted(cpu,native_reset->ground,native_reset->ground_return,0u,0u,0u,0u,1000000u,&ground_charged,&ground_cycles);
#else
        (void)psx_mod_call_guest_uncharged_counted(cpu,0x80033508u,0x8002298cu,0u,0u,0u,0u,1000000u,&ground_charged,&ground_cycles);
#endif
#ifdef BTJ_COOP_NATIVE_INTEGRATED
        respawn_ok=respawn_ok&&(!native_reset->ground||(!ground_charged&&ground_cycles))&&terrain_region(respawn_x,respawn_z,&region,&tx,&tz);
#else
        respawn_ok=respawn_ok&&!ground_charged&&ground_cycles&&terrain_region(respawn_x,respawn_z,&region,&tx,&tz);
#endif
    }
#endif
#ifdef BTJ_COOP_TEST_NATIVE_PERSISTENT_ONLY
    int attr_charged=0,collision_charged=0;uint64_t attr_cycles=0,collision_cycles=0;
#ifdef BTJ_COOP_NATIVE_INTEGRATED
    uint64_t history_cycles=0;
    /* Execute original main-loop coordinate history snapshots at their
     * original relative positions: before collision, then after collision.
     * The isolated CPU is reset to the original caller register context. */
    const NativeFrameSpans *native_frame=&native_frame_spans[native->level-1u];
    int history_ok=native_actor_frame_span(cpu,&native_frame->timer_pre,&history_cycles)&&
        native_actor_frame_span(cpu,&native_frame->timer,&history_cycles)&&
        native_actor_frame_span(cpu,&native_frame->before_collision,&history_cycles);
    *cpu=probe_saved_cpu;
    cpu->read_word=probe_read_word;cpu->read_half=probe_read_half;cpu->read_byte=probe_read_byte;
    cpu->write_word=probe_write_word;cpu->write_half=probe_write_half;cpu->write_byte=probe_write_byte;
#endif
    /* Same original attribute and terrain collision entrypoints as the
     * original main frame. No duplicate world pass or custom movement. */
    const uint32_t attr=psx_mod_call_guest_uncharged_counted(cpu,
#ifdef BTJ_COOP_NATIVE_INTEGRATED
        native->attribute,native->attribute_return,
#else
        GROUND_ATTRIBUTE,0x80021188u,
#endif
        region,
#ifdef BTJ_COOP_TEST_NATIVE_WORLD_ONLY
        respawn?respawn_x:x,respawn?respawn_z:z,
#else
        x,z,
#endif
        0u,1000000u,&attr_charged,&attr_cycles);
#ifdef BTJ_COOP_NATIVE_INTEGRATED
    psx_mod_write_word(native->gp+native->attribute_field,(uint32_t)(int32_t)(int16_t)attr);
    (void)psx_mod_call_guest_uncharged_counted(cpu,native->collision,native->collision_return,0u,0u,0u,0u,1000000u,&collision_charged,&collision_cycles);
#else
    CTX_WW(0x540u,(uint32_t)(int32_t)(int16_t)attr);
    (void)psx_mod_call_guest_uncharged_counted(cpu,0x800334a4u,0x800211a8u,0u,0u,0u,0u,1000000u,&collision_charged,&collision_cycles);
#endif
#ifdef BTJ_COOP_NATIVE_INTEGRATED
    history_ok=history_ok&&native_actor_frame_span(cpu,&native_frame->after_collision,&history_cycles);
    *cpu=probe_saved_cpu;
    cpu->read_word=probe_read_word;cpu->read_half=probe_read_half;cpu->read_byte=probe_read_byte;
    cpu->write_word=probe_write_word;cpu->write_half=probe_write_half;cpu->write_byte=probe_write_byte;
#endif
#endif
    (void)psx_mod_call_guest_uncharged_counted(cpu,
#ifdef BTJ_COOP_NATIVE_INTEGRATED
        native->actor,native->actor_return,
#else
        ACTOR_UPDATE,UPDATE_CALL+8u,
#endif
        probe_saved_cpu.gpr[4],probe_saved_cpu.gpr[5],probe_saved_cpu.gpr[6],probe_saved_cpu.gpr[7],1000000u,&charged,&cycles);
    const uint32_t state=CTX_RW(0x1d0u),frame=CTX_RW(0x1ccu);
#ifdef BTJ_COOP_TEST_NATIVE_PERSISTENT_ONLY
#ifdef BTJ_COOP_NATIVE_INTEGRATED
    native_actor_bank_capture(native->level,context_out);
#else
    for(unsigned i=0;i<CONTEXT_FIELD_COUNT;++i)context_out[i]=context_get(personal_fields[i]);
#endif
    for(unsigned i=0;i<sizeof body_out/4u;++i)body_out[i]=psx_mod_read_word(private_heap+i*4u);
    const uint32_t base=CTX_RW(0x290u),floor=CTX_RW(0x520u),
        anim=CTX_RW(0x288u),heading=CTX_RW(0x284u),
        fall=CTX_RW(0x2b4u);
#ifdef BTJ_COOP_NATIVE_INTEGRATED
    const int16_t signed_hp=(int16_t)CTX_RH(0x2bcu);
    const uint32_t hp=signed_hp<0?0u:(uint32_t)signed_hp;
    const uint32_t stock=CTX_RW(0x380u),hud=CTX_RW(0x2fcu),raw_y=psx_mod_read_word(p2+28u);
    const uint32_t native_death_flag=CTX_RB(0x280u),native_death_lock=CTX_RH(0x27eu);
#else
    const uint32_t hp=CTX_RH(0x2bcu);
#endif
#endif
#ifdef BTJ_COOP_EXPERIMENTAL_CAMPAIGN
    NativeCameraState camera_result={0};int camera_ok=0;
    if(native->level!=1u){
        /* Original native camera is a separate reversible scope inside the
         * already isolated actor execution. Preserve the committed actor
         * image and do not replay shared camera-side effects. */
        uint8_t *camera_before=malloc(bytes);
        if(camera_before){
            memcpy(camera_before,g_psx_ram,bytes);CPUState camera_cpu=*cpu;
            const unsigned rb=probe_blocked_reads,wb=probe_blocked_writes;
            NativeCameraState request;native_camera_capture(native,&request);
            if(psx_mod_read_word(s+P2_VIEW_VALID))request=(NativeCameraState){
                psx_mod_read_word(s+P2_CAMERA_YAW),psx_mod_read_word(s+P2_CAMERA_PITCH),psx_mod_read_word(s+P2_CAMERA_DISTANCE),
                psx_mod_read_word(s+P2_VIEW_YAW),psx_mod_read_word(s+P2_VIEW_PITCH),psx_mod_read_word(s+P2_VIEW_DISTANCE),
                psx_mod_read_word(s+P2_VIEW_CENTER_X),psx_mod_read_word(s+P2_VIEW_CENTER_Z),psx_mod_read_word(s+P2_VIEW_ORIGIN_X),psx_mod_read_word(s+P2_VIEW_ORIGIN_Y),psx_mod_read_word(s+P2_VIEW_ORIGIN_Z),psx_mod_read_word(s+P2_NATIVE_CAMERA_MODE)};
            native_camera_project(native,&request);uint64_t camera_cycles=0;
            camera_ok=native_camera_original(cpu,native,&camera_result,&camera_cycles)&&probe_blocked_reads==rb&&probe_blocked_writes==wb;
            *cpu=camera_cpu;probe_blocked_reads=rb;probe_blocked_writes=wb;
            for(uint32_t a=0;a<bytes;a+=4u)if(memcmp(camera_before+a,g_psx_ram+a,4u)){uint32_t v;memcpy(&v,camera_before+a,4u);psx_mod_write_word(0x80000000u+a,v);}
            /* Preserve actor body after camera evaluation; original camera
             * must never replace a player's body pose. */
            for(unsigned k=0;k<sizeof body_out/4u;++k)psx_mod_write_word(private_heap+k*4u,body_out[k]);
            if(memcmp(camera_before,g_psx_ram,bytes))camera_ok=0;free(camera_before);
            if(trace()&&(!steps||tick%24u<3u||!camera_ok))fprintf(stderr,"BTJ_CAMPAIGN_NATIVE_CAMERA level=%u tick=%u valid=%d cycles=%llu\n",native->level,tick,camera_ok,(unsigned long long)camera_cycles);
        }
    }
#endif
    const uint32_t nx=psx_mod_read_word(p2+24u),nz=psx_mod_read_word(p2+32u);
    const int root_ok=psx_mod_read_word(CTX_ROOT)==p2&&psx_mod_read_word(CTX_TABLE)==p2;
    unsigned gp_words=0,other_words=0,private_words=0,old_body_words=0;
    for(uint32_t a=0;a<bytes;a+=4u)if(memcmp(projected_ram+a,g_psx_ram+a,4u)) {
        const uint32_t address=0x80000000u+a;
        if(address>=CTX_GP&&address<CTX_GP+0x900u)++gp_words;else ++other_words;
        for(unsigned n=0;n<BODY_PARTS;++n)if(address>=p1table[n]&&address<p1table[n]+NODE_BYTES){++old_body_words;break;}
    }
    for(unsigned i=0;i<ARENA_BYTES/4u;++i)if(psx_mod_read_word(s+i*4u)!=ext[i])++private_words;
    /* Restore every changed main RAM word, scratchpad word and private arena
     * word, plus CPU/GTE state. Device callbacks are restored first. No probe
     * state is ever published as playable P2 behavior. */
    *cpu=probe_saved_cpu;native_projection_probe_active=0;
    for(uint32_t a=0;a<bytes;a+=4u)if(memcmp(before+a,g_psx_ram+a,4u)) {
        uint32_t word;memcpy(&word,before+a,4u);psx_mod_write_word(0x80000000u+a,word);
    }
    for(unsigned i=0;i<256u;++i)if(psx_mod_read_word(0x1f800000u+i*4u)!=scratch[i])psx_mod_write_word(0x1f800000u+i*4u,scratch[i]);
    for(unsigned i=0;i<ARENA_BYTES/4u;++i)if(psx_mod_read_word(s+i*4u)!=ext[i])psx_mod_write_word(s+i*4u,ext[i]);
    int restored=memcmp(before,g_psx_ram,bytes)==0;
    for(unsigned i=0;i<256u;++i)if(psx_mod_read_word(0x1f800000u+i*4u)!=scratch[i])restored=0;
    for(unsigned i=0;i<ARENA_BYTES/4u;++i)if(psx_mod_read_word(s+i*4u)!=ext[i])restored=0;
    free(before);free(projected_ram);
#ifdef BTJ_COOP_TEST_NATIVE_PERSISTENT_ONLY
    const int valid=restored&&!charged&&!attr_charged&&!collision_charged&&root_ok&&!old_body_words&&
#ifdef BTJ_COOP_TEST_NATIVE_WORLD_ONLY
       respawn_ok&&
#endif
#ifdef BTJ_COOP_NATIVE_INTEGRATED
       history_ok&&history_cycles&&
#endif
       !probe_blocked_reads&&!probe_blocked_writes&&cycles&&collision_cycles&&attr_cycles;
#ifdef BTJ_COOP_NATIVE_INTEGRATED
    if(trace()||!valid)
#endif
    fprintf(stderr,"BTJ_NATIVE_PERSIST_STEP tick=%u step=%u state=%u frame=%u input=%04x/%04x position=%d/%d delta=%d/%d base=%d floor=%d hp=%u p1_body_words=%u blocked=%u/%u restored=%d charged=%d/%d/%d cycles=%llu/%llu/%llu committed=%d\n",
       tick,steps+1u,state,frame,native_held,native_pressed,(int32_t)nx,(int32_t)nz,(int32_t)(nx-x),(int32_t)(nz-z),(int32_t)base,(int32_t)floor,hp,old_body_words,
       probe_blocked_reads,probe_blocked_writes,restored,attr_charged,collision_charged,charged,(unsigned long long)attr_cycles,(unsigned long long)collision_cycles,(unsigned long long)cycles,valid);
    psx_mod_write_word(s+P2_CONTEXT_PROBE_DONE,1u);
    if(!valid) {
#ifdef BTJ_COOP_NATIVE_INTEGRATED
        psx_mod_write_word(s+INTEGRATED_STATUS,2u);
        fprintf(stderr,"BTJ_NATIVE_INTEGRATED_REJECT tick=%u reason=original actor context safety gate\n",tick);return;
#else
        psx_mod_write_word(s+CONTEXT_STEPS,CONTEXT_LIMIT);
        fprintf(stderr,"BTJ_FIXTURE_FAIL stage=61 reason=original persistent context rejected\n");return;
#endif
    }
    for(unsigned i=0;i<CONTEXT_FIELD_COUNT;++i)psx_mod_write_word(s+CONTEXT_BANK+i*4u,context_out[i]);
    for(unsigned i=0;i<sizeof body_out/4u;++i)psx_mod_write_word(private_heap+i*4u,body_out[i]);
    psx_mod_write_word(s+P2_POSE_STATE,state);psx_mod_write_word(s+P2_POSE_FRAME,frame);
    psx_mod_write_word(s+P2_POSE_TICK,tick);psx_mod_write_word(s+P2_VERTICAL_BASE,base);
    psx_mod_write_word(s+P2_GROUND_Y,floor);psx_mod_write_word(s+P2_ANIM_Y,anim);
    psx_mod_write_word(s+P2_HEADING,heading);psx_mod_write_word(s+P2_FALL_STEPS,fall);
#ifdef BTJ_COOP_NATIVE_INTEGRATED
    psx_mod_write_word(s+INTEGRATED_RAW_Y,raw_y);
    psx_mod_write_word(p2+28u,base+anim);
    psx_mod_write_word(s+P2_HEALTH,hp);psx_mod_write_word(s+P2_CRYSTAL_BALANCE,stock);
    psx_mod_write_word(s+INTEGRATED_HUD,hud);psx_mod_write_word(s+INTEGRATED_STATUS,1u);
    psx_mod_write_word(s+P2_GROUND_VALID,1u);psx_mod_write_word(s+P2_GROUND_SAMPLE_OK,1u);
    psx_mod_write_word(s+INTEGRATED_P1_INPUT,CTX_RW(0x620u));
    /* Existing original-data camera target and original camera smoothing
     * run continuously, with the committed P2 world body coordinates. */
    /* Original respawn discontinuity: discard only the old personal follow
     * camera interpolation, exactly as the fresh native placement path. */
    if(respawn) psx_mod_write_word(s+P2_VIEW_VALID,0u);
    if(native->level==1u){p2_camera_target_update(s,tick,nx,nz);p2_view_update(cpu,s,tick,nx,nz,base+anim);}
#ifdef BTJ_COOP_EXPERIMENTAL_CAMPAIGN
    else if(camera_ok){
        psx_mod_write_word(s+P2_CAMERA_YAW,camera_result.target_yaw);psx_mod_write_word(s+P2_CAMERA_PITCH,camera_result.target_pitch);psx_mod_write_word(s+P2_CAMERA_DISTANCE,camera_result.target_distance);psx_mod_write_word(s+P2_CAMERA_VALID,1u);psx_mod_write_word(s+P2_CAMERA_TICK,tick);
        const uint32_t view[]={camera_result.yaw,camera_result.pitch,camera_result.distance,camera_result.cx,camera_result.cz,camera_result.ox,camera_result.oy,camera_result.oz,tick};
        for(unsigned k=0;k<sizeof view/sizeof view[0];++k)psx_mod_write_word(s+P2_VIEW_YAW+4u*k,view[k]);
        psx_mod_write_word(s+P2_NATIVE_CAMERA_MODE,camera_result.mode);psx_mod_write_word(s+P2_VIEW_VALID,1u);
    }
#endif
    if(trace()&&(!steps||native_pressed||tick%24u<3u))fprintf(stderr,"BTJ_NATIVE_INTEGRATED_STEP tick=%u step=%u p1input=%04x p2input=%04x p1=%d/%d x=%d z=%d hp=%u lives=%u camera=%u\n",
       tick,steps+1u,CTX_RW(0x620u),native_held,(int32_t)psx_mod_read_word(p1+24u),(int32_t)psx_mod_read_word(p1+32u),(int32_t)nx,(int32_t)nz,hp,psx_mod_read_word(s+P2_LIVES),psx_mod_read_word(s+P2_VIEW_VALID));
#endif
#ifdef BTJ_COOP_TEST_NATIVE_WORLD_ONLY
    if(respawn) {
#ifdef BTJ_COOP_NATIVE_INTEGRATED
        psx_mod_write_word(s+INTEGRATED_DEATH_PENDING,0u);psx_mod_write_word(s+INTEGRATED_DEATH_LOCK,0u);
#endif
        psx_mod_write_word(s+P2_HEALTH,respawn_hp);psx_mod_write_word(s+P2_LIVES,respawn_lives);
        psx_mod_write_word(s+P2_RESPAWNS,psx_mod_read_word(s+P2_RESPAWNS)+1u);
        psx_mod_write_word(s+CP_RESPAWN_PENDING,0u);psx_mod_write_word(s+CP_RESPAWN_DONE,1u);psx_mod_write_word(s+CP_RESPAWN_TICK,tick);
        fprintf(stderr,"BTJ_NATIVE_CP_RESPAWN tick=%u id=%u xyz=%d/%d/%d hp=%u lives=%u/%u p1lives=%u/%u p1hp=%u/%u native_cycles=%llu restored=%d\n",
            tick,psx_mod_read_word(s+P2_CHECKPOINT_ID)-1u,(int32_t)respawn_x,(int32_t)respawn_y,(int32_t)respawn_z,respawn_hp,
            p2_lives_before,respawn_lives,p1_lives_before,CTX_RB(0x27cu),p1_hp_before,CTX_RH(0x2bcu),(unsigned long long)respawn_cycles,restored);
    }
#endif
#ifdef BTJ_COOP_NATIVE_INTEGRATED
    /* Original collider itself can set death flag 1 with nonzero HP.
     * The original main frame debits a life from that flag, not HP alone.
     * Preserve its actual output for the next scoped original restore. */
    if(native_death_flag==1u) {
        psx_mod_write_word(s+INTEGRATED_DEATH_PENDING,native_death_flag);
        psx_mod_write_word(s+INTEGRATED_DEATH_LOCK,native_death_lock);
        fprintf(stderr,"BTJ_NATIVE_DEATH_WITNESS tick=%u source=actor_collision flag=%u hp=%u state=%u lives=%u\n",
            tick,native_death_flag,hp,state,psx_mod_read_word(s+P2_LIVES));
    }
#endif
    psx_mod_write_word(s+CONTEXT_STEPS,steps+1u);
    if(!steps)psx_mod_write_word(s+CONTEXT_START_TICK,tick);
#ifdef BTJ_COOP_NATIVE_INTEGRATED
    /* Continuous native actor runtime, no fixture endpoint. */
#elif defined(BTJ_COOP_TEST_NATIVE_PICKUP_ONLY)
    if(steps+1u==CONTEXT_LIMIT)fprintf(stderr,"BTJ_NATIVE_ACTOR_STEPS_COMPLETE tick=%u count=%u\n",tick,CONTEXT_LIMIT);
#else
    if(steps==23u)fprintf(stderr,"BTJ_FIXTURE_PASS stage=61 tick=%u actual_native_actor=1 actual_native_collision=1 commits=24\nBTJ_FIXTURE_COMPLETE\n",tick);
#endif
#else
    fprintf(stderr,"BTJ_NATIVE_CONTEXT_PROBE tick=%u native_state=%u frame=%u input=%04x/%04x root=%d delta=%d/%d gp_words=%u other_words=%u private_words=%u p1_body_words=%u blocked=%u/%u restored=%d charged=%d cycles=%llu\n",
       tick,state,frame,native_held,native_pressed,root_ok,(int32_t)(nx-x),(int32_t)(nz-z),gp_words,other_words,private_words,old_body_words,
       probe_blocked_reads,probe_blocked_writes,restored,charged,(unsigned long long)cycles);
    psx_mod_write_word(s+P2_CONTEXT_PROBE_DONE,1u);
    if(restored&&!charged&&root_ok&&!old_body_words&&!probe_blocked_reads&&!probe_blocked_writes&&state==P2_JUMP_FORWARD&&private_words) {
        fprintf(stderr,"BTJ_FIXTURE_PASS stage=60 tick=%u actual_native_actor=1 restore=1\nBTJ_FIXTURE_COMPLETE\n",tick);
    } else fprintf(stderr,"BTJ_FIXTURE_FAIL stage=60 reason=original native context probe incomplete\n");
#endif
}

#undef CTX_ROOT
#undef CTX_TABLE
#undef CTX_GP
#undef CTX_CP
#undef CTX_RW
#undef CTX_RH
#undef CTX_RB
#undef CTX_WW
#undef CTX_WH
#undef CTX_WB
