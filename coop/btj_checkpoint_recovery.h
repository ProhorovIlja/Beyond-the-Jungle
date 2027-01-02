#ifndef BTJ_CHECKPOINT_RECOVERY_H
#define BTJ_CHECKPOINT_RECOVERY_H
/* Host-only bridge to PSXRecomp's existing coordinated SAVE/LOAD.
 * Included by psx_netplay.c after the stock state and transfer helpers.
 * No disk format, actor data, network messages, or game progression logic here. */
static struct {
    char room[PSX_LOBBY_ID_LEN];
    int enabled, slot, pending, saving, valid, armed, resume, loading;
    uint32_t size, crc;
} btj_cp;

static const char *btj_cp_room(void)
{
    const PsxLobbyJoinInfo *j = psx_lobby_join_info();
    if (!psx_lobby_connected() || !psx_lobby_in_lobby() ||
        !psx_lobby_is_host() || !j || !j->lobby_id[0]) return NULL;
    return j->lobby_id;
}

static int btj_cp_slot(void)
{
    const char *v = getenv("BTJ_COOP_CHECKPOINT_SLOT");
    int n = 0;
    if (!v || !*v) return -1;
    for (; *v; ++v) {
        if (*v < '0' || *v > '9' || n >= SAVESTATE_SLOTS) return -1;
        n = n * 10 + (*v - '0');
    }
    return n < SAVESTATE_SLOTS ? n : -1;
}

static int btj_cp_file(uint32_t *size, uint32_t *crc)
{
    char reason[192];
    return savestate_slot_compatible(btj_cp.slot, reason, sizeof(reason)) &&
           np_slot_crc(btj_cp.slot, size, crc) && *size != 0;
}

static int btj_cp_same_file(void)
{
    uint32_t size, crc;
    return btj_cp.valid && btj_cp_file(&size, &crc) &&
           size == btj_cp.size && crc == btj_cp.crc;
}

static void btj_cp_begin(void)
{
    int slot = btj_cp_slot();
    const char *room = btj_cp_room();
    int resume = btj_cp.armed && room && !strcmp(room, btj_cp.room) &&
                 slot == btj_cp.slot;
    if (!resume) memset(&btj_cp, 0, sizeof(btj_cp));
    if (slot < 0 || !room || strlen(room) >= sizeof(btj_cp.room) ||
        g_np.local_slot != 0 || g_np.rollback) {
        memset(&btj_cp, 0, sizeof(btj_cp));
        return;
    }
    memcpy(btj_cp.room, room, strlen(room) + 1);
    btj_cp.enabled = 1;
    btj_cp.slot = slot;
    btj_cp.armed = 0;
    btj_cp.resume = resume;
    btj_cp.pending = btj_cp.saving = btj_cp.loading = 0;
    printf("btj: co-op checkpoint slot=%d resume=%d\n", slot, resume);
}

static void btj_cp_end(void)
{
    if (!btj_cp.armed) memset(&btj_cp, 0, sizeof(btj_cp));
    else {
        btj_cp.enabled = 0;
        btj_cp.pending = btj_cp.saving = btj_cp.loading = btj_cp.resume = 0;
    }
}

static void btj_cp_disconnected(void)
{
    const char *room = btj_cp_room();
    if (btj_cp.enabled && room && !strcmp(room, btj_cp.room) &&
        btj_cp_same_file()) {
        btj_cp.armed = 1;
        printf("btj: co-op checkpoint recovery armed slot=%d\n", btj_cp.slot);
    }
}

void btj_netplay_checkpoint_event(void)
{
    if (btj_cp.enabled && !btj_cp.resume && !btj_cp.loading)
        btj_cp.pending = 1;
}

static void btj_cp_save_complete(void)
{
    if (!btj_cp.enabled || !btj_cp.saving || g_np.local_slot != 0 ||
        g_np.xfer_slot != btj_cp.slot) return;
    btj_cp.saving = 0;
    btj_cp.valid = btj_cp_file(&btj_cp.size, &btj_cp.crc);
    printf("btj: co-op checkpoint slot=%d committed=%d\n", btj_cp.slot, btj_cp.valid);
}

/* 0 only for a failed recovery: use stock soft-return-to-lobby failure gate. */
static int btj_cp_poll(void)
{
    if (!btj_cp.enabled) return 1;
    if (btj_cp.saving && g_np.xfer == NP_XFER_NONE)
        btj_cp.saving = 0; /* no stock completion: failed save */
    if (btj_cp.loading && g_np.xfer == NP_XFER_NONE) {
        btj_cp.loading = 0;
        if (!g_np.load_sync_done) goto failed;
        printf("btj: co-op checkpoint slot=%d restored\n", btj_cp.slot);
    }
    if (np_xfer_busy() || savestate_pending()) return 1;
    if (btj_cp.resume) {
        btj_cp.resume = 0;
        if (!btj_cp_same_file()) goto failed;
        g_np.load_sync_done = 0;
        (void)psx_netplay_request_load(btj_cp.slot);
        if (g_np.xfer != NP_XFER_LOAD_PROBE || g_np.xfer_slot != btj_cp.slot)
            goto failed;
        btj_cp.loading = 1;
    } else if (btj_cp.pending) {
        (void)psx_netplay_request_save(btj_cp.slot);
        if (g_np.xfer == NP_XFER_SAVE_COORD && g_np.xfer_slot == btj_cp.slot) {
            btj_cp.pending = 0;
            btj_cp.saving = 1;
            btj_cp.valid = 0; /* slot may be replaced before transfer finishes */
        }
    }
    return 1;
failed:
    btj_cp.valid = btj_cp.pending = btj_cp.loading = btj_cp.armed = 0;
    g_np.load_apply_failed = 1;
    printf("btj: co-op checkpoint recovery refused: slot=%d\n", btj_cp.slot);
    return 0;
}
#endif
