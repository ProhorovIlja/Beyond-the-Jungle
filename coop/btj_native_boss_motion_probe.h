/* Reuse the stock actor projection and uncharged original-code execution.
 * Explicit diagnostic only. The original controller and actor-motion routine
 * execute with the private body and source-derived movement fields. Main RAM,
 * CPU and scratchpad are restored; no boss/world effects are accepted here. */
#include "btj_native_boss_motion_contract.h"
#include "btj_native_boss_camera.h"
#include "btj_native_boss_contact_contract.h"
#define BOSS_BANK 0x1100u
#define BOSS_STEPS 0x11f0u
#define BOSS_LAST 0x11f4u
#define BOSS_FINISH_ANCHOR 0x1200u
#define BOSS_FINISH_SEAT 0x120cu
#define BOSS_FINISH_TICK 0x1210u
#define BOSS_FINISH_VALID 0x1214u
#define BOSS_FINISH_P1_STATE 0x1218u
#define BOSS_FINISH_P1_FRAME 0x121cu
#define BOSS_CHAIN_READY 0x1220u
#define BOSS_CHAIN_COMMIT 0x1224u
#define BOSS_CHUTE_EXIT_READY 0x126cu
_Static_assert(BOSS_CHUTE_EXIT_READY+4u<=ARENA_BYTES,"source chute readiness");
_Static_assert(BOSS_CHAIN_COMMIT+4u<=ARENA_BYTES,"boss chain state");
_Static_assert(BOSS_FINISH_P1_FRAME+4u<=ARENA_BYTES,"boss finish anchor");

_Static_assert(BOSS_BANK+60u*4u<=BOSS_STEPS&&BOSS_LAST+4u<=0x1200u,"boss movement bank");
#include "btj_native_boss_phase.h"
#include "btj_native_kryll_gun.h"
#include "btj_native_scourge_hit.h"
#include "btj_native_kryll_contact.h"
#ifdef BTJ_COOP_EXPERIMENTAL_BOSS_LIFECYCLE
#include "btj_native_boss_lifecycle.h"
#endif
/* The original single-actor choreography assumes Harry reaches its chute
 * entrance before it orders mode 25. Two independent actors may instead be
 * elsewhere when the common transition starts. Bind the entrance to the
 * authored forward conveyor tiles opened by the stock phase-3 script.
 * This is a one-shot scene-entry placement, not slide velocity or AI.
 * The original motion routine performs height, displacement and contact. */
static void scourge_chute_enter(uint32_t root,unsigned seat) {
    if(psx_mod_read_word(0x80063dccu)!=3u||
       (int32_t)psx_mod_read_word(0x8005c9ccu)<=0||
       (seat?((root&3u)||root<private_heap||root>private_end-NODE_BYTES):!ram(root,NODE_BYTES)))return;
    const uint32_t map=psx_mod_read_word(0x8005ccfcu);
    if(!ram(map,192u*63u))return;
    const int32_t x=(int32_t)psx_mod_read_word(0x80054df0u),z=(int32_t)psx_mod_read_word(0x80054df8u);
    const int32_t tx=x>>10,tz=z>>10;
    const uint32_t command=psx_mod_read_word(0x80065f3cu),mode=psx_mod_read_word(0x8005ca88u);
    /* Begin on the authored surface when the shared Leave Section
     * command orders animation 41, so the original root motion and
     * conveyor are synchronized with the original Baku frame timer.
     * Late mode-25 recovery is limited to the pre-chute entrance. */
    const int leave=(command==27u&&psx_mod_read_word(0x80065f64u)==41u);
    const int late=(psx_mod_read_word(0x80065dfcu)==1u&&(command==25u||(mode==25u&&tz<12)));
    if(!leave&&!late)return;
    if(!leave&&tx>=6&&tx<=8&&tz>=12&&tz<=61){
        const uint32_t t=map+12u*((unsigned)tz*16u+(unsigned)tx);
        if((psx_mod_read_byte(t+2u)&1u)&&psx_mod_read_byte(t+4u)==64u&&psx_mod_read_byte(t+5u)>0u)return;
    }
    /* Original chute controller clamps X to [6290,9106]; initial
     * stock tile group at row 12 has its forward surfaces at 6..8. */
    const unsigned col=tx<6?6u:tx>8?8u:(unsigned)tx;
    const uint32_t tile=map+12u*(12u*16u+col);
    if(!(psx_mod_read_byte(tile+2u)&1u)||psx_mod_read_byte(tile+4u)!=64u||!psx_mod_read_byte(tile+5u))return;
    /* The original shared animation starts on the approach immediately
     * before the conveyor, not on the moving surface itself. Starting
     * too early on row 12 can reach region 21 before Baku's stock frame
     * 215 End-of-Line action executes, preventing the next arena setup. */
    const unsigned row=leave?11u:12u;
    if(leave&&psx_mod_read_byte(map+12u*(row*16u+col))!=29u)return;
    const uint32_t nx=col*1024u+512u,nz=row*1024u+64u;
    psx_mod_write_word(0x80054df0u,nx);psx_mod_write_word(0x80054df8u,nz);
    psx_mod_write_word(root+24u,nx-psx_mod_read_word(0x80054500u));
    psx_mod_write_word(root+32u,nz-psx_mod_read_word(0x80054508u));
    if(trace())fprintf(stderr,"BTJ_SCOURGE_CHUTE_ENTRY tick=%u seat=%u source_tile=%u/%u xyz=%d/%d -> %u/%u\n",psx_netplay_sim_tick(),seat,col,row,x,z,nx,nz);
}
/* Native phase-5 source action attaches Harry to a real mechanism
 * through global 223. The stock mechanism renderer is skipped/culls
 * geometry when the primary actor is dead or far away. Refresh the
 * original mechanism vertices in the already isolated P2 camera/actor
 * transaction before native motion reads that source attachment. */
/* Source "Set Harry to Fall" requests authored mechanism 13 by
 * global 223. The single-player scene assumes Harry is centered on it;
 * independent co-op lanes can leave the survivor outside its footprint.
 * Align only to the actual requested source mechanism's authored X/Z.
 * Source controller/motion still own the fall, attachment and landing. */
static void scourge_section_attach(uint32_t root,unsigned seat) {
    if(psx_mod_read_word(0x80063dccu)!=5u||(int32_t)psx_mod_read_word(0x8005c9ccu)<=0||
       (seat?((root&3u)||root<private_heap||root>private_end-NODE_BYTES):!ram(root,NODE_BYTES)))return;
    const uint32_t i=psx_mod_read_word(0x80066004u),n=psx_mod_read_word(0x8005c914u);
    if(i!=13u||i>=n||n>256u)return;
    const uint32_t obj=0x8007ad04u+i*76u;
    if(psx_mod_read_byte(obj)!=22u)return;
    const uint32_t x=psx_mod_read_word(obj+4u),z=psx_mod_read_word(obj+12u);
    if(x>16384u||z<60000u||z>70000u)return;
    psx_mod_write_word(0x80054df0u,x);psx_mod_write_word(0x80054df8u,z);
    psx_mod_write_word(root+24u,x-psx_mod_read_word(0x80054500u));
    psx_mod_write_word(root+32u,z-psx_mod_read_word(0x80054508u));
    if(trace())fprintf(stderr,"BTJ_SCOURGE_ATTACH_ENTRY tick=%u seat=%u index=%u xz=%u/%u\n",psx_netplay_sim_tick(),seat,i,x,z);
}
static int scourge_mechanism_refresh(CPUState *cpu,const NativeBossMotion *d,uint32_t ret,uint64_t *cycles) {
    if(d->level!=14u)return 0;
    /* The attachment persists into the next fight. Reuse the stock
     * refresh whenever any authored attachment remains active, not only
     * the transitional phase, so the first combat tick sees valid data. */
    int32_t index=(int32_t)psx_mod_read_word(0x80066004u);
    if(index<0)index=(int32_t)psx_mod_read_word(d->gp+0x2d0u);
    const uint32_t count=psx_mod_read_word(d->gp+0x1ecu);
    if(index<0||(uint32_t)index>=count||count>256u)return 0;
    if(!identity(0x8001f464u,"40bcc14573459031519cd2defe1b2c818a6f1bb3ef03f66e630e512e0f0be935")||
       !identity(0x8001bc3cu,"f39904111f227934cfddcbb55c2ed9e2b110953ee690f4154a276bb9f5ed4434"))return 0;
    const uint32_t obj=0x8007ad04u+76u*(uint32_t)index;
    const uint32_t model=psx_mod_read_word(obj+0x34u);
    const uint32_t vertex=ram(model,16u)?psx_mod_read_word(model+4u):0u;
    const int32_t old=ram(vertex,16u)?(int32_t)psx_mod_read_word(vertex+8u):0;
    int charged=0;
    (void)psx_mod_call_guest_uncharged_counted(cpu,0x8001f464u,ret,2u,0u,0u,0u,1000000u,&charged,cycles);
    const uint32_t refreshed=ram(model,16u)?psx_mod_read_word(model+4u):0u;
    const int32_t y=ram(refreshed,16u)?(int32_t)psx_mod_read_word(refreshed+8u):0;
    if(trace())fprintf(stderr,"BTJ_SCOURGE_MECHANISM_NATIVE tick=%u index=%d model=%08x vertex=%08x/%08x y=%d/%d cycles=%llu charged=%d\n",psx_netplay_sim_tick(),index,model,vertex,refreshed,old,y,(unsigned long long)*cycles,charged);
    if(trace())fprintf(stderr,"BTJ_SCOURGE_MECHANISM_BOUNDS tick=%u index=%d type=%u record=%d/%d/%d actor=%d/%d/%d origin=%d/%d/%d vertex=%d/%d/%d\n",psx_netplay_sim_tick(),index,psx_mod_read_byte(obj),(int32_t)psx_mod_read_word(obj+4u),(int32_t)psx_mod_read_word(obj+8u),(int32_t)psx_mod_read_word(obj+12u),(int32_t)psx_mod_read_word(0x80054df0u),(int32_t)psx_mod_read_word(0x80054df4u),(int32_t)psx_mod_read_word(0x80054df8u),(int32_t)psx_mod_read_word(0x80054500u),(int32_t)psx_mod_read_word(0x80054504u),(int32_t)psx_mod_read_word(0x80054508u),ram(refreshed,16u)?(int32_t)psx_mod_read_word(refreshed+4u):0,y,ram(refreshed,16u)?(int32_t)psx_mod_read_word(refreshed+12u):0);
    return !charged&&*cycles&&ram(refreshed,16u)&&y>-1000000&&y<1000000?1:-1;
}
static void boss_motion_probe(CPUState *cpu,const NativeBossController *control) {
    if(native_projection_probe_active||!g_psx_ram||g_psx_ram_mask!=0x1fffffu)return;
    const unsigned level=control->level;const uint32_t s=private_storage,tick=psx_netplay_sim_tick();
    /* The same guarded projection runs each original controller and
     * motion call pair. The two further profiles share the development campaign adapter.
     * Their source movement is qualified; complete battle effects and
     * independent rendering are still separate requirements. */
    if(level<12u||level>14u)return;
    const int gladiator=level==12u;
#ifdef BTJ_COOP_TEST_BOSS_ALL_MOTION
    static const uint32_t primary[]={0x8001c808u,0x8001da5cu,0x8001c85cu};
    if(control->entry!=primary[level-12u])return;
#else
    if(!gladiator||control->entry!=0x8001c808u)return;
#endif
    const NativeBossMotion *d=&native_boss_motion[level-12u];
    const uint32_t hp_address=d->gp+(gladiator?0x294u:0x2a4u);
    if(!identity(d->motion,d->entry_sha)||!identity(d->call,d->call_sha)||d->gp!=control->gp)return;
    const uint32_t p1=psx_mod_read_word(control->root),p2=psx_mod_read_word(s);
    if(!ram(p1,NODE_BYTES)||p2<private_heap||p2>private_end-NODE_BYTES||psx_mod_read_word(control->table)!=p1)return;
#ifdef BTJ_COOP_EXPERIMENTAL_BOSS_LIFECYCLE
    if(boss_lifecycle_mask(s)&2u)return;
#endif
    const uint32_t steps=psx_mod_read_word(s+BOSS_STEPS);
    if(level==13u){psx_mod_write_word(s+KRYLL_PICKUP_RULE,0u);psx_mod_write_word(s+KRYLL_PICKUP_ACTIVE,0u);}

    if(steps&&psx_mod_read_word(s+BOSS_LAST)==tick)return;
    /* The original chain wait animation belongs to the player who reaches
     * it. Do not replay the shared result or end-scene controller in P2. */
    if(gladiator&&(psx_mod_read_word(s+BOSS_CHAIN_READY)||psx_mod_read_word(d->gp+0x1c0u)))return;
    unsigned player_enabled=1u;
    if(!gladiator){
        /* The original native introduction cannot instantiate P2 yet.
         * Once initialized, however, stock scripted control-disable
         * gates zero the pad but STILL advance the actor's current state
         * and animation (especially Scourge's inter-section sequence).
         * Do not turn that short input lock into a permanent P2 freeze. */
        const unsigned enabled=psx_mod_read_word(level==13u?0x80070c40u:0x80065e4cu);
        player_enabled=enabled!=0u;
        const unsigned menu=psx_mod_read_word(d->gp+(level==13u?0x1b0u:0x160u))||
                            psx_mod_read_word(d->gp+(level==13u?0x19cu:0x164u))||
                            (level==13u&&psx_mod_read_word(d->gp+0x104u));
        if((!enabled&&!steps)||menu)return;
        if(!steps){
            const int32_t hp=(int32_t)psx_mod_read_word(hp_address);
            if(hp<=0||hp>255)return;
            for(unsigned k=0;k<3u;++k){
                const int32_t v=(int32_t)psx_mod_read_word(d->position+k*4u);
                const int32_t w=(int32_t)psx_mod_read_word(p1+24u+k*4u);
                if(v<-1000000||v>1000000||w<-1000000||w>1000000)return;
            }
        }
    }
    PsxNetPad second;if(!psx_netplay_actor_pad_for_port(1,&second))return;
    const uint32_t held=(~second.buttons)&0xffffu,old=psx_mod_read_word(s+P2_HELD);
    /* Initialize both seats as soon as the original boss is controllable.
     * Remain outside the canonical introduction and menu handlers. */
    const uint32_t first_state=psx_mod_read_word(d->state);
    if(!steps&&gladiator&&(first_state!=0u&&first_state!=1u&&first_state!=9u))return;
    if(!steps&&!gladiator&&first_state>56u)return;
    const uint32_t bytes=g_psx_ram_mask+1u;
    uint8_t *before=malloc(bytes),*projected=malloc(bytes);
    if(!before||!projected){free(before);free(projected);return;}
    uint32_t ext[ARENA_BYTES/4u],scratch[256],p1table[BODY_PARTS],bank[60],body[1424u/4u];
    const unsigned heap_bytes=private_end-private_heap;
    if(!heap_bytes||heap_bytes>sizeof body){free(before);free(projected);return;}
    uint32_t p1world[3],world_before[3],world_after[3];
    for(unsigned k=0;k<3u;++k)p1world[k]=psx_mod_read_word(d->position+k*4u);
    memcpy(before,g_psx_ram,bytes);
    for(unsigned i=0;i<ARENA_BYTES/4u;++i)ext[i]=psx_mod_read_word(s+i*4u);
    if(!steps&&!campaign_copy_native_body(control->root,control->table,s)){
        for(unsigned i=0;i<ARENA_BYTES/4u;++i)psx_mod_write_word(s+i*4u,ext[i]);
        free(before);free(projected);return;
    }
    for(unsigned i=0;i<256u;++i)scratch[i]=psx_mod_read_word(0x1f800000u+i*4u);
    for(unsigned i=0;i<BODY_PARTS;++i)p1table[i]=psx_mod_read_word(control->table+i*4u);
    psx_mod_write_word(control->root,p2);
    for(unsigned i=0;i<BODY_PARTS;++i)psx_mod_write_word(control->table+i*4u,psx_mod_read_word(private_table+i*4u));
    for(unsigned off=0;off<0xa00u;off+=4u){
        const uint32_t v=psx_mod_read_word(d->gp+off);
        for(unsigned i=0;i<BODY_PARTS;++i)if(v==p1table[i]){psx_mod_write_word(d->gp+off,psx_mod_read_word(private_table+i*4u));break;}
    }
    if(steps)for(unsigned i=0;i<d->count;++i)psx_mod_write_word(d->bank[i],psx_mod_read_word(s+BOSS_BANK+i*4u));
    const NativeBossCamera *camera=boss_camera_binding(level);
    const int camera_bound=boss_camera_project(camera,s);
    if(level==14u&&steps)scourge_chute_enter(p2,1u);
#ifdef BTJ_COOP_TEST_BOSS_VALVE
    /* Controlled QA only: use a real enabled original type-4 crank record.
     * Actual original contact/activation tests and real pad button stay intact. */
    int placed=0;
    if(gladiator&&steps&&held==6u&&psx_mod_read_word(d->gp+0x138u)==5u){
        const uint32_t vx=psx_mod_read_word(0x800609d4u),vz=psx_mod_read_word(0x800609dcu);
        psx_mod_write_word(d->position,vx);psx_mod_write_word(d->position+8u,vz);
        psx_mod_write_word(p2+24u,vx);psx_mod_write_word(p2+32u,vz);
        psx_mod_write_word(d->gp+0x278u,0);psx_mod_write_word(d->gp+0x27cu,0);
        if(trace())fprintf(stderr,"BTJ_BOSS_CHAIN_PLACE tick=%u seat=1 xyz=%d/%d\n",tick,(int32_t)vx,(int32_t)vz);
        placed=1;
    }else if(gladiator&&steps&&held==5u){
        const unsigned n=psx_mod_read_word(d->gp+0x128u),phase=psx_mod_read_word(d->gp+0x138u);
        if(phase==5u&&psx_mod_read_word(d->gp+0x34cu)==0u&&psx_mod_read_word(s+BOSS_FINISH_VALID)==1u){
            /* Controlled QA placement at the original final 3D geometry
             * reference, not a phase or personal hit-state write. Original motion and
             * proximity computation still own the result. */
            const uint32_t vx=psx_mod_read_word(0x80067f84u),vy=psx_mod_read_word(0x80067f88u),vz=psx_mod_read_word(0x80067f8cu);
            const uint32_t ax=psx_mod_read_word(s+BOSS_FINISH_ANCHOR),ay=psx_mod_read_word(s+BOSS_FINISH_ANCHOR+4u),az=psx_mod_read_word(s+BOSS_FINISH_ANCHOR+8u);
            const uint32_t dx=vx-ax,dy=vy-ay,dz=vz-az;
            psx_mod_write_word(d->position,psx_mod_read_word(d->position)+dx);psx_mod_write_word(d->position+8u,psx_mod_read_word(d->position+8u)+dz);
            psx_mod_write_word(d->position+4u,psx_mod_read_word(d->position+4u)+dy);
            psx_mod_write_word(d->gp+0x910u,psx_mod_read_word(d->gp+0x910u)+dy);
            psx_mod_write_word(p2+24u,psx_mod_read_word(p2+24u)+dx);psx_mod_write_word(p2+28u,psx_mod_read_word(p2+28u)+dy);psx_mod_write_word(p2+32u,psx_mod_read_word(p2+32u)+dz);
            psx_mod_write_word(d->gp+0x278u,0);psx_mod_write_word(d->gp+0x27cu,0);
            if(trace())fprintf(stderr,"BTJ_BOSS_FINAL_PLACE tick=%u reference=%d/%d/%d dy=%d\n",tick,(int32_t)vx,(int32_t)vy,(int32_t)vz,(int32_t)dy);
            placed=1;
        }else if(n<=256u&&phase>=1u&&phase<=4u){
            const NativeBossPhase *route=&native_boss_phases[phase-1u];
            for(unsigned k=0;k<n;++k){
                const uint32_t obj=0x8006eaacu+0x3cu*k;
                if(psx_mod_read_byte(obj)!=4u||!psx_mod_read_byte(obj+1u))continue;
                const uint32_t vx=psx_mod_read_word(obj+4u),vz=psx_mod_read_word(obj+12u);
                if((vx>>10)!=route->tile_x||(vz>>10)!=route->tile_z)continue;
                psx_mod_write_word(d->position,vx);psx_mod_write_word(d->position+8u,vz);
                psx_mod_write_word(p2+24u,vx);psx_mod_write_word(p2+32u,vz);
                psx_mod_write_word(d->gp+0x278u,0);psx_mod_write_word(d->gp+0x27cu,0);
                fprintf(stderr,"BTJ_BOSS_VALVE_PLACE tick=%u phase=%u slot=%u xyz=%d/%d/%d\n",tick,phase,k,(int32_t)vx,(int32_t)psx_mod_read_word(p2+28u),(int32_t)vz);
                placed=1;break;
            }
        }
    }
#endif
    const uint32_t x=psx_mod_read_word(p2+24u),z=psx_mod_read_word(p2+32u);
    const uint32_t hp_before=psx_mod_read_word(hp_address);
    for(unsigned k=0;k<3u;++k)world_before[k]=psx_mod_read_word(d->position+k*4u);

    const uint32_t h=player_enabled?(native_mask(held)&0xf0ffu):0u,pr=player_enabled?(native_mask(held&~old)&0xf0ffu):0u;
#ifdef BTJ_COOP_TEST_BOSS_VALVE
    const uint32_t held_native=placed?0u:h,pressed_native=placed?0u:pr;
#else
    const uint32_t held_native=h,pressed_native=pr;
#endif
#ifdef BTJ_COOP_TEST_KRYLL_GUN_FIXTURE
    /* Controlled QA positioning at one of the source cannon-adjacent
     * platform records. Do not write source contact, movement mode,
     * mount index, gun-enabled flag or reserve. The stock controller,
     * collision and input gate must establish those on subsequent frames. */
    if(level==13u&&steps&&(held==9u||held==10u||held==11u||held==12u)){
        const unsigned candidates[4]={0u,1u,63u,64u};
        const unsigned i=candidates[held-9u],n=psx_mod_read_word(KRYLL_GP+0x14cu);
        const uint32_t obj=0x800852c0u+76u*i;
        if(i<n&&n<=512u&&psx_mod_read_half(obj+2u)!=1u){
            for(unsigned k=0;k<3u;++k){
                uint32_t v=psx_mod_read_word(obj+4u+4u*k);
                psx_mod_write_word(d->position+4u*k,v);psx_mod_write_word(p2+24u+4u*k,v);
            }
            if(trace())fprintf(stderr,"BTJ_KRYLL_MOUNT_PLACE tick=%u platform=%u xyz=%d/%d/%d\n",tick,i,(int32_t)psx_mod_read_word(d->position),(int32_t)psx_mod_read_word(d->position+4u),(int32_t)psx_mod_read_word(d->position+8u));
        }
    }
    /* Private LAN-only starting-condition fixture: use the actual type-5
     * cannon and a stocked magazine. The original controller must fire,
     * allocate and debit the shot; no projectile or victory is injected. */
    if(level==13u&&steps&&held==3u&&psx_mod_read_word(s+KRYLL_P2_AMMO)==0u){
        const unsigned n=psx_mod_read_word(KRYLL_GP+0x178u);
        if(n<=256u)for(unsigned i=0;i<n;++i){
            const uint32_t obj=0x8006d1b4u+120u*i;
            if(psx_mod_read_byte(obj)!=5u)continue;
            psx_mod_write_word(KRYLL_GP+0x370u,8u);
            psx_mod_write_word(KRYLL_GP+0x2b8u,0x30u);
            psx_mod_write_word(KRYLL_GP+0x2bcu,0u);
            psx_mod_write_word(KRYLL_GP+0x2d0u,i);
            psx_mod_write_word(KRYLL_GP+0x2ccu,0xffffffffu);
            for(unsigned k=0;k<3u;++k){
                uint32_t v=psx_mod_read_word(obj+4u+k*4u);
                psx_mod_write_word(d->position+k*4u,v);
                psx_mod_write_word(p2+24u+k*4u,v);
            }
            /* Controlled distinct reserves: P1 four, P2 five. */
            psx_mod_write_word(s+KRYLL_P2_AMMO,5u);ext[KRYLL_P2_AMMO/4u]=5u;
            psx_mod_write_word(KRYLL_AMMO,4u);
            const uint32_t four=4u;memcpy(before+(KRYLL_AMMO&0x1fffffu),&four,4u);
            if(trace())fprintf(stderr,"BTJ_KRYLL_GUN_FIXTURE tick=%u index=%u ammo=5\n",tick,i);
            break;
        }
    }
#endif
    if(level==13u)psx_mod_write_word(KRYLL_GP+0x2b4u,0u);
    NativeKryllGun gun=kryll_gun_begin(level,before,s,cpu->gpr[4],held_native,pressed_native);
    memcpy(projected,g_psx_ram,bytes);
    probe_saved_cpu=*cpu;probe_blocked_reads=probe_blocked_writes=0;
    probe_private_start=s&0x1fffffffu;probe_private_end=probe_private_start+ARENA_BYTES;
    probe_gpu_start=probe_gpu_end=0;native_projection_probe_active=1;
    cpu->read_word=probe_read_word;cpu->read_half=probe_read_half;cpu->read_byte=probe_read_byte;
    cpu->write_word=probe_write_word;cpu->write_half=probe_write_half;cpu->write_byte=probe_write_byte;
    uint64_t control_cycles=0,motion_cycles=0,mech_cycles=0;int charged1=0,charged2=0;
    const int gun_geometry=kryll_gun_refresh(cpu,&gun,control->ret,&mech_cycles);
    uint64_t scourge_mech_cycles=0;
    const int scourge_geometry=scourge_mechanism_refresh(cpu,d,control->ret,&scourge_mech_cycles);
    if(level==14u&&scourge_geometry>0)scourge_section_attach(p2,1u);
    if(gun.geometry||scourge_geometry>0){
        memcpy(projected,g_psx_ram,bytes);
        *cpu=probe_saved_cpu;cpu->read_word=probe_read_word;cpu->read_half=probe_read_half;cpu->read_byte=probe_read_byte;
        cpu->write_word=probe_write_word;cpu->write_half=probe_write_half;cpu->write_byte=probe_write_byte;
    }
#ifdef BTJ_COOP_TEST_BOSS_LIFECYCLE_FIXTURE
    if(steps&&held==BOSS_DAMAGE_QA_CHORD)(void)boss_lifecycle_fixture_damage(cpu,boss_lifecycle(level),control->ret,1u);
#endif
    const uint32_t sc_phase=level==14u?psx_mod_read_word(0x80063dccu):0u;
    const uint32_t sc_command=level==14u?psx_mod_read_word(0x80065f3cu):0u;
    const uint32_t sc_anim=level==14u?psx_mod_read_word(0x80065f64u):0u;
    const uint32_t sc_before=level==14u?psx_mod_read_word(0x8005ca88u):0u;
    (void)psx_mod_call_guest_uncharged_counted(cpu,control->entry,control->ret,held_native,pressed_native,probe_saved_cpu.gpr[6],probe_saved_cpu.gpr[7],1000000u,&charged1,&control_cycles);
    const uint32_t sc_controller=level==14u?psx_mod_read_word(0x8005ca88u):0u;
    const uint32_t sc_controller_anim=level==14u?psx_mod_read_word(0x8005c9dcu):0u;
    kryll_gun_capture(&gun,projected);
    *cpu=probe_saved_cpu;cpu->read_word=probe_read_word;cpu->read_half=probe_read_half;cpu->read_byte=probe_read_byte;
    cpu->write_word=probe_write_word;cpu->write_half=probe_write_half;cpu->write_byte=probe_write_byte;
    (void)psx_mod_call_guest_uncharged_counted(cpu,d->motion,d->ret,0u,0u,0u,0u,1000000u,&charged2,&motion_cycles);
#ifdef BTJ_COOP_TEST_KRYLL_GUN_FIXTURE
    uint32_t pickup_fixture_index=0xffffffffu,pickup_old_index=0u;
    if(level==13u&&steps&&held==6u&&psx_mod_read_word(s+KRYLL_P2_AMMO)==0u){
        const unsigned n=psx_mod_read_word(KRYLL_GP+0x178u);
        for(unsigned i=7u;i<9u&&i<n;++i){
            const uint32_t obj=0x8006d1b4u+120u*i;
            if(psx_mod_read_byte(obj)!=4u)continue;
            /* Controlled initial availability and placement only; neither
             * the actual contact flag nor the ammo grant is injected. */
            psx_mod_write_word(obj+0x64u,1u);
            const uint32_t one=1u;memcpy(before+((obj+0x64u)&0x1fffffu),&one,4u);
            for(unsigned k=0;k<3u;++k){
                const uint32_t v=psx_mod_read_word(obj+4u+k*4u);
                psx_mod_write_word(d->position+k*4u,v);
                psx_mod_write_word(p2+24u+k*4u,v);
            }
            pickup_old_index=psx_mod_read_word(KRYLL_GP+0x2d0u);
            psx_mod_write_word(KRYLL_GP+0x2d0u,i);
            pickup_fixture_index=i;
            if(trace())fprintf(stderr,"BTJ_KRYLL_AMMO_FIXTURE tick=%u index=%u\n",tick,i);
            break;
        }
    }
#endif
    const uint32_t state_before_contact=psx_mod_read_word(d->state);
    const uint32_t sc_motion=level==14u?psx_mod_read_word(0x8005ca88u):0u;
    const uint32_t hp_after_motion=psx_mod_read_word(hp_address);
    const uint32_t phase_before=gladiator?psx_mod_read_word(d->gp+0x138u):0u;
    const uint32_t action=gladiator?psx_mod_read_word(d->gp+0x300u):0u,tile_x=gladiator?psx_mod_read_word(d->gp+0x790u):0u,tile_z=gladiator?psx_mod_read_word(d->gp+0x794u):0u;

    uint64_t contact_cycles=0;int contact_charged=0,contact_called=0;
    const NativeBossContact *contact=&native_boss_contacts[level-12u];
    const int contact_enabled=gladiator?
        (psx_mod_read_word(d->gp+0x2f0u)&&!psx_mod_read_word(d->gp+0x41cu)&&!psx_mod_read_word(d->gp+0x1bcu)&&
         (int32_t)psx_mod_read_word(d->gp+0x1c4u)<2):level==13u?
        (!psx_mod_read_word(d->gp+0x2f0u)&&!psx_mod_read_word(d->gp+0x1b0u)):
        (!psx_mod_read_word(d->gp+0x2e8u)&&psx_mod_read_word(d->gp+0x360u)!=19u&&
         !psx_mod_read_word(d->gp+0x1a8u)&&!psx_mod_read_word(d->gp+0x160u)&&
         (int32_t)psx_mod_read_word(d->gp+0x324u)>=3);
    uint32_t scourge_target[3]={0};
    const unsigned scourge_joints=level==14u?scourge_rebase_targets(before,scourge_target):0u;
#ifdef BTJ_COOP_TEST_SCOURGE_HIT_FIXTURE
    scourge_fixture_enabled=level==14u&&steps&&held==0x8003u?scourge_joints:0u;
    scourge_fixture_placed=0u;memcpy(scourge_fixture_xyz,scourge_target,sizeof scourge_target);
#endif
    NativeScourgeHit scourge=scourge_hit_begin(level);
    NativeKryllContact djinn=kryll_contact_begin(level);
#ifdef BTJ_COOP_TEST_KRYLL_GUN_FIXTURE
    kryll_djinn_fixture=level==13u&&steps&&held==0x8003u;
    kryll_djinn_placed=0u;kryll_djinn_point=0u;
    if(kryll_djinn_fixture&&trace())fprintf(stderr,"BTJ_KRYLL_DJINN_CONTACT tick=%u count=%u type=%u active=%u cooldown=%u mode=%u enabled=%d\n",tick,djinn.count,psx_mod_read_byte(KRYLL_ENEMY_BASE),djinn.active[0],djinn.cool[0],psx_mod_read_word(KRYLL_GP+0x370u),contact_enabled);
#endif
    /* Original native contact for each arena; Kryll and Bakuu include every
     * direct native HP debit call here. Use the existing personal actor
     * scope, exact original eligibility and original renderer output. */
    if(contact_enabled&&contact->level==level&&identity(contact->entry,contact->entry_sha)&&
       identity(contact->call,contact->call_sha)&&identity(contact->gate,contact->gate_sha)&&identity(contact->damage,contact->damage_sha)){
        *cpu=probe_saved_cpu;cpu->read_word=probe_read_word;cpu->read_half=probe_read_half;cpu->read_byte=probe_read_byte;
        cpu->write_word=probe_write_word;cpu->write_half=probe_write_half;cpu->write_byte=probe_write_byte;
        contact_called=1;
        (void)psx_mod_call_guest_uncharged_counted(cpu,contact->entry,contact->ret,0u,0u,0u,0u,1000000u,&contact_charged,&contact_cycles);
    }
#ifdef BTJ_COOP_TEST_KRYLL_GUN_FIXTURE
    if(pickup_fixture_index!=0xffffffffu){
        psx_mod_write_word(KRYLL_GP+0x2d0u,pickup_old_index);
        if(trace())fprintf(stderr,"BTJ_KRYLL_AMMO_CONTACT tick=%u expected=%u actual=%u called=%d\n",tick,pickup_fixture_index,psx_mod_read_word(KRYLL_GP+0x2b4u),contact_called);
    }
#endif
    kryll_contact_capture(&djinn);
#ifdef BTJ_COOP_TEST_KRYLL_GUN_FIXTURE
    if(kryll_djinn_placed)for(unsigned k=0;k<3;++k)psx_mod_write_word(0x8005fd80u+4u*k,kryll_djinn_old[k]);
    if(kryll_djinn_point)for(unsigned k=0;k<3;++k)psx_mod_write_word(kryll_djinn_point+4u+4u*k,kryll_djinn_point_old[k]);
    kryll_djinn_placed=kryll_djinn_fixture=kryll_djinn_point=0u;
#endif
    scourge_hit_capture(&scourge);
#ifdef BTJ_COOP_TEST_SCOURGE_HIT_FIXTURE
    if(scourge_fixture_placed)for(unsigned k=0;k<3u;++k)psx_mod_write_word(0x80054df0u+4u*k,scourge_fixture_original[k]);
    scourge_fixture_enabled=scourge_fixture_placed=0u;
#endif

    const uint32_t hp_after_contact=psx_mod_read_word(hp_address);
    if(level==14u&&trace()&&(sc_phase==4u||sc_anim==42u))
        fprintf(stderr,"BTJ_SCOURGE_SCRIPT_SEQUENCE tick=%u phase=%u command=%d anim=%d mode=%u/%u/%u/%u state=%u/%u/%u frame=%u input=%u contact=%d\n",tick,sc_phase,(int32_t)sc_command,(int32_t)sc_anim,sc_before,sc_controller,sc_motion,psx_mod_read_word(0x8005ca88u),sc_controller_anim,state_before_contact,psx_mod_read_word(d->state),psx_mod_read_word(d->frame),player_enabled,contact_called);
#ifdef BTJ_COOP_TEST_SCOURGE_HIT_FIXTURE
    /* Private representative traversal qualification at the original
     * authored chute exit box. Source region lookup and authored rule
     * own the trigger; no phase/control/region value is written here. */
    if(level==14u&&steps&&held==9u&&psx_mod_read_word(0x80063dccu)==3u&&psx_mod_read_word(0x80065dfcu)==1u){
        const unsigned region=21u;const uint32_t obj=0x8006fea4u+0x1cu*region;
        const uint32_t x0=psx_mod_read_word(obj),z0=psx_mod_read_word(obj+8u);
        const uint32_t w=psx_mod_read_half(obj+0x10u),h=psx_mod_read_half(obj+0x12u);
        if(w&&h&&w<20000u&&h<20000u){
            const uint32_t x1=x0+w/2u,z1=z0+h/2u;
            psx_mod_write_word(d->position,x1);psx_mod_write_word(d->position+8u,z1);
            psx_mod_write_word(p2+24u,x1-psx_mod_read_word(0x80054500u));psx_mod_write_word(p2+32u,z1-psx_mod_read_word(0x80054508u));
            if(trace())fprintf(stderr,"BTJ_SCOURGE_SECTION_PLACE tick=%u region=%u xz=%d/%d\n",tick,region,(int32_t)x1,(int32_t)z1);
        }
    }
#endif
    uint32_t camera_bank[BOSS_CAMERA_FIELDS]={0};uint64_t camera_cycles=0;
    const unsigned blocked_before=probe_blocked_reads+probe_blocked_writes;
    *cpu=probe_saved_cpu;cpu->read_word=probe_read_word;cpu->read_half=probe_read_half;cpu->read_byte=probe_read_byte;
    cpu->write_word=probe_write_word;cpu->write_half=probe_write_half;cpu->write_byte=probe_write_byte;
    const int camera_ok=camera_bound&&boss_camera_native(cpu,d,camera,camera_bank,&camera_cycles)&&blocked_before==probe_blocked_reads+probe_blocked_writes;
#ifdef BTJ_COOP_EXPERIMENTAL_BOSS_LIFECYCLE
    const NativeBossLifecycle *death=boss_lifecycle(level);
    const uint32_t mode_after_contact=psx_mod_read_word(death->mode);
#endif
    const uint32_t phase_after=gladiator?psx_mod_read_word(d->gp+0x138u):0u;
    const uint32_t phase_code=gladiator?psx_mod_read_word(d->gp+0x13cu):0u,phase_last=gladiator?psx_mod_read_word(d->gp+0x194u):0u;

    const uint32_t nx=psx_mod_read_word(p2+24u),nz=psx_mod_read_word(p2+32u);
    for(unsigned k=0;k<3u;++k)world_after[k]=psx_mod_read_word(d->position+k*4u);
    uint32_t finish_anchor[3]={0};if(gladiator)for(unsigned i=0;i<3u;++i)finish_anchor[i]=psx_mod_read_word(0x8006e474u+i*4u);

    const uint32_t state=psx_mod_read_word(d->state),frame=psx_mod_read_word(d->frame);
    const int root_ok=psx_mod_read_word(control->root)==p2&&psx_mod_read_word(control->table)==p2;
    unsigned old_body_words=0,other_words=0;
    for(uint32_t a=0;a<bytes;a+=4u)if(memcmp(projected+a,g_psx_ram+a,4u)){
        ++other_words;const uint32_t addr=0x80000000u+a;
        for(unsigned j=0;j<BODY_PARTS;++j)if(addr>=p1table[j]&&addr<p1table[j]+NODE_BYTES){++old_body_words;break;}
    }
    for(unsigned i=0;i<d->count;++i)bank[i]=psx_mod_read_word(d->bank[i]);
    for(unsigned i=0;i<heap_bytes/4u;++i)body[i]=psx_mod_read_word(private_heap+i*4u);
    *cpu=probe_saved_cpu;native_projection_probe_active=0;
    for(uint32_t a=0;a<bytes;a+=4u)if(memcmp(before+a,g_psx_ram+a,4u)){uint32_t v;memcpy(&v,before+a,4u);psx_mod_write_word(0x80000000u+a,v);}
    int restored=memcmp(before,g_psx_ram,bytes)==0;
    for(unsigned i=0;i<256u;++i){if(psx_mod_read_word(0x1f800000u+i*4u)!=scratch[i])psx_mod_write_word(0x1f800000u+i*4u,scratch[i]);if(psx_mod_read_word(0x1f800000u+i*4u)!=scratch[i])restored=0;}
    for(unsigned i=0;i<ARENA_BYTES/4u;++i){if(psx_mod_read_word(s+i*4u)!=ext[i])psx_mod_write_word(s+i*4u,ext[i]);if(psx_mod_read_word(s+i*4u)!=ext[i])restored=0;}
    free(before);free(projected);
    const int ok=gun_geometry&&scourge_geometry>=0&&restored&&root_ok&&!old_body_words&&!charged1&&!charged2&&control_cycles&&motion_cycles&&(!contact_called||(!contact_charged&&contact_cycles))&&!probe_blocked_reads&&!probe_blocked_writes;
    if(trace())fprintf(stderr,"BTJ_BOSS_MOTION_PROBE level=%u tick=%u step=%u input=%04x/%04x state=%u frame=%u position=%d/%d delta=%d/%d restored=%d p1body=%u dirty=%u blocked=%u/%u charged=%d/%d cycles=%llu/%llu valid=%d\n",
      level,tick,steps+1u,h,pr,state,frame,(int32_t)nx,(int32_t)nz,(int32_t)(nx-x),(int32_t)(nz-z),restored,old_body_words,other_words,probe_blocked_reads,probe_blocked_writes,charged1,charged2,(unsigned long long)control_cycles,(unsigned long long)motion_cycles,ok);
    if(trace())fprintf(stderr,"BTJ_BOSS_CONTACT tick=%u step=%u called=%d hp=%d/%d/%d p1hp=%d cycles=%llu charged=%d restored=%d valid=%d\n",
       tick,steps+1u,contact_called,(int32_t)hp_before,(int32_t)hp_after_motion,(int32_t)hp_after_contact,
       (int32_t)psx_mod_read_word(hp_address),(unsigned long long)contact_cycles,contact_charged,restored,ok);
    if(trace()&&(action||phase_before!=phase_after))
        fprintf(stderr,"BTJ_BOSS_VALVE_PROBE tick=%u phase=%u/%u action=%u tile=%u/%u phasecode=%u last=%u valid=%d\n",
            tick,phase_before,phase_after,action,tile_x,tile_z,phase_code,phase_last,ok);
    if(trace()&&!gladiator){
        const unsigned p1same=psx_mod_read_word(d->position)==p1world[0]&&psx_mod_read_word(d->position+4u)==p1world[1]&&psx_mod_read_word(d->position+8u)==p1world[2];
        fprintf(stderr,"BTJ_BOSS_NATIVE_WORLD level=%u tick=%u step=%u input=%04x before=%d/%d/%d after=%d/%d/%d p1_unchanged=%u valid=%u\n",
            level,tick,steps+1u,h,(int32_t)world_before[0],(int32_t)world_before[1],(int32_t)world_before[2],(int32_t)world_after[0],(int32_t)world_after[1],(int32_t)world_after[2],p1same,ok);
    }
    if(!ok)return;
    if(!kryll_gun_commit(&gun,s)||!kryll_contact_commit(&djinn,
#ifdef BTJ_COOP_EXPERIMENTAL_BOSS_LIFECYCLE
        boss_lifecycle_mask(s)&1u
#else
        0u
#endif
    ))return;
    if(!scourge_hit_commit(&scourge,
#ifdef BTJ_COOP_EXPERIMENTAL_BOSS_LIFECYCLE
        boss_lifecycle_mask(s)&1u
#else
        0u
#endif
    ))return;
    if(level==13u&&!gun.active)psx_mod_write_word(s+KRYLL_P2_COOLDOWN,psx_mod_read_word(s+KRYLL_P2_COOLDOWN)+1u);
    if(camera_ok){
        /* The existing stock camera selector already computes the
         * exact source authored region; reuse its existing private bank
         * for script operands rather than executing another lookup. */
        if(level==14u){
            const uint32_t region=boss_camera_saved(camera,camera_bank,0x8005ce98u);
            const uint32_t old=boss_camera_region_word(s,14u);
            if(trace()&&(!psx_mod_read_word(s+BOSS_CAMERA_VALID)||old!=region))
                fprintf(stderr,"BTJ_SCOURGE_SOURCE_REGION tick=%u p1=%d p2=%d\n",tick,(int32_t)psx_mod_read_word(0x8005ce98u),(int32_t)region);
        }
        for(unsigned i=0;i<camera->count;++i)psx_mod_write_word(s+BOSS_CAMERA_BANK+4u*i,camera_bank[i]);
        psx_mod_write_word(s+BOSS_CAMERA_VALID,1u);psx_mod_write_word(s+BOSS_CAMERA_TICK,tick);
        if(trace())fprintf(stderr,"BTJ_BOSS_CAMERA_NATIVE level=%u tick=%u p1=%d/%d/%d p2=%d/%d/%d distance=%u cycles=%llu restored=%d\n",
            level,tick,(int32_t)psx_mod_read_word(camera->origin),(int32_t)psx_mod_read_word(camera->origin+4u),(int32_t)psx_mod_read_word(camera->origin+8u),
            (int32_t)boss_camera_saved(camera,camera_bank,camera->origin),(int32_t)boss_camera_saved(camera,camera_bank,camera->origin+4u),(int32_t)boss_camera_saved(camera,camera_bank,camera->origin+8u),
            boss_camera_saved(camera,camera_bank,camera->gp+camera->distance),(unsigned long long)camera_cycles,restored);
    }else if(trace())fprintf(stderr,"BTJ_BOSS_CAMERA_REJECT level=%u tick=%u bound=%d cycles=%llu blocked=%u/%u\n",level,tick,camera_bound,(unsigned long long)camera_cycles,blocked_before,probe_blocked_reads+probe_blocked_writes);
    if(gladiator&&phase_after!=phase_before){
        if(!action||!contact_called||phase_after!=phase_before+1u||
           !boss_commit_phase(cpu,control,d,phase_before,phase_code,phase_last,tile_x,tile_z))return;
    }
    for(unsigned i=0;i<d->count;++i)psx_mod_write_word(s+BOSS_BANK+i*4u,bank[i]);
    for(unsigned i=0;i<heap_bytes/4u;++i)psx_mod_write_word(private_heap+i*4u,body[i]);
    if(gladiator){
        for(unsigned i=0;i<3u;++i)psx_mod_write_word(s+BOSS_FINISH_ANCHOR+i*4u,finish_anchor[i]);
        psx_mod_write_word(s+BOSS_FINISH_VALID,1u);
    }
    /* The authoritative original contact routine alone can enter state 16.
     * Preserve its actor-bank result as a ready seat; canonical P1 still
     * follows the same source radius gate before the single victory. */
    if(gladiator&&contact_called&&phase_before==5u&&phase_after==5u&&state_before_contact!=16u&&state==16u){
        psx_mod_write_word(s+BOSS_CHAIN_READY,1u);
        if(trace())fprintf(stderr,"BTJ_BOSS_CHAIN_READY tick=%u seat=1 native_state=16\n",tick);
    }
    const uint32_t hp=(int32_t)hp_after_contact>0?hp_after_contact:0u;
    psx_mod_write_word(s+P2_HEALTH,hp);
#ifdef BTJ_COOP_EXPERIMENTAL_BOSS_LIFECYCLE
    boss_lifecycle_mark(death,1u,(int32_t)hp_after_contact,mode_after_contact);
#endif
    if(psx_mod_read_word(s+P2_PICKUP_INIT)!=1u){
        const uint32_t options=psx_mod_read_word(d->gp+(gladiator?0xcu:level==13u?0xb0u:0xb8u));
        if(ram(options,0x1acu)){
            const uint32_t native_lives=psx_mod_read_half(options+0x1a2u);
            if(native_lives>0u&&native_lives<=99u){
                psx_mod_write_word(s+P2_LIVES,native_lives);
                psx_mod_write_word(s+P2_PICKUP_INIT,1u);
            }
        }
    }
    if(psx_mod_read_word(s+P2_PICKUP_INIT)==1u)psx_mod_write_word(s+P2_READY,1u);
    psx_mod_write_word(s+BOSS_STEPS,steps+1u);psx_mod_write_word(s+BOSS_LAST,tick);psx_mod_write_word(s+P2_HELD,held);
}
