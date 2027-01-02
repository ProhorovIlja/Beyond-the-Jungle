#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
static char current[512];
static int in_lobby=1, config_calls=0;
static const char *btj_cp_room(void) {return in_lobby?"room":NULL;}
static const char *savestate_dir(void) {return current;}
static void savestate_get_integrity(uint32_t *bios,uint32_t *entry) {*bios=123;*entry=456;}
static void savestate_configure(const char *dir,uint32_t bios,uint32_t entry,const char *token,uint32_t ws) {
    assert(bios==123 && entry==456 && !token && !ws);
    ++config_calls; assert(strlen(dir)<sizeof current);
    strcpy(current,dir); (void)mkdir(dir,0700);
}
#include "../btj_online_save_scope.h"
int main(void) {
    char root[]="/tmp/btj-save-scope-XXXXXX", online[512], solo_file[512];
    assert(mkdtemp(root)); strcpy(current,root);
    snprintf(online,sizeof online,"%s/btj-online",root);
    snprintf(solo_file,sizeof solo_file,"%s/slot.pst",root);
    FILE *f=fopen(solo_file,"wb"); assert(f && fputs("personal",f)>=0 && !fclose(f));
    in_lobby=0; assert(btj_online_save_scope_enter() && !config_calls && !strcmp(current,root));
    in_lobby=1; assert(btj_online_save_scope_enter() && config_calls==1 && !strcmp(current,online));
    assert(btj_online_save_scope_enter() && config_calls==1);
    btj_online_save_scope_leave(); assert(config_calls==2 && !strcmp(current,root));
    btj_online_save_scope_leave(); assert(config_calls==2);
    f=fopen(solo_file,"rb"); assert(f && fgetc(f)=='p' && !fclose(f));
    assert(!rmdir(online)); f=fopen(online,"wb"); assert(f && !fclose(f));
    assert(!btj_online_save_scope_enter()); btj_online_save_scope_leave(); assert(!strcmp(current,root));
    assert(!unlink(online)); assert(!unlink(solo_file)); assert(!rmdir(root));
    memset(current,'x',sizeof(current)-1); current[sizeof current-1]=0;
    assert(!btj_online_save_scope_enter() && !btj_solo_save_dir[0]);
    puts("online save scope: PASS (real filesystem, stock binding mock)");
}
