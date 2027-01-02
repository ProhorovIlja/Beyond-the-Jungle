#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif
/* ROM-free qualification: the existing libjuice TURN server and recomp-net
 * peer sessions. Signaling is carried in a bounded in-process test queue,
 * not by a deployed WebSocket server. Gameplay input and STATE use real UDP. */
#include "recomp_net/recomp_net.h"
#include "platform/rnet_platform.h"
#include "juice/juice.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <stdatomic.h>
#include <unistd.h>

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

enum { QMAX=512, TICKS=160, BYTES=262144 };
typedef struct Peer {
    RNetSession *s;
    int slot;
    int published;
    int invalid;
    rnet_u32 digest;
} Peer;
typedef struct Signal { int target; RNetSignal msg; } Signal;
static Peer p[2];
static Signal q[QMAX];
static int qn, overflow;
static unsigned char payload[BYTES];

static void signal_out(const RNetSignal *m, void *ctx)
{
    Peer *a=ctx;
    if(qn==QMAX){ overflow=1; return; }
    q[qn].target=1-a->slot;
    q[qn].msg=*m;
    if(m->type==RNET_SIGNAL_LOCAL_SDP) q[qn].msg.type=RNET_SIGNAL_REMOTE_SDP;
    if(m->type==RNET_SIGNAL_LOCAL_CANDIDATE) q[qn].msg.type=RNET_SIGNAL_REMOTE_CANDIDATE;
    ++qn;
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
static void step(void)
{
    Signal batch[QMAX]; int n=qn;
    memcpy(batch,q,(size_t)n*sizeof(*q)); qn=0;
    for(int i=0;i<n;++i) rnet_session_push_signal(p[batch[i].target].s,&batch[i].msg);
    for(int i=0;i<2;++i) rnet_session_pump(p[i].s);
    rnet_os_sleep_micros(1000);
}
static int tick_to(int target)
{
    rnet_u64 end=rnet_os_monotonic_ms()+25000;
    while(rnet_os_monotonic_ms()<end && !overflow && !p[0].invalid && !p[1].invalid) {
        step();
        for(int i=0;i<2;++i) {
            rnet_u32 t=rnet_session_sim_tick(p[i].s);
            if(t<(rnet_u32)target && rnet_session_try_admit(p[i].s,t)) rnet_session_advance(p[i].s);
        }
        if(p[0].published==target && p[1].published==target) return 1;
    }
    return 0;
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
static int run(int mode)
{
    const int relay=mode!=0;
    const char *label=mode==0?"direct":mode==1?"TURN forced":"ICE auto relay";
    int rc=1, complete[2]={0,0};
    juice_server_t *turn=NULL;
    juice_server_credentials_t cred={"btj-local-test","local-test-credential",4};
    juice_server_config_t jc={0};
    jc.credentials=&cred; jc.credentials_count=1; jc.max_allocations=4; jc.max_peers=4;
    jc.bind_address="127.0.0.1"; jc.realm="btj-local-test";
    if(relay && !(turn=juice_server_create(&jc))) { fprintf(stderr,"TURN server creation failed\n"); goto done; }
    memset(p,0,sizeof(p)); qn=overflow=0;
    atomic_store(&blocked,0); atomic_store(&to_turn,0); atomic_store(&deny_direct,relay);
    if(relay && !verify_block()) { fprintf(stderr,"FAIL: network boundary self-test\n"); goto done; }
    if(relay) atomic_store(&blocked,0);
    for(int i=0;i<2;++i) {
        RNetConfig c;
        RNetHostVTable vt={0};
        RNetIceConfig ice;
        rnet_config_init_defaults(&c);
        c.slot_count=2; c.local_slot=(rnet_u8)i; c.session_id=0x42544A00u+(unsigned)mode; c.input_delay=3;
        p[i].slot=i; p[i].digest=2166136261u;
        vt.sample_local=sample; vt.publish=publish; vt.on_signal=signal_out; vt.ctx=&p[i];
        p[i].s=rnet_session_create(&c,&vt);
        if(!p[i].s) goto done;
        rnet_ice_config_init_defaults(&ice);
        ice.stun_host=NULL; ice.bind_address=relay?(i?"127.0.0.3":"127.0.0.2"):"127.0.0.1"; ice.controlling=(rnet_u8)(i==0);
        if(relay) {
            ice.turn_host="127.0.0.1"; ice.turn_port=juice_server_get_port(turn);
            ice.turn_user=cred.username; ice.turn_pass=cred.password; ice.force_relay=(rnet_u8)(mode==1);
        }
        if(rnet_session_start_ice(p[i].s,&ice)!=0) goto done;
    }
    if(!tick_to(80)) { fprintf(stderr,"FAIL: first 80 ticks\n"); goto done; }
    for(int i=0;i<2;++i) {
        RNetSessionStats stats;
        rnet_session_get_stats(p[i].s,&stats);
        if(stats.ice_state!=RNET_ICE_STATE_COMPLETED || !path_ok(&stats,mode) ||
           stats.input_desync || !stats.is_running) {fprintf(stderr,"FAIL: slot %d path %s local=%s remote=%s\n",i,stats.ice_path,stats.ice_local,stats.ice_remote); goto done;}
    }
    if(p[0].digest!=p[1].digest) goto done;
    printf("PASS: %s connectivity and 80 matched input ticks\n",label);
    for(size_t i=0;i<sizeof(payload);++i) payload[i]=(unsigned char)((i*17u+(i>>5))&255u);
    if(rnet_session_state_begin(p[0].s,RNET_STATE_OP_SAVE,2,payload,sizeof(payload))!=0) goto done;
    {
        rnet_u64 end=rnet_os_monotonic_ms()+25000;
        while(rnet_os_monotonic_ms()<end && !overflow && (!complete[0]||!complete[1])) {
            step();
            for(int i=0;i<2;++i) if(!complete[i]) {
                rnet_u8 op=255, slot=255; const void *buf=NULL; size_t len=0;
                if(rnet_session_state_take_ready(p[i].s,&op,&slot,&buf,&len)) {
                    if(op!=RNET_STATE_OP_SAVE || slot!=2 || (i==1 && (!buf||len!=sizeof(payload)||memcmp(buf,payload,len)))) goto done;
                    complete[i]=1;
                    rnet_session_state_finish(p[i].s,0);
                }
            }
        }
        if(!complete[0]||!complete[1]) { fprintf(stderr,"FAIL: transfer incomplete\n"); goto done; }
    }
    printf("PASS: %s exact %u-byte STATE transfer and both completions\n",label,(unsigned)sizeof(payload));
    if(!tick_to(TICKS) || p[0].digest!=p[1].digest || overflow) goto done;
    for(int i=0;i<2;++i) {
        RNetSessionStats stats; rnet_session_get_stats(p[i].s,&stats);
        if(rnet_session_input_desync(p[i].s,NULL,NULL,NULL) || !path_ok(&stats,mode)) goto done;
    }
    if(relay) {
        if(!atomic_load(&to_turn)) goto done;
        printf("PASS: direct peer datagrams blocked=%u; datagrams to TURN=%u\n", atomic_load(&blocked),atomic_load(&to_turn));
    }
    printf("PASS: %s resumed to %d matched input ticks, digest %08x\n",label,TICKS,p[0].digest);
    rc=0;
done:
    for(int i=0;i<2;++i) { if(p[i].s) rnet_session_destroy(p[i].s); p[i].s=NULL; }
    if(turn) juice_server_destroy(turn);
    atomic_store(&deny_direct,0);
    return rc;
}
int main(void)
{
    if(run(0)||run(1)||run(2)) return 1;
    puts("PASS: direct, forced relay and auto relay selection qualification complete");
    return 0;
}
