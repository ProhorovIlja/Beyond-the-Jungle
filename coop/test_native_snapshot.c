/* Compile with pinned PSXRecomp memory.c, mod_snapshot.c and pst_wire.h.
 * Same section-GC approach as upstream test_mod_memory_snapshot.c.
 * Mock the package plan and ingress host fields; actual allocator and registry.
 * No guest code, disc or executable required for this unit test. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <setjmp.h>
#include "memory.c"
int g_psx_render_pass_active=0;
int psx_mod_host_output_scope(void){return 0;}
#define ID "btj.coop.ingress"
#define ARENA_BYTES 0x1800u
#define GPU_BLOCK 0x30000u
#define GPU_BLOCKS 3u
#define GPU_BASE_MIN 0x80800000u
#define GPU_BASE_END 0x81000000u
#define P2_REMOTE_ACTIVE 0xf20u

static uint32_t private_storage,private_table,private_heap,private_end,generation,ctor_tick;
static uint32_t gpu_storage,gpu_used[GPU_BLOCKS],draw_tick;
static unsigned draw_probe_logged,draw_model_reason,draw_model_node,pickup_end_samples;
static int ctor_attempted,pose_attempted,ctor_failed;
static unsigned native_projection_probe_active,local_view_attempts,local_view_commits;
static uint32_t local_view_last_tick;
static uint32_t enemy_view_cache[64];
static int local_scope,package_active=1;
static uint32_t span_lo,span_hi;
void dirty_ram_span_get(uint32_t *lo,uint32_t *hi){*lo=span_lo;*hi=span_hi;}

int mod_runtime_snapshot_package_active(const char *id) {
    return package_active && strcmp(id,ID)==0;
}
static int psx_mod_local_view_scope(void) { return local_scope; }
static uint32_t psx_mod_read_word(uint32_t addr) {
    assert(addr==private_storage+P2_REMOTE_ACTIVE);
    const uint32_t off=addr-0x9f000000u;
    assert(off+4u<=mod_memory_used);
    return (uint32_t)mod_memory[off] | ((uint32_t)mod_memory[off+1]<<8) |
        ((uint32_t)mod_memory[off+2]<<16) | ((uint32_t)mod_memory[off+3]<<24);
}
static int fail_gpu;
static uint32_t psx_mod_alloc_guest_memory(uint32_t size,uint32_t align) {
    return psx_mod_memory_alloc(size,align);
}
static uint32_t psx_mod_alloc_gpu_dma_memory(uint32_t size,uint32_t align) {
    return fail_gpu?0u:psx_mod_gpu_dma_memory_alloc(size,align);
}
#include "btj_native_snapshot_reserve.h"
#include "btj_native_snapshot.h"

static void fresh(void) {
    assert(psx_mod_memory_begin_session(1));
    btj_snapshot_reset_reservations();
    private_storage=private_table=private_heap=private_end=generation=gpu_storage=0;
    ctor_attempted=pose_attempted=ctor_failed=0;
    ctor_tick=draw_tick=UINT32_MAX;
    memset(gpu_used,0,sizeof gpu_used);
    assert(btj_snapshot_reserve_session());
    assert(!private_storage && !gpu_storage); /* reservations are not actor readiness */
    assert(mod_memory_used==ARENA_BYTES && mod_gpu_dma_memory_used==GPU_BLOCK*GPU_BLOCKS);
    const uint32_t cookie=psx_mod_memory_layout_cookie();
    assert(btj_snapshot_reserve_session()); /* no duplicate allocation */
    assert(psx_mod_memory_layout_cookie()==cookie);
}


static void init(void) {
    private_storage=btj_snapshot_actor_arena();private_table=private_storage+16u;
    private_heap=private_storage+128u;private_end=private_heap+1424u;
    generation=7u;ctor_tick=100u;gpu_storage=btj_snapshot_gpu_arena();draw_tick=111u;
    ctor_attempted=1;pose_attempted=1;ctor_failed=0;
    gpu_used[0]=4u;gpu_used[1]=8u;gpu_used[2]=GPU_BLOCK;
}
static void put_word(uint8_t *data,unsigned i,uint32_t x) {
    for (unsigned n=0;n<4;++n) data[4u*i+n]=(uint8_t)(x>>(8u*n));
}
static void reject_word(const uint8_t *image,unsigned index,uint32_t bad) {
    uint8_t mutated[BTJ_SNAPSHOT_BYTES],unchanged[BTJ_SNAPSHOT_BYTES];
    memcpy(mutated,image,sizeof mutated);put_word(mutated,index,bad);
    assert(!btj_snapshot_validate(mutated,sizeof mutated));
    assert(btj_snapshot_write(unchanged,sizeof unchanged));
    assert(!memcmp(image,unchanged,sizeof unchanged));
}
/* Synthetic section handoff between two processes: NOT a new game save format.
 * Test file contains only synthetic MODMEM and MOD_HOST payloads. */
static void handoff(const char *mode,const char *path) {
    fresh();
    const uint32_t mlen=psx_mod_memory_snapshot_bytes();
    if(!strcmp(mode,"write")) {
        init();
        memset(mod_memory,0x12,mod_memory_used);
        memset(mod_memory+P2_REMOTE_ACTIVE,0,4);
        memset(mod_gpu_dma_memory,0x34,mod_gpu_dma_memory_used);
        uint8_t *m=malloc(mlen),*h=NULL;uint32_t hlen=0;
        assert(m && psx_mod_snapshot_capture(&h,&hlen));
        psx_mod_memory_snapshot_write(m);
        FILE *f=fopen(path,"wb");assert(f);
        assert(fwrite(m,1,mlen,f)==mlen && fwrite(h,1,hlen,f)==hlen && !fclose(f));
        free(m);free(h);
    } else {
        assert(!strcmp(mode,"read"));
        uint8_t *m=malloc(mlen),*h=NULL;uint32_t hlen=0;
        uint8_t *menu=NULL;uint32_t n=0;
        assert(m && psx_mod_snapshot_capture(&menu,&n));
        hlen=n;free(menu);h=malloc(hlen);assert(h);
        FILE *f=fopen(path,"rb");assert(f);
        assert(fread(m,1,mlen,f)==mlen && fread(h,1,hlen,f)==hlen && fgetc(f)==EOF && !fclose(f));
        assert(!private_storage && !gpu_storage && !generation);
        assert(psx_mod_memory_snapshot_validate(m,mlen) && psx_mod_snapshot_validate(h,hlen));
        /* Match runtime order: validate both, then read guest memory, then host. */
        assert(psx_mod_memory_snapshot_read(m,mlen));psx_mod_snapshot_read(h,hlen);
        assert(private_storage==btj_snapshot_reserved_actor && gpu_storage==btj_snapshot_reserved_gpu);
        assert(generation==7u && draw_tick==111u && gpu_used[2]==GPU_BLOCK);
        for(unsigned i=0;i<mod_memory_used;++i)assert(mod_memory[i]==((i>=P2_REMOTE_ACTIVE&&i<P2_REMOTE_ACTIVE+4)?0:0x12));
        for(unsigned i=0;i<mod_gpu_dma_memory_used;++i)assert(mod_gpu_dma_memory[i]==0x34);
        free(m);free(h);
    }
    printf("PASS fresh-process synthetic section %s\n",mode);
}
int main(int argc,char **argv) {
    assert(!psx_mod_memory_snapshot_bytes());
    assert(btj_register_snapshot_provider());
    if(argc==3){handoff(argv[1],argv[2]);return 0;}
    assert(argc==1);
    /* A partial reservation is never silently retried. */
    fail_gpu=1;assert(!btj_snapshot_reserve_session());
    assert(mod_memory_used==ARENA_BYTES && !mod_gpu_dma_memory_used);
    assert(!btj_snapshot_reserve_session() && mod_memory_used==ARENA_BYTES);
    assert(!psx_mod_snapshot_ready());fail_gpu=0;
    fresh();const uint32_t mem_cookie=psx_mod_memory_layout_cookie();
    uint8_t *menu=NULL;uint32_t menu_len=0;
    assert(psx_mod_snapshot_capture(&menu,&menu_len));
    init();
    assert(!btj_register_snapshot_provider()); /* actual runtime rejects duplicate */
    assert(psx_mod_snapshot_ready());
    const uint32_t cookie=psx_mod_snapshot_layout_cookie();
    assert(cookie);
    uint8_t image[BTJ_SNAPSHOT_BYTES];
    assert(btj_snapshot_write(image,sizeof image));
    assert(image[0]==0 && image[1]==0 && image[2]==0 && image[3]==0x9f);
    assert(btj_snapshot_validate(image,sizeof image));
    assert(!btj_snapshot_validate(NULL,sizeof image));
    assert(!btj_snapshot_validate(image,sizeof image-1));
    assert(!btj_snapshot_validate(image,sizeof image+1));
    assert(!btj_snapshot_write(NULL,sizeof image));
    assert(!btj_snapshot_write(image,sizeof image-1));

    reject_word(image,0,private_storage+16u); /* valid aperture, wrong allocation */
    reject_word(image,1,private_table+4u);reject_word(image,2,private_heap+4u);
    reject_word(image,3,UINT32_MAX);reject_word(image,4,0u);
    reject_word(image,6,gpu_storage+16u);reject_word(image,7,UINT32_MAX);
    reject_word(image,8,2u);reject_word(image,9,2u);reject_word(image,10,1u);
    reject_word(image,11,GPU_BLOCK+4u);reject_word(image,12,3u);
    reject_word(image,13,UINT32_MAX);

    uint8_t *full=NULL;uint32_t len=0;
    native_projection_probe_active=1;
    assert(!psx_mod_snapshot_capture(&full,&len) && !full && !len);
    native_projection_probe_active=0;local_scope=1;
    assert(!psx_mod_snapshot_ready());local_scope=0;
    g_psx_render_pass_active=1;assert(!psx_mod_snapshot_ready());g_psx_render_pass_active=0;
    span_lo=0x100u;span_hi=0x200u;assert(!psx_mod_snapshot_ready());span_lo=span_hi=0;
    /* A failed live actor may load a good image, but cannot be captured. */
    ctor_failed=1;
    assert(psx_mod_snapshot_ready() && !psx_mod_snapshot_capture(&full,&len) && !full && !len);
    assert(btj_snapshot_validate(image,sizeof image));
    ctor_failed=0;
    put_word(mod_memory+P2_REMOTE_ACTIVE,0,1);assert(!psx_mod_snapshot_ready());
    put_word(mod_memory+P2_REMOTE_ACTIVE,0,0);

    /* Run actual registry framing, validation and restore. */
    assert(psx_mod_snapshot_capture(&full,&len));
    assert(full && len>sizeof image && psx_mod_snapshot_validate(full,len));
    uint8_t *broken=malloc(len);assert(broken);
    memcpy(broken,full,len);broken[0]^=1u;
    assert(!psx_mod_snapshot_validate(broken,len));
    free(broken);
    assert(!psx_mod_snapshot_validate(full,len-1));

    /* An allocated but different arena cannot be restored by this provider. */
    btj_snapshot_reserved_actor+=16u;
    assert(!psx_mod_snapshot_validate(full,len));
    btj_snapshot_reserved_actor-=16u;
    assert(psx_mod_snapshot_validate(menu,menu_len));
    psx_mod_snapshot_read(menu,menu_len);free(menu);
    assert(!private_storage && !gpu_storage && !generation);
    assert(psx_mod_snapshot_ready() && psx_mod_snapshot_validate(full,len));
    psx_mod_snapshot_read(full,len);
    /* Actor constructed but no first draw yet is a valid same-layout state. */
    gpu_storage=0;draw_tick=UINT32_MAX;memset(gpu_used,0,sizeof gpu_used);
    assert(psx_mod_snapshot_ready());
    assert(psx_mod_memory_layout_cookie()==mem_cookie);
    psx_mod_snapshot_read(full,len);

    generation=8u;ctor_tick=104u;draw_tick=122u;pose_attempted=0;
    memset(gpu_used,0,sizeof gpu_used);
    memset(enemy_view_cache,0x55,sizeof enemy_view_cache);
    local_view_attempts=20;local_view_commits=19;local_view_last_tick=122u;
    draw_probe_logged=1;draw_model_reason=2;draw_model_node=3;pickup_end_samples=4;
    assert(psx_mod_snapshot_validate(full,len));
    psx_mod_snapshot_read(full,len);
    uint8_t after[BTJ_SNAPSHOT_BYTES];assert(btj_snapshot_write(after,sizeof after));
    assert(!memcmp(image,after,sizeof image));
    assert(!local_view_attempts && !local_view_commits && local_view_last_tick==UINT32_MAX);
    for (unsigned i=0;i<64u;i++) assert(!enemy_view_cache[i]);
    assert(!draw_probe_logged && !draw_model_reason && !draw_model_node && !pickup_end_samples);
    /* Ephemeral render checkpoint: clean draw does not invalidate view cache.
     * Simulate both callback completion and runtime watchdog nonlocal exit.
     * Real render_pass.c handles the guest/device restore separately. */
    local_view_attempts=12;local_view_commits=10;enemy_view_cache[0]=123;
    BTJViewHostCheckpoint view=btj_snapshot_view_begin();
    assert(btj_snapshot_view_finish(&view));
    assert(local_view_attempts==12 && local_view_commits==10 && enemy_view_cache[0]==123);
    g_psx_render_pass_active=1;local_scope=1;
    generation+=1;gpu_used[0]=GPU_BLOCK;native_projection_probe_active=1;
    assert(!btj_snapshot_view_finish(&view)); /* wrapper rejects image */
    assert(generation==view.host.generation && gpu_used[0]==view.host.gpu_used[0] &&
           native_projection_probe_active==view.projection);
    assert(local_view_attempts==12 && enemy_view_cache[0]==123);
    assert(btj_snapshot_view_finish(&view)); /* outer caller sees restored state */
    local_scope=0;g_psx_render_pass_active=0;
    jmp_buf watchdog;
    if(setjmp(watchdog)==0) {
        generation+=2;private_table=0;native_projection_probe_active=1;
        longjmp(watchdog,1); /* bypass normal callback epilogue */
    }
    assert(!btj_snapshot_view_finish(&view));
    assert(btj_snapshot_write(after,sizeof after) && !memcmp(after,image,sizeof image));
    assert(local_view_attempts==12 && enemy_view_cache[0]==123);
    /* Peer-local presentation counters cannot change canonical provider bytes. */
    local_view_attempts=12;enemy_view_cache[0]=123;
    assert(btj_snapshot_write(after,sizeof after) && !memcmp(after,image,sizeof image));

    package_active=0;assert(psx_mod_snapshot_layout_cookie()==0);
    uint8_t *empty=NULL;uint32_t empty_len=1;
    assert(psx_mod_snapshot_capture(&empty,&empty_len) && !empty && !empty_len);
    package_active=1;assert(psx_mod_snapshot_layout_cookie()==cookie);
    /* Runtime session reset and re-reservation recreate the same layout. */
    fresh();assert(psx_mod_memory_layout_cookie()==mem_cookie);
    assert(psx_mod_snapshot_validate(full,len));
    psx_mod_snapshot_read(full,len);
    assert(btj_snapshot_write(after,sizeof after) && !memcmp(after,image,sizeof image));
    /* Competing early allocation shifts the actual MODMEM layout and host
     * reservation base; never bypass either validator. */
    const uint32_t old_mem_len=psx_mod_memory_snapshot_bytes();
    uint8_t *old_mem=malloc(old_mem_len);assert(old_mem);
    psx_mod_memory_snapshot_write(old_mem);
    assert(psx_mod_memory_begin_session(1));btj_snapshot_reset_reservations();
    assert(psx_mod_memory_alloc(16u,16u));assert(btj_snapshot_reserve_session());
    assert(!psx_mod_memory_snapshot_validate(old_mem,old_mem_len));
    assert(!psx_mod_snapshot_validate(full,len));
    free(old_mem);free(full);
    puts("PASS native snapshot schema/registry/roundtrip/negative/layout/readiness tests");
    return 0;
}
