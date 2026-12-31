/* Native transport-to-SIO qualification, not a game simulation.
 * Reuses upstream's exact SIO wire fixture instead of mocking pad reads.
 * Compile against the framework and recomp-net pins in coop/README.md. */
#define main upstream_sio_fixture_main
#include "test_sio_port_swap.c"
#undef main
#include "recomp_net/recomp_net.h"
#include "psx_netplay.h"
#include <time.h>

enum { TICKS = 120, DELAY = 2 };
typedef struct {
    unsigned local, published, changes[2];
    uint16_t previous[2];
} Probe;

static uint16_t pattern(unsigned seat, unsigned tick) {
    unsigned bit = seat ? 14 : 4;
    return (tick + seat) % 4 < 2 ? (uint16_t)(0xffffu ^ (1u << bit)) : 0xffffu;
}
static void sample(rnet_u32 tick, RNetInputSample *out, void *ctx) {
    Probe *p = ctx;
    const uint16_t buttons = pattern(p->local, tick);
    memset(out, 0, sizeof *out);
    out->tick = tick;
    out->size = PSX_NETPLAY_PAD_BYTES;
    out->bytes[0] = (uint8_t)buttons;
    out->bytes[1] = (uint8_t)(buttons >> 8);
    out->bytes[2] = out->bytes[3] = out->bytes[4] = out->bytes[5] = 0x80;
    out->bytes[6] = SIO_PAD_DIGITAL;
    out->bytes[7] = 1;
    out->valid = 1;
}
static void publish(rnet_u32 tick, const RNetInputSample *by_slot, int slots, void *ctx) {
    Probe *p = ctx;
    if (!by_slot || slots != 2 || tick != p->published) {
        ++failures;
        return;
    }
    uint16_t actual[2];
    for (unsigned seat = 0; seat < 2; ++seat) {
        const RNetInputSample *s = &by_slot[seat];
        /* Native delay-sync intentionally supplies neutral startup rows. */
        const unsigned warmup = tick < DELAY;
        uint16_t want = 0xffff;
        if (!warmup) {
            if (!s->valid || s->size != PSX_NETPLAY_PAD_BYTES) {
                ++failures;
                return;
            }
            expect("wire tick equals admitted tick", tick, s->tick);
            want = pattern(seat, tick - DELAY);
        }
        PsxNetPad pad = {0xffff, 0x80, 0x80, 0x80, 0x80, SIO_PAD_DIGITAL, 1};
        if (!warmup) {
            pad.buttons = (uint16_t)(s->bytes[0] | ((uint16_t)s->bytes[1] << 8));
            expect("published packet active-low mask", want, pad.buttons);
        }
        /* Same implementation called by psx_netplay.c apply_pad_slot.
         * This direct two-seat fixture intentionally uses identity port map. */
        psx_pad_apply_to_sio((int)seat, &pad);
        actual[seat] = want;
    }
    for (unsigned seat = 0; seat < 2; ++seat) {
        int value = poll_port(seat); /* actual controller bus/MMIO response */
        expect("native port wire value", actual[seat], (unsigned)value);
        if (p->previous[seat] != actual[seat]) ++p->changes[seat];
        p->previous[seat] = actual[seat];
    }
    printf("tick=%u p1=%04X p2=%04X\n", (unsigned)tick, actual[0], actual[1]);
    fflush(stdout);
    ++p->published;
}
int main(int argc, char **argv) {
    if (PSX_MAX_PLAYERS != 2 || argc != 4 ||
        (strcmp(argv[1], "0") && strcmp(argv[1], "1"))) return 2;
    Probe p = {(unsigned)(argv[1][0]-'0'),0,{0,0},{0xffff,0xffff}};
    /* Reuse upstream fixture to establish ordinary two-port SIO works. */
    if (upstream_sio_fixture_main() != 0) return 3;
    failures = checks = 0;
    sio_init();
    sio_set_multitap(0);
    sio_netplay_canonicalize_session_pads(2);
    pad(0, 0xffff); pad(1, 0xffff);
    RNetConfig cfg;
    rnet_config_init_defaults(&cfg);
    cfg.local_slot = (rnet_u8)p.local;
    cfg.slot_count = 2;
    cfg.input_delay = DELAY;
    cfg.session_id = 0x42544a32;
    RNetHostVTable host = {0};
    host.sample_local = sample; host.publish = publish; host.ctx = &p;
    RNetSession *session = rnet_session_create(&cfg, &host);
    if (!session) return 4;
    if (rnet_session_start_lan(session, argv[2], argv[3]) != 0) {
        rnet_session_destroy(session); return 5;
    }
    for (unsigned iter=0; iter<10000 && p.published<TICKS && !failures; ++iter) {
        rnet_session_pump(session);
        if (rnet_session_is_running(session) &&
            rnet_session_try_admit(session, rnet_session_sim_tick(session)))
            rnet_session_advance(session);
        struct timespec delay = {0, 1000000};
        nanosleep(&delay, NULL);
    }
    rnet_session_destroy(session);
    printf("result ticks=%u checks=%u failures=%u changes=%u,%u\n",
           p.published, checks, failures, p.changes[0], p.changes[1]);
    return p.published==TICKS && failures==0 &&
           p.changes[0]>20 && p.changes[1]>20 ? 0 : 6;
}
