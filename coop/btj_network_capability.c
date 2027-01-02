/* ROM-free capability verification: use the same linked recomp_net as the runtime.
 * This is a link/feature gate, not evidence of a successful WAN connection. */
#include <stdio.h>
#include "recomp_net/host_ice.h"

#ifndef BTJ_EXPECT_ICE
#error BTJ_EXPECT_ICE must be set by the build profile
#endif

int main(void)
{
    const int available = rnet_host_ice_available() != 0;
    const int expected = BTJ_EXPECT_ICE != 0;
    printf("{\"schema\":1,\"scope\":\"linked-recomp-net\","
           "\"ice_expected\":%s,\"ice_available\":%s,\"match\":%s,"
           "\"wan_qualified\":false}\n",
           expected ? "true" : "false", available ? "true" : "false",
           expected == available ? "true" : "false");
    return expected == available ? 0 : 1;
}
