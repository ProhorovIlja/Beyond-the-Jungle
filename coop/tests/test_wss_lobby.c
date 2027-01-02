/* Exercise the actual pinned lobby client. No title profile is registered. */
#include "psx_lobby_client.h"
#include "mod_netplay.h"
#include "host_time.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
const PSXModNetplayProfile *psx_mod_netplay_profile(void){return NULL;}
const char *psx_mod_netplay_version(const char *v){return v;}
int main(int argc,char **argv)
{
    assert(argc==3);
    psx_lobby_set_display_name(argv[2]);
    psx_lobby_set_game_identity("btj-transport-test","test");
    assert(!psx_lobby_connect(argv[1]));
    for(int i=0;i<5000;i++){
        psx_lobby_pump();
        if(psx_lobby_connected() && !strcmp(psx_lobby_player_id(),argv[2])) break;
        psx_host_sleep_ms(1);
    }
    assert(psx_lobby_connected() && !strcmp(psx_lobby_player_id(),argv[2]));
    psx_lobby_set_display_name("renamed");
    for(int i=0;i<1000;i++){
        psx_lobby_pump();
        if(psx_lobby_list_count()==1) break;
        psx_host_sleep_ms(1);
    }
    assert(psx_lobby_list_count()==1);
    PsxLobbyRow row; assert(psx_lobby_list_get(0,&row));
    assert(!strcmp(row.lobby_id,"test-room"));
    psx_lobby_disconnect();
    assert(!psx_lobby_connected());
    puts("PINNED CLIENT PASS: worker, welcome, hello, list, rename, disconnect");
}
