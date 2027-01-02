#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define PSX_LOBBY_ID_LEN 64
#define SAVESTATE_SLOTS 12
typedef struct { char lobby_id[PSX_LOBBY_ID_LEN]; } PsxLobbyJoinInfo;
static PsxLobbyJoinInfo join;
typedef struct { int slot,is_spectator; char player_id[PSX_LOBBY_ID_LEN],account[PSX_LOBBY_ID_LEN]; } PsxLobbyMember;
static PsxLobbyMember guest;
static int guest_present;
static int psx_lobby_member_count(void) {return guest_present;}
static int psx_lobby_member_get(int index, PsxLobbyMember *o) {if(index || !guest_present)return 0; *o=guest;return 1;}

static int connected=1, host=1, busy, pending, file_ok=1, accept_save=1, accept_load=1;
static int saves, loads;
static uint32_t file_size=262144, file_crc=0x1234;
enum { NP_XFER_NONE, NP_XFER_SAVE_COORD, NP_XFER_LOAD_PROBE, NP_XFER_LOAD_SEND };
static struct { int local_slot, rollback, xfer, xfer_slot, load_sync_done, load_apply_failed; } g_np;
static const PsxLobbyJoinInfo *psx_lobby_join_info(void) { return &join; }
static int psx_lobby_connected(void) { return connected; }
static int psx_lobby_in_lobby(void) { return connected; }
static int psx_lobby_is_host(void) { return host; }
static int savestate_slot_compatible(int slot, char *reason, size_t n) {
    (void)slot; (void)reason; (void)n; return file_ok;
}
static int np_slot_crc(int slot, uint32_t *sz, uint32_t *crc) {
    (void)slot; *sz=file_size; *crc=file_crc; return file_ok;
}
static int np_xfer_busy(void) { return busy || g_np.xfer!=NP_XFER_NONE; }
static int savestate_pending(void) { return pending; }
static int psx_netplay_request_save(int slot) {
    ++saves; if (accept_save) {g_np.xfer=NP_XFER_SAVE_COORD; g_np.xfer_slot=slot;} return 1;
}
static void btj_cp_load_accepted(void);
static int psx_netplay_request_load(int slot) {
    ++loads; if (accept_load) {g_np.xfer=NP_XFER_LOAD_PROBE; g_np.xfer_slot=slot; btj_cp_load_accepted();} return 1;
}
#include "../btj_checkpoint_recovery.h"
static int checks;
#define CHECK(x) do { assert(x); ++checks; } while (0)
static void reset(void) {
    memset(&btj_cp,0,sizeof(btj_cp)); memset(&g_np,0,sizeof(g_np));
    btj_cp_startup_consumed=0; unsetenv("BTJ_COOP_CHECKPOINT_ALT_SLOT"); unsetenv("BTJ_COOP_RESUME_SLOT");
    strcpy(join.lobby_id,"room-A"); setenv("BTJ_COOP_CHECKPOINT_SLOT","11",1);
    connected=host=file_ok=accept_save=accept_load=1;
    memset(&guest,0,sizeof guest); guest_present=1; guest.slot=1; strcpy(guest.player_id,"temporary-guest");
    busy=pending=saves=loads=0; file_size=262144; file_crc=0x1234;
}
static void commit(void) {
    btj_netplay_checkpoint_event(); CHECK(btj_cp_poll()); CHECK(btj_cp.saving);
    g_np.xfer=NP_XFER_NONE; btj_cp_save_complete(); CHECK(btj_cp.valid);
}
static void reconnect(void) { btj_cp_disconnected(); CHECK(btj_cp.armed); btj_cp_end(); btj_cp_begin(); CHECK(btj_cp.resume); }
int main(void) {
    reset(); unsetenv("BTJ_COOP_CHECKPOINT_SLOT"); btj_cp_begin(); btj_netplay_checkpoint_event();
    CHECK(btj_cp_poll() && !saves && !btj_cp.enabled);
    const char *invalid[]={"","-1","12","999999999999999999999","1x"," 1","+1"};
    for (size_t i=0;i<sizeof(invalid)/sizeof(*invalid);i++) {
        setenv("BTJ_COOP_CHECKPOINT_SLOT",invalid[i],1); CHECK(btj_cp_slot()==-1);
    }
    reset(); host=0; btj_cp_begin(); CHECK(!btj_cp.enabled);
    reset(); g_np.local_slot=1; btj_cp_begin(); CHECK(!btj_cp.enabled);
    reset(); g_np.rollback=1; btj_cp_begin(); CHECK(!btj_cp.enabled);
    reset(); connected=0; btj_cp_begin(); CHECK(!btj_cp.enabled);
    reset(); btj_cp_begin(); CHECK(btj_cp.enabled && btj_cp.slot==11);
    btj_netplay_checkpoint_event(); btj_netplay_checkpoint_event(); busy=1;
    CHECK(btj_cp_poll() && !saves && btj_cp.pending);
    busy=0; pending=1; CHECK(btj_cp_poll() && !saves); pending=0;
    accept_save=0; CHECK(btj_cp_poll() && saves==1 && btj_cp.pending && !btj_cp.saving);
    accept_save=1; CHECK(btj_cp_poll() && saves==2 && !btj_cp.pending && btj_cp.saving);
    CHECK(btj_cp_poll() && saves==2);
    g_np.xfer=NP_XFER_NONE; btj_cp_save_complete(); CHECK(btj_cp.valid && !btj_cp.saving);
    reconnect(); busy=1; CHECK(btj_cp_poll() && !loads && btj_cp.resume);
    busy=0; CHECK(btj_cp_poll() && loads==1 && btj_cp.loading && !btj_cp.resume);
    btj_netplay_checkpoint_event(); CHECK(!btj_cp.pending);
    g_np.load_sync_done=1; btj_cp_load_complete(); g_np.xfer=NP_XFER_NONE; g_np.load_sync_done=0; CHECK(btj_cp_poll() && !btj_cp.loading && btj_cp.valid);
    reconnect(); CHECK(btj_cp_poll() && loads==2);
    g_np.xfer=NP_XFER_NONE; g_np.load_sync_done=0;
    CHECK(!btj_cp_poll() && g_np.load_apply_failed && !btj_cp.valid);
    reset(); btj_cp_begin(); commit(); btj_cp_end(); btj_cp_begin(); CHECK(!btj_cp.resume && !btj_cp.valid);
    reset(); btj_cp_begin(); commit(); btj_cp_disconnected(); btj_cp_end(); strcpy(join.lobby_id,"room-B"); btj_cp_begin(); CHECK(!btj_cp.resume);
    reset(); btj_cp_begin(); commit(); reconnect(); ++file_crc;
    CHECK(!btj_cp_poll() && !loads && g_np.load_apply_failed);
    reset(); btj_cp_begin(); commit(); reconnect(); file_ok=0;
    CHECK(!btj_cp_poll() && !loads);
    reset(); btj_cp_begin(); commit(); reconnect(); accept_load=0;
    CHECK(!btj_cp_poll() && loads==1 && g_np.load_apply_failed);
    reset(); btj_cp_begin(); commit(); btj_netplay_checkpoint_event(); CHECK(btj_cp_poll() && !btj_cp.valid);
    g_np.xfer=NP_XFER_NONE; CHECK(btj_cp_poll() && !btj_cp.saving); btj_cp_disconnected(); CHECK(!btj_cp.armed);
    reset(); btj_cp_begin(); commit(); ++file_crc; btj_cp_disconnected(); CHECK(!btj_cp.armed);
    reset(); btj_cp_begin(); commit(); btj_cp_disconnected(); btj_cp_end(); setenv("BTJ_COOP_CHECKPOINT_SLOT","10",1); btj_cp_begin(); CHECK(!btj_cp.resume);
    reset(); setenv("BTJ_COOP_CHECKPOINT_ALT_SLOT","10",1); btj_cp_begin(); commit();
    CHECK(btj_cp.committed_slot==11); btj_netplay_checkpoint_event(); CHECK(btj_cp_poll() && btj_cp.valid && btj_cp.write_slot==10);
    g_np.xfer=NP_XFER_NONE; CHECK(btj_cp_poll() && !btj_cp.saving && btj_cp.committed_slot==11); reconnect();
    CHECK(btj_cp_poll() && g_np.xfer_slot==11);
    btj_cp_load_complete(); g_np.xfer=NP_XFER_NONE; CHECK(btj_cp_poll());
    commit(); CHECK(btj_cp.committed_slot==10); commit(); CHECK(btj_cp.committed_slot==11);
    CHECK(psx_netplay_request_load(3)); CHECK(!btj_cp.valid && !btj_cp.armed);
    reset(); setenv("BTJ_COOP_CHECKPOINT_ALT_SLOT","11",1); btj_cp_begin(); CHECK(!btj_cp.enabled);
    reset(); setenv("BTJ_COOP_CHECKPOINT_ALT_SLOT","10",1); setenv("BTJ_COOP_RESUME_SLOT","10",1);
    btj_cp_begin(); CHECK(btj_cp.resume && btj_cp.valid && btj_cp.committed_slot==10); CHECK(btj_cp_poll() && loads==1);
    btj_cp_load_complete(); g_np.xfer=NP_XFER_NONE; CHECK(btj_cp_poll()); btj_cp_end(); btj_cp_begin(); CHECK(!btj_cp.resume);
    reset(); setenv("BTJ_COOP_RESUME_SLOT","3",1); btj_cp_begin(); CHECK(btj_cp.resume && !btj_cp.valid);
    CHECK(!btj_cp_poll() && !loads);
    reset(); strcpy(guest.account,"account-A"); btj_cp_begin(); commit(); btj_cp_disconnected(); btj_cp_end();
    strcpy(guest.player_id,"new-connection"); strcpy(guest.account,"account-B");
    btj_cp_begin(); CHECK(g_np.load_apply_failed && !btj_cp.enabled && btj_cp.armed && !loads);
    btj_cp_end(); g_np.load_apply_failed=0; guest.account[0]=0;
    btj_cp_begin(); CHECK(g_np.load_apply_failed && btj_cp.armed && !loads);
    btj_cp_end(); g_np.load_apply_failed=0; strcpy(guest.account,"account-A");
    btj_cp_begin(); CHECK(btj_cp.resume && btj_cp_poll() && loads==1);
    reset(); strcpy(guest.account,"account-A"); btj_cp_begin(); commit(); reconnect();
    guest_present=0; CHECK(!btj_cp_poll() && g_np.load_apply_failed && btj_cp.armed && !loads);
    reset(); guest_present=0; btj_cp_begin(); commit(); btj_cp_disconnected(); CHECK(!btj_cp.armed);
    printf("checkpoint adapter: %d checks passed\n", checks);
}
