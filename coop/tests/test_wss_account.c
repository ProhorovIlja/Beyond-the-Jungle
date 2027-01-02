#include "psx_lobby_client.h"
#include "mod_netplay.h"
#include "host_time.h"
#include "recomp_net/auth.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
const PSXModNetplayProfile *psx_mod_netplay_profile(void){return NULL;}
const char *psx_mod_netplay_version(const char *v){return v;}
int main(int argc,char **argv)
{
    assert(argc==3);
    rnet_account_set_secret_path(argv[2]);
    psx_lobby_set_display_name("same-name");
    psx_lobby_set_game_identity("btj-auth-test","test");
    assert(!psx_lobby_connect(argv[1]));
    for(int i=0;i<5000 && !psx_lobby_player_id()[0];i++){psx_lobby_pump();psx_host_sleep_ms(1);}
    assert(psx_lobby_connected() && psx_lobby_player_id()[0]);
    /* First hello was anonymous. Stored-key worker starts after welcome. */
    for(int i=0;i<10000 && !psx_lobby_list_count();i++) {
        rnet_account_pump();psx_lobby_pump();psx_host_sleep_ms(1);
    }
    assert(psx_lobby_list_count()==1 && rnet_account_state()==RNET_ACCOUNT_SIGNED_IN);
    assert(!strcmp(psx_lobby_display_name(),"same-name"));
    assert(!rnet_account_sign_out());
    for(int i=0;i<10000 && psx_lobby_connected();i++){psx_lobby_pump();psx_host_sleep_ms(1);}
    assert(!psx_lobby_connected() && rnet_account_state()==RNET_ACCOUNT_GUEST);
    puts("PASS late authenticated hello without rename, stock sign-out and socket removal");
}
