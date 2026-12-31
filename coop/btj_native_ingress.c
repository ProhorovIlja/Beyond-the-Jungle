/* Native Pitfall Level 01 actor ingress qualification.
 * This is compiled into the experimental kit, not a standalone simulation.
 * The canonical P2 row is reserved in pinned PSXRecomp's netplay publisher.
 * Online: deterministic isolated second-body construction and input state;
 * no movement, world registration or render pass yet. Offline opt-in remains.
 */
#include "cpu_state.h"
#include "mod_plugins.h"
#include "mod_netplay.h"
#include "psx_netplay.h"
#include "psx_sha256.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ID "btj.coop.ingress"
#define GP 0x8007c0ccu
#define ROOT_SLOT 0x8007c8c0u
#define OBJECT_CTOR 0x80053cf8u
#define ACTOR_UPDATE 0x8002acc0u
#define POSE_APPLY 0x80053fb0u
#define P1_TABLE 0x800c6874u
#define BODY_PARTS 15u
#define NODE_BYTES 0x4cu
#define INIT_CALL 0x8001f17cu
#define UPDATE_CALL 0x80021a98u

/* Derived SHA256 identities of 32-byte reviewed code ranges. No game code
 * bytes copied. Multiple anchors prevent misinterpreting shared addresses
 * when another overlay replaces the first level. */
static const char ctor_sha[] = "f55ed601b40c8eabfc0711ded6f2d11994e4e6de5f4aef9844c6544bbe7f56ef";
static const char update_sha[] = "bc5a23b12f14cf28369a387fb47f8a9760625b5fa7d14e0b5eb5c99bf2a0f042";
static const char init_sha[] = "e04a28640a0d6fe42d4ad59cee8ab17fa379bc2553520f1ab36bea982c7f30de";
static const char pose_sha[] = "f160dd2e60431f843adfcad758a766e3bd5586d4cdafe5a6eb09d70f23913c10";
static const char pose_init_sha[] = "ac061ffc18ddbc0239da0747e7f1e83c5ea47bda9db7d3ad87ef253654ce3264";
/* Guest arena layout: root/cursor/count [0,12), table [16,76),
 * input descriptor [80,92), native objects at +128. Host values are
 * deterministic local mirrors, never native host pointers. */
#define ARENA_BYTES 4096u
#define P2_HELD 80u
#define P2_PRESSED 84u
#define P2_TICK 88u
static uint32_t private_storage, private_table, private_heap, private_end;
static uint32_t generation, ctor_tick;
static int ctor_attempted, pose_attempted, ctor_failed;
static void reset_session(void) {
    private_storage=private_table=private_heap=private_end=0;
    generation=0;ctor_tick=UINT32_MAX;ctor_attempted=pose_attempted=ctor_failed=0;
}
static uint32_t digest_word(uint32_t hash,uint32_t word) {
    for(unsigned i=0;i<4;++i){hash^=(uint8_t)(word>>(8u*i));hash*=16777619u;}
    return hash;
}
static uint32_t actor_digest(void) {
    /* Framework invokes this on the emulation thread. The byte stream is
     * defined guest storage only; no clock, native pointers or padding. */
    if(!ctor_attempted && !generation) return 0;
    uint32_t h=2166136261u;
    h=digest_word(h,generation);h=digest_word(h,(uint32_t)ctor_failed);
    h=digest_word(h,ctor_tick);h=digest_word(h,(uint32_t)(private_table!=0));
    if(private_storage) for(unsigned i=0;i<ARENA_BYTES;++i) {
        h^=psx_mod_read_byte(private_storage+i);h*=16777619u;
    }
    return h;
}
static const char call_sha[] = "592388f71742789ca3bc7648d77b383c6c1d700e33952c7ed7629c6cec5df650";
static int identity(uint32_t addr, const char *sha) {
    uint8_t bytes[32], digest[32];
    static const char hex[] = "0123456789abcdef";
    for (unsigned i=0;i<32;++i) bytes[i] = psx_mod_read_byte(addr+i);
    psx_sha256_compute(bytes,sizeof bytes,digest);
    for (unsigned i=0;i<32;++i)
        if (sha[2*i]!=hex[digest[i]>>4] || sha[2*i+1]!=hex[digest[i]&15]) return 0;
    return 1;
}
static int ram(uint32_t address, unsigned bytes) {
    return bytes && bytes<=0x200000u && !(address&3u) &&
           address>=0x80000000u && address<=0x80200000u-bytes;
}
static int trace(void) {
    const char *e=getenv("BTJ_COOP_INPUT_TRACE");
    return e && e[0]=='1' && e[1]=='\0';
}
static int guard(CPUState *cpu, uint32_t address, uint32_t expected,
                 const char *sha, uint32_t context, const char *context_sha) {
    return cpu && (address&0x1fffffffu)==(expected&0x1fffffffu) &&
           cpu->gpr[28]==GP && identity(expected,sha) && identity(context,context_sha);
}
/* Shared v3 profile: both peers construct at the same exact Level 01 edge.
 * Ordinary offline play is untouched; the explicit offline test still works.
 * Isolated body only, no registration in the world's original tables.
 * Allocator words and fifth argument are restored after ordinary return. */
static void try_private_constructor(CPUState *cpu, uint32_t source,
                                    uint32_t caller_sp) {
    const int online=psx_netplay_active();
    const char *opt=getenv("BTJ_COOP_ALLOCATE_P2");
    const uint32_t tick=online?psx_netplay_sim_tick():UINT32_MAX;
    if(!online && (!opt || strcmp(opt,"1"))) return;
    if(ctor_attempted && (!online || ctor_tick==tick)) return;
    if (!ram(source,1132u) || !ram(caller_sp,20u)) return;
    /* Exact original HARRY.PFT identity, not a copied asset. */
    uint8_t bytes[1132], digest[32];
    static const char sha[]="6069dd78b85a41a87ad458e5ae7c08ca92e599de4551797a2e32e979c8de98d5";
    static const char hex[]="0123456789abcdef";
    for(unsigned i=0;i<sizeof bytes;++i) bytes[i]=psx_mod_read_byte(source+i);
    psx_sha256_compute(bytes,sizeof bytes,digest);
    for(unsigned i=0;i<32;++i)
        if(sha[2*i]!=hex[digest[i]>>4] || sha[2*i+1]!=hex[digest[i]&15]) {
            psx_mod_counter_add("btj.ingress.p2_template_reject",1); return;
        }
    /* 4 KiB descriptor+arena allocation: native constructor's measured
     * static requests for this exact template total 1424 bytes; its legacy
     * twenty-word clears require 80 bytes of extra headroom. The separate
     * root slot, cursor, table and count are before the object heap. */
    const uint32_t ra=cpu->gpr[31];
    /* Called only on the exact original player-constructor edge, whose return
     * address is the instruction following the JAL delay slot. */
    if(ra!=0x8001f1b0u) {
        psx_mod_counter_add("btj.ingress.p2_return_reject",1);return;
    }
    ctor_attempted=1;ctor_tick=tick;ctor_failed=1;
    private_table=private_heap=private_end=0;pose_attempted=0;
    if(!private_storage) {
        const uint32_t candidate=psx_mod_alloc_guest_memory(ARENA_BYTES,16);
        if(candidate<0x9f000000u || candidate>0x9f100000u-ARENA_BYTES || (candidate&15u)) {
            psx_mod_counter_add("btj.ingress.p2_arena_reject",1);return;
        }
        private_storage=candidate;
    }
    const uint32_t storage=private_storage;
    /* A later guarded construction edge reuses this session's arena rather
     * than growing the heap. Reset host mirrors when the framework resets
     * the session's Expansion-1 storage. */
    for(unsigned i=0;i<ARENA_BYTES;i+=4u) psx_mod_write_word(storage+i,0);
    psx_mod_write_word(storage+P2_TICK,UINT32_MAX);
    const uint32_t root_slot=storage, cursor=storage+4u, count=storage+8u;
    const uint32_t table=storage+16u, heap=storage+128u;
    const uint32_t old_base=psx_mod_read_word(GP);
    const uint32_t old_cursor=psx_mod_read_word(GP+4u);
    const uint32_t old_arg=psx_mod_read_word(caller_sp+16u);
    const uint32_t original_root=psx_mod_read_word(ROOT_SLOT);
    psx_mod_write_word(cursor,source);
    psx_mod_write_word(GP,heap);
    psx_mod_write_word(GP+4u,heap);
    psx_mod_write_word(caller_sp+16u,count);
    int charged=0;
    const uint32_t result=psx_mod_call_guest_uncharged(cpu,OBJECT_CTOR,ra,
                       root_slot,cursor,table,0,200000u,&charged);
    const uint32_t end=psx_mod_read_word(GP+4u);
    /* Restore the original native allocator and caller before any validation.
     * Synchronous, using the existing runtime call API. The profile forbids
     * rollback/savestates; abnormal guest escape remains a test failure. */
    psx_mod_write_word(GP,old_base);
    psx_mod_write_word(GP+4u,old_cursor);
    psx_mod_write_word(caller_sp+16u,old_arg);
    const uint32_t root=psx_mod_read_word(root_slot);
    unsigned valid=result && end==heap+1424u && psx_mod_read_word(count)==15u &&
        root==psx_mod_read_word(table) && root>=heap && root<=end-0x4cu &&
        psx_mod_read_word(ROOT_SLOT)==original_root && root!=original_root;
    for(unsigned i=0;valid && i<15;++i) {
        const uint32_t node=psx_mod_read_word(table+4u*i);
        if(node<heap || node>end-0x4cu || (node&3u) ||
           (psx_mod_read_word(node)&0xffffu)!=i) {valid=0;break;}
        for(unsigned j=0;j<i;++j)
            if(node==psx_mod_read_word(table+4u*j))valid=0;
    }
    if(valid){private_table=table;private_heap=heap;private_end=end;++generation;ctor_failed=0;}
    psx_mod_counter_add(valid?"btj.ingress.p2_native_ctor_ok":"btj.ingress.p2_native_ctor_reject",1);
    if(trace()) fprintf(stderr,"BTJ_P2_CTOR valid=%u root=%08x nodes=%u bytes=%u charged=%d\n",
                  valid,root,(unsigned)psx_mod_read_word(count),
                  end>=heap?(unsigned)(end-heap):0u,charged);
}

static void ctor_entry(CPUState *cpu, uint32_t address) {
    if (!cpu || cpu->gpr[4]!=ROOT_SLOT) return; /* only original player's destination */
    if (!guard(cpu,address,OBJECT_CTOR,ctor_sha,INIT_CALL,init_sha)) {
        psx_mod_counter_add("btj.ingress.ctor_guard_reject",1); return;
    }
    const uint32_t template_ref=cpu->gpr[5], table=cpu->gpr[6], sp=cpu->gpr[29];
    if (!ram(template_ref,4) || table!=P1_TABLE || !ram(table,BODY_PARTS*4u) || !ram(sp,20)) {
        psx_mod_counter_add("btj.ingress.ctor_pointer_reject",1);return;
    }
    const uint32_t src=psx_mod_read_word(template_ref);
    const uint32_t count_ref=psx_mod_read_word(sp+16);
    if (!ram(src,0x44) || count_ref!=0x8007c2b4u || !ram(count_ref,4)) {
        psx_mod_counter_add("btj.ingress.ctor_template_reject",1);return;
    }
    const uint32_t index=psx_mod_read_word(src)&0xffffu;
    const uint32_t children=psx_mod_read_word(src+0x30);
    psx_mod_counter_add("btj.ingress.harry_constructor",1);
    /* The original P1 constructor still runs after the private call. */
    if (trace())
        fprintf(stderr,"BTJ_ACTOR_CTOR template=%08x index=%u child_count=%u table=%08x count_ref=%08x count=%u\n",
                src,(unsigned)index,(unsigned)children,table,count_ref,
                (unsigned)psx_mod_read_word(count_ref));
    try_private_constructor(cpu,src,sp);
}
/* The original animation routine takes an explicit table of object parts.
 * Its initial Level 01 call has a zero fourth argument (relative pose).
 * Exercise exactly that one call, with the original immutable frame and
 * the private table. Not an actor simulation, controller, or render pass.
 * Refuse all online calls, non-initialization sites and uncertain pointers. */
static int body_snapshot(uint32_t table, int second, uint8_t *out) {
    uint32_t nodes[BODY_PARTS];
    for(unsigned i=0;i<BODY_PARTS;++i) {
        const uint32_t node=psx_mod_read_word(table+4u*i);
        if(second ? ((node&3u)||node<private_heap||node>private_end-NODE_BYTES) :
                    !ram(node,NODE_BYTES)) return 0;
        if ((psx_mod_read_word(node)&0xffffu)!=i) return 0;
        for(unsigned j=0;j<i;++j) if(node==nodes[j]) return 0;
        nodes[i]=node;
        for(unsigned j=0;j<NODE_BYTES;++j)
            out[i*NODE_BYTES+j]=psx_mod_read_byte(node+j);
    }
    return 1;
}
static void pose_entry(CPUState *cpu, uint32_t address) {
    const char *opt=getenv("BTJ_COOP_ALLOCATE_P2");
    if (pose_attempted || !private_table || psx_netplay_active() || !opt || strcmp(opt,"1")) return;
    if(!cpu || cpu->gpr[4]!=P1_TABLE || cpu->gpr[7]!=0u ||
       cpu->gpr[31]!=0x8001f5ecu ||
       !guard(cpu,address,POSE_APPLY,pose_sha,0x8001f5d4u,pose_init_sha)) return;
    const uint32_t frame=cpu->gpr[5];
    if(!ram(frame,8u)) return;
    const uint32_t n=psx_mod_read_word(frame), records=psx_mod_read_word(frame+4u);
    if(!n || n>64u || !ram(records,8u*n)) {
        psx_mod_counter_add("btj.ingress.p2_pose_frame_reject",1); return;
    }
    for(unsigned i=0;i<n;++i) {
        const uint32_t index=(psx_mod_read_word(records+8u*i+4u)>>16)&0x7fffu;
        if(index>=BODY_PARTS) {
            psx_mod_counter_add("btj.ingress.p2_pose_index_reject",1);return;
        }
    }
    uint8_t p1_before[BODY_PARTS*NODE_BYTES],p2_before[BODY_PARTS*NODE_BYTES];
    uint8_t p1_after[BODY_PARTS*NODE_BYTES],p2_after[BODY_PARTS*NODE_BYTES];
    if(psx_mod_read_word(P1_TABLE)!=psx_mod_read_word(ROOT_SLOT) ||
       !body_snapshot(P1_TABLE,0,p1_before)||!body_snapshot(private_table,1,p2_before)) {
        psx_mod_counter_add("btj.ingress.p2_pose_pointer_reject",1);return;
    }
    pose_attempted=1;
    int charged=0;
    (void)psx_mod_call_guest_uncharged(cpu,POSE_APPLY,cpu->gpr[31],
                            private_table,frame,cpu->gpr[6],0,200000u,&charged);
    const int intact=body_snapshot(P1_TABLE,0,p1_after) &&
                     body_snapshot(private_table,1,p2_after) &&
                     !memcmp(p1_before,p1_after,sizeof p1_before);
    const int changed=intact && memcmp(p2_before,p2_after,sizeof p2_before)!=0;
    psx_mod_counter_add(intact?"btj.ingress.p2_pose_isolated":"btj.ingress.p2_pose_reject",1);
    if(changed) psx_mod_counter_add("btj.ingress.p2_pose_changed",1);
    if(trace()) fprintf(stderr,"BTJ_P2_POSE isolated=%d changed=%d records=%u charged=%d\n",
                         intact,changed,(unsigned)n,charged);
}

static void update_entry(CPUState *cpu, uint32_t address) {
    if (!guard(cpu,address,ACTOR_UPDATE,update_sha,UPDATE_CALL,call_sha)) {
        psx_mod_counter_add("btj.ingress.update_guard_reject",1);return;
    }
    const uint32_t object=psx_mod_read_word(ROOT_SLOT);
    if (!ram(object,0x4c)) {
        psx_mod_counter_add("btj.ingress.update_pointer_reject",1); return;
    }
    const uint32_t position_x=psx_mod_read_word(object+0x18);
    const uint32_t position_z=psx_mod_read_word(object+0x20);
    const uint32_t animation=psx_mod_read_word(GP+0x1d0);
    const uint32_t frame=psx_mod_read_word(GP+0x1cc);
    psx_mod_counter_add("btj.ingress.harry_update",1);
    PsxNetPad second;
    if (psx_netplay_actor_pad_for_port(1,&second)) {
        /* Actual canonical input is available here for the eventual P2 actor
         * update. Do not feed it into the original P1 globals or old debug pad. */
        psx_mod_counter_add("btj.ingress.p2_actor_row",1);
        if (second.buttons!=0xffffu) psx_mod_counter_add("btj.ingress.p2_actor_pressed",1);
        if(private_table && psx_netplay_active()) {
            const uint32_t tick=psx_netplay_sim_tick();
            const uint32_t last=psx_mod_read_word(private_storage+P2_TICK);
            if(last!=tick) {
                const uint32_t old=psx_mod_read_word(private_storage+P2_HELD);
                const uint32_t held=(uint32_t)(~second.buttons)&0xffffu;
                const uint32_t pressed=held&~old;
                psx_mod_write_word(private_storage+P2_HELD,held);
                psx_mod_write_word(private_storage+P2_PRESSED,pressed);
                psx_mod_write_word(private_storage+P2_TICK,tick);
                if(trace() && (old!=held || last==UINT32_MAX))
                    fprintf(stderr,"BTJ_P2_ACTOR_INPUT tick=%u held=%04x pressed=%04x root=%08x\n",
                            (unsigned)tick,(unsigned)held,(unsigned)pressed,
                            psx_mod_read_word(private_storage));
            }
        }
    }
    /* Bounded diagnostic samples, not simulation state. */
    static unsigned samples;
    if (trace() && samples<8) {
        ++samples;
        fprintf(stderr,"BTJ_ACTOR_UPDATE root=%08x x=%08x z=%08x state=%u frame=%u\n",
                object,position_x,position_z,(unsigned)animation,(unsigned)frame);
    }
}
static void activate(void) { psx_mod_counter_add("btj.ingress.profile_active",1); }

PSX_MOD_CONSTRUCTOR(btj_register_native_ingress) {
    /* Fail visibly if registration is rejected, do not silently advertise a
     * playable co-op build. This is a private experimental compatibility ID. */
    static const PSXModNetplayProfile profile = {
        .plugin_id=ID, .compatibility_id="btj-native-coop-actor-v3",
        .rollback_supported=0, .savestates_supported=0,
        .skip_bios_intro=1, .fixed_aspect_mask=1u, .state_digest=actor_digest,
        .min_players=2, .max_players=2
    };
    if (!psx_mod_register_activation_plugin(ID,activate) ||
        !psx_mod_register_session_reset_plugin(ID,reset_session) ||
        !psx_game_register_netplay_function_entry(OBJECT_CTOR,ctor_entry) ||
        !psx_game_register_netplay_function_entry(ACTOR_UPDATE,update_entry) ||
        !psx_game_register_netplay_function_entry(POSE_APPLY,pose_entry) ||
        !psx_mod_register_netplay_profile(&profile)) {
        fprintf(stderr,"BTJ ingress registration failed\n");
        abort();
    }
}
