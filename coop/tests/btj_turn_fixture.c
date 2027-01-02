/* One-shot local server. Exit when the parent closes stdin. */
#include "juice/juice.h"
#include <stdio.h>
int main(void) {
    juice_server_credentials_t cred={"btj-local-test","local-test-credential",16};
    juice_server_config_t c={0};
    c.credentials=&cred; c.credentials_count=1; c.max_allocations=32;
    c.max_peers=16; c.bind_address="127.0.0.1"; c.realm="btj-local-test";
    juice_server_t *s=juice_server_create(&c);
    if(!s) return 1;
    printf("%u\n",(unsigned)juice_server_get_port(s)); fflush(stdout);
    while(getchar()!=EOF) {}
    juice_server_destroy(s); return 0;
}
