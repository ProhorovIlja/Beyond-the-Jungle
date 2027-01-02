/* Actual original native four-crank transition call identities. */
typedef struct {uint32_t phase,tile_x,tile_z,call,entry,ret;const char *entry_sha,*call_sha;} NativeBossPhase;
static const NativeBossPhase native_boss_phases[]={
    {1u,1u,9u,0x80021368u,0x80027520u,0x80021370u,"8ad931d680b73447673ddf4758ea37199134bdb6ce7b9bb19fe62983bae149c5","3051a3a4a560188eccc10b5936b60d90ba51df99f6b274a93a860afc1b0e5794"},
    {2u,9u,1u,0x800214c0u,0x8002759cu,0x800214c8u,"404025ba1e4ec231887bca792299ab86855e18fc2d2afee147e2da2bc6b77955","5a1b64c146752e6605927ecccb7a9c39e79c6742f14831cb8c9875fea874c9ce"},
    {3u,9u,9u,0x8002161cu,0x8002760cu,0x80021624u,"1b8954b1decb95c019327ad8c6ffabd6954124e6bc34221e6526f38d36930b30","25cb5e0d7d9367d591f37fcd6808f2ef84ec4aeb3dd78ad8c408bb3b8a7f93f6"},
    {4u,1u,1u,0x80021780u,0x80027680u,0x80021788u,"957f450bbc3db3825ab09b373e54ef59ab0e59682c2979ba81ed235fc3044b17","cfaca2c7ddd799ddff5e6509fbbd2e4160c5c234203e589d31beae53e6e53c98"},
};
