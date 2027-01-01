#ifndef BTJ_NATIVE_SNAPSHOT_RESERVE_H
#define BTJ_NATIVE_SNAPSHOT_RESERVE_H

/* Session layout, not live actor state. Reserve during the existing host-only
 * activation callback, after PSX_MOD_SESSION_RESOURCES retires the old arenas.
 * Do not publish these as private_storage/gpu_storage until the original
 * lazy constructor/draw edges. This preserves pre-constructor predicates. */
static uint32_t btj_snapshot_reserved_actor,btj_snapshot_reserved_gpu;
static int btj_snapshot_reservation_attempted;

static void btj_snapshot_reset_reservations(void) {
    btj_snapshot_reserved_actor=btj_snapshot_reserved_gpu=0;
    btj_snapshot_reservation_attempted=0;
}

static int btj_snapshot_reservations_valid(void) {
    return btj_snapshot_reserved_actor>=0x9f000000u &&
        btj_snapshot_reserved_actor<=0x9f100000u-ARENA_BYTES &&
        !(btj_snapshot_reserved_actor&15u) &&
        btj_snapshot_reserved_gpu>=GPU_BASE_MIN &&
        btj_snapshot_reserved_gpu<=GPU_BASE_END-GPU_BLOCK*GPU_BLOCKS &&
        !(btj_snapshot_reserved_gpu&15u);
}

static int btj_snapshot_reserve_session(void) {
    if (btj_snapshot_reservation_attempted)
        return btj_snapshot_reservations_valid();
    btj_snapshot_reservation_attempted=1;
    const uint32_t actor=psx_mod_alloc_guest_memory(ARENA_BYTES,16u);
    if(actor<0x9f000000u || actor>0x9f100000u-ARENA_BYTES || (actor&15u))
        return 0;
    const uint32_t gpu=psx_mod_alloc_gpu_dma_memory(GPU_BLOCK*GPU_BLOCKS,16u);
    if(gpu<GPU_BASE_MIN || gpu>GPU_BASE_END-GPU_BLOCK*GPU_BLOCKS || (gpu&15u))
        return 0;
    /* Publish both or neither. No retry/fallback allocation within a session
     * after a partial failure: activation fails visibly before gameplay. */
    btj_snapshot_reserved_actor=actor;
    btj_snapshot_reserved_gpu=gpu;
    return 1;
}

static uint32_t btj_snapshot_actor_arena(void) {
    return btj_snapshot_reservations_valid()?btj_snapshot_reserved_actor:0u;
}

static uint32_t btj_snapshot_gpu_arena(void) {
    return btj_snapshot_reservations_valid()?btj_snapshot_reserved_gpu:0u;
}
#endif
