/* One actual pinned-runtime batch for all original main-level constructors.
 * Private original EXE/PFT files are supplied; no extracted bytes emitted. */
#define BTJ_COOP_NATIVE_INTEGRATED 1
#include "btj_native_ingress.c"
#include "btj_native_world_binding.h"
#include "btj_native_enemy_binding.h"
#include "btj_native_mechanism_binding.h"
#include "btj_native_pickup_binding.h"
#include "btj_native_heal_binding.h"
#include "psx_cycles.h"
#include "psx_memory.h"
#include "psx_bios_backend.h"
#include "fntrace.h"
extern void memory_init(const char *);
extern uint32_t psx_read_word(uint32_t);
extern uint16_t psx_read_half(uint32_t);
extern uint8_t psx_read_byte(uint32_t);
extern void psx_write_word(uint32_t,uint32_t);
extern void psx_write_half(uint32_t,uint16_t);
extern void psx_write_byte(uint32_t,uint8_t);
static uint32_t u32(const unsigned char *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static int load_exe(const char *path) {
    FILE *f=fopen(path,"rb");unsigned char h[2048];
    if(!f)return 0;
    if(fread(h,1,sizeof h,f)!=sizeof h||memcmp(h,"PS-X EXE",8)){fclose(f);return 0;}
    const uint32_t base=u32(h+24),n=u32(h+28);
    if(!ram(base,n)){fclose(f);return 0;}
    const int ok=fread(g_psx_ram+(base&g_psx_ram_mask),1,n,f)==n;
    fclose(f);if(ok)dirty_ram_mark_executable_range(base&0x1fffffffu,n);
    return ok;
}
int main(int argc,char **argv) {
    if(argc!=4){fprintf(stderr,"usage: qualifier private-overlay-directory owned-bios level\n");return 2;}
    const unsigned selected=(unsigned)strtoul(argv[3],NULL,10);if(selected<1u||selected>NATIVE_ACTOR_FACTORY_COUNT)return 2;
    if(!psx_bios_activate(psx_bios_find("SCPH-1001")))return 1;
    psx_cycles_reset_for_boot();memory_init(argv[2]);
    /* The owned overlay has been loaded after game entry, so the existing
     * runtime must route the overwritten BIOS shell window as game RAM. */
    fntrace_restore_game_started(1);
    const uint32_t storage=psx_mod_alloc_guest_memory(ARENA_BYTES,16u);if(!storage)return 1;
    unsigned passed=0;
    for(unsigned i=selected-1u;i<selected;++i) {
        const NativeActorFactoryContract *d=&native_actor_factories[i];
        char path[2048];if(snprintf(path,sizeof path,"%s/level%02u.exe",argv[1],d->level)>=(int)sizeof path)return 1;
        if(!load_exe(path))return 1;
        if(snprintf(path,sizeof path,"%s/level%02u.pft",argv[1],d->level)>=(int)sizeof path)return 1;
        FILE *f=fopen(path,"rb");if(!f)return 1;
        const uint32_t source=0x801e0000u,sp=0x801f0000u;
        int ok=fread(g_psx_ram+(source&g_psx_ram_mask),1,1132u,f)==1132u;fclose(f);if(!ok)return 1;
        CPUState cpu={0};cpu.ld_which_t=0x20;cpu.gpr[28]=d->gp;cpu.gpr[29]=sp;cpu.gpr[31]=d->ret;
        cpu.read_word=psx_read_word;cpu.read_half=psx_read_half;cpu.read_byte=psx_read_byte;
        cpu.write_word=psx_write_word;cpu.write_half=psx_write_half;cpu.write_byte=psx_write_byte;
        for(unsigned j=0;j<ARENA_BYTES;j+=4u)psx_mod_write_word(storage+j,0u);
        psx_mod_write_word(d->root,0x801ef000u);psx_mod_write_word(sp+16u,0xaabbccddu);
        fprintf(stderr,"FACTORY_GUARD level=%u storage=%08x gp=%08x ra=%08x entry=%d call=%d template=%d sp=%d\n",d->level,storage,cpu.gpr[28],cpu.gpr[31],identity(d->entry,d->entry_sha),identity(d->call,d->call_sha),factory_template_identity(source,d->template_sha),ram(sp,20u));
        NativeActorFactoryResult out;
        ok=native_actor_factory(&cpu,d,source,sp,storage,&out);
        printf("FACTORY level=%u success=%d nodes=%u bytes=%u charged=%d p1root_preserved=%d\n",d->level,ok,out.nodes,
            out.end>=out.heap?out.end-out.heap:0u,out.charged,psx_mod_read_word(d->root)==0x801ef000u);
        fflush(stdout);
        /* Execute the same exact original life-debit span now used by the
         * integrated frame, with controlled per-player inputs. This is not
         * a whole level boot. L09's authentic halfword counter is preserved. */
        const NativeActorRuntimeContract *r=&native_actor_runtimes[i];
        uint64_t cycles=0;int lifeok=native_actor_runtime_identity(&cpu,r);
        psx_mod_write_word(r->debit,1u);native_actor_set_lives(r,5u);
        const uint32_t p1_lives=native_actor_lives(r);
        native_actor_set_lives(r,7u);
        lifeok=lifeok&&native_actor_life_debit(&cpu,r,&cycles)&&native_actor_lives(r)==6u&&cycles;
        native_actor_set_lives(r,p1_lives);
        native_actor_history_init(r,0x1234u,0x5678u,0x9abcu);
        int historyok=1;for(unsigned h=0;h<3u;++h)if(psx_mod_read_word(r->history[h])!=0x1234u||psx_mod_read_word(r->history[h]+4u)!=0x5678u||psx_mod_read_word(r->history[h]+8u)!=0x9abcu)historyok=0;
        printf("ORIGINAL_FRAME_CONTRACT level=%u identity=%d life=%d width=%u cycles=%llu restored=%d histories=%d\n",r->level,native_actor_runtime_identity(&cpu,r),lifeok,r->lives_width,(unsigned long long)cycles,native_actor_lives(r)==5u,historyok);
        uint32_t original[NATIVE_ACTOR_BANK_FIELDS],projected[NATIVE_ACTOR_BANK_FIELDS],got[NATIVE_ACTOR_BANK_FIELDS];
        uint8_t *ram_before=malloc(g_psx_ram_mask+1u);if(!ram_before)return 1;
        memcpy(ram_before,g_psx_ram,g_psx_ram_mask+1u);native_actor_bank_capture(r->level,original);
        unsigned fields=0;for(unsigned f=0;f<NATIVE_ACTOR_BANK_FIELDS;++f){
            unsigned width=native_actor_banks[i][f].width;fields+=width!=0;
            const uint32_t mask=width==1?255u:width==2?65535u:width==4?UINT32_MAX:0u;
            projected[f]=(original[f]^0xa55ac33cu)&mask;
        }
        native_actor_bank_project(r->level,projected);native_actor_bank_capture(r->level,got);
        const int projected_ok=!memcmp(projected,got,sizeof got);
        native_actor_bank_project(r->level,original);native_actor_bank_capture(r->level,got);
        const int restored_ok=!memcmp(original,got,sizeof got)&&!memcmp(ram_before,g_psx_ram,g_psx_ram_mask+1u);free(ram_before);
        printf("ORIGINAL_PERSONAL_BANK level=%u fields=%u projected=%d p1_and_world_restored=%d\n",r->level,fields,projected_ok,restored_ok);
        /* Execute the real per-frame timer and coordinate history spans in
         * the same pinned runtime after constructing the original body. */
        const NativeFrameSpans *frame=&native_frame_spans[i];
        const NativeActorBankField hurt=native_actor_banks[i][35],camera=native_actor_banks[i][37];
        native_actor_bank_set(hurt,9u);native_actor_bank_set(camera,10u);
        psx_mod_write_word(r->root,out.root);
        psx_mod_write_word(out.root+24u,100u);psx_mod_write_word(out.root+28u,200u);psx_mod_write_word(out.root+32u,300u);
        uint64_t frame_cycles=0;int frameok=native_actor_frame_span(&cpu,&frame->timer_pre,&frame_cycles)&&native_actor_frame_span(&cpu,&frame->timer,&frame_cycles)&&native_actor_bank_get(hurt)==8u&&native_actor_bank_get(camera)==9u;
        frameok=frameok&&native_actor_frame_span(&cpu,&frame->before_collision,&frame_cycles)&&psx_mod_read_word(r->history[0])==100u&&psx_mod_read_word(r->history[0]+4u)==200u&&psx_mod_read_word(r->history[0]+8u)==300u&&psx_mod_read_word(r->history[2])==0x1234u&&psx_mod_read_word(r->history[2]+4u)==0x5678u&&psx_mod_read_word(r->history[2]+8u)==0x9abcu;
        psx_mod_write_word(out.root+24u,101u);psx_mod_write_word(out.root+28u,202u);psx_mod_write_word(out.root+32u,303u);
        frameok=frameok&&native_actor_frame_span(&cpu,&frame->after_collision,&frame_cycles)&&psx_mod_read_word(r->history[1])==101u&&psx_mod_read_word(r->history[1]+4u)==202u&&psx_mod_read_word(r->history[1]+8u)==303u;
        psx_mod_write_word(r->root,0x801ef000u);
        printf("ORIGINAL_FRAME_SPANS level=%u timers_history=%d cycles=%llu p1root_preserved=%d\n",r->level,frameok,(unsigned long long)frame_cycles,psx_mod_read_word(r->root)==0x801ef000u);
        /* Original native checkpoint XYZ, HP, death flag and animation
         * restore spans, using the same actual body and checkpoint memory. */
        const NativeRespawnSpans *reset=&native_respawn_spans[i];
        psx_mod_write_word(r->root,out.root);
        psx_mod_write_word(r->checkpoint,123u);psx_mod_write_word(r->checkpoint+4u,456u);psx_mod_write_word(r->checkpoint+8u,789u);
        psx_mod_write_half(r->gp+r->health,17u);psx_mod_write_half(r->gp+r->health_display,19u);
        psx_mod_write_byte(r->gp+r->death,1u);psx_mod_write_half(r->gp+r->lock,7u);
        psx_mod_write_word(r->gp+r->state,39u);psx_mod_write_word(r->gp+r->frame,12u);
        uint64_t reset_cycles=0;int resetok=native_actor_frame_span(&cpu,&reset->restore,&reset_cycles)&&native_actor_frame_span(&cpu,&reset->state,&reset_cycles);
        resetok=resetok&&psx_mod_read_word(out.root+24u)==123u&&psx_mod_read_word(out.root+28u)==456u&&psx_mod_read_word(out.root+32u)==789u&&psx_mod_read_half(r->gp+r->health)==255u&&psx_mod_read_half(r->gp+r->health_display)==255u&&psx_mod_read_byte(r->gp+r->death)==0u&&psx_mod_read_word(r->gp+r->state)==0u&&psx_mod_read_word(r->gp+r->frame)==0u;
        psx_mod_write_word(r->root,0x801ef000u);
        printf("ORIGINAL_CHECKPOINT_RESTORE level=%u xyz_hp_state=%d cycles=%llu ground_wrapper=%u p1root_preserved=%d\n",r->level,resetok,(unsigned long long)reset_cycles,reset->ground!=0,psx_mod_read_word(r->root)==0x801ef000u);
        /* Real native P1 constructor alongside the original private P2
         * instance, then the actual shared stage dispatch and scene spawn
         * copy logic. No synthetic P1 model/tree. */
        const uint32_t src_ref=0x801eff00u,p1_alloc=0x801d0000u;
        psx_mod_write_word(r->gp,p1_alloc);psx_mod_write_word(r->gp+4u,p1_alloc);
        psx_mod_write_word(src_ref,source);psx_mod_write_word(sp+16u,d->count);psx_mod_write_word(d->count,0u);
        cpu.gpr[31]=d->ret;int native_charged=0;
        uint32_t p1result=psx_mod_call_guest_uncharged(&cpu,d->entry,d->ret,d->root,src_ref,d->table,0u,200000u,&native_charged);
        const uint32_t p1=psx_mod_read_word(d->root);private_storage=storage;private_table=out.table;private_heap=out.heap;private_end=out.end;
        uint8_t before_body[BODY_PARTS*NODE_BYTES],after_body[BODY_PARTS*NODE_BYTES];
        int poseok=p1result&&!native_charged&&p1!=out.root&&body_snapshot(d->table,0,before_body);
        if(poseok){psx_mod_write_word(p1+24u,987u);psx_mod_write_word(p1+28u,345u);psx_mod_write_word(p1+32u,654u);poseok=body_snapshot(d->table,0,before_body);}
        poseok=poseok&&campaign_copy_native_body(r->root,r->table,storage)&&body_snapshot(d->table,0,after_body)&&!memcmp(before_body,after_body,sizeof before_body)&&
            psx_mod_read_word(out.root+24u)==987u&&psx_mod_read_word(out.root+28u)==345u&&psx_mod_read_word(out.root+32u)==654u;
        cpu.gpr[31]=r->actor_return;int dispatch=native_stage_actor(&cpu,r->actor)==r;
        cpu.gpr[31]+=4u;dispatch=dispatch&&native_stage_actor(&cpu,r->actor)==NULL;cpu.gpr[31]-=4u;
        const uint32_t oldgp=cpu.gpr[28];cpu.gpr[28]^=4u;dispatch=dispatch&&native_stage_actor(&cpu,r->actor)==NULL;cpu.gpr[28]=oldgp;
        native_stage_write(r,0x27cu,5u);
        printf("ORIGINAL_STAGE_DISPATCH level=%u selector=%d native_pose_copy=%d p1_preserved=%d\n",r->level,dispatch,poseok,poseok);
        /* Original camera target/follow executed on actual native code,
         * controlled ordinary camera parameters and native actor body. */
        native_stage_write(r,0x1d0u,0u);native_stage_write(r,0x280u,0u);native_stage_write(r,0x7ecu,40u);native_stage_write(r,0x298u,0u);
        native_stage_write(r,0x290u,0u);native_stage_write(r,0x288u,0u);
        NativeCameraState cam_seed={3072u,224u,8600u,3000u,200u,8000u,987u,654u,987u,(uint32_t)-2000,654u,0u};native_camera_project(r,&cam_seed);
        uint64_t camcy=0;NativeCameraState camout={0};int camok=native_camera_original(&cpu,r,&camout,&camcy);
        printf("ORIGINAL_CAMERA level=%u success=%d yaw=%u pitch=%u distance=%u origin=%d/%d/%d cycles=%llu\n",r->level,camok,camout.yaw,camout.pitch,camout.distance,(int32_t)camout.ox,(int32_t)camout.oy,(int32_t)camout.oz,(unsigned long long)camcy);
        camok=camok&&camout.yaw==3002u&&camout.pitch==201u&&camout.distance==8037u;
        /* Use actual relocated RAM tables and native instruction identity.
         * Controlled region cases verify one append, no duplicate, malformed
         * list refusal. No simulated full-world gameplay claim. */
        const NativeWorldBinding *ww=&native_world_bindings[i];unsigned chosen=0,prior=0;
        int regionok=identity(ww->gate,ww->gate_sha)&&identity(ww->pickup_contact,ww->pickup_sha)&&psx_mod_read_word(ww->gate)==ww->gate_word&&psx_mod_read_word(ww->pickup_contact)==ww->pickup_word;
        psx_mod_write_byte(ww->gp+ww->region_count,3u);psx_mod_write_byte(ww->region_list,0u);psx_mod_write_byte(ww->region_list+1u,1u);psx_mod_write_byte(ww->region_list+2u,7u);psx_mod_write_byte(ww->visibility+35u,0u);
        regionok=regionok&&native_world_region_union(ww,40000u,40000u,&chosen,&prior)==1&&chosen==35u&&prior==3u&&psx_mod_read_byte(ww->gp+ww->region_count)==4u&&psx_mod_read_byte(ww->region_list+3u)==35u&&psx_mod_read_byte(ww->visibility+35u)==1u;
        regionok=regionok&&native_world_region_union(ww,40000u,40000u,&chosen,&prior)==0&&prior==4u&&psx_mod_read_byte(ww->region_list)==0u&&psx_mod_read_byte(ww->region_list+1u)==1u&&psx_mod_read_byte(ww->region_list+2u)==7u;
        psx_mod_write_byte(ww->region_list+2u,1u);regionok=regionok&&native_world_region_union(ww,40000u,40000u,&chosen,&prior)==-1&&psx_mod_read_byte(ww->gp+ww->region_count)==4u;
        printf("ORIGINAL_SHARED_REGION level=%u identity_and_union=%d\n",r->level,regionok);
        const NativePickupBinding *pp=&native_pickup_bindings[i];int pickupok=identity(pp->entry,pp->entry_sha)&&identity(pp->end,pp->end_sha)&&identity(pp->contact,pp->contact_sha)&&psx_mod_read_word(pp->contact)==pp->contact_word;
        for(unsigned j=0;j<pp->hook_count;++j)pickupok=pickupok&&identity(pp->hooks[j].pc,pp->hooks[j].sha)&&psx_mod_read_word(pp->hooks[j].pc)==pp->hooks[j].word;
        for(unsigned j=0;j<36u;++j)psx_mod_write_byte(pp->count+j,0u);
        psx_mod_write_byte(pp->count,1u);unsigned route_count=0;
        for(unsigned j=0;j<pp->route_count;++j){const NativePickupRoute *q=&pp->routes[j];unsigned stock=0,lives=0,n=0;
            psx_mod_write_byte(pp->types,(uint8_t)q->type);psx_mod_write_byte(pp->state,q->checkpoint?1u:2u);psx_mod_write_half(pp->timer,q->checkpoint?128u:100u);psx_mod_write_byte(storage+P2_PICKUP_LEDGER,0u);
            int valid=native_pickup_grant_plan(pp,storage,&stock,&lives,&n)&&stock==q->stock&&lives==q->life&&n==(!q->checkpoint);
            native_pickup_ledger_sync(pp,storage);valid=valid&&native_pickup_grant_plan(pp,storage,&stock,&lives,&n)&&!stock&&!lives&&!n;
            if(!q->checkpoint){psx_mod_write_byte(storage+P2_PICKUP_LEDGER,0u);psx_mod_write_half(pp->timer,99u);valid=valid&&!native_pickup_grant_plan(pp,storage,&stock,&lives,&n);}
            pickupok=pickupok&&valid;route_count+=valid;
        }
        printf("ORIGINAL_SHARED_PICKUP level=%u identity_and_routes=%d routes=%u/%u\n",r->level,pickupok,route_count,pp->route_count);
        const NativeHealBinding *hh=&native_heal_bindings[i];uint32_t hh_hp=0,hh_stock=0;uint64_t hh_cycles=0;
        int healok=identity(hh->gate,hh->gate_sha)&&psx_mod_read_word(hh->gate)==hh->gate_word&&native_heal_span_identity(hh);
        const uint32_t timer0=psx_mod_read_word(r->gp+hh->timer_offset);psx_mod_write_word(r->gp+hh->timer_offset,0u);
        const uint32_t hp0=psx_mod_read_half(r->gp+r->health),st0=psx_mod_read_word(r->gp+r->stock);
        healok=healok&&native_heal_projected(&cpu,r,hh,231u,3u,&hh_hp,&hh_stock,&hh_cycles)&&hh_hp==239u&&hh_stock==2u;
        hh_cycles=0;healok=healok&&native_heal_projected(&cpu,r,hh,251u,3u,&hh_hp,&hh_stock,&hh_cycles)&&hh_hp==255u&&hh_stock==2u;
        hh_cycles=0;healok=healok&&native_heal_projected(&cpu,r,hh,255u,3u,&hh_hp,&hh_stock,&hh_cycles)&&hh_hp==255u&&hh_stock==3u;
        hh_cycles=0;healok=healok&&native_heal_projected(&cpu,r,hh,231u,0u,&hh_hp,&hh_stock,&hh_cycles)&&hh_hp==231u&&!hh_stock;
        healok=healok&&hp0==psx_mod_read_half(r->gp+r->health)&&st0==psx_mod_read_word(r->gp+r->stock);psx_mod_write_word(r->gp+hh->timer_offset,timer0);
        printf("ORIGINAL_SHARED_HEAL level=%u type=%u native_span=%d independent_fields=%d\n",r->level,hh->heal_type,healok,healok);
        /* Native encounter binding qualifies every real original slot and
         * exact call/return identity. The controlled personal-bank mutation
         * verifies complete restoration; live AI execution is separate. */
        const NativeEnemyBinding *ee=&native_enemy_bindings[i];
        int enemyok=native_enemy_binding_identity(ee);unsigned entries=0,qualified=0;
        if(snprintf(path,sizeof path,"%s/level%02u.mon",argv[1],d->level)>=(int)sizeof path)return 1;
        f=fopen(path,"rb");if(!f)return 1;unsigned char orig[484];
        for(unsigned region=0;region<36u;++region){
            if(fread(orig,1,sizeof orig,f)!=sizeof orig){fclose(f);return 1;}
            const unsigned n=orig[480]; if(n>16u){fclose(f);return 1;}
            psx_mod_write_byte(ee->count+region,n);
            for(unsigned j=0;j<n;++j){const unsigned id=region*16u+j;const uint32_t a=ee->pos+16u*id,x=u32(orig+32u+16u*j),z=u32(orig+40u+16u*j);
                psx_mod_write_byte(ee->types+id,orig[336u+j]);psx_mod_write_word(a,x);psx_mod_write_word(a+4u,u32(orig+36u+16u*j));psx_mod_write_word(a+8u,z);
                psx_mod_write_word(p1+24u,x+1800u);psx_mod_write_word(p1+32u,z);psx_mod_write_word(out.root+24u,x);psx_mod_write_word(out.root+32u,z);unsigned chosen_id=UINT32_MAX;
                int v=native_enemy_choose(ee,p1,out.root,region,j,&chosen_id)&&chosen_id==id;
                psx_mod_write_word(p1+24u,x);psx_mod_write_word(p1+32u,z);
                v=v&&!native_enemy_choose(ee,p1,out.root,region,j,&chosen_id);++entries;qualified+=v;
            }
        }
        fclose(f);enemyok=enemyok&&entries==qualified&&entries>0u;
        uint32_t bank[NATIVE_ACTOR_BANK_FIELDS],last_bank[NATIVE_ACTOR_BANK_FIELDS];native_actor_bank_capture(r->level,bank);
        uint8_t *enemy_before=malloc(g_psx_ram_mask+1u);if(!enemy_before)return 1;memcpy(enemy_before,g_psx_ram,g_psx_ram_mask+1u);
        NativeEnemyPersonalScope scope;int scoped=native_enemy_scope_enter(&scope,r,out.root,out.table,bank,231u,7u,4u,0u,0u);
        if(scoped){
            scoped=psx_mod_read_word(r->root)==out.root&&psx_mod_read_half(r->gp+r->health)==231u&&native_actor_lives(r)==4u&&psx_mod_read_word(r->gp+r->stock)==7u;
            psx_mod_write_half(r->gp+r->health,207u);native_enemy_scope_leave(&scope,r,last_bank);
            scoped=scoped&&last_bank[23]==207u&&!memcmp(enemy_before,g_psx_ram,g_psx_ram_mask+1u);
        }
        free(enemy_before);enemyok=enemyok&&scoped;
        printf("ORIGINAL_SHARED_ENEMIES level=%u calls=%u slots=%u/%u scope_and_restore=%d identity=%d\n",r->level,ee->call_count,qualified,entries,scoped,enemyok);
        /* Source-native mechanism and static table layouts and remote
         * selection checked against every actual original placement.
         * Both-near/P1 priority is explicitly preserved. */
        int mechanismok=1;unsigned slotsall=0,qualifiedall=0;
        for(int32_t center=-100000;center<=100000;center+=4096)for(int32_t offset=-512;offset<=512;offset+=128){
            const uint32_t local=(uint32_t)center,actual=(uint32_t)(center+offset),wrapped=(uint32_t)(int32_t)(int16_t)actual;
            mechanismok=mechanismok&&native_world_anchor(wrapped,local)==actual;
        }
        printf("ORIGINAL_WORLD_ANCHOR level=%u signed_wrap=%d\n",r->level,mechanismok);
        for(unsigned kind=0;kind<2u;++kind){
            const NativeMechanismBinding *mm=&native_mechanism_bindings[i][kind];
            int ident=native_mechanism_identity(mm);
            if(snprintf(path,sizeof path,"%s/level%02u.%s",argv[1],d->level,kind?"obj":"mek")>=(int)sizeof path)return 1;
            f=fopen(path,"rb");if(!f)return 1;unsigned char orig_obj[868];const unsigned stride=kind?868u:772u;
            unsigned total=0,qualified_m=0;
            for(unsigned region=0;region<36u;++region){
                if(fread(orig_obj,1,stride,f)!=stride){fclose(f);return 1;}
                const unsigned n=orig_obj[stride-4u];if(n>32u){fclose(f);return 1;}psx_mod_write_byte(mm->count+region,n);
                for(unsigned j=0;j<n;++j){const unsigned id=region*32u+j,idx=id*16u;const uint32_t a=mm->positions+idx,x=u32(orig_obj+96u+16u*j),z=u32(orig_obj+104u+16u*j);
                    psx_mod_write_byte(mm->types+id,orig_obj[64u+j]);psx_mod_write_word(a,x);psx_mod_write_word(a+4u,u32(orig_obj+100u+16u*j));psx_mod_write_word(a+8u,z);
                    psx_mod_write_word(p1+24u,x+9000u);psx_mod_write_word(p1+32u,z);psx_mod_write_word(out.root+24u,x);psx_mod_write_word(out.root+32u,z);unsigned chosen_id=UINT32_MAX;
                    int v=native_mechanism_choose(mm,p1,out.root,idx,&chosen_id)&&chosen_id==id;
                    psx_mod_write_word(p1+24u,x+100u);v=v&&!native_mechanism_choose(mm,p1,out.root,idx,&chosen_id)&&native_mechanism_overlap(mm,p1,out.root,idx,&chosen_id)&&chosen_id==id;
                    psx_mod_write_word(p1+24u,x+9000u);psx_mod_write_word(out.root+24u,x+9000u);v=v&&!native_mechanism_choose(mm,p1,out.root,idx,&chosen_id)&&!native_mechanism_overlap(mm,p1,out.root,idx,&chosen_id);
                    psx_mod_write_word(out.root+24u,x);v=v&&!native_mechanism_overlap(mm,p1,out.root,idx,&chosen_id);
                    ++total;qualified_m+=v;
                }
            }
            fclose(f);printf("ORIGINAL_SHARED_MECHANISMS level=%u kind=%u slots=%u/%u identity=%d p1_priority_and_overlap=%d\n",r->level,kind,qualified_m,total,ident,total==qualified_m);
            mechanismok=mechanismok&&ident&&total==qualified_m;slotsall+=total;qualifiedall+=qualified_m;
        }
        {const NativeResultBinding *rr=&native_result_bindings[i];
            uint32_t a=native_result_intent(RESULT_ACTIVE,1,0),b=native_result_intent(a,0,1);
            uint32_t c=native_result_intent(RESULT_ACTIVE,0,1),d2=native_result_intent(c,0,0),e2=native_result_intent(d2,0,1),f2=native_result_intent(e2,1,0);
            const int resultok=native_result_identity(rr)&&(a&3u)==1u&&!(a&RESULT_DONE)&&(b&3u)==3u&&(b&RESULT_DONE)&&
                !(c&3u)&&!(d2&3u)&&(e2&3u)==2u&&!(e2&RESULT_DONE)&&(f2&RESULT_DONE)&&
                native_result_life_bonus(5u,3)==8u&&native_result_life_bonus(98u,3)==99u&&native_result_life_bonus(2u,0)==2u;
            printf("ORIGINAL_RESULT level=%u identity_and_both=%d personal_bonus=%d\n",rr->level,resultok,native_result_life_bonus(5u,3)==8u);
            mechanismok=mechanismok&&resultok;
        }
        {const NativeExitBinding *e=&native_exit_bindings[i];const NativeMechanismBinding *mm=&native_mechanism_bindings[i][1];
            const uint32_t x=psx_mod_read_word(mm->positions+16u*e->slot),z=psx_mod_read_word(mm->positions+16u*e->slot+8u);
            const uint32_t p2=out.root;
            psx_mod_write_word(p1+24u,x);psx_mod_write_word(p1+32u,z);psx_mod_write_word(p2+24u,x+9000u);psx_mod_write_word(p2+32u,z);
            int exitok=native_exit_identity(e)&&native_exit_near_mask(e,mm,p1,p2)==1u;
            psx_mod_write_word(p1+24u,x+9000u);psx_mod_write_word(p2+24u,x);exitok=exitok&&native_exit_near_mask(e,mm,p1,p2)==2u;
            psx_mod_write_word(p1+24u,x);exitok=exitok&&native_exit_near_mask(e,mm,p1,p2)==3u;
            psx_mod_write_word(p1+24u,x+9000u);psx_mod_write_word(p2+24u,x+9000u);exitok=exitok&&!native_exit_near_mask(e,mm,p1,p2);
            printf("ORIGINAL_LEVEL_EXIT level=%u type=%u slot=%u threshold=%u identity_and_both=%d\n",e->level,e->type,e->slot,e->threshold,exitok);
            mechanismok=mechanismok&&exitok;
        }
        for(unsigned j=0;j<NATIVE_ACTION_BINDING_COUNT;++j){const NativeActionBinding *a=&native_action_bindings[j];
            if(a->level!=r->level)continue;
            const int ok=native_action_identity(a)&&native_action_select(a,0u,12u)&&!native_action_select(a,12u,12u)&&
                !native_action_select(a,12u,0u)&&!native_action_select(a,64u,12u)&&!native_action_select(a,0u,64u);
            const NativeMechanismBinding *mm=&native_mechanism_bindings[i][a->kind];
            const NativeCameraBinding *cb=&native_camera_bindings[i];
            unsigned id=0;while(id/32u<36u&&!psx_mod_read_byte(mm->count+id/32u))id+=32u;
            if(id>=1152u)return 1;
            const uint32_t oldstate=psx_mod_read_word(r->gp+r->state);uint32_t oldanchor[3],pos[3];
            for(unsigned k=0;k<3u;++k){oldanchor[k]=psx_mod_read_word(a->output+0xb0u+4u*k);
                pos[k]=psx_mod_read_word(mm->positions+id*16u+4u*k)-psx_mod_read_word(cb->origin+4u*k);
                psx_mod_write_word(a->output+0xb0u+4u*k,pos[k]);}
            psx_mod_write_word(r->gp+r->state,12u);CPUState ac=cpu;ac.gpr[mm->index_reg]=id*16u;
            int near=0,far=1;int range=native_action_range(&ac,a,&near)&&near;
            psx_mod_write_word(a->output+0xb0u,pos[0]+10000u);range=range&&native_action_range(&ac,a,&far)&&!far;
            for(unsigned k=0;k<3u;++k)psx_mod_write_word(a->output+0xb0u+4u*k,oldanchor[k]);
            psx_mod_write_word(r->gp+r->state,oldstate);
            printf("ORIGINAL_BOUNDED_ACTION level=%u identity_and_priority=%d exact_range=%d near=%d far=%d\n",r->level,ok,range,near,far);mechanismok=mechanismok&&ok&&range;
        }
        if(mechanismok&&slotsall==qualifiedall&&enemyok&&healok&&pickupok&&regionok&&ok&&lifeok&&native_actor_lives(r)==5u&&historyok&&projected_ok&&restored_ok&&frameok&&resetok&&dispatch&&poseok&&camok)++passed;


    }
    return passed==1u?0:1;
}
