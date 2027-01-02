#ifndef BTJ_NATIVE_BOSS_RENDER_H
#define BTJ_NATIVE_BOSS_RENDER_H
/* Reuse the stock PSXDrawReplay mechanism on the original boss frame
 * sections: save source draw start, restore only inside the runtime's
 * own-view transaction, replay stock drawing instructions, and let the
 * framework restore the entire canonical machine. No new arena meshes.
 * A local pass cannot advance the authoritative boss or actor simulation. */
#include "mod_memory.h"
#include "pgxp.h"
#include "dma.h"
extern uint8_t *memory_get_scratchpad_ptr(void);
typedef struct {
    uint32_t level,gp,start,start_word,stop,flip,body,body_return,heading,root,menu,choice,vsync,vsync_counter,vsync_prior,drawot,drawsync,split,split2,split3,last,tail,index,ot0,stride0,ot1,stride1,packet;
    const char *start_sha,*stop_sha,*flip_sha,*body_sha,*body_call_sha,*vsync_sha,*drawot_sha,*drawsync_sha,*split_sha,*split2_sha,*split3_sha,*last_sha,*tail_sha;
} NativeBossRender;
#include "btj_native_boss_render_contract.h"
typedef struct {
    CPUState cpu;
    uint8_t *ram,*arena;
    uint8_t scratch[1024];
    uint32_t arena_bytes,tick,generation,level;
    unsigned valid,seat,bodies,body_busy,hud_busy,submits,packets,rejected,body_delta;
} BossDrawReplay;
static BossDrawReplay boss_draw_replay;
static const NativeBossRender *boss_render_binding(unsigned level){
    return level>=12u&&level<=14u?&native_boss_renders[level-12u]:NULL;
}
static int boss_render_identity(const NativeBossRender *r) {
    return r&&identity(r->start,r->start_sha)&&identity(r->stop,r->stop_sha)&&
        identity(r->flip,r->flip_sha)&&identity(r->body,r->body_sha)&&identity(r->body_return-8u,r->body_call_sha)&&identity(r->split,r->split_sha)&&identity(r->split2,r->split2_sha)&&identity(r->split3,r->split3_sha)&&identity(r->last,r->last_sha)&&identity(r->tail,r->tail_sha);
}
static void boss_draw_capture(CPUState *cpu,uint32_t address){
    BossDrawReplay *b=&boss_draw_replay;
    const uint32_t s=private_storage;
    if(!cpu||!s||native_projection_probe_active||psx_mod_local_view_scope()||!psx_netplay_active()||!psx_mod_read_word(s+BOSS_CAMERA_VALID))return;
    const NativeBossRender *r=boss_render_binding(psx_mod_read_word(s+P2_CAMPAIGN_LEVEL));
    if(!r||address!=r->start||cpu->gpr[28]!=r->gp||!boss_render_identity(r))return;
#ifdef BTJ_COOP_EXPERIMENTAL_BOSS_LIFECYCLE
    /* A dead primary must not keep the original world/model update
     * anchored to a remote corpse. At the exact stock frame start,
     * reuse the already calculated original survivor camera before
     * the original matrix and model/geometry generation. This is the
     * authoritative shared frame, not a second enemy/world update.
     * The dead local seat spectates the survivor, with its own HUD. */
    if(r->level==14u&&boss_lifecycle_mask(s)==1u&&psx_mod_read_word(s+P2_HEALTH)>0u){
        const NativeBossCamera *c=boss_camera_binding(r->level);
        if(boss_camera_project(c,s)&&trace()&&!(psx_netplay_sim_tick()&31u))
            fprintf(stderr,"BTJ_SCOURGE_SURVIVOR_VIEW tick=%u origin=%d/%d/%d\n",psx_netplay_sim_tick(),(int32_t)psx_mod_read_word(c->origin),(int32_t)psx_mod_read_word(c->origin+4u),(int32_t)psx_mod_read_word(c->origin+8u));
    }
#endif
    b->valid=0;
    if(psx_mod_read_word(r->gp+r->menu)||psx_mod_read_word(r->gp+r->choice)>=2u||
       psx_mod_read_word(s+P2_READY)!=1u||!g_psx_ram||g_psx_ram_mask!=0x1fffffu)return;
    const unsigned seat=psx_netplay_local_slot();
    if(seat>1u||!btj_snapshot_ready()||psx_mod_render_local_view_status()!=PSX_MOD_RENDER_PASS_READY)return;
    if(!b->ram)b->ram=malloc(g_psx_ram_mask+1u);
    const uint32_t size=psx_mod_memory_snapshot_bytes();
    if(!size||size>0x800000u)return;
    if(size!=b->arena_bytes){uint8_t *next=realloc(b->arena,size);if(!next)return;b->arena=next;b->arena_bytes=size;}
    if(!b->ram||!b->arena)return;
    b->cpu=*cpu;b->tick=psx_netplay_sim_tick();b->generation=generation;b->level=r->level;b->seat=seat;
    memcpy(b->ram,g_psx_ram,g_psx_ram_mask+1u);memcpy(b->scratch,memory_get_scratchpad_ptr(),sizeof b->scratch);
    psx_mod_memory_snapshot_write(b->arena);b->valid=1;
}
/* A stock VSync wait cannot advance time in PSXRecomp's frozen render
 * transaction. Preserve non-waiting native queries; only finish the exact
 * original waiting call with its resident timer delta, just as a completed
 * canonical wait would return. Never apply this to gameplay or FMV. */
static int boss_draw_vsync(CPUState *cpu,uint32_t address){
    BossDrawReplay *b=&boss_draw_replay;
    if(!cpu||!b->valid||!psx_mod_local_view_scope())return 0;
    const NativeBossRender *r=boss_render_binding(b->level);
    if(!r||address!=r->vsync||!identity(address,r->vsync_sha)||(int32_t)cpu->gpr[4]<0||cpu->gpr[4]==1u)return 0;
    const uint32_t pointer=psx_mod_read_word(r->vsync_counter);
    const uint32_t phys=pointer&0x1fffffffu;
    if(!ram(pointer,4u)&&!(phys>=0x1f801100u&&phys<0x1f801130u&&!(phys&3u))){
        b->rejected=1u;cpu->gpr[2]=0u;return 1;
    }
    cpu->gpr[2]=(cpu->read_word(pointer)-psx_mod_read_word(r->vsync_prior))&0xffffu;
    return 1;
}
/* Source SDK queued DrawOTag waits for guest interrupts, which cannot
 * occur in frozen presentation time. The runtime already supports
 * synchronous native GPU linked-list DMA in a render transaction. Submit
 * the ORIGINAL native packet chain through that path, not a new renderer. */
static int boss_draw_dma(CPUState *cpu,uint32_t address){
    BossDrawReplay *b=&boss_draw_replay;
    if(!cpu||!b->valid||!psx_mod_local_view_scope())return 0;
    const NativeBossRender *r=boss_render_binding(b->level);
    if(!r)return 0;
    if(address==r->drawsync&&identity(address,r->drawsync_sha)){
        if(dma_gpu_linked_list_active())b->rejected=1u;
        cpu->gpr[2]=0u;return 1;
    }
    if(address!=r->drawot||!identity(address,r->drawot_sha))return 0;
    /* The original double-buffered loop submits the PREVIOUS prepared
     * ordering tables while constructing the current frame. The pass
     * defers those two old-frame submissions; it will present the actual
     * current source tables after the original scene build. */
    return 1;
}
static int boss_draw_submit(CPUState *cpu,BossDrawReplay *b,uint32_t address){
    uint32_t node=address&0xffffffu;unsigned count=0,steps=0;
    for(;steps<32768u&&node!=0xffffffu;++steps){
        const uint32_t a=node|0x80000000u;
        if(!ram(a,4u))return 0;
        const uint32_t h=psx_mod_read_word(a),words=h>>24;
        if(words&&!ram(a,(words+1u)*4u))return 0;
        if(words)++count;
        node=h&0xffffffu;
    }
    if(node!=0xffffffu||dma_gpu_linked_list_active())return 0;
    cpu->write_word(0x1f801814u,0x04000002u);
    cpu->write_word(0x1f8010a0u,address&0xffffffu);
    cpu->write_word(0x1f8010a8u,0x01000401u);
    if(dma_gpu_linked_list_active())return 0;
    ++b->submits;b->packets+=count;
    return 1;
}
static void boss_draw_body(CPUState *cpu,uint32_t address){
    BossDrawReplay *b=&boss_draw_replay;
    if(!cpu||!private_storage||!psx_mod_local_view_scope()||!b->valid||b->body_busy)return;
    const NativeBossRender *r=boss_render_binding(b->level);
    const NativeBossCamera *c=boss_camera_binding(b->level);
    const NativeBossMotion *d=&native_boss_motion[b->level-12u];
    const uint32_t s=private_storage,p1=psx_mod_read_word(r->gp+r->root),p2=psx_mod_read_word(s);
    if(cpu->gpr[28]!=r->gp||address!=r->body||cpu->gpr[31]!=r->body_return||
       cpu->gpr[4]!=p1||!ram(p1,NODE_BYTES)||p2<private_heap||p2>private_end-NODE_BYTES||!ram(cpu->gpr[29],32u))return;
    /* The source player's exact original body function draws the second
     * stock pose too. Use the same native matrix, light and ordering table.
     * Glad's source matrices translate world XZ themselves; the other two
     * explicitly subtract the selected native camera origin in motion. */
    if(r->level!=12u)for(unsigned i=0;i<3u;++i)
        psx_mod_write_word(p2+24u+i*4u,boss_bank_word(d,s,d->position+i*4u)-psx_mod_read_word(c->origin+i*4u));
    psx_mod_write_word(p2+4u,psx_mod_read_word(p1+4u));
    psx_mod_write_word(p2+0x40u,psx_mod_read_word(p1+0x40u));
    const uint32_t sp=cpu->gpr[29],output=psx_mod_read_word(sp+16u);
    const uint32_t heading=boss_bank_word(d,s,r->gp+r->heading)&4095u;
    CPUState saved=*cpu;
    const uint32_t cursor=psx_mod_read_word(r->gp+r->packet);
    b->body_busy=1u;
    psx_mod_write_word(sp+16u,s+P2_OUTPUT_OFFSET);
    (void)psx_mod_call_guest(cpu,r->body,r->body_return,p2,saved.gpr[5],saved.gpr[6],0x1000u-heading);
    psx_mod_write_word(sp+16u,output);*cpu=saved;
    b->body_busy=0u;++b->bodies;
    const uint32_t end=psx_mod_read_word(r->gp+r->packet);
    if(end>cursor&&end-cursor<0x40000u)b->body_delta+=end-cursor;
}
/* The existing original HUD routine draws the P2 health on P2's local
 * screen. Run it unchanged, with the original health field scoped only
 * around its exact source call; restore immediately after packet creation. */
static int boss_draw_hud(CPUState *cpu,uint32_t address){
    BossDrawReplay *b=&boss_draw_replay;const uint32_t s=private_storage;
    if(!cpu||!s||!b->valid||b->hud_busy||b->seat!=1u||!psx_mod_local_view_scope())return 0;
    const NativeBossHUD *h=&native_boss_hud_sites[b->level-12u];
    const uint32_t gp=native_boss_motion[b->level-12u].gp;
    if(address!=h->entry||cpu->gpr[28]!=gp||cpu->gpr[31]!=h->call+8u||
       !identity(h->entry,h->entry_sha)||!identity(h->call,h->call_sha)||psx_mod_read_word(s+P2_READY)!=1u)return 0;
    const uint32_t hp=psx_mod_read_word(s+P2_HEALTH),old=psx_mod_read_word(gp+h->hp);
    if(hp>255u)return 0;
    b->hud_busy=1u;
    psx_mod_write_word(gp+h->hp,hp);
    const uint32_t value=psx_mod_call_guest(cpu,h->entry,h->call+8u,cpu->gpr[4],cpu->gpr[5],cpu->gpr[6],cpu->gpr[7]);
    psx_mod_write_word(gp+h->hp,old);cpu->gpr[2]=value;b->hud_busy=0u;
    if(trace())fprintf(stderr,"BTJ_BOSS_HUD_LOCAL level=%u seat=1 tick=%u source=%08x native=%u display=%u\n",
       h->level,psx_netplay_sim_tick(),h->entry,old,hp);
    return 1;
}
typedef struct {const NativeBossRender *r;BTJViewHostCheckpoint host;int phase,escaped;} BossViewPass;
static int boss_draw_scene(CPUState *cpu,void *opaque,uint32_t alpha){
    BossViewPass *v=opaque;BossDrawReplay *b=&boss_draw_replay;
    const NativeBossRender *r=v->r;const NativeBossCamera *c=boss_camera_binding(r->level);
    if(!psx_mod_local_view_scope()||!b->valid||b->arena_bytes!=psx_mod_memory_snapshot_bytes()||
       !psx_mod_memory_snapshot_read(b->arena,b->arena_bytes))return 0;
    memcpy(g_psx_ram,b->ram,g_psx_ram_mask+1u);memcpy(memory_get_scratchpad_ptr(),b->scratch,sizeof b->scratch);
    pgxp_invalidate_all();*cpu=b->cpu;v->phase=1;b->bodies=0u;b->body_busy=0u;b->hud_busy=0u;b->submits=0u;b->packets=0u;b->rejected=0u;b->body_delta=0u;
    if(b->seat&&!boss_camera_project(c,private_storage))return 0;
    v->phase=2;
    /* Contiguous original sections at native call/branch convergence
     * boundaries. Respect the stock per-span instruction budget. */
    const int ran=psx_mod_run_guest_span(cpu,r->start,r->split)&&
        psx_mod_run_guest_span(cpu,r->split,r->split2)&&psx_mod_run_guest_span(cpu,r->split2,r->split3)&&
        psx_mod_run_guest_span(cpu,r->split3,r->last);
    if(ran){
        const uint32_t index=psx_mod_read_word(r->gp+r->index);
        if(index>1u||!boss_draw_submit(cpu,b,r->ot0+index*r->stride0)||
           !boss_draw_submit(cpu,b,r->ot1+index*r->stride1))return 0;
        /* The native OT contains scene, both actor models and prepared
         * HUD primitives. The original late direct text/flip path owns
         * hardware timing; do not replay it in this local scene pass. */
    }
    v->phase=ran?3:2;
    if(!ran&&trace()){
        DirtyRamSpanFailure f;dirty_ram_span_last_failure(&f);
        fprintf(stderr,"BTJ_BOSS_RENDER_SPAN_FAIL level=%u reason=%u pc=%08x ra=%08x bytes=%llu\n",r->level,f.reason,f.pc,f.ra,(unsigned long long)f.insns);
    }
    (void)alpha;
    if(!btj_snapshot_view_finish(&v->host)){v->escaped=1;return 0;}
    return ran&&b->bodies>0u&&b->submits&&b->packets&&!b->rejected;
}
static void boss_draw_flip(CPUState *cpu,uint32_t address){
    BossDrawReplay *b=&boss_draw_replay;
    if(!cpu||!private_storage||native_projection_probe_active||psx_mod_local_view_scope()||!b->valid)return;
    const unsigned level=psx_mod_read_word(private_storage+P2_CAMPAIGN_LEVEL);
    const NativeBossRender *r=boss_render_binding(level);
    if(!r||r->flip!=address||cpu->gpr[28]!=r->gp||cpu->gpr[31]!=r->stop+8u)return;
    const uint32_t tick=psx_netplay_sim_tick();
    if(b->level!=level||b->generation!=generation||tick-b->tick>8u||b->seat!=psx_netplay_local_slot()||
       psx_mod_render_local_view_status()!=PSX_MOD_RENDER_PASS_READY){b->valid=0;return;}
    GpuDrawArea area;gpu_get_draw_area(&area);
    /* Native boss output uses a full standard PS1 320x240 display. Respect
     * the stock draw offset and actual clipping area, never a partial frame. */
    const uint32_t x=area.left,y=area.top;
    if(area.right+1u<x+320u||area.bottom+1u<y+240u||x+320u>1024u||y+240u>512u){
        if(trace())fprintf(stderr,"BTJ_BOSS_RENDER_RECT_REJECT level=%u area=%u/%u/%u/%u\n",level,area.left,area.top,area.right,area.bottom);
        b->valid=0;return;
    }
    const PSXModRenderPass rect={sizeof rect,0,x,y,320u,240u};
    const uint32_t before=actor_digest();BossViewPass pass={.r=r,.host=btj_snapshot_view_begin()};
    const int ok=psx_mod_render_local_view(cpu,&rect,boss_draw_scene,&pass);
    const int host_ok=btj_snapshot_view_finish(&pass.host);
    const uint32_t after=actor_digest();
    if(trace())fprintf(stderr,"BTJ_BOSS_RENDER level=%u seat=%u tick=%u ok=%d phase=%d bodies=%u body_delta=%u submits=%u packets=%u rejected=%u state=%08x/%08x host=%d rect=%u/%u\n",
       level,b->seat,tick,ok&&host_ok&&!pass.escaped&&before==after,pass.phase,b->bodies,b->body_delta,b->submits,b->packets,b->rejected,before,after,host_ok&&!pass.escaped,x,y);
    b->valid=0;b->body_busy=0;b->hud_busy=0;
}
#endif
