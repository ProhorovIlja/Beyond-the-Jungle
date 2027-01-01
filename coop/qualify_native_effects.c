/* One batch diagnostic using the actual pinned runtime interpreter, actual
 * owned Level01 executable and the production effect adapter. No gameplay
 * claim: actor/stock inputs are deliberately synthetic, all effect
 * instructions are original. No game bytes bundled or emitted. */
#define BTJ_COOP_NATIVE_INTEGRATED 1
#include "btj_native_ingress.c"
#include "psx_cycles.h"
#include "psx_memory.h"
extern void memory_init(const char *);
extern uint32_t psx_read_word(uint32_t);
extern uint16_t psx_read_half(uint32_t);
extern uint8_t psx_read_byte(uint32_t);
extern void psx_write_word(uint32_t,uint32_t);
extern void psx_write_half(uint32_t,uint16_t);
extern void psx_write_byte(uint32_t,uint8_t);
#define CHECK(x) do {if(!(x)){fprintf(stderr,"EFFECT_BATCH_FAIL line=%d expr=%s\n",__LINE__,#x);return 1;}}while(0)
static uint32_t u32(const unsigned char *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static int load_exe(const char *path) {
    FILE *f=fopen(path,"rb");unsigned char h[2048];
    if(!f)return 0;
    if(fread(h,1,sizeof h,f)!=sizeof h||memcmp(h,"PS-X EXE",8)){fclose(f);return 0;}
    const uint32_t base=u32(h+24),n=u32(h+28);
    if(!ram(base,n)){fclose(f);return 0;}
    const int ok=fread(g_psx_ram+(base&g_psx_ram_mask),1,n,f)==n;
    fclose(f);return ok;
}
int main(int argc,char **argv) {
    if(argc!=4){fprintf(stderr,"usage: qualifier owned-level01.exe owned-bios owned-mechanic.bin\n");return 2;}
    psx_cycles_reset_for_boot();memory_init(argv[2]);CHECK(load_exe(argv[1]));
    CPUState cpu={0};cpu.ld_which_t=0x20;cpu.gpr[28]=GP;cpu.gpr[29]=0x801f0000u;
    cpu.read_word=psx_read_word;cpu.read_half=psx_read_half;cpu.read_byte=psx_read_byte;
    cpu.write_word=psx_write_word;cpu.write_half=psx_write_half;cpu.write_byte=psx_write_byte;
    private_storage=psx_mod_alloc_guest_memory(ARENA_BYTES,16u);CHECK(private_storage);
    const uint32_t s=private_storage,p2=s+128u,p1=0x801e0000u;
    psx_mod_write_word(s,p2);psx_mod_write_word(s+INTEGRATED_STATUS,1u);
    psx_mod_write_word(ROOT_SLOT,p1);psx_mod_write_half(GP+0x2bcu,177u);
    psx_mod_write_word(GP+0x1d0u,8u);psx_mod_write_word(GP+0x1ccu,21u);
    psx_mod_write_word(GP+0x380u,19u);psx_mod_write_word(GP+0x2fcu,7u);
    psx_mod_write_word(cpu.gpr[29]+16u,0xaabbccddu);
    psx_mod_write_half(ENEMY_STATE+2u,0xab03u);
    psx_mod_write_word(s+P2_HEALTH,255u);psx_mod_write_word(s+P2_POSE_STATE,0u);
    NativeEffect e={0};
    CHECK(native_damage_effect(&cpu,1u,1u,&e));CHECK(e.hp==231u&&e.state==P2_HURT_STATE&&e.frame==0u);
    CHECK(psx_mod_read_half(ENEMY_STATE+2u)==0xab1du);
    CHECK(native_damage_effect(&cpu,2u,0u,&e));CHECK(e.hp==215u&&e.state==P2_TRAP_HURT_STATE);
    CHECK(native_damage_effect(&cpu,3u,0u,&e));CHECK(e.hp==199u&&e.state==P2_TRAP_HURT_STATE);
    psx_mod_write_word(s+P2_HEALTH,10u);CHECK(native_damage_effect(&cpu,2u,0u,&e));CHECK(e.hp==0u);
    CHECK(psx_mod_read_half(GP+0x2bcu)==177u&&psx_mod_read_word(GP+0x1d0u)==8u&&psx_mod_read_word(GP+0x1ccu)==21u);
    CHECK(psx_mod_read_word(cpu.gpr[29]+16u)==0xaabbccddu);
    /* Actual original station placement, controlled personal stock/HP. */
    unsigned char data[772u*36u];FILE *f=fopen(argv[3],"rb");CHECK(f);
    CHECK(fread(data,1,sizeof data,f)==sizeof data);fclose(f);
    const unsigned r=24u,j=0u,id=r*32u+j;const unsigned char *record=data+r*772u;
    CHECK(record[768]>j&&record[64+j]==1u);
    const uint32_t x=u32(record+96+j*16u),y=u32(record+100+j*16u),z=u32(record+104+j*16u);
    psx_mod_write_word(MECHANIC_POS+id*16u,x);psx_mod_write_word(MECHANIC_POS+id*16u+4u,y);
    psx_mod_write_word(MECHANIC_POS+id*16u+8u,z);psx_mod_write_byte(MECHANIC_TYPE+id,1u);
    psx_mod_write_word(p2+24u,x);psx_mod_write_word(p2+28u,y);psx_mod_write_word(p2+32u,z);
    psx_mod_write_word(s+P2_HEALTH,240u);psx_mod_write_word(s+P2_CRYSTAL_BALANCE,3u);
    psx_mod_write_word(GP+0x2e8u,0u);
    CHECK(native_station_effect(&cpu,r,j,&e));CHECK(e.hp==248u&&e.stock==2u&&e.hud==50u);
    CHECK(native_station_effect(&cpu,r,j,&e));CHECK(e.hp==255u&&e.stock==1u);
    CHECK(native_station_effect(&cpu,r,j,&e));CHECK(e.hp==255u&&e.stock==1u);
    psx_mod_write_word(s+P2_HEALTH,200u);psx_mod_write_word(GP+0x2e8u,1u);
    CHECK(native_station_effect(&cpu,r,j,&e));CHECK(e.hp==200u&&e.stock==1u);
    psx_mod_write_word(GP+0x2e8u,0u);psx_mod_write_word(p2+24u,x+300u);
    CHECK(native_station_effect(&cpu,r,j,&e));CHECK(e.hp==200u&&e.stock==1u);
    CHECK(psx_mod_read_word(ROOT_SLOT)==p1&&psx_mod_read_half(GP+0x2bcu)==177u&&psx_mod_read_word(GP+0x380u)==19u&&psx_mod_read_word(GP+0x2fcu)==7u);
    /* Original fatal trap's native flag/state/center snap; not a fake HP0. */
    const unsigned fr=19u,fj=0u,fid=fr*32u+fj;record=data+fr*772u;
    CHECK(record[768]>fj&&record[64+fj]==2u);
    const uint32_t fx=u32(record+96u),fz=u32(record+104u);
    psx_mod_write_word(MECHANIC_POS+fid*16u,fx);psx_mod_write_word(MECHANIC_POS+fid*16u+8u,fz);
    psx_mod_write_word(cpu.gpr[29]+0x298u,fr);psx_mod_write_word(cpu.gpr[29]+0x318u,0u);
    CHECK(native_fatal_effect(&cpu,fr,fj));CHECK(psx_mod_read_word(s+INTEGRATED_DEATH_PENDING)==1u);
    CHECK(psx_mod_read_word(s+P2_POSE_STATE)==33u&&psx_mod_read_word(s+P2_HEALTH)==255u);
    CHECK(psx_mod_read_word(p2+24u)==fx&&psx_mod_read_word(p2+32u)==fz);
    CHECK(psx_mod_read_word(ROOT_SLOT)==p1&&psx_mod_read_half(GP+0x2bcu)==177u&&psx_mod_read_word(GP+0x1d0u)==8u);
    /* The actual original instruction-edge queue must not run guest code.
     * Drain only from the same safe entry used by normal actor update. */
    psx_mod_write_word(s+INTEGRATED_DEATH_PENDING,0u);psx_mod_write_word(s+INTEGRATED_DEATH_LOCK,0u);
    psx_mod_write_word(s+P2_HEALTH,255u);psx_mod_write_word(s+P2_POSE_STATE,P2_IDLE_STATE);
    psx_mod_write_half(ENEMY_STATE+2u,0xab03u);
    CHECK(native_effect_queue(1u,1u,0u,10u));CHECK(native_effect_queue(1u,1u,0u,10u));
    CHECK(native_effect_queue(2u,0u,0u,10u));CHECK(native_effect_queue(3u,1u,0u,10u));
    CHECK(psx_mod_read_word(s+EFFECT_QUEUE_COUNT)==3u&&psx_mod_read_word(s+P2_HEALTH)==255u);
    CHECK(psx_mod_read_half(ENEMY_STATE+2u)==0xab03u);
    native_effect_drain(&cpu,10u);
    CHECK(psx_mod_read_word(s+EFFECT_QUEUE_COUNT)==0u&&psx_mod_read_word(s+P2_HEALTH)==215u);
    CHECK(psx_mod_read_word(s+P2_POSE_STATE)==P2_TRAP_HURT_STATE&&psx_mod_read_half(ENEMY_STATE+2u)==0xab1du);
    CHECK(psx_mod_read_half(GP+0x2bcu)==177u&&psx_mod_read_word(GP+0x1d0u)==8u);
    psx_mod_write_word(s+P2_POSE_STATE,P2_IDLE_STATE);
    CHECK(native_effect_queue(4u,fid,0u,11u));
    CHECK(psx_mod_read_word(s+INTEGRATED_DEATH_PENDING)==0u);
    native_effect_drain(&cpu,11u);
    CHECK(psx_mod_read_word(s+INTEGRATED_DEATH_PENDING)==1u&&psx_mod_read_word(s+EFFECT_QUEUE_COUNT)==0u);
    puts("EFFECT_BATCH_PASS actual_original_spans=1 enemy=1 polygon=1 sweep=1 underflow=1 station=5 fatal=1 deferred_queue=1 p1_restored=1");
    return 0;
}
