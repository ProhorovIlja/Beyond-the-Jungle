/* One original native constructor adapter shared by all verified overlays.
 * The current continuous gameplay profile uses Level01 only. The batch
 * qualifier exercises every descriptor against the original native code. */
typedef struct {
    unsigned level;uint32_t gp,root,table,entry,call,ret,count;
    const char *entry_sha,*call_sha,*template_sha;
} NativeActorFactoryContract;
#include "btj_native_actor_factory_contract.h"
#define NATIVE_ACTOR_FACTORY_COUNT (sizeof native_actor_factories/sizeof native_actor_factories[0])
typedef struct {uint32_t table,heap,end,root,nodes;int charged;} NativeActorFactoryResult;
static int factory_template_identity(uint32_t source,const char *sha) {
    uint8_t bytes[1132],digest[32];static const char hex[]="0123456789abcdef";
    if(!ram(source,sizeof bytes))return 0;
    for(unsigned i=0;i<sizeof bytes;++i)bytes[i]=psx_mod_read_byte(source+i);
    psx_sha256_compute(bytes,sizeof bytes,digest);
    for(unsigned i=0;i<32;++i)if(sha[2*i]!=hex[digest[i]>>4]||sha[2*i+1]!=hex[digest[i]&15u])return 0;
    return 1;
}
static int native_actor_factory(CPUState *cpu,const NativeActorFactoryContract *d,uint32_t source,
        uint32_t caller_sp,uint32_t storage,NativeActorFactoryResult *out) {
    memset(out,0,sizeof *out);
    if(!cpu||cpu->gpr[28]!=d->gp||cpu->gpr[31]!=d->ret||!ram(caller_sp,20u)||
       !identity(d->entry,d->entry_sha)||!identity(d->call,d->call_sha)||!factory_template_identity(source,d->template_sha)||
       storage<0x9f000000u||storage>0x9f100000u-ARENA_BYTES||(storage&15u))return 0;
    const uint32_t root_slot=storage,cursor=storage+4u,count=storage+8u,table=storage+16u,heap=storage+128u;
    const uint32_t old_base=psx_mod_read_word(d->gp),old_cursor=psx_mod_read_word(d->gp+4u);
    const uint32_t old_arg=psx_mod_read_word(caller_sp+16u),original_root=psx_mod_read_word(d->root);
    psx_mod_write_word(cursor,source);psx_mod_write_word(d->gp,heap);psx_mod_write_word(d->gp+4u,heap);
    psx_mod_write_word(caller_sp+16u,count);
    int charged=0;
    const uint32_t result=psx_mod_call_guest_uncharged(cpu,d->entry,d->ret,root_slot,cursor,table,0,200000u,&charged);
    const uint32_t end=psx_mod_read_word(d->gp+4u);
    psx_mod_write_word(d->gp,old_base);psx_mod_write_word(d->gp+4u,old_cursor);psx_mod_write_word(caller_sp+16u,old_arg);
    const uint32_t root=psx_mod_read_word(root_slot),nodes=psx_mod_read_word(count);
    unsigned valid=result&&!charged&&end==heap+1424u&&nodes==BODY_PARTS&&
        root==psx_mod_read_word(table)&&root>=heap&&root<=end-NODE_BYTES&&
        psx_mod_read_word(d->root)==original_root&&root!=original_root&&
        psx_mod_read_word(d->gp)==old_base&&psx_mod_read_word(d->gp+4u)==old_cursor&&psx_mod_read_word(caller_sp+16u)==old_arg;
    for(unsigned i=0;valid&&i<BODY_PARTS;++i) {
        const uint32_t node=psx_mod_read_word(table+4u*i);
        if(node<heap||node>end-NODE_BYTES||(node&3u)||(psx_mod_read_word(node)&0xffffu)!=i){valid=0;break;}
        for(unsigned j=0;j<i;++j)if(node==psx_mod_read_word(table+4u*j))valid=0;
    }
    *out=(NativeActorFactoryResult){table,heap,end,root,nodes,charged};
    return valid;
}
