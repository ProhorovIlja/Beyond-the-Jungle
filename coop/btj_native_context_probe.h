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
static int probe_address_allowed(uint32_t a,unsigned width,int writing) {
    if(a>=0xc0000000u||!width)return 0;
    const uint32_t p=a&0x1fffffffu;
    if(p<0x00800000u && (p&g_psx_ram_mask)<=g_psx_ram_mask+1u-width)return 1;
    if(p>=0x1f800000u&&p<=0x1f800400u-width)return 1;
    if(p>=probe_private_start&&p<=probe_private_end-width)return 1;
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
static void native_context_probe(CPUState *cpu,uint32_t tick) {
    const uint32_t s=private_storage,p1=psx_mod_read_word(ROOT_SLOT),p2=psx_mod_read_word(s);
    if(!s||native_projection_probe_active||psx_mod_read_word(s+P2_CONTEXT_PROBE_DONE)||
       psx_mod_read_word(s+P2_READY)!=1u||!ram(p1,NODE_BYTES)||
       p2<private_heap||p2>private_end-NODE_BYTES||psx_mod_read_word(P1_TABLE)!=p1||
       psx_mod_read_word(GP+0x804u)!=1u||psx_mod_read_word(GP+0x258u)!=UINT32_MAX||
       psx_mod_read_word(GP+0x1d0u)!=P2_IDLE_STATE||psx_mod_read_word(s+P2_POSE_STATE)!=P2_IDLE_STATE||
       (psx_mod_read_word(GP+0x620u)&0xf0c0u)||!(psx_mod_read_word(s+P2_NATIVE_PRESSED)&0x40u))return;
    if(!g_psx_ram||g_psx_ram_mask!=0x1fffffu)return;
    const uint32_t bytes=g_psx_ram_mask+1u;
    uint8_t *before=(uint8_t*)malloc(bytes),*projected_ram=(uint8_t*)malloc(bytes);
    if(!before||!projected_ram){free(before);free(projected_ram);return;}
    uint32_t ext[ARENA_BYTES/4u],scratch[256],p1table[BODY_PARTS];
    for(unsigned i=0;i<ARENA_BYTES/4u;++i)ext[i]=psx_mod_read_word(s+i*4u);
    for(unsigned i=0;i<256u;++i)scratch[i]=psx_mod_read_word(0x1f800000u+i*4u);
    for(unsigned i=0;i<BODY_PARTS;++i)p1table[i]=psx_mod_read_word(P1_TABLE+i*4u);
    memcpy(before,g_psx_ram,bytes);
    probe_saved_cpu=*cpu;probe_blocked_reads=probe_blocked_writes=0;
    probe_private_start=s&0x1fffffffu;probe_private_end=probe_private_start+ARENA_BYTES;
    const uint32_t x=psx_mod_read_word(p2+24u),z=psx_mod_read_word(p2+32u);
    /* Project native actor pointers, personal native fields and confirmed P2
     * input. This first dry-run starts with an actual original idle context,
     * so unclassified original fields are not claimed as private ownership. */
    psx_mod_write_word(ROOT_SLOT,p2);
    for(unsigned i=0;i<BODY_PARTS;++i)psx_mod_write_word(P1_TABLE+i*4u,psx_mod_read_word(private_table+i*4u));
    for(unsigned off=0;off<0x900u;off+=4u) {
        const uint32_t value=psx_mod_read_word(GP+off);
        for(unsigned i=0;i<BODY_PARTS;++i)if(value==p1table[i]) {
            psx_mod_write_word(GP+off,psx_mod_read_word(private_table+i*4u));break;
        }
    }
    const uint32_t native_held=psx_mod_read_word(s+P2_NATIVE_HELD),native_pressed=psx_mod_read_word(s+P2_NATIVE_PRESSED);
    psx_mod_write_word(GP+0x620u,native_held&0xf0c0u);
    psx_mod_write_word(GP+0x704u,native_pressed&0xf0c0u);
    psx_mod_write_word(GP+0x1d0u,psx_mod_read_word(s+P2_POSE_STATE));
    psx_mod_write_word(GP+0x1ccu,0u);
    psx_mod_write_word(GP+0x284u,psx_mod_read_word(s+P2_HEADING));
    psx_mod_write_word(GP+0x290u,psx_mod_read_word(s+P2_VERTICAL_BASE));
    psx_mod_write_word(GP+0x288u,psx_mod_read_word(s+P2_ANIM_Y));
    psx_mod_write_word(GP+0x2b4u,0u);psx_mod_write_word(GP+0x2b8u,0u);
    memcpy(projected_ram,g_psx_ram,bytes);
    /* Generated original C uses CPU memory callbacks. Unknown device accesses
     * are rejected and inventory-reported in this disposable probe. Native
     * code runs with original fixed GP addresses; no second world tick. */
    native_projection_probe_active=1;
    cpu->read_word=probe_read_word;cpu->read_half=probe_read_half;cpu->read_byte=probe_read_byte;
    cpu->write_word=probe_write_word;cpu->write_half=probe_write_half;cpu->write_byte=probe_write_byte;
    int charged=0;uint64_t cycles=0;
    (void)psx_mod_call_guest_uncharged_counted(cpu,ACTOR_UPDATE,UPDATE_CALL+8u,
        probe_saved_cpu.gpr[4],probe_saved_cpu.gpr[5],probe_saved_cpu.gpr[6],probe_saved_cpu.gpr[7],1000000u,&charged,&cycles);
    const uint32_t state=psx_mod_read_word(GP+0x1d0u),frame=psx_mod_read_word(GP+0x1ccu);
    const uint32_t nx=psx_mod_read_word(p2+24u),nz=psx_mod_read_word(p2+32u);
    const int root_ok=psx_mod_read_word(ROOT_SLOT)==p2&&psx_mod_read_word(P1_TABLE)==p2;
    unsigned gp_words=0,other_words=0,private_words=0,old_body_words=0;
    for(uint32_t a=0;a<bytes;a+=4u)if(memcmp(projected_ram+a,g_psx_ram+a,4u)) {
        const uint32_t address=0x80000000u+a;
        if(address>=GP&&address<GP+0x900u)++gp_words;else ++other_words;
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
    fprintf(stderr,"BTJ_NATIVE_CONTEXT_PROBE tick=%u native_state=%u frame=%u input=%04x/%04x root=%d delta=%d/%d gp_words=%u other_words=%u private_words=%u p1_body_words=%u blocked=%u/%u restored=%d charged=%d cycles=%llu\n",
       tick,state,frame,native_held,native_pressed,root_ok,(int32_t)(nx-x),(int32_t)(nz-z),gp_words,other_words,private_words,old_body_words,
       probe_blocked_reads,probe_blocked_writes,restored,charged,(unsigned long long)cycles);
    psx_mod_write_word(s+P2_CONTEXT_PROBE_DONE,1u);
    if(restored&&!charged&&root_ok&&!old_body_words&&!probe_blocked_reads&&!probe_blocked_writes&&state==P2_JUMP_FORWARD&&private_words) {
        fprintf(stderr,"BTJ_FIXTURE_PASS stage=60 tick=%u actual_native_actor=1 restore=1\nBTJ_FIXTURE_COMPLETE\n",tick);
    } else fprintf(stderr,"BTJ_FIXTURE_FAIL stage=60 reason=original native context probe incomplete\n");
}
