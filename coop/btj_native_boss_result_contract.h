/* Native result confirm branches after the actual source victory script.
 * Choice 2 continues; choice 3 returns through the original exit path. */
typedef struct {unsigned level;uint32_t pc,word,gp,menu,choice,active,outcome,hits,required,selection;const char *sha;} NativeBossResult;
static const NativeBossResult native_other_boss_results[]={
    {13u,0x8003eb2cu,0x1040000eu,0x800678f0u,0x1b0u,0x1a0u,0x19cu,0x80070e70u,0x80070b78u,7u,2u,"8cf36faab02e84ad09921d3d47b08b085aea9487b18ab8496d5043473bd898b4"},
    {13u,0x8003eb4cu,0x10400006u,0x800678f0u,0x1b0u,0x1a0u,0x19cu,0x80070e70u,0x80070b78u,7u,3u,"eab97477b2c1043abd31f43a9b3c489a8b8be75fe56bf4c37435011fb9f1c453"},
    {14u,0x800327f0u,0x1040000eu,0x8005c728u,0x160u,0x168u,0x164u,0x800664b4u,0x80065dd4u,10u,2u,"0bcae6b3c0e8cf90e00fdb16d1dbb8174ae0605681af66952e00359b91c0dae8"},
    {14u,0x80032810u,0x10400006u,0x8005c728u,0x160u,0x168u,0x164u,0x800664b4u,0x80065dd4u,10u,3u,"9ec56c14f7a697ab285d38e81c0cac59f2dd002d037647537e69281ae4b871f7"},
};
