#ifndef BTJ_CHECKPOINT_RECOVERY_H
#define BTJ_CHECKPOINT_RECOVERY_H
/* Host-only bridge to PSXRecomp's existing coordinated SAVE/LOAD.
 * No disk format, actor data, network messages, or game progression logic here. */
static struct {
    char room[PSX_LOBBY_ID_LEN];
    char guest_account[PSX_LOBBY_ID_LEN];
    int guest_known;
    int enabled, slot, alternate, committed_slot, write_slot;
    int pending, saving, valid, armed, resume, loading, issuing_load;
    uint32_t size, crc;
} btj_cp;
/* An explicit startup selection is consumed only once in this process. */
static int btj_cp_startup_consumed;

static const char *btj_cp_room(void)
{
    const PsxLobbyJoinInfo *j = psx_lobby_join_info();
    if (!psx_lobby_connected() || !psx_lobby_in_lobby() ||
        !psx_lobby_is_host() || !j || !j->lobby_id[0]) return NULL;
    return j->lobby_id;
}

/* Use server-stamped member account, never the display name or ephemeral
 * connection ID. Empty account is an anonymous seat, not authenticated. */
static int btj_cp_guest(char out[PSX_LOBBY_ID_LEN])
{
    int count=0;
    out[0]=0;
    for(int i=0;i<psx_lobby_member_count();++i) {
        PsxLobbyMember m;
        if(!psx_lobby_member_get(i,&m) || m.is_spectator || m.slot!=1) continue;
        if(!m.player_id[0] || ++count!=1) return 0;
        snprintf(out,PSX_LOBBY_ID_LEN,"%s",m.account);
    }
    return count==1;
}

static int btj_cp_parse_slot(const char *v)
{
    int n = 0;
    if (!v || !*v) return -1;
    for (; *v; ++v) {
        if (*v < '0' || *v > '9' || n >= SAVESTATE_SLOTS) return -1;
        n = n * 10 + (*v - '0');
    }
    return n < SAVESTATE_SLOTS ? n : -1;
}
static int btj_cp_slot(void) { return btj_cp_parse_slot(getenv("BTJ_COOP_CHECKPOINT_SLOT")); }

static int btj_cp_file(int slot, uint32_t *size, uint32_t *crc)
{
    char reason[192];
    return slot >= 0 && savestate_slot_compatible(slot, reason, sizeof(reason)) &&
           np_slot_crc(slot, size, crc) && *size != 0;
}

static int btj_cp_same_file(void)
{
    uint32_t size, crc;
    return btj_cp.valid && btj_cp_file(btj_cp.committed_slot, &size, &crc) &&
           size == btj_cp.size && crc == btj_cp.crc;
}

static void btj_cp_begin(void)
{
    int slot = btj_cp_slot();
    const char *alt_value = getenv("BTJ_COOP_CHECKPOINT_ALT_SLOT");
    int alt = btj_cp_parse_slot(alt_value);
    const char *room = btj_cp_room();
    char guest[PSX_LOBBY_ID_LEN];
    int known=btj_cp_guest(guest);
    int resume = btj_cp.armed && room && !strcmp(room, btj_cp.room) &&
                 slot == btj_cp.slot && alt == btj_cp.alternate;
    if (resume && (!known || (btj_cp.guest_account[0] &&
                            strcmp(guest,btj_cp.guest_account)))) {
        /* Keep the same-room ticket so the correct player can retry. */
        btj_cp.enabled=0;
        g_np.load_apply_failed=1;
        printf("btj: co-op recovery refused: guest account mismatch or missing seat\n");
        return;
    }
    if (!resume) memset(&btj_cp, 0, sizeof(btj_cp));
    if (slot < 0 || (alt_value && (alt < 0 || alt == slot)) ||
        !room || strlen(room) >= sizeof(btj_cp.room) ||
        g_np.local_slot != 0 || g_np.rollback) {
        memset(&btj_cp, 0, sizeof(btj_cp));
        return;
    }
    memcpy(btj_cp.room, room, strlen(room) + 1);
    btj_cp.enabled = 1;
    btj_cp.guest_known=known;
    if (!resume) snprintf(btj_cp.guest_account,sizeof btj_cp.guest_account,"%s",guest);
    btj_cp.slot = slot;
    btj_cp.alternate = alt;
    btj_cp.armed = 0;
    btj_cp.resume = resume;
    btj_cp.pending = btj_cp.saving = btj_cp.loading = btj_cp.issuing_load = 0;
    if (!btj_cp_startup_consumed) {
        const char *v = getenv("BTJ_COOP_RESUME_SLOT");
        btj_cp_startup_consumed = 1;
        if (v && !resume) {
            int selected = btj_cp_parse_slot(v);
            btj_cp.resume = 1;
            btj_cp.committed_slot = selected;
            btj_cp.valid = selected >= 0 && (selected == slot || selected == alt) &&
                btj_cp_file(selected, &btj_cp.size, &btj_cp.crc);
        }
    }
    printf("btj: co-op checkpoint slot=%d alternate=%d resume=%d\n", slot, alt, btj_cp.resume);
}

static void btj_cp_end(void)
{
    if (!btj_cp.armed) memset(&btj_cp, 0, sizeof(btj_cp));
    else {
        btj_cp.enabled = 0;
        btj_cp.pending = btj_cp.saving = btj_cp.loading = btj_cp.resume = btj_cp.issuing_load = 0;
    }
}

static void btj_cp_disconnected(void)
{
    const char *room = btj_cp_room();
    if (btj_cp.enabled && btj_cp.guest_known && room && !strcmp(room, btj_cp.room) &&
        btj_cp_same_file()) {
        btj_cp.armed = 1;
        printf("btj: co-op checkpoint recovery armed slot=%d\n", btj_cp.committed_slot);
    }
}

void btj_netplay_checkpoint_event(void)
{
    if (btj_cp.enabled && !btj_cp.resume && !btj_cp.loading)
        btj_cp.pending = 1;
}

static void btj_cp_save_complete(void)
{
    uint32_t size, crc;
    if (!btj_cp.enabled || !btj_cp.saving || g_np.local_slot != 0 ||
        g_np.xfer_slot != btj_cp.write_slot) return;
    btj_cp.saving = 0;
    if (btj_cp_file(btj_cp.write_slot, &size, &crc)) {
        btj_cp.committed_slot = btj_cp.write_slot;
        btj_cp.size = size;
        btj_cp.crc = crc;
        btj_cp.valid = 1;
        printf("btj: co-op checkpoint slot=%d committed=1\n", btj_cp.committed_slot);
    } else {
        printf("btj: co-op checkpoint slot=%d committed=0\n", btj_cp.write_slot);
    }
}

/* Called at the exact stock transition from LOAD_READY to first admitted
 * lockstep tick, before stock load_sync_done is cleared. */
static void btj_cp_load_complete(void)
{
    if (!btj_cp.enabled || !btj_cp.loading || g_np.local_slot != 0 ||
        g_np.xfer_slot != btj_cp.committed_slot) return;
    btj_cp.loading = 0;
    printf("btj: co-op checkpoint slot=%d restored\n", btj_cp.committed_slot);
}

/* A deliberate manual load may go backwards. Never recover an older receipt
 * from the abandoned future. Only the bridge-issued LOAD preserves it. */
static void btj_cp_load_accepted(void)
{
    if (!btj_cp.enabled || btj_cp.issuing_load) return;
    btj_cp.valid = btj_cp.pending = btj_cp.armed = btj_cp.resume = 0;
}

/* 0 only for a failed recovery: use stock soft-return-to-lobby failure gate. */
static int btj_cp_poll(void)
{
    if (!btj_cp.enabled) return 1;
    if (btj_cp.saving && g_np.xfer == NP_XFER_NONE)
        btj_cp.saving = 0; /* no stock completion: failed save */
    if (btj_cp.loading && g_np.xfer == NP_XFER_NONE) goto failed;
    if (np_xfer_busy() || savestate_pending()) return 1;
    if (btj_cp.resume) {
        char guest[PSX_LOBBY_ID_LEN];
        if (!btj_cp_guest(guest) || (btj_cp.guest_account[0] &&
                                     strcmp(guest,btj_cp.guest_account))) {
            btj_cp.resume=0;
            btj_cp.armed=btj_cp_same_file();
            g_np.load_apply_failed=1;
            return 0;
        }
        btj_cp.resume = 0;
        if (!btj_cp_same_file()) goto failed;
        btj_cp.issuing_load = 1;
        (void)psx_netplay_request_load(btj_cp.committed_slot);
        btj_cp.issuing_load = 0;
        if (g_np.xfer != NP_XFER_LOAD_PROBE || g_np.xfer_slot != btj_cp.committed_slot)
            goto failed;
        btj_cp.loading = 1;
    } else if (btj_cp.pending) {
        int next = btj_cp.slot;
        if (btj_cp.valid && btj_cp.committed_slot == next && btj_cp.alternate >= 0)
            next = btj_cp.alternate;
        (void)psx_netplay_request_save(next);
        if (g_np.xfer == NP_XFER_SAVE_COORD && g_np.xfer_slot == next) {
            btj_cp.pending = 0;
            btj_cp.saving = 1;
            btj_cp.write_slot = next;
            if (btj_cp.valid && btj_cp.committed_slot == next)
                btj_cp.valid = 0; /* only single-slot mode overwrites latest */
        }
    }
    return 1;
failed:
    btj_cp.valid = btj_cp.pending = btj_cp.loading = btj_cp.armed = 0;
    g_np.load_apply_failed = 1;
    printf("btj: co-op checkpoint recovery refused: slot=%d\n", btj_cp.committed_slot);
    return 0;
}
#endif
