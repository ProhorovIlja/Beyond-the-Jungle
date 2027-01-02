#ifndef BTJ_NATIVE_RENDER_BINDING_H
#define BTJ_NATIVE_RENDER_BINDING_H
/* Entire original region render dispatch in the stock local-view sandbox.
 * Shared simulation is never advanced canonically by this replay. */
typedef struct {uint32_t pc;const char *sha;} NativeRenderIdentity;
typedef struct {
    uint32_t level,flip,flip_return,matrix,rotation,rot_save,scale,terrain_ot,ot,output,visibility,region_list,rect_base;
    uint32_t display_index,ot_index,heading,body_flag,packet,vis_count,region_count,terrain_count,light_current;
    uint32_t rot,rot_store,scale_fn,setrot,settrans,light_setup,light,terrain,body,mesh,dma,region_special,region_static,region_platform,pickup,hud,effects,background;
    NativeRenderIdentity guards[20];
} NativeRenderBinding;
#include "btj_native_render_binding_contract.h"
static int campaign_render_identity(const NativeRenderBinding *v) {
    for(unsigned i=0;i<sizeof v->guards/sizeof v->guards[0];++i)
        if(!v->guards[i].pc||!identity(v->guards[i].pc,v->guards[i].sha))return 0;
    return 1;
}
static void campaign_render_call(CPUState *c,const NativeRenderBinding *v,uint32_t fn,uint32_t a0,uint32_t a1,uint32_t a2,uint32_t a3) {
    (void)psx_mod_call_guest(c,fn,v->flip_return,a0,a1,a2,a3);
}
static int campaign_packet_cursor(const NativeActorRuntimeContract *d,const NativeRenderBinding *v,uint32_t begin,uint32_t end,uint32_t *cursor) {
    const uint32_t n=psx_mod_read_word(d->gp+v->packet);
    if(n<begin||n>end||(n&3u))return 0;
    *cursor=n;return 1;
}
/* Native OT packets may reference original resident HUD/world primitives.
 * Permit only bounded original main RAM, the native OT and allocated GPU
 * packet arena; validate sizes, alignment and termination before DMA. */
static unsigned campaign_native_packets(uint32_t ot,uint32_t start,uint32_t end) {
    uint32_t p=(ot+OT_BYTES-4u)&0xffffffu;unsigned count=0;
    for(unsigned n=0;n<OT_BYTES/4u+GPU_BLOCK*GPU_BLOCKS/4u;++n){
        if(p==0xffffffu)return count;
        if(p&3u)return 0;
        const uint32_t a=p|0x80000000u;
        if(!ram(a,4u)&&!(a>=start&&a<end))return 0;
        const uint32_t h=psx_mod_read_word(a),words=h>>24;
        if(a>=ot&&a<ot+OT_BYTES){if(words)return 0;}
        else if(words){if(words>48u||(!ram(a,4u*(words+1u))&&!(a>=start&&a<end&&4u*(words+1u)<=end-a)))return 0;++count;}
        else return 0;
        p=h&0xffffffu;
    }return 0;
}
static void campaign_camera_matrix(CPUState *cpu,const NativeActorRuntimeContract *d,const NativeRenderBinding *v,const NativeCameraState *cam) {
    const NativeCameraBinding *cb=&native_camera_bindings[d->level-1u];
    native_camera_project(d,cam);
    psx_mod_write_half(d->gp+cb->current_pitch+2u,0u);
    psx_mod_write_half(v->rotation,(uint16_t)cam->pitch);psx_mod_write_half(v->rotation+2u,(uint16_t)cam->yaw);psx_mod_write_half(v->rotation+4u,0u);
    campaign_render_call(cpu,v,v->rot,v->rotation,v->matrix,0,0);
    campaign_render_call(cpu,v,v->rot_store,v->matrix,v->rot_save,0,0);
    campaign_render_call(cpu,v,v->scale_fn,v->matrix,v->scale,0,0);
    for(unsigned k=0;k<3u;++k){psx_mod_write_word(v->scale+4u*k,0x1000u);psx_mod_write_word(v->matrix+0x14u+4u*k,0u);}
    campaign_render_call(cpu,v,v->setrot,v->matrix,0,0,0);campaign_render_call(cpu,v,v->settrans,v->matrix,0,0,0);
}
static void campaign_render_body(CPUState *cpu,const NativeActorRuntimeContract *d,const NativeRenderBinding *v,const NativeCameraState *cam,uint32_t root,uint32_t ot,uint32_t output,uint32_t yaw,uint32_t y) {
    psx_mod_write_word(root+24u,psx_mod_read_word(root+24u)-cam->ox);psx_mod_write_word(root+28u,y-cam->oy);psx_mod_write_word(root+32u,psx_mod_read_word(root+32u)-cam->oz);
    const uint32_t sp=cpu->gpr[29];psx_mod_write_word(sp+16u,output);psx_mod_write_word(sp+20u,0);psx_mod_write_word(sp+24u,0);psx_mod_write_word(sp+28u,0);
    psx_mod_write_word(d->gp+v->body_flag,1u);campaign_render_call(cpu,v,v->body,root,v->matrix,ot,0x1000u-(yaw&4095u));psx_mod_write_word(d->gp+v->body_flag,0u);
}
typedef struct {const NativeActorRuntimeContract *d;const NativeRenderBinding *v;const PSXModRenderPass *rect;BTJViewHostCheckpoint host;unsigned seat,terrain_packets,world_packets,body_packets,hud_packets,regions,phase;int escaped;} CampaignRenderPass;
static int campaign_render_scene(CPUState *cpu,void *opaque,uint32_t alpha) {
    CampaignRenderPass *r=opaque;const NativeActorRuntimeContract *d=r->d;const NativeRenderBinding *v=r->v;const uint32_t gp=d->gp,s=private_storage;
    const uint32_t p1=psx_mod_read_word(d->root),p2=psx_mod_read_word(s),gpu=btj_snapshot_gpu_arena(),end=gpu+GPU_BLOCK*GPU_BLOCKS;
    if(!psx_mod_local_view_scope()||!gpu||!ram(p1,NODE_BYTES)||!ram(cpu->gpr[29],32u)||cpu->gpr[29]<0x80018000u||p2<private_heap||p2>private_end-NODE_BYTES)return 0;
    const uint32_t index=psx_mod_read_word(gp+v->ot_index);if(index>=2u)return 0;
    const uint32_t ot=v->ot+index*OT_BYTES; if(!ram(ot,OT_BYTES)||!ram(v->terrain_ot,OT_BYTES)||!ram(v->visibility,36u))return 0;
    const uint32_t p1y=native_stage_read(d,0x288u)+native_stage_read(d,0x290u),p2y=psx_mod_read_word(p2+28u),p1heading=psx_mod_read_half(gp+v->heading),p2heading=psx_mod_read_word(s+P2_HEADING);
    uint32_t p1table[BODY_PARTS],p1body[BODY_PARTS][NODE_BYTES/4u],p2body[BODY_PARTS][NODE_BYTES/4u];
    for(unsigned i=0;i<BODY_PARTS;++i){p1table[i]=psx_mod_read_word(d->table+4u*i);const uint32_t b=psx_mod_read_word(private_table+4u*i);if(!ram(p1table[i],NODE_BYTES)||b<private_heap||b>private_end-NODE_BYTES)return 0;for(unsigned j=0;j<NODE_BYTES/4u;++j){p1body[i][j]=psx_mod_read_word(p1table[i]+4u*j);p2body[i][j]=psx_mod_read_word(b+4u*j);}}
    uint32_t local[NATIVE_ACTOR_BANK_FIELDS];native_actor_bank_capture(d->level,local);NativeCameraState cam;native_camera_capture(d,&cam);
    if(r->seat){
        for(unsigned i=0;i<NATIVE_ACTOR_BANK_FIELDS;++i)local[i]=psx_mod_read_word(s+CONTEXT_BANK+4u*i);
        cam=(NativeCameraState){psx_mod_read_word(s+P2_CAMERA_YAW),psx_mod_read_word(s+P2_CAMERA_PITCH),psx_mod_read_word(s+P2_CAMERA_DISTANCE),psx_mod_read_word(s+P2_VIEW_YAW),psx_mod_read_word(s+P2_VIEW_PITCH),psx_mod_read_word(s+P2_VIEW_DISTANCE),psx_mod_read_word(s+P2_VIEW_CENTER_X),psx_mod_read_word(s+P2_VIEW_CENTER_Z),psx_mod_read_word(s+P2_VIEW_ORIGIN_X),psx_mod_read_word(s+P2_VIEW_ORIGIN_Y),psx_mod_read_word(s+P2_VIEW_ORIGIN_Z),psx_mod_read_word(s+P2_NATIVE_CAMERA_MODE)};
        native_actor_bank_project(d->level,local);psx_mod_write_word(d->root,p2);for(unsigned i=0;i<BODY_PARTS;++i)psx_mod_write_word(d->table+4u*i,psx_mod_read_word(private_table+4u*i));
    }
    const uint32_t native_light=psx_mod_read_word(gp+v->light_current);
    if(cam.distance==0u||cam.distance>32767u||native_light>31u)return 0;
    r->phase=1;campaign_render_call(cpu,v,v->background,0,0,0,0);
    campaign_camera_matrix(cpu,d,v,&cam);campaign_render_call(cpu,v,v->light_setup,0u,15u,0,0);campaign_render_call(cpu,v,v->light,13u,0,0,0);
    if(v->vis_count)psx_mod_write_byte(gp+v->vis_count,0u);
    for(unsigned i=0;i<36u;++i)psx_mod_write_byte(v->visibility+i,0u);
    psx_mod_write_half(gp+v->terrain_count,0u);view_clear_ot(v->terrain_ot);view_clear_ot(ot);psx_mod_write_word(gp+v->packet,gpu);
    r->phase=2;campaign_render_call(cpu,v,v->terrain,0,0,0,0);uint32_t cursor=0;
    if(!campaign_packet_cursor(d,v,gpu,end,&cursor)||!(r->terrain_packets=view_ot_packets(v->terrain_ot,gpu,cursor)))return 0;
    campaign_render_call(cpu,v,v->light,native_light,0,0,0);
    /* Original region traversal, same original dispatchers, in a disposable
     * replay. We deliberately do not execute the full game simulation loop. */
    r->phase=3;
    for(unsigned i=0;i<36u;++i)if(psx_mod_read_byte(v->visibility+i)==1u){
        psx_mod_write_byte(v->region_list+r->regions,(uint8_t)i);++r->regions;
    }
    if(!r->regions)return 0;
    psx_mod_write_byte(gp+v->region_count,(uint8_t)r->regions);
    const uint32_t world_start=cursor;
    for(unsigned i=0;i<r->regions;++i){const unsigned region=psx_mod_read_byte(v->region_list+i);
        campaign_render_call(cpu,v,v->region_special,region,0,0,0);campaign_render_call(cpu,v,v->region_static,region,0,0,0);campaign_render_call(cpu,v,v->region_platform,region,0,0,0);
        if(!campaign_packet_cursor(d,v,world_start,end,&cursor))return 0;
    }
    for(unsigned i=0;i<r->regions;++i){campaign_render_call(cpu,v,v->pickup,psx_mod_read_byte(v->region_list+i),0,0,0);if(!campaign_packet_cursor(d,v,world_start,end,&cursor))return 0;}
#ifdef BTJ_COOP_TEST_RENDER09_DIAG
    const char *diag09=getenv("BTJ_COOP_TEST_RENDER09");
    if(d->level!=9u||!diag09||strcmp(diag09,"skip-effects"))
#endif
    campaign_render_call(cpu,v,v->effects,0,0,0,0);
    if(!campaign_packet_cursor(d,v,world_start,end,&cursor))return 0;
    r->world_packets=campaign_native_packets(ot,world_start,cursor);
    if(cursor>world_start&&!r->world_packets)return 0;
    /* Restore actual canonical actor poses following the disposable world
     * draw. The same stock body entry draws both actors. */
    r->phase=4;native_actor_bank_project(d->level,local);
    psx_mod_write_word(d->root,p1);for(unsigned i=0;i<BODY_PARTS;++i){const uint32_t b=psx_mod_read_word(private_table+4u*i);psx_mod_write_word(d->table+4u*i,p1table[i]);for(unsigned j=0;j<NODE_BYTES/4u;++j){psx_mod_write_word(p1table[i]+4u*j,p1body[i][j]);psx_mod_write_word(b+4u*j,p2body[i][j]);}}
    campaign_camera_matrix(cpu,d,v,&cam);campaign_render_call(cpu,v,v->light,native_light,0,0,0);
    campaign_render_body(cpu,d,v,&cam,p1,ot,v->output,p1heading,p1y);
    psx_mod_write_word(p2+4u,p1body[0][1]);psx_mod_write_word(p2+0x40u,p1body[0][0x40u/4u]);
    campaign_render_body(cpu,d,v,&cam,p2,ot,s+P2_OUTPUT_OFFSET,p2heading,p2y);
    if(!campaign_packet_cursor(d,v,world_start,end,&cursor))return 0;
    const unsigned all=campaign_native_packets(ot,world_start,cursor);if(!all||all<=r->world_packets)return 0;r->body_packets=all-r->world_packets;
    r->phase=5;campaign_render_call(cpu,v,v->dma,v->terrain_ot+OT_BYTES-4u,0,0,0);campaign_render_call(cpu,v,v->dma,ot+OT_BYTES-4u,0,0,0);
    view_clear_ot(ot);const uint32_t hud_start=cursor;
    if(r->seat){native_actor_bank_project(d->level,local);native_stage_write(d,0x2bcu,psx_mod_read_word(s+P2_HEALTH));native_stage_write(d,0x2c4u,psx_mod_read_word(s+P2_HEALTH));native_stage_write(d,0x27cu,psx_mod_read_word(s+P2_LIVES));native_stage_write(d,0x380u,psx_mod_read_word(s+P2_CRYSTAL_BALANCE));}
    r->phase=6;campaign_render_call(cpu,v,v->hud,0,0,0,0);if(!campaign_packet_cursor(d,v,hud_start,end,&cursor))return 0;
    r->hud_packets=campaign_native_packets(ot,hud_start,cursor);if(!r->hud_packets)return 0;
    campaign_render_call(cpu,v,v->dma,ot+OT_BYTES-4u,0,0,0);r->phase=7;
    if(!btj_snapshot_view_finish(&r->host)){r->escaped=1;return 0;}
    (void)alpha;return 1;
}
static void campaign_render_flip(CPUState *cpu,const NativeActorRuntimeContract *d,const NativeRenderBinding *v,uint32_t tick) {
    const uint32_t s=private_storage;const unsigned seat=psx_netplay_local_slot();
#ifdef BTJ_COOP_TEST_RENDER09_DIAG
    const char *diag09=getenv("BTJ_COOP_TEST_RENDER09");
    if(d->level==9u&&diag09&&!strcmp(diag09,"off"))return;
#endif
    if(!cpu||cpu->gpr[28]!=d->gp||cpu->gpr[31]!=v->flip_return||!s||seat>1u||!psx_netplay_active()||!psx_mod_read_word(s+P2_VIEW_VALID)||psx_mod_read_word(s+P2_READY)!=1u||native_stage_read(d,0x258u)!=UINT32_MAX||local_view_last_tick==tick||tick-psx_mod_read_word(s+P2_VIEW_TICK)>6u||!campaign_render_identity(v)||!btj_snapshot_ready())return;
    const unsigned status=psx_mod_render_local_view_status();if(status!=PSX_MOD_RENDER_PASS_READY)return;
    const unsigned ri=psx_mod_read_word(d->gp+v->display_index);if(ri>1u)return;const uint32_t rr=v->rect_base+ri*8u;
    PSXModRenderPass rect={sizeof rect,0,psx_mod_read_half(rr),psx_mod_read_half(rr+2u),psx_mod_read_half(rr+4u),psx_mod_read_half(rr+6u)};
    GpuDrawArea area;gpu_get_draw_area(&area);if(rect.w!=320u||rect.h!=240u||rect.x+rect.w>1024u||rect.y+rect.h>512u||area.left>rect.x||area.top>rect.y||area.right+1u<rect.x+rect.w||area.bottom+1u<rect.y+rect.h)return;
    local_view_last_tick=tick;++local_view_attempts;
    const uint32_t before=actor_digest();CampaignRenderPass r={.d=d,.v=v,.rect=&rect,.host=btj_snapshot_view_begin(),.seat=seat};
    const int ok=psx_mod_render_local_view(cpu,&rect,campaign_render_scene,&r);const int host_ok=btj_snapshot_view_finish(&r.host);const uint32_t after=actor_digest();
    if(ok&&host_ok&&!r.escaped&&before==after)++local_view_commits;
    if(trace())fprintf(stderr,"BTJ_CAMPAIGN_RENDER level=%u seat=%u tick=%u ok=%d phase=%u terrain=%u regions=%u world=%u bodies=%u hud=%u state=%08x/%08x host=%d\n",d->level,seat,tick,ok&&host_ok&&!r.escaped&&before==after,r.phase,r.terrain_packets,r.regions,r.world_packets,r.body_packets,r.hud_packets,before,after,host_ok&&!r.escaped);
}
#endif
