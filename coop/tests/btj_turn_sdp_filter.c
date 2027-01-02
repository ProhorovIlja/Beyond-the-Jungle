/* Compile against exact upstream source to exercise the internal filter,
 * like the pinned upstream lobby tests do. No replacement implementation. */
#include "rnet_ice_agent.c"
#include <stdio.h>
static int fails;
#define CHECK(x) do { if(!(x)) { fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x); ++fails; } } while(0)
int main(void)
{
    char out[1024];
    const char *mixed="a=ice-ufrag:abc\r\n"
      "a=candidate:1 1 UDP 1 10.1.1.1 1234 typ host\r\n"
      "a=candidate:2 1 UDP 2 192.0.2.1 1234 typ srflx\r\n"
      "a=candidate:3 1 UDP 3 192.0.2.2 4567 typ relay raddr 0.0.0.0 rport 0\r\n"
      "a=candidate:4 1 UDP 4 192.0.2.3 4567 typ prflx\n"
      "a=end-of-candidates\n";
    CHECK(ice_sdp_strip_non_relay(mixed,out,sizeof(out))==0);
    CHECK(strstr(out,"ice-ufrag:abc")!=NULL);
    CHECK(strstr(out,"candidate:1")==NULL);
    CHECK(strstr(out,"candidate:2")==NULL);
    CHECK(strstr(out,"candidate:3")!=NULL);
    CHECK(strstr(out,"candidate:4")==NULL);
    CHECK(strstr(out,"end-of-candidates")!=NULL);
    CHECK(!ice_candidate_is_relay("a=candidate:1 1 UDP 1 10.1.1.1 1234 typ relayfoo"));
    CHECK(!ice_candidate_is_relay("a=candidate:1 1 UDP 1 10.1.1.1 1234 typ host\na=candidate:2 1 UDP 2 192.0.2.1 1234 typ relay"));
    CHECK(!ice_candidate_is_relay("a=candidate:1 1 UDP 1 10.1.1.1 1234 typ host typ relay"));
    CHECK(ice_candidate_is_relay("a=candidate:1 1 UDP 1 192.0.2.2 1234 typ relay"));
    CHECK(ice_candidate_is_relay("a=candidate:1 1 UDP 1 192.0.2.2 1234 typ relay\r\n"));
    CHECK(ice_sdp_strip_non_relay(mixed,out,8)!=0);
    CHECK(ice_sdp_strip_non_relay(NULL,out,sizeof(out))==0 && !out[0]);
    if(fails) return 1;
    puts("PASS: 14 bounded SDP/relay checks"); return 0;
}
