/* ROM-free capability verification: use the same linked recomp_net as the runtime.
 * This is a link/feature gate, not evidence of a successful WAN connection. */
#include <stdio.h>
#include "recomp_net/host_ice.h"
#ifdef BTJ_EXPECT_WSS
#include "btj_wss.h"
#endif

#ifndef BTJ_EXPECT_ICE
#error BTJ_EXPECT_ICE must be set by the build profile
#endif

int main(void)
{
    const int available = rnet_host_ice_available() != 0;
    const int expected = BTJ_EXPECT_ICE != 0;
#ifdef BTJ_EXPECT_WSS
    const int wss = btj_wss_init() == 0;
#else
    const int wss = 0;
#endif
    const int match = expected == available
#ifdef BTJ_EXPECT_WSS
                      && wss
#endif
                      ;
    printf("{\"schema\":1,\"scope\":\"linked-recomp-net\","
           "\"ice_expected\":%s,\"ice_available\":%s,\"match\":%s,"
           "\"wss_available\":%s,\"wan_qualified\":false}\n",
           expected ? "true" : "false", available ? "true" : "false",
           match ? "true" : "false", wss ? "true" : "false");
    return match ? 0 : 1;
}
