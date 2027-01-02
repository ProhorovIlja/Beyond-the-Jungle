/* Verified original source sites. */
typedef struct {unsigned level;uint32_t pc,word,reg;const char *sha;} NativeBossSharedGate;
typedef struct {unsigned level;uint32_t hp,entry,call;const char *entry_sha,*call_sha;} NativeBossHUD;
static const NativeBossHUD native_boss_hud_sites[]={
    {12u,0x294u,0x80027060u,0x8001b554u,"b470e3c9ea45772e448db4ae2d278fc0f526ae4b395ddf1c55be02522f0b0cad","14a14eb0c7f631f646f3dee28a6c792c26ab29a17b09277d4ef618ae67876fd9"},
    {13u,0x2a4u,0x8003568cu,0x8001cf64u,"9a2a26e131883cd4c25c83c8e0a2a206c5bd88b257a19e7c7cafef7840d968df","914fe1850416b02afe50459b90840f556fdbae4a6e93b8b735f01930cb3dff56"},
    {14u,0x2a4u,0x80029890u,0x8001bd98u,"8e5dec90a70d5d61b1dc07bec4341a78b8368863a2fe3acfd82d878db51bdcf0","1d66cab65f696ed2f0897f91421d7f3d799c00e2529f4cdc0e2b97b534c65a84"},
};
static const NativeBossSharedGate native_kryll_script_sites[]={
    {13u,0x8003ab74u,0x8e640010u,0u,"5fed4d38a180db8bbe85bda6f939b983549e8fe1c66e9e7b21170ae466fd82c9"},
    {13u,0x8003ac20u,0x0c00eb5bu,0u,"6f6a67bb217a84d8f9f88dd02c6261526eb2cbc2477e18c7dbbd53f43b79c0c5"},
    {13u,0x8003ac28u,0x8f8300ecu,0u,"17059c4049da6396e91a0905e2c1b141694b421af3d21d8ab5a00cfb1f6cabc7"},
};
static const NativeBossSharedGate native_scourge_script_site={14u,0x8002bfa0u,0x8e640008u,0u,"5fbc0b191b74cd980a03e07477c6bfe7545a1c808702ab56091cdc0cf6da13a4"};
static const NativeBossSharedGate native_scourge_world_site={14u,0x8001bda8u,0x10400028u,0u,"6202ede3702ec85685e28888b45f005839c7788eeac4714d61006b07aff0d8d4"};
static const NativeBossSharedGate native_scourge_mechanism_world_site={14u,0x8001bc20u,0x10400022u,0u,"012b2b592e75965a7fef50f1a0571ab34776c42617cae12c3bdea0a4e4096ac5"};
static const NativeBossSharedGate native_scourge_distance_sites[]={
    {14u,0x80023a3cu,0x00431023u,8u,"16a0a7b6ddddc7d0554c42b3a87b5de0b5ce84437bc0afbb476c7f73b408c9b4"},
    {14u,0x80023a54u,0x00431023u,0u,"2eb3d28ba836c0e2324df4d04e8a9f5c081ae40a80aced2dab81f3fc7dd0b0ad"},
    {14u,0x80023a70u,0x00431023u,4u,"bd35d39fa19b134e9448b95d75b99578482834c1e8c38881110cd7cbee9e224f"},
};
