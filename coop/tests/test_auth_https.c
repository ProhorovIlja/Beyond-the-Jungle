#define _POSIX_C_SOURCE 200809L
#include "recomp_net/auth.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
int main(int argc,char **argv) {
    assert(argc==4);
    int pass=atoi(argv[3]);
    rnet_account_set_secret_path(argv[2]);
    rnet_account_init(argv[1]);
    rnet_account_pump();
    for(int i=0;i<2000 && rnet_account_state()==RNET_ACCOUNT_WAITING;++i) {
        struct timespec ts={0,10000000}; nanosleep(&ts,NULL);
        rnet_account_pump();
    }
    if(pass) {
        assert(rnet_account_state()==RNET_ACCOUNT_SIGNED_IN);
        assert(!strcmp(rnet_account_session_for_url(argv[1]),"fixture-session"));
        assert(!rnet_account_session_for_url("wss://other.invalid:443/")[0]);
        assert(!rnet_account_session_for_url("ws://127.0.0.1:8765/")[0]);
        rnet_account_init("wss://other.invalid/");
        assert(!rnet_account_session()[0] && !rnet_account_available());
        assert(rnet_account_login_begin()!=0);
        rnet_account_init(argv[1]);
        assert(!strcmp(rnet_account_session_for_url(argv[1]),"fixture-session"));
    } else {
        assert(rnet_account_state()!=RNET_ACCOUNT_SIGNED_IN);
        assert(!rnet_account_session()[0]);
    }
    puts("AUTH HTTPS CASE PASS");
    return 0;
}
