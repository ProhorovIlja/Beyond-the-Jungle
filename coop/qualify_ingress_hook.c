/* Developer harness of the actual title hook using locally owned Level 01 EXE
 * and HARRY.PFT bytes only. No copyrighted input bytes are part of this test.
 * Stubs are a memory boundary, not a PS1 emulator or gameplay proof. */
#include <assert.h>
#include "btj_native_ingress.c"

static uint8_t ram_image[0x200000], expansion[4096];
static unsigned allocation_count, call_count, private_ok, pose_calls, pose_ok, pose_changed;
static int online=1;
static PSXModFunctionEntryCallback ctor_cb, update_cb, pose_cb;
static const PSXModNetplayProfile *profile;
static unsigned ctor_count, update_count, p2_count, pressed_count, rejects;
static unsigned registration;

int psx_mod_register_activation_plugin(const char *id, PSXModActivationCallback cb) {
    assert(!strcmp(id,ID) && cb);++registration;return 1;
}
int psx_game_register_netplay_function_entry(uint32_t address, PSXModFunctionEntryCallback cb) {
    if(address==OBJECT_CTOR) ctor_cb=cb;
    else if(address==ACTOR_UPDATE) update_cb=cb;
    else if(address==POSE_APPLY) pose_cb=cb;
    else return 0;
    ++registration;return 1;
}
int psx_mod_register_netplay_profile(const PSXModNetplayProfile *p) {
    profile=p;++registration;return 1;
}
uint8_t psx_mod_read_byte(uint32_t a) {
    if(a>=0x9f000000u && a<0x9f001000u)return expansion[a-0x9f000000u];
    assert(a>=0x80000000u && a<0x80200000u);
    return ram_image[a-0x80000000u];
}
uint32_t psx_mod_read_word(uint32_t a) {
    uint32_t v=0;
    for(unsigned i=0;i<4;i++)v|=(uint32_t)psx_mod_read_byte(a+i)<<(8*i);
    return v;
}
int psx_netplay_actor_pad_for_port(int port,PsxNetPad *out) {
    assert(port==1 && out);
    *out=(PsxNetPad){0xbfff,0x80,0x80,0x80,0x80,0,1};return 1;
}
void psx_mod_counter_add(const char *name,uint32_t d) {
    if(!strcmp(name,"btj.ingress.harry_constructor"))ctor_count+=d;
    else if(!strcmp(name,"btj.ingress.harry_update"))update_count+=d;
    else if(!strcmp(name,"btj.ingress.p2_actor_row"))p2_count+=d;
    else if(!strcmp(name,"btj.ingress.p2_actor_pressed"))pressed_count+=d;
    else if(!strcmp(name,"btj.ingress.p2_native_ctor_ok"))private_ok+=d;
    else if(!strcmp(name,"btj.ingress.p2_pose_isolated"))pose_ok+=d;
    else if(!strcmp(name,"btj.ingress.p2_pose_changed"))pose_changed+=d;
    else if(strstr(name,"reject")) rejects+=d;
}
static void put(uint32_t addr,uint32_t v) {
    uint8_t *dest;
    if(addr>=0x9f000000u && addr<=0x9f000ffcu)dest=expansion+addr-0x9f000000u;
    else {assert(addr>=0x80000000 && addr<=0x801ffffc);dest=ram_image+addr-0x80000000u;}
    for(unsigned i=0;i<4;i++)dest[i]=(uint8_t)(v>>(i*8));
}
int psx_netplay_active(void){return online;}
void psx_mod_write_word(uint32_t addr,uint32_t v){put(addr,v);}
uint32_t psx_mod_alloc_guest_memory(uint32_t size,uint32_t alignment){
    assert(size==4096 && alignment==16);++allocation_count;return 0x9f000000u;
}
uint32_t psx_mod_call_guest_uncharged(CPUState *c,uint32_t fn,uint32_t ra,
                          uint32_t a0,uint32_t a1,uint32_t a2,uint32_t a3,
                          uint32_t budget,int *charged) {
    if(fn==POSE_APPLY) {
        ++pose_calls;assert(ra==0x8001f5ecu && a0==0x9f000010u && a1==0x80119000u && a3==0);
        const uint32_t node=psx_mod_read_word(a0);
        put(node+0x10,0x1234);*charged=0;return 0;
    }
    ++call_count;assert(fn==OBJECT_CTOR && ra==0x8001f1b0u && a3==0 && budget==200000u);
    assert(a0==0x9f000000u && a1==a0+4u && a2==a0+16u);
    assert(psx_mod_read_word(a1)==0x80118000u);
    const uint32_t heap=psx_mod_read_word(GP);
    assert(heap==a0+128u && psx_mod_read_word(GP+4u)==heap);
    const uint32_t count=psx_mod_read_word(c->gpr[29]+16u);
    assert(count==a0+8u);
    /* Mock the native call's contract, not its implementation or behavior.
     * Each resulting node points into the separate private arena. */
    for(unsigned i=0;i<15;++i){put(a2+4*i,heap+i*0x4c);put(heap+i*0x4c,i);}
    put(a0,heap);put(count,15);put(GP+4u,heap+1424);*charged=0;return 1;
}
static size_t read_file(const char *path,uint8_t *dest,size_t cap,size_t skip) {
    FILE *f=fopen(path,"rb");assert(f);
    assert(!fseek(f,(long)skip,SEEK_SET));
    size_t n=fread(dest,1,cap,f);
    assert(feof(f));fclose(f);return n;
}
int main(int argc,char **argv) {
    if(argc!=3){fprintf(stderr,"usage: %s <owned Level01 EXE> <owned HARRY.PFT>\n",argv[0]);return 2;}
    assert(registration==5 && ctor_cb && update_cb && pose_cb && profile);
    assert(profile->min_players==2 && profile->max_players==2);
    assert(!profile->rollback_supported && !profile->savestates_supported);
    /* Actual immutable original overlay and template; synthetic actor pointers. */
    assert(read_file(argv[1],ram_image+0x18000,0x70000,2048)==0x64800);
    assert(read_file(argv[2],ram_image+0x118000,2048,0)==1132);
    assert(identity(OBJECT_CTOR,ctor_sha) && identity(ACTOR_UPDATE,update_sha));
    CPUState cpu={0};cpu.gpr[28]=GP;
    cpu.gpr[4]=ROOT_SLOT;cpu.gpr[5]=0x801ffc00;cpu.gpr[6]=0x800c6874;cpu.gpr[29]=0x801ffd00;
    put(cpu.gpr[5],0x80118000);put(cpu.gpr[29]+16,0x8007c2b4);
    put(ROOT_SLOT,0x800a0000);put(0x800a0018,0x5000);put(0x800a0020,0x6000);
    uint8_t before[32],after[32];psx_sha256_compute(ram_image,sizeof ram_image,before);
    ctor_cb(&cpu,OBJECT_CTOR);update_cb(&cpu,ACTOR_UPDATE);
    assert(ctor_count==1 && update_count==1 && p2_count==1 && pressed_count==1 && rejects==0);
    psx_sha256_compute(ram_image,sizeof ram_image,after);assert(!memcmp(before,after,32));
    cpu.gpr[28]=0;update_cb(&cpu,ACTOR_UPDATE);assert(rejects==1 && update_count==1);
    cpu.gpr[28]=GP;ram_image[UPDATE_CALL-0x80000000]^=1;
    update_cb(&cpu,ACTOR_UPDATE);assert(rejects==2 && update_count==1);
    ram_image[UPDATE_CALL-0x80000000]^=1;
    put(ROOT_SLOT,0x1f801040);update_cb(&cpu,ACTOR_UPDATE);assert(rejects==3 && update_count==1);
    printf("BTJ native hook verified: owned overlay anchors, ctor/update, raw P2 row, no guest writes, three guard rejections\n");
    /* Explicit opt-in is still ignored online. In offline developer mode the
     * call is mocked to verify argument isolation and native state restoration. */
    put(ROOT_SLOT,0x800a0000);put(GP,0x80090000);put(GP+4,0x80091000);
    cpu.gpr[31]=0x8001f1b0;put(cpu.gpr[29]+16,0x8007c2b4);
    setenv("BTJ_COOP_ALLOCATE_P2","1",1);online=1;
    ctor_cb(&cpu,OBJECT_CTOR);assert(call_count==0 && allocation_count==0);
    online=0;psx_sha256_compute(ram_image,sizeof ram_image,before);
    ctor_cb(&cpu,OBJECT_CTOR);
    psx_sha256_compute(ram_image,sizeof ram_image,after);
    assert(call_count==1 && allocation_count==1 && private_ok==1);
    assert(!memcmp(before,after,32));
    ctor_cb(&cpu,OBJECT_CTOR);assert(call_count==1); /* bounded one-shot */
    puts("BTJ private allocation boundary verified (mocked guest call): original memory restored, separate table, no online mutation");
    /* Actual frame routine and initialization-call bytes, synthetic frame and
     * independent tree pointers. A stub stands in for original pose execution. */
    assert(identity(POSE_APPLY,pose_sha) && identity(0x8001f5d4u,pose_init_sha));
    for(unsigned i=0;i<BODY_PARTS;i++){put(P1_TABLE+4*i,0x800a0000+i*NODE_BYTES);put(0x800a0000+i*NODE_BYTES,i);}
    cpu.gpr[4]=P1_TABLE;cpu.gpr[5]=0x80119000;cpu.gpr[6]=0;cpu.gpr[7]=0;cpu.gpr[31]=0x8001f5ec;
    put(0x80119000,1);put(0x80119004,0x80119008);
    put(0x80119008,0);put(0x8011900c,0x7fff0000);
    pose_cb(&cpu,POSE_APPLY);assert(pose_calls==0 && rejects==4);
    put(0x8011900c,0);online=1;
    pose_cb(&cpu,POSE_APPLY);assert(pose_calls==0);
    online=0;psx_sha256_compute(ram_image,sizeof ram_image,before);
    pose_cb(&cpu,POSE_APPLY);psx_sha256_compute(ram_image,sizeof ram_image,after);
    assert(pose_calls==1 && pose_ok==1 && pose_changed==1 && !memcmp(before,after,32));
    pose_cb(&cpu,POSE_APPLY);assert(pose_calls==1);
    puts("BTJ private pose boundary verified (mocked guest call): independent table, P1 unchanged, invalid index rejected, offline only");
    return 0;
}
