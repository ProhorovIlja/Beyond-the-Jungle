#ifndef BTJ_NATIVE_SNAPSHOT_H
#define BTJ_NATIVE_SNAPSHOT_H

/* Included after the ingress state declarations and original local-view
 * callbacks. This is opt-in; the reservation helper keeps the allocated layout fixed.
 * No private game bytes are duplicated: BS_SEC_MODMEM owns those bytes. */
#include "mod_snapshot.h"
#include "pst_wire.h"
#include "dirty_ram_interp.h"
#include "psx_cycle_freeze.h"

#define BTJ_SNAPSHOT_SCHEMA 3u
#define BTJ_SNAPSHOT_WORDS 14u
#define BTJ_SNAPSHOT_BYTES (BTJ_SNAPSHOT_WORDS * 4u)
_Static_assert(GPU_BLOCKS == 3u, "update snapshot wire schema for new block count");

typedef struct {
    uint32_t storage, table, heap, end, generation, ctor_tick;
    uint32_t gpu_storage, draw_tick, ctor_attempted, pose_attempted, ctor_failed;
    uint32_t gpu_used[GPU_BLOCKS];
} BTJHostSnapshot;

static BTJHostSnapshot btj_snapshot_live(void) {
    BTJHostSnapshot v = {
        private_storage, private_table, private_heap, private_end, generation, ctor_tick,
        gpu_storage, draw_tick, (uint32_t)ctor_attempted, (uint32_t)pose_attempted,
        (uint32_t)ctor_failed, {0}
    };
    for (unsigned i=0; i<GPU_BLOCKS; ++i) v.gpu_used[i]=gpu_used[i];
    return v;
}

/* Validate against session-owned reserved bases, not the current actor
 * pointer or an arbitrary aperture address. A fully constructed snapshot
 * can now be validated from a fresh, reserved-but-unconstructed session.
 * The runtime separately checks the actual MODMEM lengths and contents. */
static int btj_snapshot_shape(const BTJHostSnapshot *v) {
    if (!btj_snapshot_reservations_valid()) return 0;
    if (!v->storage) {
        if (v->table || v->heap || v->end || v->generation ||
            v->ctor_tick!=UINT32_MAX || v->ctor_attempted || v->pose_attempted ||
            v->ctor_failed || v->gpu_storage) return 0;
    } else if (v->storage!=btj_snapshot_reserved_actor ||
        v->table!=v->storage+16u || v->heap!=v->storage+128u ||
        (
#ifdef BTJ_COOP_TEST_BOSS_HANDOFF
        v->end!=v->heap+1408u &&
#endif
        v->end!=v->heap+1424u) || v->end>v->storage+ARENA_BYTES ||
        !v->generation || v->ctor_attempted!=1u || v->ctor_failed ||
        v->pose_attempted>1u) return 0;
    if (v->gpu_storage && v->gpu_storage!=btj_snapshot_reserved_gpu) return 0;
    if (!v->gpu_storage && v->draw_tick!=UINT32_MAX) return 0;
    for (unsigned i=0;i<GPU_BLOCKS;++i)
        if (v->gpu_used[i]>GPU_BLOCK || (v->gpu_used[i]&3u) ||
            ((!v->gpu_storage || v->draw_tick==UINT32_MAX) && v->gpu_used[i])) return 0;
    return 1;
}

static int btj_snapshot_ready(void) {
    uint32_t lo=0,hi=0;
    dirty_ram_span_get(&lo,&hi);
    if (native_projection_probe_active || psx_mod_local_view_scope() ||
        g_psx_render_pass_active || lo || hi || !btj_snapshot_reservations_valid())
        return 0;
#ifdef BTJ_COOP_EXPERIMENTAL_CAMPAIGN
    if(campaign_enemy_projection_active)return 0;
    /* A native item pass may be between original state consumption and
     * the shared-grant mirror. Never save that partially completed frame. */
    if(private_storage&&psx_mod_read_word(private_storage+P2_CAMPAIGN_LEVEL)>1u&&
       psx_mod_read_word(private_storage+NP_COMPLETE)==1u&&
       psx_mod_read_word(private_storage+P2_PICKUP_BEGIN_TICK)==psx_netplay_sim_tick()&&
       psx_mod_read_word(private_storage+P2_PICKUP_END_TICK)!=psx_netplay_sim_tick()){
#if defined(BTJ_COOP_TEST_ROLLBACK) || defined(BTJ_COOP_CAMPAIGN_UNIFIED)
        if(!campaign_pickup_snapshot_safe()){
            if(trace())fprintf(stderr,"BTJ_ROLLBACK_SNAPSHOT_WAIT tick=%u reason=pickup-in-progress\n",psx_netplay_sim_tick());
            return 0;
        }
#else
        return 0;
#endif
    }
#endif
    /* The runtime calls ready for both save and load. A constructed-but-failed
     * live actor is not safe to SAVE, but can load an earlier good image at a
     * safe boundary. Check live address ownership before the only guest read. */
    return !private_storage || (private_storage==btj_snapshot_reserved_actor &&
           psx_mod_read_word(private_storage+P2_REMOTE_ACTIVE)==0u);
}

static uint32_t btj_snapshot_bytes(void) { return BTJ_SNAPSHOT_BYTES; }

static int btj_snapshot_write(uint8_t *out, uint32_t len) {
    if (!out || len!=BTJ_SNAPSHOT_BYTES || !btj_snapshot_ready()) return 0;
    const BTJHostSnapshot v=btj_snapshot_live();
    if(!btj_snapshot_shape(&v)) return 0;
    const uint32_t words[BTJ_SNAPSHOT_WORDS]= {
        v.storage,v.table,v.heap,v.end,v.generation,v.ctor_tick,
        v.gpu_storage,v.draw_tick,v.ctor_attempted,v.pose_attempted,v.ctor_failed,
        v.gpu_used[0],v.gpu_used[1],v.gpu_used[2]
    };
    PstW w; pst_w_init(&w,out,len);
    for (unsigned i=0;i<BTJ_SNAPSHOT_WORDS;++i)
        if (!pst_w_u32(&w,words[i])) return 0;
#if defined(BTJ_COOP_TEST_ROLLBACK) || defined(BTJ_COOP_CAMPAIGN_UNIFIED)
    if(trace()&&w.written==len)fprintf(stderr,"BTJ_ROLLBACK_SNAPSHOT_WRITTEN tick=%u level=%u generation=%u bytes=%u\n",psx_netplay_sim_tick(),private_storage?psx_mod_read_word(private_storage+P2_CAMPAIGN_LEVEL):0,generation,len);
#endif
    return w.written==len;
}

/* Only decode to a temporary. Never mutate the live actor during validation. */
static int btj_snapshot_decode(const uint8_t *data,uint32_t len,BTJHostSnapshot *out) {
    if (!data || !out || len!=BTJ_SNAPSHOT_BYTES) return 0;
    uint32_t words[BTJ_SNAPSHOT_WORDS];
    PstR r; pst_r_init(&r,data,len);
    for (unsigned i=0;i<BTJ_SNAPSHOT_WORDS;++i)
        if (!pst_r_u32(&r,&words[i])) return 0;
    if (r.p!=r.end) return 0;
    *out=(BTJHostSnapshot){
        words[0],words[1],words[2],words[3],words[4],words[5],
        words[6],words[7],words[8],words[9],words[10],
        {words[11],words[12],words[13]}
    };
    return 1;
}

static int btj_snapshot_validate(const uint8_t *data,uint32_t len) {
    BTJHostSnapshot v;
    return btj_snapshot_decode(data,len,&v) && btj_snapshot_shape(&v);
}

/* Restore only canonical host mirrors. This is shared by persistent loading
 * and the ephemeral local-render checkpoint; neither path allocates. */
static void btj_snapshot_apply_host(const BTJHostSnapshot *v) {
#ifdef BTJ_COOP_NATIVE_INTEGRATED
    native_camera_local_target=0u;
#endif
    private_storage=v->storage;private_table=v->table;private_heap=v->heap;private_end=v->end;
    generation=v->generation;ctor_tick=v->ctor_tick;gpu_storage=v->gpu_storage;draw_tick=v->draw_tick;
    ctor_attempted=(int)v->ctor_attempted;pose_attempted=(int)v->pose_attempted;ctor_failed=(int)v->ctor_failed;
    for (unsigned i=0;i<GPU_BLOCKS;++i) gpu_used[i]=v->gpu_used[i];
}

static int btj_snapshot_host_equal(const BTJHostSnapshot *a,const BTJHostSnapshot *b) {
    if(a->storage!=b->storage||a->table!=b->table||a->heap!=b->heap||a->end!=b->end||
       a->generation!=b->generation||a->ctor_tick!=b->ctor_tick||
       a->gpu_storage!=b->gpu_storage||a->draw_tick!=b->draw_tick||
       a->ctor_attempted!=b->ctor_attempted||a->pose_attempted!=b->pose_attempted||
       a->ctor_failed!=b->ctor_failed)return 0;
    for(unsigned i=0;i<GPU_BLOCKS;++i)if(a->gpu_used[i]!=b->gpu_used[i])return 0;
    return 1;
}

/* The upstream render checkpoint restores devices, guest CPU/RAM and mod
 * arena journals, not arbitrary title C statics. Retain the same canonical
 * host fields on the caller's stack. No snapshot file/cache invalidation or
 * guest writes in this guard. Called before render commit on normal exit and
 * again after runtime restore (also reached on render watchdog longjmp). */
typedef struct {
    BTJHostSnapshot host;
    unsigned projection;
} BTJViewHostCheckpoint;

static BTJViewHostCheckpoint btj_snapshot_view_begin(void) {
    return (BTJViewHostCheckpoint){btj_snapshot_live(),native_projection_probe_active};
}

static int btj_snapshot_view_finish(const BTJViewHostCheckpoint *saved) {
    const BTJHostSnapshot now=btj_snapshot_live();
    if(btj_snapshot_host_equal(&saved->host,&now) &&
       saved->projection==native_projection_probe_active)return 1;
    btj_snapshot_apply_host(&saved->host);
    native_projection_probe_active=saved->projection;
    return 0;
}

/* Runtime guarantees a prevalidated unchanged payload. Apply host mirrors
 * only, with no allocation or guest call. Presentation-local diagnostics
 * and pose cache must not enter the shared wire image. */
static void btj_snapshot_read(const uint8_t *data,uint32_t len) {
    BTJHostSnapshot v;
    if (!btj_snapshot_decode(data,len,&v)) abort();
    btj_snapshot_apply_host(&v);
#if defined(BTJ_COOP_TEST_ROLLBACK) || defined(BTJ_COOP_CAMPAIGN_UNIFIED)
    if(trace())fprintf(stderr,"BTJ_ROLLBACK_SNAPSHOT_RESTORED tick=%u level=%u generation=%u bytes=%u\n",psx_netplay_sim_tick(),private_storage?psx_mod_read_word(private_storage+P2_CAMPAIGN_LEVEL):0,generation,len);
#endif
    draw_probe_logged=draw_model_reason=draw_model_node=pickup_end_samples=0;
    local_view_attempts=local_view_commits=0;local_view_last_tick=UINT32_MAX;
    memset(enemy_view_cache,0,sizeof enemy_view_cache);
}

static int btj_register_snapshot_provider(void) {
    static const PSXModSnapshotProvider provider={
        .version=BTJ_SNAPSHOT_SCHEMA,.bytes=btj_snapshot_bytes,
        .write=btj_snapshot_write,.validate=btj_snapshot_validate,
        .read=btj_snapshot_read,.ready=btj_snapshot_ready
    };
    return psx_mod_register_snapshot_provider(ID,&provider);
}
#endif
