/* One actual pinned-runtime batch for all original main-level constructors.
 * Private original EXE/PFT files are supplied; no extracted bytes emitted. */
#define BTJ_COOP_NATIVE_INTEGRATED 1
#include "btj_native_ingress.c"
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
        if(ok&&lifeok&&native_actor_lives(r)==5u&&historyok&&projected_ok&&restored_ok&&frameok&&resetok)++passed;
    }
    return passed==1u?0:1;
}
