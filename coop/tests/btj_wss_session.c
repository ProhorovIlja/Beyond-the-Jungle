/* ROM-free actual PSXRecomp lobby + actual independent recomp-net peers.
 * The application callbacks below are the same synthetic input/state contract
 * as btj_turn_session.c, not a title simulation. */
#define _POSIX_C_SOURCE 200809L
#include "psx_lobby_client.h"
#include "mod_netplay.h"
#include "host_time.h"
#include "recomp_net/recomp_net.h"
#include "platform/rnet_platform.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <stdatomic.h>
#include <unistd.h>
#include <assert.h>
const PSXModNetplayProfile *psx_mod_netplay_profile(void){return NULL;}
const char *psx_mod_netplay_version(const char *v){return v;}
/* Test-only network boundary: clients on distinct loopback aliases cannot
 * send to each other directly; the real TURN server lives at .1. No kernel
 * firewall changes, no privileged operation or packet synthesis. */
static atomic_int deny_direct;
static atomic_uint blocked, to_turn;
ssize_t __real_sendto(int, const void *, size_t, int, const struct sockaddr *, socklen_t);
static unsigned endpoint_ipv4(const struct sockaddr *a, socklen_t len)
{
    if(a && a->sa_family==AF_INET && len>=sizeof(struct sockaddr_in))
        return ntohl(((const struct sockaddr_in *)a)->sin_addr.s_addr);
    if(a && a->sa_family==AF_INET6 && len>=sizeof(struct sockaddr_in6)) {
        const struct sockaddr_in6 *v=(const struct sockaddr_in6 *)a;
        if(IN6_IS_ADDR_V4MAPPED(&v->sin6_addr)) { unsigned x; memcpy(&x,&v->sin6_addr.s6_addr[12],4); return ntohl(x); }
    }
    return 0;
}
ssize_t __wrap_sendto(int fd,const void *data,size_t len,int flags,const struct sockaddr *dst,socklen_t dlen)
{
    if(atomic_load(&deny_direct)) {
        struct sockaddr_storage src; socklen_t slen=sizeof(src);
        if(getsockname(fd,(struct sockaddr *)&src,&slen)==0) {
            unsigned a=endpoint_ipv4((struct sockaddr *)&src,slen), b=endpoint_ipv4(dst,dlen);
            if(a==0x7f000002u || a==0x7f000003u) {
                if(b==0x7f000001u) atomic_fetch_add(&to_turn,1);
                else if(a!=b) { atomic_fetch_add(&blocked,1); return (ssize_t)len; }
            }
        }
    }
    return __real_sendto(fd,data,len,flags,dst,dlen);
}

enum { TICKS=160, BYTES=262144 };
typedef struct Peer { RNetSession *s; int slot, published, invalid; rnet_u32 digest; } Peer;
static Peer p;
static unsigned char payload[BYTES];
static int signal_failed, match_signals;
/* Exercise the identical production checkpoint policy with real transport.
 * Only PSX machine serialization is synthetic; files and transfers are real. */
#define SAVESTATE_SLOTS 12
enum { NP_XFER_NONE, NP_XFER_SAVE_COORD, NP_XFER_LOAD_PROBE };
static struct { int local_slot, rollback, xfer, xfer_slot, load_sync_done, load_apply_failed; } g_np;
static FILE *state_slots[SAVESTATE_SLOTS];
static int savestate_slot_compatible(int slot, char *reason, size_t cap) {
    (void)reason; (void)cap; return slot>=0 && slot<SAVESTATE_SLOTS && state_slots[slot];
}
static int np_slot_crc(int slot, uint32_t *sz, uint32_t *crc) {
    FILE *f=state_slots[slot]; unsigned char buf[4096]; size_t n; uint32_t c=0xffffffffu, total=0;
    if(!f || fseek(f,0,SEEK_SET)) return 0;
    while((n=fread(buf,1,sizeof buf,f))) {
        total+=(uint32_t)n;
        for(size_t i=0;i<n;++i) {
            c^=buf[i];
            for(int j=0;j<8;++j)c=(c>>1)^((0u-(c&1u))&0xedb88320u);
        }
    }
    if(ferror(f)) return 0;
    *sz=total; *crc=~c; return total==BYTES;
}
static int np_xfer_busy(void) { return g_np.xfer!=NP_XFER_NONE || rnet_session_state_busy(p.s); }
static int savestate_pending(void) { return 0; }
static int psx_netplay_request_save(int slot) {
    if(rnet_session_state_probe(p.s,RNET_STATE_OP_SAVE,(rnet_u8)slot,0,rnet_session_sim_tick(p.s))!=0) return 1;
    g_np.xfer=NP_XFER_SAVE_COORD; g_np.xfer_slot=slot; return 1;
}
static void btj_cp_load_accepted(void);
static int psx_netplay_request_load(int slot) {
    uint32_t size,crc;
    if(!np_slot_crc(slot,&size,&crc) ||
       rnet_session_state_probe(p.s,RNET_STATE_OP_LOAD,(rnet_u8)slot,size,crc)!=0) return 1;
    g_np.xfer=NP_XFER_LOAD_PROBE; g_np.xfer_slot=slot; btj_cp_load_accepted(); return 1;
}
#include "../btj_checkpoint_recovery.h"
static void store_slot(int slot, const void *buf, size_t len) {
    if(state_slots[slot]) fclose(state_slots[slot]);
    state_slots[slot]=tmpfile();
    assert(state_slots[slot] && fwrite(buf,1,len,state_slots[slot])==len && !fflush(state_slots[slot]));
}

static void signal_out(const RNetSignal *m,void *ctx) {
    (void)ctx;
    if(psx_lobby_send_signal((int)m->type,(int)m->flag,m->text)!=0) signal_failed=1;
}
static void sample(rnet_u32 t,RNetInputSample *o,void *ctx)
{
    Peer *a=ctx;
    memset(o,0,sizeof(*o)); o->valid=1; o->size=3;
    o->bytes[0]=(rnet_u8)(a->slot+1); o->bytes[1]=(rnet_u8)t;
    o->bytes[2]=(rnet_u8)(t^(a->slot?0xA5:0x5A));
}
static void publish(rnet_u32 t,const RNetInputSample *v,int n,void *ctx)
{
    Peer *a=ctx;
    if(n!=2 || (int)t!=a->published) { a->invalid=1; return; }
    if(t>=3) {
        for(int i=0;i<2;++i) {
            if(!v[i].valid || v[i].size!=3 || v[i].bytes[0]!=i+1 ||
               v[i].bytes[1]!=(rnet_u8)(t-3) ||
               v[i].bytes[2]!=(rnet_u8)((t-3)^(i?0xA5:0x5A))) a->invalid=1;
            for(unsigned k=0;k<v[i].size && k<3;++k)
                a->digest=(a->digest^v[i].bytes[k])*16777619u;
        }
    }
    ++a->published;
}
static int verify_block(void)
{
    struct sockaddr_in a={0}, b={0}; socklen_t len=sizeof(b);
    int s=-1,t=-1,ok=0; char c='x',receive;
    a.sin_family=AF_INET; b.sin_family=AF_INET;
    a.sin_addr.s_addr=htonl(0x7f000002u); b.sin_addr.s_addr=htonl(0x7f000003u);
    s=socket(AF_INET,SOCK_DGRAM,0); t=socket(AF_INET,SOCK_DGRAM,0);
    if(s<0||t<0||bind(s,(struct sockaddr *)&a,sizeof(a))||bind(t,(struct sockaddr *)&b,sizeof(b))||
       getsockname(t,(struct sockaddr *)&b,&len)) goto done;
    if(sendto(s,&c,1,0,(struct sockaddr *)&b,len)!=1) goto done;
    if(atomic_load(&blocked)!=1 || recv(t,&receive,1,MSG_DONTWAIT)>=0) goto done;
    ok=1;
done:
    if(s>=0) close(s);
    if(t>=0) close(t);
    return ok;
}
static int path_ok(const RNetSessionStats *stats,int mode)
{
    if(mode==0) return !strcmp(stats->ice_path,"host");
    if(!strcmp(stats->ice_path,"relay")) return 1;
    /* In auto mode libjuice can discover a TURN allocation as a peer
     * reflexive candidate. Keep the actual endpoint proof, not just label:
     * .1 is the test TURN server, while the two clients only bind .2/.3. */
    return mode==2 && !strcmp(stats->ice_path,"prflx") &&
        (!strncmp(stats->ice_local,"127.0.0.1:",10) || !strncmp(stats->ice_remote,"127.0.0.1:",10));
}
static int pump(void) {
    psx_lobby_pump();
    if(!psx_lobby_connected() || signal_failed || p.invalid) return -1;
    if(p.s) {
        int type,flag; char text[2048];
        while(psx_lobby_poll_signal(&type,&flag,text,sizeof text)) {
            RNetSignal sig={0};
            if(type==RNET_SIGNAL_LOCAL_SDP) type=RNET_SIGNAL_REMOTE_SDP;
            if(type==RNET_SIGNAL_LOCAL_CANDIDATE) type=RNET_SIGNAL_REMOTE_CANDIDATE;
            sig.type=(RNetSignalType)type; sig.flag=(rnet_u8)(flag&255);
            snprintf(sig.text,sizeof sig.text,"%s",text);
            if(type==RNET_SIGNAL_REMOTE_SDP || type==RNET_SIGNAL_REMOTE_CANDIDATE) match_signals++;
            rnet_session_push_signal(p.s,&sig);
        }
        rnet_session_pump(p.s);
    }
    psx_host_sleep_ms(1);
    return 0;
}
static void stock_rematch(void) {
    assert(!psx_lobby_set_ready(0));
    psx_lobby_clear_launch_pending();
    psx_lobby_clear_signals();
    psx_lobby_set_ice_signal_accept(0);
    psx_lobby_resume_waiting_room_rtt();
}
static void tick_to(int target) {
    uint64_t end=psx_host_mono_ms()+25000;
    while(p.published<target && psx_host_mono_ms()<end) {
        assert(!pump());
        rnet_u32 t=rnet_session_sim_tick(p.s);
        if(t<(rnet_u32)target && rnet_session_try_admit(p.s,t)) rnet_session_advance(p.s);
    }
    if(p.published!=target || p.invalid) {
        RNetSessionStats stats={0};
        rnet_session_get_stats(p.s,&stats);
        fprintf(stderr,"TICK_TIMEOUT seat=%d target=%d published=%d invalid=%d sim=%u running=%d desync=%d path=%s\n",
                p.slot,target,p.published,p.invalid,rnet_session_sim_tick(p.s),stats.is_running,stats.input_desync,stats.ice_path);
    }
    assert(p.published==target && !p.invalid);
}
static void check_path(int mode) {
    RNetSessionStats stats;
    rnet_session_get_stats(p.s,&stats);
    if(!path_ok(&stats,mode)) fprintf(stderr,"unexpected path %s local=%s remote=%s\n",stats.ice_path,stats.ice_local,stats.ice_remote);
    assert(stats.ice_state==RNET_ICE_STATE_COMPLETED && path_ok(&stats,mode));
    assert(!stats.input_desync && stats.is_running);
}
int main(int argc,char **argv){
    assert(argc==4 || argc==5);
    int recovery=argc==5; int replacement=recovery && !strcmp(argv[4],"replacement");
    int crash=recovery && !strcmp(argv[4],"crash");
    assert(!recovery || replacement || crash || !strcmp(argv[4],"host"));
    int seat=atoi(argv[2]),mode=atoi(argv[3]);
    assert((seat==0||seat==1) && mode>=0 && mode<=2);
    p.slot=seat; p.digest=2166136261u;
    char name[16]; snprintf(name,sizeof name,"peer%d%s",seat,replacement?"r":"");
    psx_lobby_set_display_name(name);
    psx_lobby_set_game_identity("btj-chain-test","test");
    psx_lobby_set_max_slots(2);
    psx_lobby_set_relay_host_pref(0);
    psx_lobby_set_relay_via_ice_pref(0);
    psx_lobby_set_allow_spectators(0);
    assert(!psx_lobby_connect(argv[1]));
    uint64_t end=psx_host_mono_ms()+10000;
    while(psx_host_mono_ms()<end) {
        psx_lobby_pump();
        if(psx_lobby_connected() && !strcmp(psx_lobby_player_id(),name) &&
            (mode==0 || psx_lobby_turn_credentials()->valid)) break;
        psx_host_sleep_ms(1);
    }
    assert(psx_lobby_connected() && !strcmp(psx_lobby_player_id(),name));
    PsxLobbyMatchCaps caps={0};
    caps.valid=1; caps.aspect_num=4; caps.aspect_den=3; caps.input_delay=3;
    caps.input_prediction=10; caps.force_turn=mode==1; caps.guest_memcard=1;
    if(!seat) assert(!psx_lobby_create("test-room","btj-chain-test","test","","127.0.0.1:0",&caps));
    else {
        end=psx_host_mono_ms()+10000;
        while(psx_lobby_list_count()!=1 && psx_host_mono_ms()<end) {
            psx_lobby_request_list(); assert(!pump()); psx_host_sleep_ms(30);
        }
        assert(psx_lobby_list_count()==1);
        PsxLobbyRow row; assert(psx_lobby_list_get(0,&row));
        assert(!psx_lobby_join(row.lobby_id,"","127.0.0.1:0"));
    }
    end=psx_host_mono_ms()+10000;
    while(!psx_lobby_in_lobby() && psx_host_mono_ms()<end) assert(!pump());
    assert(psx_lobby_in_lobby() && psx_lobby_is_host()==!seat);
    g_np.local_slot=seat;
    assert(!setenv("BTJ_COOP_CHECKPOINT_SLOT","2",1));
    assert(!setenv("BTJ_COOP_CHECKPOINT_ALT_SLOT","3",1));
    unsetenv("BTJ_COOP_RESUME_SLOT");
    unsigned last_sid=psx_lobby_join_info()->session_id;
    for(int round=replacement?1:0; round<(crash?1:2); ++round) {
    p.published=p.invalid=0; p.digest=2166136261u; match_signals=0;
    atomic_store(&blocked,0); atomic_store(&to_turn,0);
    if(!seat) assert(psx_lobby_request_start(&caps)<0);
    /* Upstream resets ready on membership changes, wait for the full room. */
    end=psx_host_mono_ms()+15000;
    while(psx_lobby_member_count()!=2 && psx_host_mono_ms()<end) assert(!pump());
    assert(psx_lobby_member_count()==2 && !psx_lobby_launch_pending());
    assert(!psx_lobby_set_ready(1));
    end=psx_host_mono_ms()+10000;
    int start_sent=0;
    while(!psx_lobby_launch_pending() && psx_host_mono_ms()<end) {
        assert(!pump());
        if(!seat && !start_sent && psx_lobby_all_ready()) {
            assert(!psx_lobby_request_start(&caps)); assert(psx_lobby_request_start(&caps)<0); start_sent=1;
        }
    }
    assert(psx_lobby_launch_pending());
    PsxLobbyJoinInfo join=*psx_lobby_join_info();
    assert(join.transport_ice && !join.transport_host && join.player_count==2 && join.local_slot==seat && join.session_id);
    assert(join.session_id>last_sid); last_sid=join.session_id;
    assert(!psx_lobby_all_ready());
    assert(psx_lobby_set_ready(1)<0);
    assert(psx_lobby_match_caps()->force_turn==(mode==1));
    psx_lobby_clear_launch_pending();
    printf("LAUNCH seat=%d session=%u mode=%d round=%d\n",seat,join.session_id,mode,round+1); fflush(stdout);
    if(mode) {
        atomic_store(&deny_direct,1);
        assert(verify_block());
        atomic_store(&blocked,0);
    }
    RNetConfig c; RNetHostVTable vt={0}; RNetIceConfig ice;
    rnet_config_init_defaults(&c);
    c.slot_count=2; c.local_slot=(rnet_u8)seat; c.session_id=join.session_id; c.input_delay=3;
    vt.sample_local=sample; vt.publish=publish; vt.on_signal=signal_out; vt.ctx=&p;
    p.s=rnet_session_create(&c,&vt); assert(p.s);
    rnet_ice_config_init_defaults(&ice); ice.stun_host=NULL;
    ice.bind_address=mode?(seat?"127.0.0.3":"127.0.0.2"):"127.0.0.1";
    ice.controlling=(rnet_u8)!seat;
    if(mode) {
        const PsxLobbyTurnCredentials *tc=psx_lobby_turn_credentials();
        assert(tc->valid && !strcmp(tc->turn_host,"127.0.0.1"));
        ice.turn_host=tc->turn_host; ice.turn_port=(rnet_u16)tc->turn_port;
        ice.turn_user=tc->username; ice.turn_pass=tc->password;
        ice.force_relay=(rnet_u8)psx_lobby_match_caps()->force_turn;
    }
    assert(!rnet_session_start_ice(p.s,&ice));
    tick_to(80); check_path(mode);
    printf("INPUT seat=%d ticks=80 signals=%d\n",seat,match_signals); fflush(stdout);
    /* Stock zero-size SAVE coordination probe carries the target sim tick.
     * Do not start a state transfer until the slower peer has reached it:
     * STATE_BEGIN can stall admission, so starting earlier deadlocks a
     * receiver still in tick_to(). */
    int coordinated=0;
    int recover_load=recovery && round;
    if(!seat) {
        btj_cp_begin();
        if(!round) {
            btj_netplay_checkpoint_event(); assert(btj_cp_poll() && btj_cp.saving);
            assert(g_np.xfer_slot==2);
        } else if(recover_load) {
            assert(btj_cp.resume && btj_cp.committed_slot==2);
            assert(!strcmp(btj_cp.guest_account,"test-guest-account"));
            assert(btj_cp_poll() && btj_cp.loading && g_np.xfer_slot==2);
        } else assert(!rnet_session_state_probe(p.s,RNET_STATE_OP_SAVE,2,0,80));
    }
    end=psx_host_mono_ms()+15000;
    while(!coordinated && psx_host_mono_ms()<end) {
        assert(!pump());
        if(!seat) {
            int match=0;
            if(rnet_session_state_probe_take_reply(p.s,&match)) {
                assert(match==!recover_load);
                rnet_session_state_probe_finish(p.s); coordinated=1;
            }
        } else {
            rnet_u8 op=255,slot=255; rnet_u32 size=1,crc=0;
            if(rnet_session_state_probe_pending(p.s,&op,&slot,&size,&crc)) {
                if(recover_load) {
                    assert(op==RNET_STATE_OP_LOAD && slot==2 && size==BYTES && crc);
                    assert(!rnet_session_state_probe_reply(p.s,0));
                } else {
                    assert(op==RNET_STATE_OP_SAVE && slot==2 && !size && crc==80);
                    assert(!rnet_session_state_probe_reply(p.s,1));
                }
                coordinated=1;
            }
        }
    }
    assert(coordinated);
    printf("COORDINATED seat=%d sim=%u op=%s\n",seat,rnet_session_sim_tick(p.s),recover_load?"load":"save"); fflush(stdout);
    if(!seat && recover_load) {
        memset(payload,0,sizeof payload);
        rewind(state_slots[2]);
        assert(fread(payload,1,sizeof payload,state_slots[2])==sizeof payload);
    } else for(size_t i=0;i<sizeof payload;i++) payload[i]=(unsigned char)((i*17u+(i>>5))&255u);
    int op_expected=round ? RNET_STATE_OP_LOAD : RNET_STATE_OP_SAVE;
    if(!seat) assert(!rnet_session_state_begin(p.s,op_expected,2,payload,sizeof payload));
    end=psx_host_mono_ms()+25000;
    int completed=0;
    while(psx_host_mono_ms()<end && !completed) {
        assert(!pump());
        rnet_u8 op=255,slot=255; const void *buf=NULL; size_t len=0;
        if(rnet_session_state_take_ready(p.s,&op,&slot,&buf,&len)) {
            assert(op==op_expected && slot==2);
            if(seat) assert(buf && len==sizeof payload && !memcmp(buf,payload,len));
            rnet_session_state_finish(p.s,0); completed=1;
        }
    }
    assert(completed);
    if(!seat && !round) {
        store_slot(2,payload,sizeof payload);
        g_np.xfer=NP_XFER_NONE; btj_cp_save_complete();
        assert(btj_cp.valid && btj_cp.committed_slot==2);
    }
    if(round) {
        /* Same ready rendezvous and resync/prime calls as stock PSXRecomp
         * np_drive_load_barrier / np_commit_load_sync. Synthetic apply is
         * immediate here; real title save-state application is not tested. */
        const rnet_u32 ready_crc=0x4C4F4144u;
        int acknowledged=0;
        if(!seat) assert(!rnet_session_state_probe(p.s,RNET_STATE_OP_LOAD,2,0,ready_crc));
        end=psx_host_mono_ms()+15000;
        while(!acknowledged && psx_host_mono_ms()<end) {
            assert(!pump());
            if(!seat) {
                int match=0;
                if(rnet_session_state_probe_take_reply(p.s,&match)) {
                    assert(match); rnet_session_state_probe_finish(p.s); acknowledged=1;
                }
            } else {
                rnet_u8 op=255,slot=255; rnet_u32 size=1,crc=0;
                if(rnet_session_state_probe_pending(p.s,&op,&slot,&size,&crc)) {
                    assert(op==RNET_STATE_OP_LOAD && slot==2 && !size && crc==ready_crc);
                    assert(!rnet_session_state_probe_reply(p.s,1)); acknowledged=1;
                }
            }
        }
        assert(acknowledged);
        rnet_session_set_input_send_suppress(p.s,1);
        rnet_session_hard_resync(p.s);
        p.published=0; p.digest=2166136261u;
        rnet_u8 initial[3]={(rnet_u8)(seat+1),0,(rnet_u8)(seat?0xA5:0x5A)};
        rnet_session_prime_delay_inputs(p.s,initial,sizeof initial);
        assert(rnet_session_sim_tick(p.s)==0);
        /* Match stock callback order: first admitted tick, then clear the
         * transient load_sync_done flag, then policy polls again. */
        if(!seat && recover_load) {
            tick_to(1); g_np.load_sync_done=1; btj_cp_load_complete();
            g_np.xfer=NP_XFER_NONE; g_np.load_sync_done=0;
            assert(btj_cp_poll() && !btj_cp.loading && !g_np.load_apply_failed);
            printf("CHECKPOINT POLICY restored=2 partial_alternate_ignored=1\n");
        }
        printf("LOAD SYNC seat=%d ready=1 resync=1\n",seat); fflush(stdout);
    }
    tick_to(TICKS); check_path(mode);
    assert(match_signals>0 && !signal_failed);
    if(mode) assert(atomic_load(&to_turn)>0);
    printf("DONE seat=%d ticks=%d digest=%08x state=%zu signals=%d blocked=%u turn=%u\n",
        seat,p.published,p.digest,sizeof payload,match_signals,atomic_load(&blocked),atomic_load(&to_turn));
    fflush(stdout);
    if(recovery && round==0) {
        if(crash) {
            /* No BYE, no destroy and no WebSocket close handshake: real process loss. */
            end=psx_host_mono_ms()+500;
            while(psx_host_mono_ms()<end) assert(!pump());
            fflush(stdout); _exit(42);
        }
        assert(!seat);
        /* Second real SAVE probe is accepted but the guest never replies.
         * Simulate an interrupted serialized write to the alternate file. */
        btj_netplay_checkpoint_event(); assert(btj_cp_poll() && btj_cp.saving);
        assert(btj_cp.write_slot==3 && btj_cp.committed_slot==2 && btj_cp.valid);
        store_slot(3,payload,4096);
        end=psx_host_mono_ms()+15000;
        while(!rnet_session_peer_disconnected(p.s,1200) && psx_host_mono_ms()<end) {
            assert(!pump());
            rnet_u32 t=rnet_session_sim_tick(p.s);
            if(rnet_session_try_admit(p.s,t)) rnet_session_advance(p.s);
            /* Only already-buffered legitimate delayed input can advance. */
            assert(p.published<=TICKS+3 && !p.invalid);
        }
        assert(!rnet_session_try_admit(p.s,rnet_session_sim_tick(p.s)));
        assert(rnet_session_peer_disconnected(p.s,1200));
        assert(!rnet_session_peer_disconnected(p.s,0)); /* timeout, not BYE */
        assert(psx_lobby_connected());
        printf("HARD LOSS seat=%d timeout=1 bye=0 ticks=%d\n",seat,p.published); fflush(stdout);
        btj_cp_disconnected(); assert(btj_cp.armed && btj_cp.committed_slot==2);
        btj_cp_end(); g_np.xfer=NP_XFER_NONE;
        rnet_session_destroy(p.s); p.s=NULL;
        stock_rematch();
        assert(!psx_lobby_all_ready());
        atomic_store(&deny_direct,0);
        continue;
    }
    /* Brief bounded grace for the other peer's final input delivery. */
    end=psx_host_mono_ms()+500;
    while(psx_host_mono_ms()<end) { if(pump()) break; }
    assert(rnet_session_send_bye(p.s)==0);
    end=psx_host_mono_ms()+5000;
    while(!rnet_session_peer_disconnected(p.s,0) && psx_host_mono_ms()<end) assert(!pump());
    assert(rnet_session_peer_disconnected(p.s,0));
    btj_cp_end(); g_np.xfer=NP_XFER_NONE;
    rnet_session_destroy(p.s); p.s=NULL;
    stock_rematch();
    assert(!psx_lobby_all_ready());
    atomic_store(&deny_direct,0);
    }
    for(int i=0;i<SAVESTATE_SLOTS;++i) if(state_slots[i]) fclose(state_slots[i]);
    psx_lobby_disconnect(); return 0;
}
