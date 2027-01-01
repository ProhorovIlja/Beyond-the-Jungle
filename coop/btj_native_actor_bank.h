#ifndef BTJ_NATIVE_ACTOR_BANK_H
#define BTJ_NATIVE_ACTOR_BANK_H
/* Stable canonical slot order shared by all native main-level contexts.
 * Absent native fields are zero, never alias a shared or neighboring field. */
typedef struct {uint32_t address;unsigned width;} NativeActorBankField;
#include "btj_native_actor_bank_contract.h"
static uint32_t native_actor_bank_get(NativeActorBankField f) {
    if(!f.width)return 0u;
    return f.width==1u?psx_mod_read_byte(f.address):f.width==2u?psx_mod_read_half(f.address):psx_mod_read_word(f.address);
}
static void native_actor_bank_set(NativeActorBankField f,uint32_t v) {
    if(f.width==1u)psx_mod_write_byte(f.address,(uint8_t)v);
    else if(f.width==2u)psx_mod_write_half(f.address,(uint16_t)v);
    else if(f.width==4u)psx_mod_write_word(f.address,v);
}
static void native_actor_bank_capture(unsigned level,uint32_t out[NATIVE_ACTOR_BANK_FIELDS]) {
    for(unsigned i=0;i<NATIVE_ACTOR_BANK_FIELDS;++i)out[i]=native_actor_bank_get(native_actor_banks[level-1u][i]);
}
static void native_actor_bank_project(unsigned level,const uint32_t in[NATIVE_ACTOR_BANK_FIELDS]) {
    for(unsigned i=0;i<NATIVE_ACTOR_BANK_FIELDS;++i)native_actor_bank_set(native_actor_banks[level-1u][i],in[i]);
}
#endif
