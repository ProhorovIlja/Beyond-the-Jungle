/* One actual pinned-runtime constructor pass for each owned boss overlay.
 * This qualifies the common native Harry allocator, not boss gameplay. */
#define BTJ_COOP_NATIVE_INTEGRATED 1
#include "btj_native_ingress.c"
#include "btj_native_boss_factory_contract.h"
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
int main(int argc,char **argv){
    if(argc!=4)return 2;
    unsigned sel=(unsigned)strtoul(argv[3],NULL,10);if(sel>=3u)return 2;
    if(!psx_bios_activate(psx_bios_find("SCPH-1001")))return 1;
    psx_cycles_reset_for_boot();memory_init(argv[2]);fntrace_restore_game_started(1);
    const uint32_t storage=psx_mod_alloc_guest_memory(ARENA_BYTES,16u);if(!storage)return 1;
    const NativeActorFactoryContract *d=&native_boss_factories[sel];
    const char *names[]={"pitfall_gladlev_boss.exe","pitfall_kryllev_boss2.exe","pitfall_bakulev_boss4.exe"};
    const char *templates[]={"gladlev.pft","kryllev.pft","bakulev.pft"};
    char path[2048];if(snprintf(path,sizeof path,"%s/%s",argv[1],names[sel])>=(int)sizeof path||!load_exe(path))return 1;
    if(snprintf(path,sizeof path,"%s/%s",argv[1],templates[sel])>=(int)sizeof path)return 1;
    FILE *f=fopen(path,"rb");if(!f)return 1;
    const uint32_t source=0x801e0000u,sp=0x801f0000u;
    int readok=fread(g_psx_ram+(source&g_psx_ram_mask),1,d->template_bytes,f)==d->template_bytes;fclose(f);if(!readok)return 1;
    CPUState cpu={0};cpu.ld_which_t=0x20;cpu.gpr[28]=d->gp;cpu.gpr[29]=sp;cpu.gpr[31]=d->ret;
    cpu.read_word=psx_read_word;cpu.read_half=psx_read_half;cpu.read_byte=psx_read_byte;
    cpu.write_word=psx_write_word;cpu.write_half=psx_write_half;cpu.write_byte=psx_write_byte;
    for(unsigned j=0;j<ARENA_BYTES;j+=4u)psx_mod_write_word(storage+j,0u);
    psx_mod_write_word(d->root,0x801ef000u);psx_mod_write_word(sp+16u,0xaabbccddu);
    NativeActorFactoryResult out;int ok=native_actor_factory(&cpu,d,source,sp,storage,&out);
    printf("ORIGINAL_BOSS_FACTORY arena=%u success=%d template=%u nodes=%u bytes=%u charged=%d p1root_preserved=%d\n",
        d->level,ok,d->template_bytes,out.nodes,out.end>=out.heap?out.end-out.heap:0u,out.charged,psx_mod_read_word(d->root)==0x801ef000u);
    return ok?0:1;
}
