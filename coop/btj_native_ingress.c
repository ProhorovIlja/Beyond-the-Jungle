/* Native Pitfall Level 01 actor ingress qualification.
 * This is compiled into the experimental kit, not a standalone simulation.
 * The canonical P2 row is reserved in pinned PSXRecomp's netplay publisher.
 * Online: deterministic P2 body, bounded original root motion and original
 * shared-camera draw with independent native terrain-height sampling and private
 * DMA packet storage. No actor-to-actor or full world collision yet.
 */
#include "cpu_state.h"
#include "mod_plugins.h"
#include "mod_netplay.h"
#include "psx_netplay.h"
#if defined(BTJ_COOP_CHECKPOINT_AUTOSAVE)
#include "psx_netplay_rb.h"
#include "savestate.h"
#endif
#include "psx_sha256.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Integrated experimental profile uses the same original-code adapters
 * already qualified in diagnostics, but never includes test placement hooks. */
#ifdef BTJ_COOP_NATIVE_INTEGRATED
#define BTJ_COOP_TEST_NATIVE_CONTEXT_ONLY 1
#define BTJ_COOP_TEST_NATIVE_PERSISTENT_ONLY 1
#define BTJ_COOP_TEST_NATIVE_PICKUP_ONLY 1
#define BTJ_COOP_TEST_NATIVE_WORLD_ONLY 1
#endif
#if defined(BTJ_COOP_TEST_VIEW_ONLY) && !defined(BTJ_COOP_TEST_REGION_ONLY)
#define BTJ_COOP_TEST_REGION_ONLY 1
#endif
#define ID "btj.coop.ingress"
#define GP 0x8007c0ccu
#define ROOT_SLOT 0x8007c8c0u
#define OBJECT_CTOR 0x80053cf8u
#define ACTOR_UPDATE 0x8002acc0u
#define POSE_APPLY 0x80053fb0u
#define BODY_DRAW 0x80052880u
#define GROUND_HEIGHT 0x80035720u
#define GROUND_ATTRIBUTE 0x800354b8u
#define GROUND_TRIANGLE_TEST 0x80060b2cu
#define GROUND_FLAGS 0x80089420u
#define GROUND_VERTICES 0x800f41d4u
#define GROUND_REGION_STRIDE (17u*17u*8u)
#define NATIVE_START 0x0800u
#define WIRE_START 0x0008u
#define MESH_DRAW 0x800516ecu
#define DRAW_CALL 0x80021d04u
#define DRAW_MATRIX 0x8008c97cu
#define DRAW_OUTPUT 0x800d15a4u
#define DRAW_OT_BASE 0x800a6898u
#define OT_BYTES 0x4000u
#define GPU_BLOCK 0x30000u
#define GPU_BLOCKS 3u
#define GPU_BASE_MIN 0x80800000u
#define GPU_BASE_END 0x81000000u
#define P2_OUTPUT_OFFSET 0x800u
#define P2_OUTPUT_BYTES 0x100u
#define MAX_MODEL_FACES 2048u
#define MAX_BODY_FACES 4096u
#define P1_TABLE 0x800c6874u
#define BODY_PARTS 15u
#define NODE_BYTES 0x4cu
#define INIT_CALL 0x8001f17cu
#define UPDATE_CALL 0x80021a98u

/* Derived SHA256 identities of 32-byte reviewed code ranges. No game code
 * bytes copied. Multiple anchors prevent misinterpreting shared addresses
 * when another overlay replaces the first level. */
static const char p1_death_branch_sha[]="189e081ee17ace0aed7e49b0535ae21268e5fc8c1b5af7bcb709d6eb47a74134";
static const char p1_death_debit_sha[]="8b4c6a4e39286f352343f793c83200d8113512ebd7614db78547b55448f6354d";
static const char p1_death_skip_sha[]="6b5905df0596fc03cbbcb569f80d8aab62e058f0fddfcd64c4131ce0eac30b21";
static const char p1_draw_projection_sha[]="3451e286038d029174d9d30ea1fc875887b95fa7b58edc29a34a389427b6e8b7";
static const char p1_reset_fields_sha[]="c2b10fb2e7b24e6dc718421d9aed4993e9e830fe55aa5d9c3204feeee9a3048a";
static const char p1_reset_pose_sha[]="96cde90cbf463a2ab276bc9e3d77b198249426523e9c4b8ef4fa9e98f404fb66";
static const char fatal_dispatch_sha[]="c934495b183b6eaa09f3f45e4811bac7ccaff15a41115a7fcec735d0db244f99";
static const char fatal_range_sha[]="e8d0933baf1af4ef6fd089d006368380873dff4a279f4248b756c1715a8ee71a";
static const char fatal_open_sha[]="daad8fb8ad3b037fadacbb3ff44a16136aad7eb49d7e1596f068026b7b8fbf23";
static const char fatal_polygon0_sha[]="cdc69800a24a4cfd7af34e444452d8c79d31f63ace38647a9ef591575fac5915";
static const char fatal_polygon12_sha[]="cb7c1378d9ddef0934e83a8708418f7c110751f092dea42b754ed46ab27e30a6";
static const char fatal_polygon3_sha[]="8b830c5bb626e37f479020054bccdd3f13e72925a53ad56fbd600d3375fe5b20";
static const char fatal_tail_sha[]="481e53a449da106b8dd0f52e1320ac0f9aceb66718da17482e732d366404ecd2";
static const char fatal_death_sha[]="af407640963e8a6ebdc2664a509217fa36926b2f2aa21a8a99a1a4dd8bf1d508";
static const char trap_call_sha[]="d840bb54a2c32e76c0761b393a7daf90d845c2f82a73856b9ab39106038834da";
static const char trap_entry_sha[]="3b9928cff6efe8a8c7a7d3af3a204bcec53a5963b7358ac1cded8cc6db6e9f54";
static const char trap_distance_sha[]="1bae29be87bccfb31c1367378f32684c4976eac3a31dd242b825f5fde8670a91";
static const char trap_height_sha[]="9a2b10db9d025c7366c242e85b676636fd09bc9f7557db43e84723192dfcf081";
static const char trap_polygon_sha[]="075e1502506f01416d53e994ccefbfd80961829f956cdfa6988e4fb5b30e3a38";
static const char trap_hit_guard_sha[]="aa6027fcdf2bae6734b40982f22f7c71a6ab6be31b15b493e9e3a572245085b2";
static const char trap_debit_sha[]="b387810303e69b8e35071b2b711ade1caf59d7397f77a3851bd2b39f7eb5949f";
static const char trap_nclip_sha[]="f4f9d6b55786ed642c2d770a94c5de2607d6ee2cd30aa6651a9b7e59fa606014";
static const char swept_pose_sha[]="fbcb03e6c98834ac496fa3c0dbbb286c704a6d52ef9b9a6ff612b54db5728087";
static const char swept_old_sha[]="7ca0934168bbcbfe441182201f1663c0865aeb7b515fc5d63b500fd2f86f0a53";
static const char swept_new_sha[]="125a0dcb98776f709cdc706be26f47ef1d3924d55c9f743a691c701e5962dcf9";
static const char swept_branch_sha[]="2af5380152fccabcadbc9360a0d492cce9520052e573165584664542fe8724db";
static const char swept_last_sha[]="7e77a13c77f28ff8b9c000e430acf7cb007f9a10904f676ab0bc88b3b7787662";
static const char swept_debit_sha[]="0cfb702f3b051435ca757cfe6f21f10bd4876255d63ac1ed20be6e940fd084da";
static const char remote_move_swept_sha[]="f50c6c42ccc5b11829cb76a6f22401c9bd46e1cc5fcad355d2a9ee43592fd018";
static const char remote_move_pose_sha[]="f0061d1966a6c2914c947e8496d09fbb8aeb57e617d452afb50b9f17489efbf3";
static const char remote_move_tail_sha[]="cb3291276dfc3523ea2fe37d0739c5e11b96ce3c5d850274622a46b433526589";
static const char remote_move_swept_tail_sha[]="26a6242afb56f038268dabdd86d08cc7a9f79fed9206bb8b44cdb363a012c633";
static const char remote_mech_begin_sha[]="52edd44836b2b41db457da5c8792cb5ec108554c4340c9d6d3c7b41da1fbc41d";
static const char remote_mech_end_sha[]="129183e77c5a9d67b7186530becad2f9d67b8887d52091faec2bff28ff4f2574";
static const char remote_aux1_entry_sha[]="43b7ea4995f35aebbacb7de937de47c5ce9a3afea2ac6083970b3c42608efca3";
static const char remote_aux1_guard_sha[]="6880c8d26aca8897499ffd3fb6640357ce01a9e3ec8dbc36db9d6f5a85279beb";
static const char remote_aux2_entry_sha[]="1b7fb88d8eb4f46437db585a28d8c3d960b5dbd0478028218fbab5d28c71dd2e";
static const char remote_aux2_guard_sha[]="f9eb92b195ecd64b994262961ec40afcc7a511723c6cf48331e9dbdb352a409b";
static const char remote_mech_range_sha[]="2b79b1461408e87a310bf5cb7db80a4ca14b2d9c73393ee494d31807910e5ce9";
static const char remote_list_init_sha[]="83f6f9e6391b252b47913b183008812273903910c60dd663ff70717fbaf2eb95";
static const char remote_list_store_sha[]="f739776ca97489dfc49a6be1220cb18666ce3cbcf35a737430febcbb469622a4";
static const char remote_loop_begin_sha[]="e0ee20fe353354a81f7b1cfe019ddf07a1f51d740cfaa037e75b6fce18877324";
static const char remote_loop_pass_sha[]="c4730e874d48d90c6af8a95462f9faf7273c294d3a61c1ac101b5187c39ad275";
static const char remote_loop_end_sha[]="2191e9f849158ec9509be03fa1e679afb75d3045365b297cfb495d6bd3d56373";
static const char enemy_region_sha[]="a6333bf914a32f90fcf873a1e8a2e978a419b7e845337ce4bd0fb3fb8298468d";
static const char enemy_region_distance_sha[]="75ee00b61762a7af25e1e1998fda1702e28396d52a9d242f6b0a701a8835c817";
static const char enemy_target_distance_sha[]="ff843a89a9789649011c2068392dfd9ca476319fef35eaebb78569c7fefa4077";
static const char enemy_charge_x_sha[]="29a26629ff0b81cc583d712a844a2502bf9d73c519b15e1cc60f87dced0d29fd";
static const char enemy_charge_y_sha[]="eaf9551f796d9ca740fed800059a567c234cae6ad0fe5d807cbc378d6b4dbf82";
static const char enemy_charge_z_sha[]="db44b5516503c3ba917f49c63d10350c6ab9e21330ca8c50cd732e78bcceaacf";
static const char enemy_entry_sha[]="0fa2391ac5280edfc0230573447220730cb3117ea9107f3d5bb0060b51d1511a";
static const char enemy_dispatch_sha[]="c85d15b53451c4c980e360e7c99572d4447384c26c9f7a4d2669c28426319a63";
static const char enemy_attack_sha[]="f3b0793f7d328559069c192a3250c742fef2483eb5cd14a78c741a879111edb1";
static const char enemy_compare_sha[]="2c92e4273a9165003c18d9e02d70774460dfe35d0964a38119d5142cac817bf5";
static const char enemy_kill_sha[]="2ee0d127f9d523b6c2f5b83048a7669aa251cfddbc8fc6d0be44ef6b97fae334";
static const char enemy_damage_sha[]="318b5de60d50707bd340e7df26cc057e03714dbf9bd115b189f25c46f374fa14";
static const char enemy_debit_sha[]="7f077597c46366b284bf3a1919522146d5b8c9ceacc6529d807914a1b2065cb1";
static const char hurt_fallback_sha[]="e2a4ced287ce7c0f39840ee19c2db5ed7dd3b16e4ce9a03d1ffb74241b987fc8";
static const char ctor_sha[] = "f55ed601b40c8eabfc0711ded6f2d11994e4e6de5f4aef9844c6544bbe7f56ef";
static const char update_sha[] = "bc5a23b12f14cf28369a387fb47f8a9760625b5fa7d14e0b5eb5c99bf2a0f042";
static const char init_sha[] = "e04a28640a0d6fe42d4ad59cee8ab17fa379bc2553520f1ab36bea982c7f30de";
static const char pose_sha[] = "f160dd2e60431f843adfcad758a766e3bd5586d4cdafe5a6eb09d70f23913c10";
static const char pose_init_sha[] = "ac061ffc18ddbc0239da0747e7f1e83c5ea47bda9db7d3ad87ef253654ce3264";
static const char draw_sha[] = "dcb32966ad2f17a479d8262ca359fdedf6694cfeea8d0e4b55210d84db26a8a2";
static const char draw_call_sha[] = "a535d811c467b8a6cb4d17febaa394dd99610fef6638c2f94a7a45cb029d1250";
static const char mesh_sha[] = "b53aa2422ef459b89067616516de9eac32eb57d3ce7132710ebf6fd7d6010007";
static const char jump_entry_sha[]="efa3e3df87e9b799a8f75cb140b4d663292b30407bbbd1f4d8171d22793f1162";
static const char jump_stand_sha[]="1cfd956557a265b57ef2efb9511a19d3dd0cfd04cdf53ceb8623c625e06592ae";
static const char attack_entry_sha[]="43c7be03d95dea04d1a1e1bbf4cf91ca1fe8a004a10852eecfb3b59754745372";
static const char view_yaw_sha[]="fd8fc1c9cc5d28b6809f80e09ffa59fdc3591c6cf9a574db084c23cfdfac548f";
static const char view_distance_sha[]="89a6b399d4a4c72d6e8aadc2d68637d02643252916d75429fb78c9130763b606";
static const char view_pitch_sha[]="1c57125352b6496612b0931e5cc3ca77714e80562fc38f31ed53a953dc9c7936";
static const char view_follow_sha[]="6340d1aef1daffe1344e051f83f76a9987186ccdc4a9c453560b87ee9c1b0cf2";
static const char view_origin_x_sha[]="0e9598164a057df563977f5f3596558a0ff77bbc192e7627d20a0ee07cdc62fc";
static const char view_origin_y_sha[]="7eba6a40d9ecf9cc1283d22cc716d45ec71a77426ba69e84de252466d20dc24c";
static const char view_origin_z_sha[]="fdc927ad096a3508a96524fc3f3e45af2a1b7a6c58d96a59cc44b39f28abc61a";
static const char view_origin_smooth_sha[]="8ef21121ab7949a0b3e65be04f3341b9acd80b6fa39303646eddd141bd43c941";
static const char camera_loader_sha[]="3f1eb8f4bbf2d036213dcea314c7636b0918abac9885f7c11d159a204d4405bc";
static const char camera_count_sha[]="4de21297c15cd491ef68cc32fb1db1e4456842319370ab1969c19b2e64fe3bd1";
static const char camera_entry_sha[]="faa76217771addf7eb65a1d2c5b0c4a432b2fc4f31b5c1ccca9562cd9fa5a333";
static const char camera_distance_sha[]="49462d793e7b697a8f16e1f7b3cb5534578c4ad8cbc2e012220206f3389add33";
static const char camera_compare_sha[]="6bcc28e568c4329a872a25fc17e5dd20bcbe27190409d6b2485b5abd4758a780";
static const char camera_type0_sha[]="b69365709ae5fb284ec991b1269a56c1e7bf68ac8c27ddeabda2bc444719aeff";
static const char camera_target_sha[]="53a0b7cabef4d952a2d7ef1eb52d3282e3c0f2d067ed983f508539c9924b2d29";
static const char camera_census_sha[]="4746855ba0c1ee85882fcd11452bf0b484eeb5bd1245e9689d5f62fa556cc810";
static const char ledge_threshold_sha[]="8906c425fab8b843d18809cb74591bb1bd3b813115e06edd63a899bf16746df6";
static const char ledge_entry_sha[]="1b089d86533357ed132cfff3349c18aedf3d1bf1c92b306a7a89048b953da7b1";
static const char ledge_drift_sha[]="1556f48bca71c3de512a24d6e03ba89cc78302d1f47f9341f8ba781894f6e197";
static const char ledge_state_sha[]="ffeaaea065cc14728b8704b334f9b15f133510b9122bd0efd91f8726e6c85fb9";
static const char fall_update_sha[]="d4d22f5910a58a897269397da50ec4927ee7cb6da042ec34b80c64e3def1e226";
static const char land_update_sha[]="06e08aa25b53d9fa8a061ae19423f7ccbbd3c154ffa9d855ef118ac4e5a56479";
static const char sine_sha[]="e7aa6e710fb280f83378d192974701bcab10aaa4698056b68c4d3a72fd34bd78";
static const char cosine_sha[]="eb4afbd76797e46bb4253b688474aed336f5076e732fb6b7123b6a4b009931b4";
static const char pickup_begin_sha[]="fbbcd32c41d8876ea75c6af97eda5f3f8f9de36b8a38d81f0ebcdefc9861223d";
static const char pickup_end_sha[]="288c4114029d353a716a5b68c2780ee98f46be147c917d09120c52525100cafc";
static const char pickup_end_edge_sha[]="5d3d885bd6fa1dbf96874d2298d2e5b08b81dba4d33d84b6c1a81fa79041830b";
static const char pickup_contact_sha[]="fd69bcb35ff792fe4fbbac83f36d0e1b49f4bb6a557583140eaef1a04ee32109";
static const char pickup_one_sha[]="6a21ed7b8c61287b23865b22b1200f107d2aeca7a3521e4ab96576b09326461e";
static const char pickup_five_sha[]="e1215e870f5b0bd29126ccb51660310d3fe5fc086ed8896ee4c2585397d02b57";
static const char pickup_life_sha[]="a9795221400ec83da115654fed4fb0ed7a8719a56b008ac12aea1401981709e9";
static const char pickup_life_debit_sha[]="9846149bf5330660ca69e09c55ff9dcbf8c909fea4f61595d4cf4029063a96fc";
static const char pickup_timer_sha[]="4a8034eeaf546c083955cdb1a7ae89affeae01fd82aef03018b816ae4e89bb3b";
static const char checkpoint_region_loop_sha[]="7315b9002beec8f85771b12d09fdde75f2762950b19b96a6678357d930602c94";
static const char checkpoint_timer_branch_sha[]="4275204ceeef5983e30a2584d0b5640e6dca2e7d9c3e314da355d09d10dc9999";
static const char checkpoint_timer_store_sha[]="4c0794d8434bcc25cb6c529a0b16e0c10a1fa9384f18dfc78ab064fb6e7f11a2";
static const char checkpoint_entry_sha[]="932117e0ebcdb90dd25c9c0d294a1689734d2bc5ddf90f77016f966ff783a522";
static const char checkpoint_commit_sha[]="234f3cb0c7b37cb3b9b6a68783a69f354a291af41b3f500b7cf34cde71f3942d";
static const char checkpoint_restore_sha[]="fdc027c3e7b3e0e453cc22dd95be48477df4432faed8722816c97718c4a507ee";
static const char checkpoint_health_sha[]="87aacaed0aba67045c393d653dee240824cd0d34b6cddb84eccdb52c0cd3fd1c";
static const char regen_census_sha[]="ebcb3d8ef54d44d189a50ec7ecd5b317a486e61ba42861c1558cb97825366e50";
static const char regen_table_sha[]="2015863a9097bd4e9ab5a2ae6582f47305ea2df868fe75889af015435645c829";
static const char regen_pos_sha[]="b2078051a844301897fdcc35feacd048383b29c4efe24c506bc1ec84cd34f693";
static const char regen_type_sha[]="c934495b183b6eaa09f3f45e4811bac7ccaff15a41115a7fcec735d0db244f99";
static const char regen_contact_sha[]="9a6736fe65280e98bcf77ae46345e0e5baa1851a9a291fa47b7d08946bbaa308";
static const char regen_use_sha[]="04882b55275bb9a78c1118f213b591a7a0a936cc29ceb0d37449d9a2e5b51b0f";
static const char regen_debit_sha[]="5a45965f0748cfc1b2b096b266ada19cafffdb95305ac9a4cd1e3f09003841ec";
static const char pickup_census_sha[]="4dd1780dc8fd31bda3cde54bffcac7d3749a43c7ad727217b993cfb328b8c4d9";
static const char ground_attr_sha[]="8e088648f256a43a30b8f81748687a1bb33be0e3171b3be626a42419cfd156fc";
static const char ground_attr_table_sha[]="d4cdbd72898255ae4dd8625bf8acec9fa0e084c64ed320ffa4a4c35b5ec61e57";
static const char ground_attr_return_sha[]="4d0eca6633f9ea89ba01604c0ec7de429a443cc8bd1b984a033caaf72a01c00d";
static const char ground_attr_caller_sha[]="aefa401ee5b08da77e6827eb474b65a1186ba9d28d075c38a522c89bd3d962b8";
static const char ground_attr_gate_sha[]="36fafab203c84753bfa874ed4887ab7a1ffeb80626c5ef562a2cb6cb0df0ecd1";
static const char ground_height_sha[] = "c1451a9bfca9c1b9f49ba29a5ed7e78792ee549405b2c5feff3b38dd56873326";
static const char ground_triangle_sha[] = "f4f9d6b55786ed642c2d770a94c5de2607d6ee2cd30aa6651a9b7e59fa606014";
static const char ground_caller_sha[] = "9d8a1e43345d4588cced1a7e675e5e52f693764756e1c93ec19f604e2d8c13d0";
static const char pose_update_sha[] = "9ba4c347d256f72f14460fb3fa584afd4e9901dc8a0ffb02f5172af2a55356c3";
#define ANIM_FRAME_TABLE 0x8010f5bcu
#define ANIM_LENGTH_TABLE 0x80094cb8u
#define P2_IDLE_STATE 0u
#define P2_DIRECTION_STATE 8u
#define P2_JUMP_FORWARD 1u
#define P2_JUMP_STAND 14u
#define P2_FALL_LEDGE 33u
#define P2_FALL_STAND 48u
#define P2_FALL_FORWARD 49u
#define P2_LAND_STAND 28u
#define P2_LAND_FORWARD 37u
#define P2_ATTACK_STAND 12u
#define P2_ATTACK_MOVING 51u
#define P2_LAND_MOVING 9u
#define P2_HURT_STATE 58u
#define P2_TRAP_HURT_STATE 57u
#define P2_NATIVE_SIN 0x8005e588u
#define P2_NATIVE_COS 0x8005e664u
#define P2_STEP_GUARD 128 /* bounded surface gate, not full original obstacle solver */
#define P2_MOTION_MAX_STEP 0x400u /* corruption guard per native update, not spawn radius */
#define P2_SURFACE_NORMAL_LIMIT (-3583) /* original signed threshold at 0x800211dc */
#define P2_MOVE_REJECT_STEP 1u
#define P2_MOVE_REJECT_PROJECTION 2u
#define P2_MOVE_REJECT_GROUND 3u
#define P2_MOVE_REJECT_HEIGHT 4u
#define P2_MOVE_REJECT_ATTRIBUTE 5u
#define P2_MOVE_REJECT_SLOPE 6u
#define P2_MOVE_REJECT_AIR_WALL 7u
#define P2_MOVE_REJECT_LANDING 8u
/* Guest arena layout: root/cursor/count [0,12), table [16,76),
 * input descriptor [80,92), native objects at +128. Host values are
 * deterministic local mirrors, never native host pointers. */
#ifdef BTJ_COOP_TEST_PLATFORM_SUPPORT_ONLY
#ifdef BTJ_COOP_TEST_PLATFORM_JUMP_ONLY
#define ARENA_BYTES 0x1380u
#elif defined(BTJ_COOP_TEST_PLATFORM_MODE5_ONLY)
#define ARENA_BYTES 0x1280u
#else
#define ARENA_BYTES 0x1200u
#endif
#define P2_PLATFORM_SNAPSHOT_TICK 0x1070u
#define P2_PLATFORM_SUPPORT_TICK 0x1074u
#define P2_PLATFORM_SUPPORT_ID 0x1078u
#define P2_PLATFORM_SUPPORT_Y 0x107cu
#define P2_PLATFORM_SUPPORT_POLY 0x1080u
#define P2_PLATFORM_SNAPSHOT 0x1090u
#define P2_PLATFORM_SUPPORT_COUNT 0x1120u
#define P2_PLATFORM_MOVE_COUNT 0x1124u
#define P2_PLATFORM_FIX_START 0x1128u
#define P2_PLATFORM_FIX_TARGET 0x112cu
#define P2_PLATFORM_REMOTE_TICK 0x1130u
#define P2_PLATFORM_REMOTE_COUNT 0x1134u
#define P2_PLATFORM_FIX_SPAWN_X 0x1138u
#define P2_PLATFORM_FIX_SPAWN_Z 0x113cu
#define P2_PLATFORM_FIX_TRACK_COUNT 0x1140u
#define P2_PLATFORM_FIX_WRAP_COUNT 0x1144u
#define P2_PLATFORM_PREV_ID 0x1148u
#define P2_PLATFORM_PREV_Y 0x114cu
#define P2_PLATFORM_PREV_TICK 0x1150u
#define P2_PLATFORM_FIX_P1_SEEN 0x1154u
#define P2_PLATFORM_FIX_FALL_COUNT 0x1158u
#define P2_PLATFORM_FIX_LOSS_TICK 0x115cu

#define P2_PLATFORM_DROP_TICK 0x11e0u
#define P2_PLATFORM_FIX_REF_COUNT 0x11e4u
#define P2_PLATFORM_FIX_REF_PHASE 0x11e8u
#define P2_PLATFORM_FIX_REF_WRAP 0x11ecu
#ifdef BTJ_COOP_TEST_PLATFORM_JUMP_ONLY
#define P2_PLATFORM_JUMP_READY_TICK 0x1200u
#define P2_PLATFORM_JUMP_SEEN 0x1204u
#define P2_PLATFORM_JUMP_FALL_SEEN 0x1208u
#define P2_PLATFORM_JUMP_STEP_COUNT 0x120cu
#define P2_PLATFORM_JUMP_START_TICK 0x1210u
#define P2_PLATFORM_JUMP_START_BASE 0x1214u
#define P2_PLATFORM_JUMP_START_PHASE 0x1218u
#define P2_PLATFORM_JUMP_P1_HP 0x121cu
#define P2_PLATFORM_JUMP_P2_HP 0x1220u
#define P2_PLATFORM_JUMP_REF_PHASE 0x1224u
#define P2_DEPART_START_X 0x1228u
#define P2_DEPART_START_Z 0x122cu
#define P2_DEPART_HEADING 0x1230u
#define P2_DEPART_LOST 0x1234u
#define P2_DEPART_PAD 0x1238u
#define P2_DEPART_LANDED_TICK 0x123cu
#define P2_DEPART_DRAW_STAGE 0x1240u
#define P2_WALK_PLATFORM_FALL 0x1244u
#define P2_WALK_SEEN_P1 0x1248u
#define P2_WALK_SEEN_P2 0x124cu
#define P2_WALK_FALL_P1 0x1250u
#define P2_WALK_FALL_P2 0x1254u
_Static_assert(P2_WALK_FALL_P2+4u<=0x1280u,"departure fixture bounds");
#define P2_HISTORY_RING 0x1280u
#define P2_HISTORY_PREV_X 0x1300u
#define P2_HISTORY_PREV_Z 0x1304u
#define P2_HISTORY_VALID 0x1308u
#define P2_HISTORY_MEAN_X 0x130cu
#define P2_HISTORY_MEAN_Z 0x1310u
#define P2_HISTORY_TICK 0x1314u
#define P2_HISTORY_USED_X 0x1318u
#define P2_HISTORY_USED_Z 0x131cu
_Static_assert(P2_HISTORY_RING+16u*8u==P2_HISTORY_PREV_X&&P2_HISTORY_USED_Z+4u<=ARENA_BYTES,"private motion history bounds");

_Static_assert(P2_PLATFORM_JUMP_REF_PHASE+4u<=ARENA_BYTES,"jump fixture bounds");
#endif

#ifdef BTJ_COOP_TEST_PLATFORM_MODE5_ONLY
#define P2_EFFECT_BEGIN_TICK 0x1200u
#define P2_EFFECT_BEGIN_COUNT 0x1204u
#define P2_EFFECT_BEGIN_PHASE 0x1208u
#define P2_EFFECT_BEGIN_X 0x120cu
#define P2_EFFECT_BEGIN_Y 0x1210u
#define P2_EFFECT_BEGIN_Z 0x1214u
#define P2_EFFECT_PENDING_TICK 0x1218u
#define P2_EFFECT_PENDING_PATH 0x121cu
#define P2_EFFECT_PENDING_DURATION 0x1220u
#define P2_EFFECT_PENDING_ROT 0x1224u
#define P2_EFFECT_PENDING_X 0x1228u
#define P2_EFFECT_PENDING_Y 0x122cu
#define P2_EFFECT_PENDING_Z 0x1230u
#define P2_EFFECT_FIX_REF_EVENTS 0x1234u
#define P2_EFFECT_FIX_REMOTE_EVENTS 0x1238u
#define P2_EFFECT_FIX_REF_CONSUMED 0x123cu
#define P2_EFFECT_FIX_REMOTE_CONSUMED 0x1240u
_Static_assert(P2_EFFECT_FIX_REMOTE_CONSUMED+4u<=ARENA_BYTES,"effect private bounds");
#define PLATFORM_MODE5_ID 770u
#define EFFECT_COUNT (GP+0x6d4u)
#define EFFECT_TYPE 0x800b6e1cu
#define EFFECT_DURATION 0x800a0878u
#define EFFECT_ROT 0x800a0a78u
#define EFFECT_POS 0x800d1730u
#define EFFECT_REGION 0x800d83e0u
/* Conservative diagnostic cap, not a claim about native maximum.
 * Native duration and rotation arrays are separated by 0x200 bytes. */
#define EFFECT_GUARD_CAP 16u
#endif

#if defined(BTJ_COOP_TEST_PLATFORM_MODE3_ONLY) || defined(BTJ_COOP_TEST_PLATFORM_MODE5_ONLY) || defined(BTJ_COOP_TEST_PLATFORM_JUMP_ONLY)
#define PLATFORM_REMOTE_STAGE 47u
#else
#define PLATFORM_REMOTE_STAGE 46u
#endif
#define P2_PLATFORM_SCRATCH 0x1160u
#define P2_PLATFORM_SCRATCH_BYTES 0x80u
_Static_assert(P2_PLATFORM_SNAPSHOT+17u*8u<=P2_PLATFORM_SUPPORT_COUNT&&P2_PLATFORM_SCRATCH+P2_PLATFORM_SCRATCH_BYTES<=ARENA_BYTES,"platform private arena bounds");
#elif defined(BTJ_COOP_TEST_NATIVE_WORLD_ONLY)
#define ARENA_BYTES 0x1800u
#elif defined(BTJ_COOP_TEST_NATIVE_PICKUP_ONLY)
#define ARENA_BYTES 0x1700u
#elif defined(BTJ_COOP_TEST_NATIVE_PERSISTENT_ONLY)
#define ARENA_BYTES 0x1200u
#else
#define ARENA_BYTES 0x1070u
#endif
#define P2_VIEW_VALID 0x1040u
#define P2_VIEW_YAW 0x1044u
#define P2_VIEW_PITCH 0x1048u
#define P2_VIEW_DISTANCE 0x104cu
#define P2_VIEW_CENTER_X 0x1050u
#define P2_VIEW_CENTER_Z 0x1054u
#define P2_VIEW_ORIGIN_X 0x1058u
#define P2_VIEW_ORIGIN_Y 0x105cu
#define P2_VIEW_ORIGIN_Z 0x1060u
#define P2_VIEW_TICK 0x1064u
#define P2_CAMERA_CENSUS 0x1018u
#define P2_CAMERA_REGION 0x101cu
#define P2_CAMERA_SLOT 0x1020u
#define P2_CAMERA_TYPE 0x1024u
#define P2_CAMERA_VALID 0x1028u
#define P2_CAMERA_YAW 0x102cu
#define P2_CAMERA_PITCH 0x1030u
#define P2_CAMERA_DISTANCE 0x1034u
#define P2_CAMERA_TICK 0x1038u
#define P2_CAMERA_CHANGES 0x103cu
#define CAMERA_COUNT 0x80088f1cu
#define CAMERA_TYPE 0x80088418u
#define CAMERA_RADIUS 0x800b5b88u
#define CAMERA_POS 0x8010e378u
#define CAMERA_ANGLES 0x800a1a50u
#define CAMERA_DISTANCE 0x800cb0ecu
#define REGION_ORIGIN 0x800948e0u
#define P2_LEDGE_DX 0x1010u
#define P2_LEDGE_DZ 0x1014u
#define P2_AIR_SAFE_X 0x1000u
#define P2_AIR_SAFE_Z 0x1004u
#define P2_AIR_SAFE_Y 0x1008u
#define P2_AIR_SAFE_VALID 0x100cu
#define P2_HELD 80u
#define P2_PRESSED 84u
#define P2_TICK 88u
#define P2_NATIVE_HELD 92u
#define P2_NATIVE_PRESSED 96u
#define P2_POSE_STATE 100u
#define P2_POSE_FRAME 104u
#define P2_HEADING 108u
#define P2_SPAWN_X 112u
#define P2_SPAWN_Z 116u
#define P2_POSE_TICK 120u
#define P2_READY 124u
/* After native body and private renderer output. Never overlap those arenas. */
#define P2_GROUND_VALID 0x900u
#define P2_GROUND_Y 0x904u
#define P2_ANIM_Y 0x908u
#define P2_GROUND_SAMPLE_OK 0x90cu
#define P2_VERTICAL_BASE 0x910u
#define P2_FALL_STEPS 0x914u
#define P2_PICKUP_INIT 0x918u
#define P2_CRYSTAL_BALANCE 0x91cu
#define P2_CRYSTAL_SPENT 0xdc4u
#define P2_CHECKPOINT_ID 0xdc8u
#define P2_RESPAWNS 0xdccu
#define P2_DEATH_HANDLED 0xdd0u
#define P2_CHECKPOINT_BEFORE_X 0xdd4u
#define P2_CHECKPOINT_BEFORE_Z 0xdd8u
#define P2_CHECKPOINT_BEFORE_Y 0xddcu
#define P2_HEALTH 0x920u
#define P2_LIVES 0x924u
#define P2_SHARED_CRYSTAL_UNITS 0x928u
#define P2_SHARED_LIFE_PICKUPS 0x92cu
#define P2_PICKUP_BEGIN_TICK 0x930u
#define P2_PICKUP_END_TICK 0x934u
#define P2_P1_STOCK_BEFORE 0x938u
#define P2_P1_LIVES_BEFORE 0x93cu
#define P2_PICKUP_LEDGER 0x940u
#define P2_CONTINUES 0xdc0u
#define PICKUP_REGIONS 36u
#define PICKUP_SLOTS 32u
#define PICKUP_COUNT 0x800c1868u
#define PICKUP_TYPE 0x80087f98u
#define PICKUP_POS 0x800cbad0u
#define PICKUP_STATE 0x800b44d8u
#define PICKUP_TIMER 0x800b3bb0u
#define PICKUP_NATIVE_BEGIN 0x80044f14u
#define PICKUP_NATIVE_END 0x80045c8cu
#define PICKUP_P1 1u
#define PICKUP_P2 2u
#define PICKUP_P2_NATIVE 3u
#define PICKUP_RADIUS2 79999u
#define MECHANIC_COUNT 0x800d0c20u
#define MECHANIC_TYPE 0x80088a04u
#define MECHANIC_POS 0x800d3084u
#define REGEN_RADIUS2 65535u
#define NATIVE_CHECKPOINT 0x800888c8u
/* After checkpoint state and fixture area, in the same canonical arena. */
#define P2_COMBAT_VALID 0xe00u
#define P2_COMBAT_POSE 0xe04u
#define P2_COMBAT_DRAW 0xe08u
#define P2_COMBAT_ORIGIN 0xe0cu
#define P2_COMBAT_ROOT 0xe18u
#define P2_COMBAT_FORCED 0xe24u
#define P2_COMBAT_PENDING 0xe28u
#define P2_COMBAT_HITS 0xe2cu
#define P2_COMBAT_KILLS 0xe30u
#define P1_CP_VALID 0xe60u
#define P1_CP_X 0xe64u
#define P1_CP_GROUND 0xe68u
#define P1_CP_Z 0xe6cu
#define P1_IDLE_VALID 0xe70u
#define P1_IDLE_Y 0xe74u
#define P1_RESPAWNS 0xe78u
#define P1_RESPAWN_TICK 0xe7cu
#define P1_DEATH_GATE 0x80022340u
_Static_assert(P1_RESPAWN_TICK+4u<=ARENA_BYTES,"P1 respawn arena bounds");

#define ENEMY_COUNT 0x80108780u
#define ENEMY_TYPE 0x8008fac4u
#define ENEMY_STATE 0x800b28a0u
#define ENEMY_POS 0x80092160u
#define ENEMY_CENTER_PTR 0x800bd83cu
#define ENEMY_ATTACK_GATE 0x8001c8a8u
#define ENEMY_ATTACK_COMPARE 0x8001c974u
#define ENEMY_KILL_STORE 0x8001c9a8u
#define ENEMY_DAMAGE_GATE 0x8001cb90u
#define ENEMY_REGION_COMPARE 0x8003fd6cu
#define ENEMY_TARGET_DISTANCE 0x8001c57cu
#define ENEMY_CHARGE_X 0x8001c82cu
#define ENEMY_CHARGE_Y 0x8001c86cu
#define ENEMY_CHARGE_Z 0x8001c898u
#define P2_ENEMY_TARGETS 0xe34u
#define P2_ENEMY_CHARGES 0xe38u
#define P2_ENEMY_DISPATCH 0xe3cu
#define P2_TRAP_HITS 0xeb0u
#define TRAP_POLYGON_GATE 0x80043c30u
#define FATAL_GATE_0 0x80044268u
#define FATAL_GATE_1 0x8004454cu
#define FATAL_GATE_2 0x80044830u
#define FATAL_GATE_3 0x80044b14u
#define MECHANIC_PHASE 0x800c0f68u
#define P2_FATAL_HITS 0xeb4u
#define P2_FATAL_LAST_ID 0xeb8u
#define P2_FATAL_TICK 0xebcu
_Static_assert(P2_FATAL_TICK+4u<=ARENA_BYTES,"fatal contact arena");
_Static_assert(P2_TRAP_HITS+4u<=ARENA_BYTES,"trap state bounds");
#define REGION_LIST 0x800888d8u
#define REGION_COUNT (GP+0x21du)
#define REMOTE_REGION_BEGIN 0x80021368u
#define REMOTE_REGION_END 0x800213d0u
#define P2_REMOTE_ACTIVE 0xf20u
#define P2_REMOTE_ORIG_COUNT 0xf24u
#define P2_REMOTE_ADDED 0xf28u
#define P2_REMOTE_TICK 0xf2cu
#define P2_REMOTE_MASK_LO 0xf30u
#define P2_REMOTE_MASK_HI 0xf34u
#define P2_REMOTE_SAVED 0xf38u /* full 36-byte original list snapshot */
#define P2_REMOTE_PASSES 0xf5cu
#define P2_REMOTE_DISPATCH 0xf60u
#define P2_REMOTE_DAMAGE 0xf64u
#define P2_REMOTE_KILLS 0xf68u
#define P2_REMOTE_RESTORES 0xf6cu
#define P2_REMOTE_ERROR 0xf70u
#define P2_REMOTE_MECH_PASSES 0xf74u
#define P2_REMOTE_MECH_RESTORES 0xf78u
#define P2_REMOTE_MECH_FATAL 0xf7cu
#define P2_REMOTE_MOVING_HITS 0xfbcu
#define P2_LOCAL_MECH_TAG 0xe5cu
#define P2_LOCAL_MECH_TICK 0xeacu
#define P2_SWEPT_HITS 0xea4u
#define P2_SWEEP_TICK 0xea8u
#define P2_PREVIOUS_X 0xfe8u
#define P2_PREVIOUS_Z 0xfecu
#define P2_PREVIOUS_TICK 0xff0u
#define P2_SWEEP_OLD 0xff4u
#define P2_SWEEP_NEW 0xff8u
#define P2_SWEEP_TAG 0xffcu
#ifdef BTJ_COOP_EXPERIMENTAL_CAMPAIGN
#define P2_CAMPAIGN_LEVEL 0x17fcu
#define P2_NATIVE_CAMERA_MODE 0x17f8u
_Static_assert(P2_CAMPAIGN_LEVEL+4u<=ARENA_BYTES,"canonical level identity");
#endif
#define SWEEP_POSE_GATE 0x80043510u
#define SWEEP_OLD_GATE 0x800436ccu
#define SWEEP_NEW_GATE 0x80043850u
#define SWEEP_CONTACT_GATE 0x800438c0u
#define SWEEP_DUAL_DECISION 0x80043888u
#define SWEEP_DUAL_TAG 0x80000000u
_Static_assert(P2_SWEEP_TAG+4u<=ARENA_BYTES,"sweep arena bounds");
#define REMOTE_MOVE_SWEPT_GATE 0x80043500u
#define REMOTE_MOVE_POSE_GATE 0x80043a1cu
#define REMOTE_MOVE_TAIL 0x80043c8cu
#define REMOTE_MOVE_SWEPT_TAIL 0x800438d0u
_Static_assert(P2_REMOTE_MOVING_HITS+4u<=ARENA_BYTES,"remote moving bounds");
#define REMOTE_MECH_BEGIN 0x80021024u
#define REMOTE_MECH_END 0x80021074u
#define REMOTE_MECH_AUX1 0x80040918u
#define REMOTE_MECH_AUX2 0x80041c30u
#define REMOTE_MECH_RANGE 0x80042a9cu
#define REMOTE_MECH_FATAL_TAIL 0x80044b98u
_Static_assert(P2_REMOTE_SAVED+36u<=P2_REMOTE_PASSES&&P2_REMOTE_MECH_FATAL+4u<=ARENA_BYTES,"remote list bounds");
#define COMBAT_SENTINEL 0x7fffffffu
_Static_assert(P2_ENEMY_DISPATCH+4u<=ARENA_BYTES,"combat arena bounds");

_Static_assert(P2_PICKUP_LEDGER+PICKUP_REGIONS*PICKUP_SLOTS<=P2_CONTINUES,"pickup ledger must not overlap continues");
_Static_assert(P2_CHECKPOINT_BEFORE_Y+4u<=ARENA_BYTES,"pickup state must fit private arena");
static uint32_t private_storage, private_table, private_heap, private_end;
static uint32_t generation, ctor_tick;
static uint32_t gpu_storage,gpu_used[GPU_BLOCKS],draw_tick;
static unsigned draw_probe_logged,draw_model_reason,draw_model_node,pickup_end_samples;
static int ctor_attempted, pose_attempted, ctor_failed;
#ifdef BTJ_COOP_CHECKPOINT_AUTOSAVE
/* Host-only queue; never included in the shared simulation digest. A source
 * event is accepted only when its canonical tick has been confirmed. */
static struct {uint32_t level,id,tick,generation,status_generation;unsigned kind,inflight;} btj_autosave;
static void btj_autosave_tick(void);
static void btj_autosave_note(unsigned kind,unsigned level,unsigned id,uint32_t tick) {
    if(!psx_netplay_is_host())return;
    if(btj_autosave.kind==kind&&btj_autosave.level==level&&btj_autosave.id==id&&btj_autosave.tick==tick&&btj_autosave.generation==generation)return;
    if(btj_autosave.inflight)return; /* an already coordinated save owns its tick */
    PSXSavestateStatus st;savestate_get_status(&st);
    btj_autosave.kind=kind;btj_autosave.level=level;btj_autosave.id=id;btj_autosave.tick=tick;btj_autosave.generation=generation;btj_autosave.status_generation=st.generation;
}
#endif

#define ENEMY_VIEW_NODES 24u
#define ENEMY_VIEW_CHILDREN 8u
#define ENEMY_VIEW_ROOT 0x8008c9d8u
#define ENEMY_VIEW_SLOTS (36u*16u)
typedef struct {uint32_t addr,words[NODE_BYTES/4u];} EnemyViewNode;
typedef struct {uint32_t tick,generation,count,budget,x,y,z,light,reject,bad_node,type,yaw,res_x,res_y,res_z,pose_hash;EnemyViewNode nodes[ENEMY_VIEW_NODES];} EnemyViewPose;
#if (defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_VIEW_ONLY)) || defined(BTJ_COOP_NATIVE_INTEGRATED)
/* Presentation-only cache, never consulted by simulation. Captured solely
 * on seat2 from the real canonical draw edge, discarded on reset. */
static EnemyViewPose enemy_view_cache[ENEMY_VIEW_SLOTS];
#endif
#ifdef BTJ_COOP_EXPERIMENTAL_SNAPSHOT_PROVIDER
#include "btj_native_snapshot_reserve.h"
#endif
static void reset_session(void) {
#ifdef BTJ_COOP_CHECKPOINT_AUTOSAVE
    memset(&btj_autosave,0,sizeof btj_autosave);
#endif
#ifdef BTJ_COOP_EXPERIMENTAL_SNAPSHOT_PROVIDER
    btj_snapshot_reset_reservations();
#endif
    private_storage=private_table=private_heap=private_end=0;
    generation=0;ctor_tick=UINT32_MAX;ctor_attempted=pose_attempted=ctor_failed=0;
    gpu_storage=0;draw_tick=UINT32_MAX;memset(gpu_used,0,sizeof gpu_used);
    draw_probe_logged=draw_model_reason=draw_model_node=pickup_end_samples=0;
#if (defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_VIEW_ONLY)) || defined(BTJ_COOP_NATIVE_INTEGRATED)
    memset(enemy_view_cache,0,sizeof enemy_view_cache);
#endif
}
static uint32_t digest_word(uint32_t hash,uint32_t word) {
    for(unsigned i=0;i<4;++i){hash^=(uint8_t)(word>>(8u*i));hash*=16777619u;}
    return hash;
}
static uint32_t actor_digest(void) {
    /* Framework invokes this on the emulation thread. The byte stream is
     * defined guest storage only; no clock, native pointers or padding. */
    if(!ctor_attempted && !generation) return 0;
    uint32_t h=2166136261u;
    h=digest_word(h,generation);h=digest_word(h,(uint32_t)ctor_failed);
    h=digest_word(h,ctor_tick);h=digest_word(h,(uint32_t)(private_table!=0));
    if(private_storage) for(unsigned i=0;i<ARENA_BYTES;++i) {
        h^=psx_mod_read_byte(private_storage+i);h*=16777619u;
    }
    h=digest_word(h,draw_tick);
    for(unsigned b=0;b<GPU_BLOCKS;++b) {
        h=digest_word(h,gpu_used[b]);
        if(gpu_storage && gpu_used[b]<=GPU_BLOCK)
            for(unsigned i=0;i<gpu_used[b];++i) {
                h^=psx_mod_read_byte(gpu_storage+b*GPU_BLOCK+i);h*=16777619u;
            }
    }
    return h;
}
static const char call_sha[] = "592388f71742789ca3bc7648d77b383c6c1d700e33952c7ed7629c6cec5df650";
static int identity(uint32_t addr, const char *sha) {
    uint8_t bytes[32], digest[32];
    static const char hex[] = "0123456789abcdef";
    for (unsigned i=0;i<32;++i) bytes[i] = psx_mod_read_byte(addr+i);
    psx_sha256_compute(bytes,sizeof bytes,digest);
    for (unsigned i=0;i<32;++i)
        if (sha[2*i]!=hex[digest[i]>>4] || sha[2*i+1]!=hex[digest[i]&15]) return 0;
    return 1;
}
static int ram(uint32_t address, unsigned bytes) {
    return bytes && bytes<=0x200000u && !(address&3u) &&
           address>=0x80000000u && address<=0x80200000u-bytes;
}
static int trace(void) {
    const char *e=getenv("BTJ_COOP_INPUT_TRACE");
    return e && e[0]=='1' && e[1]=='\0';
}
#ifdef BTJ_COOP_TEST_NATIVE_CONTEXT_ONLY
static unsigned native_projection_probe_active;
#ifdef BTJ_COOP_EXPERIMENTAL_CAMPAIGN
static unsigned campaign_enemy_projection_active;
#endif
#endif
static int guard(CPUState *cpu, uint32_t address, uint32_t expected,
                 const char *sha, uint32_t context, const char *context_sha) {
#ifdef BTJ_COOP_TEST_NATIVE_CONTEXT_ONLY
    if(native_projection_probe_active)return 0;
#endif
    return cpu && (address&0x1fffffffu)==(expected&0x1fffffffu) &&
           cpu->gpr[28]==GP && identity(expected,sha) && identity(context,context_sha);
}
/* Shared v3 profile: both peers construct at the same exact Level 01 edge.
 * Ordinary offline play is untouched; the explicit offline test still works.
 * Isolated body only, no registration in the world's original tables.
 * Allocator words and fifth argument are restored after ordinary return. */
#include "btj_native_actor_factory.h"
#ifdef BTJ_COOP_TEST_BOSS_HANDOFF
#include "btj_native_boss_factory_contract.h"
#endif
#ifdef BTJ_COOP_NATIVE_INTEGRATED
#include "btj_native_actor_runtime.h"
#include "btj_native_actor_bank.h"
#include "btj_native_stage_binding.h"
#include "btj_native_camera_binding.h"
#endif
static void try_private_constructor(CPUState *cpu, uint32_t source,
                                    uint32_t caller_sp,const NativeActorFactoryContract *d) {
    const int online=psx_netplay_active();
    const char *opt=getenv("BTJ_COOP_ALLOCATE_P2");
    const uint32_t tick=online?psx_netplay_sim_tick():UINT32_MAX;
    if(!online && (!opt || strcmp(opt,"1"))) return;
    if(ctor_attempted && (!online || ctor_tick==tick)) return;
    const unsigned template_bytes=d->template_bytes?d->template_bytes:1132u;
    if (!ram(source,template_bytes) || !ram(caller_sp,20u)) return;
    if(!factory_template_identity_n(source,d->template_sha,template_bytes)) {
        psx_mod_counter_add("btj.ingress.p2_template_reject",1);return;
    }
    /* 4 KiB descriptor+arena allocation: native constructor's measured
     * static requests for this exact template total 1424 bytes; its legacy
     * twenty-word clears require 80 bytes of extra headroom. The separate
     * root slot, cursor, table and count are before the object heap. */
    const uint32_t ra=cpu->gpr[31];
    /* Called only on the exact original player-constructor edge, whose return
     * address is the instruction following the JAL delay slot. */
    if(ra!=d->ret) {
        psx_mod_counter_add("btj.ingress.p2_return_reject",1);return;
    }
    ctor_attempted=1;ctor_tick=tick;ctor_failed=1;
    private_table=private_heap=private_end=0;pose_attempted=0;
    draw_tick=UINT32_MAX;memset(gpu_used,0,sizeof gpu_used);
    if(!private_storage) {
#ifdef BTJ_COOP_EXPERIMENTAL_SNAPSHOT_PROVIDER
        const uint32_t candidate=btj_snapshot_actor_arena();
#else
        const uint32_t candidate=psx_mod_alloc_guest_memory(ARENA_BYTES,16);
#endif
        if(candidate<0x9f000000u || candidate>0x9f100000u-ARENA_BYTES || (candidate&15u)) {
            psx_mod_counter_add("btj.ingress.p2_arena_reject",1);return;
        }
        private_storage=candidate;
    }
    const uint32_t storage=private_storage;
#ifdef BTJ_COOP_EXPERIMENTAL_CAMPAIGN
    const unsigned prior_level=psx_mod_read_word(storage+P2_CAMPAIGN_LEVEL);
    const int carry=psx_mod_read_word(storage+P2_READY)==1u&&psx_mod_read_word(storage+P2_PICKUP_INIT)==1u;
    const uint32_t old_lives=carry?psx_mod_read_word(storage+P2_LIVES):0u;
    const uint32_t old_stock=carry?psx_mod_read_word(storage+P2_CRYSTAL_BALANCE):0u;
    const uint32_t old_continues=carry?psx_mod_read_word(storage+P2_CONTINUES):0u;
#endif
    /* A later guarded construction edge reuses this session's arena rather
     * than growing the heap. Reset host mirrors when the framework resets
     * the session's Expansion-1 storage. */
    for(unsigned i=0;i<ARENA_BYTES;i+=4u) psx_mod_write_word(storage+i,0);
    psx_mod_write_word(storage+P2_TICK,UINT32_MAX);
    psx_mod_write_word(storage+P2_POSE_TICK,UINT32_MAX);
    psx_mod_write_word(storage+P2_PICKUP_BEGIN_TICK,UINT32_MAX);
    psx_mod_write_word(storage+P2_PICKUP_END_TICK,UINT32_MAX);
    NativeActorFactoryResult out;
    const int valid=native_actor_factory(cpu,d,source,caller_sp,storage,&out);
    if(valid){private_table=out.table;private_heap=out.heap;private_end=out.end;++generation;ctor_failed=0;
#ifdef BTJ_COOP_EXPERIMENTAL_CAMPAIGN
        psx_mod_write_word(storage+P2_CAMPAIGN_LEVEL,d->level);
        if(carry){psx_mod_write_word(storage+P2_LIVES,old_lives);psx_mod_write_word(storage+P2_CRYSTAL_BALANCE,old_stock);psx_mod_write_word(storage+P2_CONTINUES,old_continues);psx_mod_write_word(storage+P2_PICKUP_INIT,1u);}
        fprintf(stderr,"BTJ_CAMPAIGN_CONSTRUCTOR level=%u previous=%u generation=%u carry=%d root=%08x\n",d->level,prior_level,generation,carry,out.root);
        memset(enemy_view_cache,0,sizeof enemy_view_cache);
#endif
    }
    psx_mod_counter_add(valid?"btj.ingress.p2_native_ctor_ok":"btj.ingress.p2_native_ctor_reject",1);
    if(trace())fprintf(stderr,"BTJ_P2_CTOR valid=%u root=%08x nodes=%u bytes=%u charged=%d\n",
                  valid,out.root,out.nodes,out.end>=out.heap?out.end-out.heap:0u,out.charged);
}

static void ctor_entry(CPUState *cpu,uint32_t address) {
    if(!cpu)return;
    const NativeActorFactoryContract *d=NULL;
#ifdef BTJ_COOP_EXPERIMENTAL_CAMPAIGN
    for(unsigned i=0;i<NATIVE_ACTOR_FACTORY_COUNT;++i){const NativeActorFactoryContract *q=&native_actor_factories[i];
        if(cpu->gpr[28]==q->gp&&address==q->entry&&cpu->gpr[31]==q->ret&&cpu->gpr[4]==q->root&&identity(q->entry,q->entry_sha)&&identity(q->call,q->call_sha)){d=q;break;}}
#ifdef BTJ_COOP_TEST_BOSS_HANDOFF
    if(!d)for(unsigned i=0;i<sizeof native_boss_factories/sizeof native_boss_factories[0];++i){const NativeActorFactoryContract *q=&native_boss_factories[i];
        if(cpu->gpr[28]==q->gp&&address==q->entry&&cpu->gpr[31]==q->ret&&cpu->gpr[4]==q->root&&identity(q->entry,q->entry_sha)&&identity(q->call,q->call_sha)){d=q;break;}}
#endif
#else
    if(cpu->gpr[4]!=ROOT_SLOT||!guard(cpu,address,OBJECT_CTOR,ctor_sha,INIT_CALL,init_sha))return;
    d=&native_actor_factories[0];
#endif
    if(!d)return;
    const uint32_t template_ref=cpu->gpr[5],table=cpu->gpr[6],sp=cpu->gpr[29];
    if(!ram(template_ref,4)||table!=d->table||!ram(table,BODY_PARTS*4u)||!ram(sp,20))return;
    const uint32_t src=psx_mod_read_word(template_ref),count_ref=psx_mod_read_word(sp+16u);
    if(!ram(src,0x44)||count_ref!=d->count||!ram(count_ref,4))return;
    psx_mod_counter_add("btj.ingress.harry_constructor",1);
    if(trace())fprintf(stderr,"BTJ_ACTOR_CTOR template=%08x index=%u child_count=%u table=%08x count_ref=%08x count=%u\n",src,psx_mod_read_word(src)&0xffffu,psx_mod_read_word(src+0x30u),table,count_ref,psx_mod_read_word(count_ref));
    try_private_constructor(cpu,src,sp,d);
}
/* The original animation routine takes an explicit table of object parts.
 * Its initial Level 01 call has a zero fourth argument (relative pose).
 * Exercise exactly that one call, with the original immutable frame and
 * the private table. Not an actor simulation, controller, or render pass.
 * Refuse all online calls, non-initialization sites and uncertain pointers. */
static int body_snapshot(uint32_t table, int second, uint8_t *out) {
    uint32_t nodes[BODY_PARTS];
    for(unsigned i=0;i<BODY_PARTS;++i) {
        const uint32_t node=psx_mod_read_word(table+4u*i);
        if(second ? ((node&3u)||node<private_heap||node>private_end-NODE_BYTES) :
                    !ram(node,NODE_BYTES)) return 0;
        if ((psx_mod_read_word(node)&0xffffu)!=i) return 0;
        for(unsigned j=0;j<i;++j) if(node==nodes[j]) return 0;
        nodes[i]=node;
        for(unsigned j=0;j<NODE_BYTES;++j)
            out[i*NODE_BYTES+j]=psx_mod_read_byte(node+j);
    }
    return 1;
}
/* The original BIOS decoder swaps the two active-low button bytes
 * before forming its positive P1 held/edge fields. P2 keeps both the
 * canonical wire mask and this exact native mask, never touching P1. */
static uint32_t native_mask(uint32_t wire_held) {
    return ((wire_held&0x00ffu)<<8)|((wire_held&0xff00u)>>8);
}
static int frame_valid(uint32_t frame,unsigned *count) {
    if(!ram(frame,8u)) return 0;
    const uint32_t n=psx_mod_read_word(frame), records=psx_mod_read_word(frame+4u);
    if(!n || n>64u || !ram(records,8u*n)) return 0;
    for(unsigned i=0;i<n;++i) {
        const uint32_t index=(psx_mod_read_word(records+8u*i+4u)>>16)&0x7fffu;
        if(index>=BODY_PARTS) return 0;
    }
    if(count) *count=(unsigned)n;
    return 1;
}
/* Heading offsets are the original directional state transition's eight
 * camera-relative cases. Opposing directions cancel; no invented speed.
 * The native animation data supplies root translation. */
static int native_heading(uint32_t mask,uint32_t camera,uint32_t *angle) {
    const int up=(mask&0x1000u)!=0, right=(mask&0x2000u)!=0;
    const int down=(mask&0x4000u)!=0,left=(mask&0x8000u)!=0;
    const int x=right-left,z=down-up;
    uint32_t offset;
    if(!x && !z) return 0;
    if(z<0) offset=x<0?0xa00u:(x>0?0x600u:0x800u);
    else if(z>0) offset=x<0?0xe00u:(x>0?0x200u:0u);
    else offset=x<0?0xc00u:0x400u;
    *angle=(camera+offset)&0xfffu;
    return 1;
}
static inline uint32_t movement_camera_yaw(uint32_t original,uint32_t private_yaw,int valid,uint32_t age) {
    return ((valid&&age<=6u)?private_yaw:original)&4095u;
}
static uint32_t actor_camera_yaw(uint32_t s,uint32_t tick) {
#if defined(BTJ_COOP_TEST_PLATFORM_DEPART_ONLY) || defined(BTJ_COOP_NATIVE_INTEGRATED)
    return movement_camera_yaw(psx_mod_read_word(GP+0x740u),psx_mod_read_word(s+P2_VIEW_YAW),
        psx_mod_read_word(s+P2_VIEW_VALID)==1u&&psx_mod_read_word(s+P2_CAMERA_VALID)==1u,
        tick-psx_mod_read_word(s+P2_VIEW_TICK));
#else
    (void)s;(void)tick;return psx_mod_read_word(GP+0x740u)&4095u;
#endif
}
static unsigned action_clip_length(uint32_t state) {
    switch(state) {
      case P2_JUMP_FORWARD:return 9;
      case P2_JUMP_STAND:return 17;
      case P2_FALL_STAND:case P2_FALL_FORWARD:return 9;
      case P2_LAND_STAND:return 5;
      case P2_LAND_FORWARD:return 9;
      case P2_LAND_MOVING:return 7;
      case P2_ATTACK_STAND:return 12;
      case P2_ATTACK_MOVING:return 6;
      case P2_FALL_LEDGE:case P2_TRAP_HURT_STATE:case P2_HURT_STATE: {
          const uint32_t n=psx_mod_read_word(ANIM_LENGTH_TABLE+state*4u);
          return n>1u&&n<=128u?n:0u;
      }
      default:return 0;
    }
}
static uint32_t frame_for(uint32_t state,uint32_t index,uint32_t *length) {
    const unsigned expected=action_clip_length(state);
    if(!expected&&state!=P2_IDLE_STATE&&state!=P2_DIRECTION_STATE)return 0;
    const uint32_t n=psx_mod_read_word(ANIM_LENGTH_TABLE+state*4u);
    if(expected&&n!=expected)return 0;
    const uint32_t base=psx_mod_read_word(ANIM_FRAME_TABLE+state*4u);
    if(!n||n>512u||!ram(base,8u*n)||index>=n) return 0;
    if(length)*length=n;
    return base+index*8u;
}
static int body_table_same(const uint32_t *saved,uint32_t table) {
    for(unsigned i=0;i<BODY_PARTS;++i)if(saved[i]!=psx_mod_read_word(table+4u*i))return 0;
    return 1;
}
/* Original 0x80033508 wrapper calls 0x80035720 and stores its result in
 * GP+0x290 (world surface Y). This is distinct from 0x800354b8's triangle
 * attribute result in GP+0x540. Native height interpolates either triangle
 * of a 17x17 vertex grid. Guard both possible denominators before calling:
 * degenerate tiles would otherwise execute the original division trap.
 * This is a conservative safety guard, not a replacement collision solver. */
static int terrain_region(uint32_t x,uint32_t z,uint32_t *region,unsigned *tx,unsigned *tz) {
    const int64_t xx=(int64_t)(int32_t)x+49152,zz=(int64_t)(int32_t)z+49152;
    if(xx<0||xx>=98304||zz<0||zz>=98304)return 0;
    *region=(uint32_t)(zz/16384)*6u+(uint32_t)(xx/16384);
    *tx=(x&0x3fffu)>>10;*tz=(z&0x3fffu)>>10;
    return 1;
}
static int32_t terrain_s16(uint32_t a) {
    const uint32_t u=(uint32_t)psx_mod_read_byte(a)|((uint32_t)psx_mod_read_byte(a+1u)<<8);
    return u>=0x8000u?(int32_t)u-65536:(int32_t)u;
}
static int terrain_triangle_safe(uint32_t a,uint32_t b,uint32_t c) {
    const int64_t ax=terrain_s16(a),az=terrain_s16(a+4u);
    const int64_t bx=terrain_s16(b),bz=terrain_s16(b+4u);
    const int64_t cx=terrain_s16(c),cz=terrain_s16(c+4u);
    const int64_t area=(bx-ax)*(cz-az)-(cx-ax)*(bz-az);
    /* Native denominator is a signed sum of three 32-bit products >> 8.
     * Check both signs conservatively, including the INT_MIN/-1 trap.
     * Bounds also exclude overflowing intermediate coordinate products. */
    return area>=512 && area<=INT32_MAX/2 ? 1 :
           area<=-512 && area>=-INT32_MAX/2;
}
static int terrain_tile_safe(uint32_t x,uint32_t z,uint32_t *region) {
    unsigned tx,tz;
    if(!terrain_region(x,z,region,&tx,&tz))return 0;
    const uint32_t a=GROUND_VERTICES+*region*GROUND_REGION_STRIDE+(tz*17u+tx)*8u;
    const uint32_t b=a+8u,c=a+17u*8u,d=c+8u;
    if(!ram(a,8u)||!ram(d,8u))return 0;
    const uint8_t flag=psx_mod_read_byte(GROUND_FLAGS+*region*256u+tx*16u+tz);
    if(flag&0x80u)return terrain_triangle_safe(a,c,b)&&terrain_triangle_safe(b,c,d);
    return terrain_triangle_safe(b,a,d)&&terrain_triangle_safe(d,a,c);
}
static int native_ground_height(CPUState *cpu,uint32_t x,uint32_t z,uint32_t *height) {
    uint32_t region;
    if(!cpu||cpu->gpr[28]!=GP||!height||
       !ram(cpu->gpr[29],4u)||cpu->gpr[29]<0x80018058u||
       !identity(GROUND_HEIGHT,ground_height_sha)||
       !identity(GROUND_TRIANGLE_TEST,ground_triangle_sha)||
       !identity(0x80033508u,ground_caller_sha)||
       !terrain_tile_safe(x,z,&region))return 0;
    const uint32_t diagnostic=psx_mod_read_word(GP+0x154u);
    uint32_t gte_data[32],gte_ctrl[32];
    memcpy(gte_data,cpu->gte_data,sizeof gte_data);memcpy(gte_ctrl,cpu->gte_ctrl,sizeof gte_ctrl);
    int charged=0;
    const uint32_t y=psx_mod_call_guest_uncharged(cpu,GROUND_HEIGHT,cpu->gpr[31],
                            region,x,z,0,200000u,&charged);
    const int intact=psx_mod_read_word(GP+0x154u)==diagnostic;
    psx_mod_write_word(GP+0x154u,diagnostic);
    memcpy(cpu->gte_data,gte_data,sizeof gte_data);memcpy(cpu->gte_ctrl,gte_ctrl,sizeof gte_ctrl);
    if(charged||!intact||(int32_t)y<-32768||(int32_t)y>32767)return 0;
    *height=y;return 1;
}
/* Query the original terrain triangle attribute (native signed normal Y).
 * Native main loop compares this value against -3583 before its
 * steep-surface reactions; preserve original GP and GTE state. */
static int native_ground_attribute(CPUState *cpu,uint32_t x,uint32_t z,int32_t *attribute) {
    uint32_t region;
    if(!cpu||cpu->gpr[28]!=GP||!attribute||!ram(cpu->gpr[29],4u)||cpu->gpr[29]<0x80018058u||
       !identity(GROUND_ATTRIBUTE,ground_attr_sha)||!identity(0x80035510u,ground_attr_table_sha)||
       !identity(0x800356a0u,ground_attr_return_sha)||!identity(0x800211c8u,ground_attr_caller_sha)||
       !identity(0x800211dcu,ground_attr_gate_sha)||!identity(GROUND_TRIANGLE_TEST,ground_triangle_sha)||
       !terrain_tile_safe(x,z,&region))return 0;
    const uint32_t diagnostic=psx_mod_read_word(GP+0x154u),native_attr=psx_mod_read_word(GP+0x540u);
    uint32_t gd[32],gc[32];memcpy(gd,cpu->gte_data,sizeof gd);memcpy(gc,cpu->gte_ctrl,sizeof gc);
    int charged=0;
    const uint32_t raw=psx_mod_call_guest_uncharged(cpu,GROUND_ATTRIBUTE,cpu->gpr[31],region,x,z,0,200000u,&charged);
    const int intact=psx_mod_read_word(GP+0x154u)==diagnostic&&psx_mod_read_word(GP+0x540u)==native_attr;
    psx_mod_write_word(GP+0x154u,diagnostic);psx_mod_write_word(GP+0x540u,native_attr);
    memcpy(cpu->gte_data,gd,sizeof gd);memcpy(cpu->gte_ctrl,gc,sizeof gc);
    if(charged||!intact||(int32_t)raw<INT16_MIN||(int32_t)raw>INT16_MAX)return 0;
    *attribute=(int32_t)raw;return 1;
}
static unsigned traversal_candidate(uint32_t x0,uint32_t z0,uint32_t x,uint32_t z) {
    const int64_t dx=(int64_t)(int32_t)x-(int32_t)x0,dz=(int64_t)(int32_t)z-(int32_t)z0;
    if(dx<-(int64_t)P2_MOTION_MAX_STEP||dx>P2_MOTION_MAX_STEP||dz<-(int64_t)P2_MOTION_MAX_STEP||dz>P2_MOTION_MAX_STEP)
        return P2_MOVE_REJECT_STEP;
    const int64_t px=(int64_t)(int32_t)x-(int32_t)psx_mod_read_word(0x80073944u),
                  pz=(int64_t)(int32_t)z-(int32_t)psx_mod_read_word(0x8007394cu);
    if(px<-30000||px>30000||pz<-30000||pz>30000)return P2_MOVE_REJECT_PROJECTION;
    return 0u;
}
/* Original Level01 CAMERA.BIN loader splits the 516-byte region
 * records into these resident tables; the original camera-trigger routine
 * visits the first in-range supported entry in the current region.
 * Reproduce only the pure type0 camera-target selection for P2. Never run
 * native special trigger branches (shared world events/audio/teleports),
 * never write the original P1 camera, and do not yet change the displayed
 * renderer or the camera-relative input basis on this shared view. */
static int camera_identity(void) {
    return identity(0x80024f20u,camera_loader_sha)&&identity(0x800250b0u,camera_count_sha)&&
        identity(0x8003f78cu,camera_entry_sha)&&identity(0x8003f7d8u,camera_distance_sha)&&
        identity(0x8003f844u,camera_compare_sha)&&identity(0x8003f8a8u,camera_type0_sha)&&
        identity(0x8003f8d0u,camera_target_sha);
}
static int camera_census(void) {
    uint8_t bytes[36u*(1u+32u*15u)],digest[32];unsigned len=0;
    static const char hex[]="0123456789abcdef";
    for(unsigned r=0;r<36u;++r) {
        const unsigned n=psx_mod_read_byte(CAMERA_COUNT+r);
        if(n>32u)return 0;
        bytes[len++]=(uint8_t)n;
        for(unsigned j=0;j<n;++j) {
            const unsigned id=r*32u+j;
            bytes[len++]=psx_mod_read_byte(CAMERA_TYPE+id);
            for(unsigned k=0;k<4u;++k)bytes[len++]=psx_mod_read_byte(CAMERA_RADIUS+id*4u+k);
            for(unsigned k=0;k<4u;++k)bytes[len++]=psx_mod_read_byte(CAMERA_POS+id*4u+k);
            for(unsigned k=0;k<4u;++k)bytes[len++]=psx_mod_read_byte(CAMERA_ANGLES+id*4u+k);
            for(unsigned k=0;k<2u;++k)bytes[len++]=psx_mod_read_byte(CAMERA_DISTANCE+id*2u+k);
        }
    }
    psx_sha256_compute(bytes,len,digest);
    for(unsigned i=0;i<32u;++i)if(camera_census_sha[2u*i]!=hex[digest[i]>>4]||
                                  camera_census_sha[2u*i+1u]!=hex[digest[i]&15u])return 0;
    return 1;
}
typedef struct {uint32_t region,slot,type,yaw,pitch,distance;} CameraTarget;
/* Returns 0 on invalid resident geometry, 1 on a valid region sample
 * (slot UINT32_MAX means no native supported trigger), 2 on type0. */
static int camera_target(uint32_t x,uint32_t z,CameraTarget *a) {
    uint32_t r=0;unsigned tx=0,tz=0;
    if(!a||!terrain_region(x,z,&r,&tx,&tz))return 0;
    const int32_t ox=(int32_t)psx_mod_read_word(REGION_ORIGIN+r*16u),
                  oz=(int32_t)psx_mod_read_word(REGION_ORIGIN+r*16u+8u);
    if(ox!=((int32_t)(r%6u)-3)*16384+8192||oz!=((int32_t)(r/6u)-3)*16384+8192)return 0;
    const unsigned n=psx_mod_read_byte(CAMERA_COUNT+r);
    if(n>32u)return 0;
    *a=(CameraTarget){r,UINT32_MAX,UINT32_MAX,0,0,0};
    for(unsigned j=0;j<n;++j) {
        const unsigned id=r*32u+j;
        const int32_t radius=(int32_t)psx_mod_read_word(CAMERA_RADIUS+id*4u);
        const int64_t dx=(int64_t)(int32_t)x-ox+8192-terrain_s16(CAMERA_POS+id*4u),
                      dz=(int64_t)(int32_t)z-oz+8192-terrain_s16(CAMERA_POS+id*4u+2u);
        if(radius<=0||dx*dx+dz*dz>=radius)continue;
        const unsigned type=psx_mod_read_byte(CAMERA_TYPE+id);
        if(type>=7u)continue;
        a->slot=j;a->type=type;
        if(type!=0u)return 1;
        const int32_t yaw=terrain_s16(CAMERA_ANGLES+id*4u),pitch=terrain_s16(CAMERA_ANGLES+id*4u+2u),
                      distance=terrain_s16(CAMERA_DISTANCE+id*2u);
        if(yaw<0||yaw>=4096||pitch<-4096||pitch>4096||distance<=0)return 0;
        a->yaw=(uint32_t)yaw;a->pitch=(uint32_t)pitch;a->distance=(uint32_t)distance;
        return 2;
    }
    return 1;
}
static void p2_camera_target_update(uint32_t s,uint32_t tick,uint32_t x,uint32_t z) {
    if(!psx_mod_read_word(s+P2_CAMERA_CENSUS)) {
        if(!camera_identity()||!camera_census())return;
        psx_mod_write_word(s+P2_CAMERA_CENSUS,1u);
    }
    CameraTarget a;const int hit=camera_target(x,z,&a);
    if(!hit)return;
    const unsigned old_region=psx_mod_read_word(s+P2_CAMERA_REGION),old_slot=psx_mod_read_word(s+P2_CAMERA_SLOT);
    const int changed=psx_mod_read_word(s+P2_CAMERA_TICK)==0u||old_region!=a.region||old_slot!=a.slot||
                      psx_mod_read_word(s+P2_CAMERA_TYPE)!=a.type;
    psx_mod_write_word(s+P2_CAMERA_REGION,a.region);
    psx_mod_write_word(s+P2_CAMERA_SLOT,a.slot);
    psx_mod_write_word(s+P2_CAMERA_TYPE,a.type);
    psx_mod_write_word(s+P2_CAMERA_TICK,tick);
    if(hit==2) {
        psx_mod_write_word(s+P2_CAMERA_VALID,1u);
        psx_mod_write_word(s+P2_CAMERA_YAW,a.yaw);
        psx_mod_write_word(s+P2_CAMERA_PITCH,a.pitch);
        psx_mod_write_word(s+P2_CAMERA_DISTANCE,a.distance);
    }
    if(changed) {
        const unsigned count=psx_mod_read_word(s+P2_CAMERA_CHANGES);
        if(count!=UINT32_MAX)psx_mod_write_word(s+P2_CAMERA_CHANGES,count+1u);
        if(trace())fprintf(stderr,"BTJ_P2_CAMERA_TARGET tick=%u region=%u slot=%u type=%u valid=%u yaw=%u pitch=%d distance=%u p1=%u/%u/%u\n",
            tick,a.region,a.slot,a.type,psx_mod_read_word(s+P2_CAMERA_VALID),
            psx_mod_read_word(s+P2_CAMERA_YAW),(int32_t)psx_mod_read_word(s+P2_CAMERA_PITCH),
            psx_mod_read_word(s+P2_CAMERA_DISTANCE),psx_mod_read_word(GP+0x740u),psx_mod_read_word(GP+0x744u),psx_mod_read_word(GP+0x150u));
    }
}
/* Original ordinary follow-camera math, independent of P1's root,
 * motion lead, cinematic or special trigger modes. Retain the native
 * fixed-point rounding and shortest angular path. No local peer settings
 * are consulted here: these fields are shared deterministic state. */
static int64_t floor_shift(int64_t v,unsigned n) {
    const int64_t scale=INT64_C(1)<<n;
    return v>=0?v/scale:-((-v+scale-1)/scale);
}
static uint32_t view_angle_step(uint32_t current,uint32_t target) {
    int32_t d=(int32_t)((target-current)&4095u);
    if(d>=2048)d-=4096;
    int32_t step=d>32||d<-32?(int32_t)floor_shift(d,5):d>0?1:d<0?-1:0;
    return (current+(uint32_t)step)&4095u;
}
static int32_t view_follow_step(int32_t current,int32_t target) {
    const int64_t d=(int64_t)target-current;
    return current+(int32_t)floor_shift(d,d>256||d<-256?3u:4u);
}
static int view_identity(void) {
    return identity(0x80023ff8u,view_yaw_sha)&&identity(0x80024080u,view_distance_sha)&&
        identity(0x800240b8u,view_pitch_sha)&&identity(0x800242e8u,view_follow_sha)&&
        identity(0x80024390u,view_origin_x_sha)&&identity(0x80024428u,view_origin_y_sha)&&
        identity(0x800244c4u,view_origin_z_sha)&&identity(0x80024524u,view_origin_smooth_sha)&&
        identity(P2_NATIVE_SIN,sine_sha)&&identity(P2_NATIVE_COS,cosine_sha);
}
static int view_trig(CPUState *cpu,uint32_t fn,uint32_t a,int32_t *v) {
    int charged=0;
    const int32_t raw=(int32_t)psx_mod_call_guest_uncharged(cpu,fn,cpu->gpr[31],a&4095u,0,0,0,200000u,&charged);
    if(charged||raw<-4096||raw>4096)return 0;
    *v=raw;return 1;
}
static int p2_view_update(CPUState *cpu,uint32_t s,uint32_t tick,uint32_t x,uint32_t z,uint32_t world_y) {
    if(psx_mod_read_word(s+P2_CAMERA_VALID)!=1u||!view_identity())return 0;
    const int valid=psx_mod_read_word(s+P2_VIEW_VALID)==1u;
    const uint32_t target_yaw=psx_mod_read_word(s+P2_CAMERA_YAW)&4095u,
                   target_pitch=psx_mod_read_word(s+P2_CAMERA_PITCH)&4095u,
                   target_d=psx_mod_read_word(s+P2_CAMERA_DISTANCE);
    if(!target_d||target_d>32767u||(int32_t)world_y<-65536||(int32_t)world_y>65536)return 0;
    const uint32_t yaw=valid?view_angle_step(psx_mod_read_word(s+P2_VIEW_YAW),target_yaw):target_yaw,
                   pitch=valid?view_angle_step(psx_mod_read_word(s+P2_VIEW_PITCH),target_pitch):target_pitch;
    const int32_t oldd=(int32_t)psx_mod_read_word(s+P2_VIEW_DISTANCE);
    if(valid&&(oldd<=0||oldd>32767))return 0;
    const int32_t dist=valid?oldd+((int32_t)target_d-oldd)/16:(int32_t)target_d;
    const int32_t cx=valid?view_follow_step((int32_t)psx_mod_read_word(s+P2_VIEW_CENTER_X),(int32_t)x):(int32_t)x,
                  cz=valid?view_follow_step((int32_t)psx_mod_read_word(s+P2_VIEW_CENTER_Z),(int32_t)z):(int32_t)z;
    int32_t co=0,si=0,cp=0,sp=0;
    if(!view_trig(cpu,P2_NATIVE_COS,yaw-1024u,&co)||!view_trig(cpu,P2_NATIVE_SIN,yaw-1024u,&si)||
       !view_trig(cpu,P2_NATIVE_SIN,1024u-pitch,&cp)||!view_trig(cpu,P2_NATIVE_COS,pitch+1024u,&sp))return 0;
    int32_t ox=cx+(int32_t)floor_shift(floor_shift((int64_t)dist*co,8)*cp,16),
            oz=cz+(int32_t)floor_shift(floor_shift((int64_t)dist*si,8)*cp,16),
            oy=(int32_t)world_y+(int32_t)floor_shift((int64_t)dist*sp,12);
    if(valid) {
        const int32_t px=(int32_t)psx_mod_read_word(s+P2_VIEW_ORIGIN_X),
                      py=(int32_t)psx_mod_read_word(s+P2_VIEW_ORIGIN_Y),
                      pz=(int32_t)psx_mod_read_word(s+P2_VIEW_ORIGIN_Z);
        ox=px+(int32_t)floor_shift((int64_t)ox-px,1);
        oz=pz+(int32_t)floor_shift((int64_t)oz-pz,1);
        const int64_t dy=(int64_t)py-oy;
        oy=dy>64||dy<-64?py-(int32_t)floor_shift(dy,1):py;
    }
    const uint32_t values[]={yaw,pitch,(uint32_t)dist,(uint32_t)cx,(uint32_t)cz,(uint32_t)ox,(uint32_t)oy,(uint32_t)oz,tick};
    for(unsigned i=0;i<sizeof values/sizeof values[0];++i)psx_mod_write_word(s+P2_VIEW_YAW+i*4u,values[i]);
    psx_mod_write_word(s+P2_VIEW_VALID,1u);
    if(trace()&&(!valid||tick%24u<3u))fprintf(stderr,"BTJ_P2_VIEW_POSE tick=%u yaw=%u pitch=%u dist=%d center=%d/%d origin=%d/%d/%d\n",tick,yaw,pitch,dist,cx,cz,ox,oy,oz);
    return 1;
}
/* Exact reviewed original action and gravity code anchors, separate from
 * the animation asset identity already qualified by the native constructor.
 * This is a bounded action pass, not duplicated world/AI/audio logic. */
static int native_actions_ready(void) {
    return identity(0x8002ce44u,jump_entry_sha)&&identity(0x8002fb64u,jump_stand_sha)&&
           identity(0x8002cdacu,attack_entry_sha)&&identity(0x80033bb4u,fall_update_sha)&&
           identity(0x80033c84u,land_update_sha)&&
           identity(P2_NATIVE_SIN,sine_sha)&&identity(P2_NATIVE_COS,cosine_sha)&&
           psx_mod_read_word(GP+0xdcu)==0x40u&&psx_mod_read_word(GP+0xe8u)==0x80u;
}
/* Native forward-fall path applies 90*sin(yaw)>>12, -90*cos(yaw)>>12.
 * Use existing original trigonometric routines. Signed floor division is
 * explicit instead of relying on implementation-defined negative shifts. */
static int32_t shift12(int32_t v) {return v>=0?v/4096:-(((-v)+4095)/4096);}
static int native_motion_vector(CPUState *cpu,uint32_t angle,int32_t speed,uint32_t *x,uint32_t *z) {
    int charged=0;
    const int32_t si=(int32_t)psx_mod_call_guest_uncharged(cpu,P2_NATIVE_SIN,cpu->gpr[31],angle,0,0,0,200000u,&charged);
    if(charged||si < -4096||si>4096)return 0;
    const int32_t co=(int32_t)psx_mod_call_guest_uncharged(cpu,P2_NATIVE_COS,cpu->gpr[31],angle,0,0,0,200000u,&charged);
    if(charged||co < -4096||co>4096)return 0;
    *x+=(uint32_t)shift12(speed*si);*z+=(uint32_t)shift12(-speed*co);return 1;
}
static int native_fall_travel(CPUState *cpu,uint32_t angle,uint32_t *x,uint32_t *z) {
    return native_motion_vector(cpu,angle,90,x,z);
}
/* Original state1's eight directional branches add 16 units in the
 * camera-relative direction before the native animation root movement.
 * Its transition to state49 instead adds the existing 90-unit fall vector. */
static inline int native_forward_steer_identity(void) {
    return identity(0x8002e1f8u,"1f18d6b35fe86a5a98d3dc961421d427ab180cf1c5c3abf5e31500921773cb31")&&
      identity(0x8002e2f8u,"b2e3b6ab733185f3cd60d22f271b9e8e436192b2ffcae383791f32294027d659")&&
      identity(0x8002e384u,"72f1294a78ea966ccc09f885491c6a96a2aefa5d18ab18aa74c50f8e51806980")&&
      identity(0x8002e414u,"a8d8a274a212519940d3990e93a94f5ede691bdc20b76b997a16f0e2825b55a2")&&
      identity(0x8002e498u,"16791e99c2df3e98922e23aaa3e871e2fc1082f01aedac536c59bff4a1cd959e")&&
      identity(0x8002e514u,"b7c041b3f68d26d8e813276027fb5c79883a34fb3f52441257119d5ed1dd8771")&&
      identity(0x8002e58cu,"2e0ef505ccde9151a210ed505a5ef2c8dbae5862fae074c5c579dae3d141f804")&&
      identity(0x8002e608u,"29d7e1ba8de669ac17d038eceec57563d3e483fa51e3b836457557b98db3c0a4")&&
      identity(0x8002e684u,"17167a297a49c6aded16d76f58c2fe3376b8938eeceeba1beb7e38c05e7d92f2");
}
/* Original collision updates the vertical base and switches state49 to
 * landing before the actor's state49 90-unit travel dispatcher runs.
 * Non-forward fall states still use their original pre-landing drift. */
static inline int native_forward_landing_identity(void) {
    return identity(0x80033c1cu,"0d800b272c4df79ecd9532d977ee845fbe7e14d3182f75b14f0c084035b4336d")&&
      identity(0x80033c84u,"06e08aa25b53d9fa8a061ae19423f7ccbbd3c154ffa9d855ef118ac4e5a56479")&&
      identity(0x80033ca4u,"2b278301f9eded802182f393662b653d3c1096899ff29d1a128b77fc7fd79580")&&
      identity(0x8002e0c8u,"7851e20d391391264bdddda512ef691f939268f0f2ce98e91e30f6a7ef013066")&&
      identity(0x8002e154u,"b35b97a5dc1c855efc35cb0f3f5cd55ce779779a44baed412eed82bf9bc4f6e5");
}
static inline int fall_motion_applies(int original_forward_order,int falling,int landing) {
    return falling||(landing&&!original_forward_order);
}
/* Native idle state0 may randomly select idle variants2/3/35, with
 * variant54 for the original special condition. No input is injected. */
static inline int native_idle_variant(uint32_t state) {
    return state==0u||state==2u||state==3u||state==35u||state==54u;
}
static inline int native_idle_variants_identity(void) {
    return identity(0x8002ccf0u,"acbf88ec44c27e4be4378ccd5e9b4182c0851f0214ce2bc83366d74a08cab7d3")&&
      identity(0x8002cd2cu,"c726c097784f4de5666e5bda850cf49533f8be663c292c0c775f844eb453c350")&&
      identity(0x8002cd64u,"555ca4ee8bcabff067d15da5e524cc5574c0fba431be90b61fed728cc7186a18");
}
/* Original collision routine starts a ground drop when previous base minus
 * actual floor is strictly below -128, sets fall counter 1 and state 33.
 * The private walking clip uses a narrower adapted entry gate; do not
 * re-run P1's original global collision body or share its fall fields. */
static int native_ledge_ready(void) {
    return identity(0x80033a60u,ledge_threshold_sha)&&identity(0x80033a94u,ledge_entry_sha)&&
           identity(0x80033adcu,ledge_drift_sha)&&identity(0x80033f04u,ledge_state_sha)&&
           frame_valid(frame_for(P2_FALL_LEDGE,0u,NULL),NULL);
}
/* Reviewed original state class0 ground-drop threshold and first +5
 * vertical step, only for neutral standing support loss. Do not treat
 * the discarded old platform floor as a safe landing or add a carry. */
static inline int platform_drop_start(uint32_t state,int32_t support,int32_t floor,int32_t *base) {
    if(state!=P2_IDLE_STATE||!base||(int64_t)floor-support<=P2_STEP_GUARD||support>INT32_MAX-5)return 0;
    *base=support+5;return 1;
}
/* Original class2 (walking state8) uses the later strict -256
 * support-loss branch, distinct from class0's -128 idle drop. */
static inline int native_walk_drop_identity(void) {
    return identity(0x80033f2cu,"ec1d2c219a501c162bcdb0cb40d3b71e7b91089b8644a46a402b6dab140db8f5")&&
      identity(0x80033f48u,"a84dd084524063656be60e6173c65e1184037c1e3966e715e0340dd06885247e")&&
      identity(0x80033f64u,"0511b55f5e4c2862a95cd1e524bc8a3873ab55c2e7022c718bb83a9c9c6e42e7")&&
      identity(0x80033fa8u,"1556f48bca71c3de512a24d6e03ba89cc78302d1f47f9341f8ba781894f6e197")&&
      identity(0x80033fd0u,"561fa0ec985df750625367bef629acbf78be5561f9aeb519c29f4e754a12ef90")&&
      identity(0x80034004u,"8a8660ccb9e63bc957da2a9df569971d18a4896631b832d421243471417543a1");
}
static inline int platform_walk_drop_start(uint32_t state,unsigned action_class,int32_t support,int32_t floor,int32_t *base) {
    if(state!=P2_DIRECTION_STATE||action_class!=2u||!base||(int64_t)floor-support<=256||support>INT32_MAX-5)return 0;
    *base=support+5;return 1;
}
static int is_fall(uint32_t state) {return state==P2_FALL_STAND||state==P2_FALL_FORWARD||state==P2_FALL_LEDGE;}
static int is_jump(uint32_t state) {return state==P2_JUMP_STAND||state==P2_JUMP_FORWARD;}
static int is_air(uint32_t state) {return is_jump(state)||is_fall(state);}
static int is_land(uint32_t state) {return state==P2_LAND_STAND||state==P2_LAND_FORWARD||state==P2_LAND_MOVING;}
static uint32_t landing_state(uint32_t fall,int directional,uint32_t dir_angle,uint32_t heading) {
    return fall==P2_FALL_STAND?P2_LAND_STAND:fall==P2_FALL_LEDGE?P2_LAND_FORWARD:((directional&&dir_angle==heading)?P2_LAND_MOVING:P2_LAND_FORWARD);
}
/* Original state 14 applies 11 frames then shifts world base -638 into
 * state 48. State 1 advances nine frames then shifts -410 into state 49.
 * The reviewed collision fall update increments its counter, adds
 * 5*counter^2 to the preceding world base and clamps on crossing floor.
 * Reuse those rules for the private actor, without writing P1's GP fields. */
typedef struct {uint32_t state,index,angle,fall_steps;int32_t base;} ActionStep;
static ActionStep action_step(uint32_t old,uint32_t next,uint32_t heading,uint32_t dir_angle,
        int directional,uint32_t pressed,int actions,int32_t base,int32_t floor,uint32_t fall_steps) {
    ActionStep a={directional?P2_DIRECTION_STATE:P2_IDLE_STATE,0,directional?dir_angle:heading,0,floor};
    if(actions&&action_clip_length(old)) {
        const unsigned n=action_clip_length(old);
        a.state=old;a.index=next;a.angle=heading;a.base=base;a.fall_steps=fall_steps;
        if(old==P2_JUMP_STAND&&next>=11u) {
            a.state=P2_FALL_STAND;a.index=0;a.base=base-638;a.fall_steps=1;return a;
        }
        if(old==P2_JUMP_FORWARD&&next>=9u) {
            a.state=P2_FALL_FORWARD;a.index=0;a.base=base-410;a.fall_steps=1;return a;
        }
        if(is_fall(old)) {
            if(fall_steps<64u)++a.fall_steps;
            const int64_t after=(int64_t)base+5*(int64_t)a.fall_steps*a.fall_steps;
            if(after>floor||fall_steps>=64u) {
                a.state=landing_state(old,directional,dir_angle,heading);
                a.index=1;a.base=floor;a.fall_steps=0;return a;
            }
            a.base=(int32_t)after;if(a.index>=n)a.index=n-1;return a;
        }
        if(next<n) {
            /* Native standing/directional takeoff and attack own the pose
             * until completion; later mid-air steering/attack needs its
             * own original world collision and damage qualification. */
            a.base=is_jump(old)?base:floor;a.fall_steps=0;return a;
        }
        a=(ActionStep){directional?P2_DIRECTION_STATE:P2_IDLE_STATE,0,directional?dir_angle:heading,0,floor};
    }
    if(actions&&(pressed&0x80u))a.state=directional?P2_ATTACK_MOVING:P2_ATTACK_STAND;
    else if(actions&&(pressed&0x40u))a.state=directional?P2_JUMP_FORWARD:P2_JUMP_STAND;
    else if(a.state==old&&!action_clip_length(old))a.index=next;
    return a;
}
/* Independent native body/action pass. Accumulated distance from spawn
 * is no longer limited. Each movement still requires native terrain and
 * the conservative slope/height/projection safety gates. Full original
 * obstacle solver, slopes and independent camera remain future work. */
#ifdef BTJ_COOP_TEST_PLATFORM_SUPPORT_ONLY
static int platform_support_floor(uint32_t s,uint32_t tick,uint32_t x,uint32_t z,uint32_t *y);
static void platform_support_begin(CPUState *cpu,uint32_t tick);
static void platform_support_end(CPUState *cpu,uint32_t tick);
#ifdef BTJ_COOP_TEST_PLATFORM_MODE5_ONLY
static void platform_effect_consumer_observe(uint32_t tick);
#endif
#endif
static int p2_ground_query(CPUState *cpu,uint32_t x,uint32_t z,uint32_t *y) {
#ifdef BTJ_COOP_TEST_PLATFORM_SUPPORT_ONLY
    if(platform_support_floor(private_storage,psx_netplay_sim_tick(),x,z,y))return 1;
#endif
    return native_ground_height(cpu,x,z,y);
}
static int p2_attribute_query(CPUState *cpu,uint32_t x,uint32_t z,int32_t *a) {
#ifdef BTJ_COOP_TEST_PLATFORM_SUPPORT_ONLY
    uint32_t y=0;if(platform_support_floor(private_storage,psx_netplay_sim_tick(),x,z,&y)){*a=-4096;return 1;}
#endif
    return native_ground_attribute(cpu,x,z,a);
}
/* Native 16-sample displacement mean uses signed arithmetic right
 * shift; the original 15/16 falling drift uses signed truncation. */
static inline int32_t platform_motion_average16(const int32_t v[16]) {
    int64_t sum=0;for(unsigned i=0;i<16u;++i)sum+=v[i];
    return (int32_t)(sum>=0?sum/16:-((-sum+15)/16));
}
static inline int32_t platform_motion_fall_drift(int32_t v) {
    return (int32_t)((int64_t)v*15/16);
}
static inline int p2_history_identity(void) {
    return identity(0x800226bcu,"7899d12bfbc8343307090400614ffaf941fb9dc69e717a0f52d31dcb5415f22a")&&
      identity(0x80022734u,"c7cfb36a857ba331947344382881bb84be9519838a1cf817d834704a1da04da0")&&
      identity(0x800227a8u,"0c5e4532e0fdaf68ee1b8d5050f74b229f470902c715f1e09fede89156e340f0")&&
      identity(0x80033c24u,"a7452e013c96cc4fc737a67cefafcb26a19fb01e4ddc10dddae0fe3eb8f395f2")&&
      identity(0x80033c54u,"8a8660ccb9e63bc957da2a9df569971d18a4896631b832d421243471417543a1");
}
#ifdef BTJ_COOP_TEST_PLATFORM_JUMP_ONLY
static void p2_history_reset(uint32_t s,uint32_t x,uint32_t z) {
#ifdef BTJ_COOP_TEST_PLATFORM_WALK_ONLY
    psx_mod_write_word(s+P2_WALK_PLATFORM_FALL,0u);
#endif
    for(unsigned i=0;i<16u*2u;++i)psx_mod_write_word(s+P2_HISTORY_RING+4u*i,0u);
    psx_mod_write_word(s+P2_HISTORY_PREV_X,x);psx_mod_write_word(s+P2_HISTORY_PREV_Z,z);
    psx_mod_write_word(s+P2_HISTORY_MEAN_X,0u);psx_mod_write_word(s+P2_HISTORY_MEAN_Z,0u);
    psx_mod_write_word(s+P2_HISTORY_USED_X,0u);psx_mod_write_word(s+P2_HISTORY_USED_Z,0u);
    psx_mod_write_word(s+P2_HISTORY_TICK,UINT32_MAX);psx_mod_write_word(s+P2_HISTORY_VALID,1u);
}
static void p2_history_commit(uint32_t s,uint32_t tick,uint32_t x,uint32_t z) {
    if(!p2_history_identity()) {psx_mod_write_word(s+P2_HISTORY_VALID,0u);return;}
    if(!psx_mod_read_word(s+P2_HISTORY_VALID)){p2_history_reset(s,x,z);return;}
    if(psx_mod_read_word(s+P2_HISTORY_TICK)==tick)return;
    const int64_t dx=(int64_t)(int32_t)x-(int32_t)psx_mod_read_word(s+P2_HISTORY_PREV_X),
                  dz=(int64_t)(int32_t)z-(int32_t)psx_mod_read_word(s+P2_HISTORY_PREV_Z);
    /* Native ordinary root steps are bounded; reset diagnostic teleports
     * rather than letting an artificial displacement enter the ring. */
    if(dx< -4096||dx>4096||dz< -4096||dz>4096){p2_history_reset(s,x,z);return;}
    const unsigned slot=psx_mod_read_word(GP+0x2e8u)&15u;
    psx_mod_write_word(s+P2_HISTORY_RING+8u*slot,(uint32_t)dx);
    psx_mod_write_word(s+P2_HISTORY_RING+8u*slot+4u,(uint32_t)dz);
    int32_t vx[16],vz[16];for(unsigned i=0;i<16u;++i){
        vx[i]=(int32_t)psx_mod_read_word(s+P2_HISTORY_RING+8u*i);vz[i]=(int32_t)psx_mod_read_word(s+P2_HISTORY_RING+8u*i+4u);}
    psx_mod_write_word(s+P2_HISTORY_MEAN_X,(uint32_t)platform_motion_average16(vx));
    psx_mod_write_word(s+P2_HISTORY_MEAN_Z,(uint32_t)platform_motion_average16(vz));
    psx_mod_write_word(s+P2_HISTORY_PREV_X,x);psx_mod_write_word(s+P2_HISTORY_PREV_Z,z);
    psx_mod_write_word(s+P2_HISTORY_TICK,tick);
}
#endif
static void respawn_p2(CPUState *cpu,uint32_t tick);
static void cache_p1_checkpoint(CPUState *cpu);
#if defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_REGION_ONLY)
static void fixture_region_observe(CPUState *cpu,uint32_t tick,uint32_t x,uint32_t z,uint32_t state,int ground,int32_t attribute,unsigned reject);
#endif
#if defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_LEDGE_ONLY)
static void fixture_ledge_observe(CPUState *cpu,uint32_t tick,uint32_t x,uint32_t z,uint32_t state, int ground,int32_t attribute,unsigned reject,unsigned rollback,uint32_t mask);
#endif
#if defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_AIR_TRAVERSAL_ONLY)
static void fixture_air_observe(CPUState *cpu,uint32_t tick,uint32_t x,uint32_t z,uint32_t state,
                                int ground,int32_t attribute,unsigned reject,unsigned rollback,uint32_t mask);
#endif
#if defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_TRAVERSAL_ONLY)
static void fixture_traverse_observe(uint32_t tick,uint32_t x0,uint32_t z0,uint32_t x,uint32_t z,
                                     int ground,int32_t attribute,unsigned reject,uint32_t mask);
#endif
static void online_pose(CPUState *cpu,uint32_t address) {
    if(!private_table||!cpu||cpu->gpr[4]!=P1_TABLE||cpu->gpr[31]!=0x80032e98u||
       !guard(cpu,address,POSE_APPLY,pose_sha,0x80032e80u,pose_update_sha))return;
    const uint32_t s=private_storage,tick=psx_netplay_sim_tick();
    if(psx_mod_read_word(s+P2_TICK)!=tick||psx_mod_read_word(s+P2_POSE_TICK)==tick||
       psx_mod_read_word(s+P2_READY)>1u)return;
    const uint32_t p1=psx_mod_read_word(ROOT_SLOT),p2=psx_mod_read_word(s);
    uint8_t before[BODY_PARTS*NODE_BYTES],after[BODY_PARTS*NODE_BYTES],other[BODY_PARTS*NODE_BYTES];
    uint32_t p1_table[BODY_PARTS];
    if(!ram(p1,NODE_BYTES)||psx_mod_read_word(P1_TABLE)!=p1||
       !body_snapshot(P1_TABLE,0,before)||!body_snapshot(private_table,1,other)) {
        psx_mod_counter_add("btj.ingress.p2_motion_pointer_reject",1);return;
    }
    for(unsigned i=0;i<BODY_PARTS;++i)p1_table[i]=psx_mod_read_word(P1_TABLE+i*4u);
    const uint32_t ready=psx_mod_read_word(s+P2_READY);
    const uint32_t step=psx_mod_read_word(GP+0x804u);
    /* No change to pose, direction or root when the original game is paused. */
    if(step!=1u)return;
    if(ready&&psx_mod_read_word(s+P2_PICKUP_INIT)==1u) {
        cache_p1_checkpoint(cpu);
        respawn_p2(cpu,tick);
    }
    const int dead=psx_mod_read_word(s+P2_PICKUP_INIT)==1u&&!psx_mod_read_word(s+P2_HEALTH);
    const uint32_t mask=dead?0u:psx_mod_read_word(s+P2_NATIVE_HELD);
    const uint32_t oldstate=psx_mod_read_word(s+P2_POSE_STATE);
    const uint32_t heading=ready?psx_mod_read_word(s+P2_HEADING):psx_mod_read_word(GP+0x284)&0xfffu;
    uint32_t dir_angle=heading;
    const int directional=native_heading(mask,actor_camera_yaw(s,tick),&dir_angle);
    const int actions=!dead&&ready&&psx_mod_read_word(s+P2_GROUND_VALID)&&native_actions_ready();
    /* The older conservative traversal samples prospective ground.
     * In the qualified departure experiment, original state49's native
     * collision-before-dispatch ordering uses current ground instead. */
    uint32_t fall_x=psx_mod_read_word(p2+0x18u),fall_z=psx_mod_read_word(p2+0x20u),candidate_floor=psx_mod_read_word(s+P2_GROUND_Y);
    int fall_step_valid=0;
#ifdef BTJ_COOP_TEST_PLATFORM_DEPART_ONLY
    uint32_t current_fall_floor=candidate_floor;
    const int original_forward_order=actions&&oldstate==P2_FALL_FORWARD&&native_forward_landing_identity()&&
      p2_ground_query(cpu,fall_x,fall_z,&current_fall_floor);
#else
    const int original_forward_order=0;
#endif
#ifdef BTJ_COOP_TEST_PLATFORM_JUMP_ONLY
#ifdef BTJ_COOP_TEST_PLATFORM_WALK_ONLY
    const int platform_ledge_history=oldstate==P2_FALL_LEDGE&&psx_mod_read_word(s+P2_WALK_PLATFORM_FALL)&&
      psx_mod_read_word(s+P2_HISTORY_VALID)&&p2_history_identity()&&native_walk_drop_identity();
    uint32_t current_ledge_floor=candidate_floor;
    const int current_ledge_order=platform_ledge_history&&p2_ground_query(cpu,fall_x,fall_z,&current_ledge_floor);
#else
    const int platform_ledge_history=0;
#endif
    const int stand_travel=(oldstate==P2_FALL_STAND||platform_ledge_history)&&psx_mod_read_word(s+P2_HISTORY_VALID)&&p2_history_identity();
    psx_mod_write_word(s+P2_HISTORY_USED_X,psx_mod_read_word(s+P2_HISTORY_MEAN_X));
    psx_mod_write_word(s+P2_HISTORY_USED_Z,psx_mod_read_word(s+P2_HISTORY_MEAN_Z));
#else
    const int stand_travel=0;
#endif
    const int fall_travel_state=oldstate==P2_FALL_FORWARD||oldstate==P2_FALL_LEDGE||stand_travel;
    if(actions&&fall_travel_state) {
        const uint32_t fx0=fall_x,fz0=fall_z;
        int travel=1;
#ifdef BTJ_COOP_TEST_PLATFORM_JUMP_ONLY
        if(stand_travel) {
            fall_x+=(uint32_t)platform_motion_fall_drift((int32_t)psx_mod_read_word(s+P2_HISTORY_USED_X));
            fall_z+=(uint32_t)platform_motion_fall_drift((int32_t)psx_mod_read_word(s+P2_HISTORY_USED_Z));
        } else
#endif
        if(oldstate==P2_FALL_LEDGE) {
            fall_x+=psx_mod_read_word(s+P2_LEDGE_DX);fall_z+=psx_mod_read_word(s+P2_LEDGE_DZ);
        } else travel=native_fall_travel(cpu,heading,&fall_x,&fall_z);
        if(travel&&!traversal_candidate(fx0,fz0,fall_x,fall_z)&&
           p2_ground_query(cpu,fall_x,fall_z,&candidate_floor))fall_step_valid=1;
        else {fall_x=fx0;fall_z=fz0;candidate_floor=psx_mod_read_word(s+P2_GROUND_Y);}
#ifdef BTJ_COOP_TEST_PLATFORM_DEPART_ONLY
        if(original_forward_order)candidate_floor=current_fall_floor;
#endif
#ifdef BTJ_COOP_TEST_PLATFORM_WALK_ONLY
        if(current_ledge_order)candidate_floor=current_ledge_floor;
#endif
    }
    ActionStep act=action_step(oldstate,ready?psx_mod_read_word(s+P2_POSE_FRAME):0,
          heading,dir_angle,directional,psx_mod_read_word(s+P2_NATIVE_PRESSED),actions,
          (int32_t)psx_mod_read_word(s+P2_VERTICAL_BASE),(int32_t)candidate_floor,
          psx_mod_read_word(s+P2_FALL_STEPS));
#ifdef BTJ_COOP_TEST_PLATFORM_SUPPORT_ONLY
    int platform_drop=0;
    if(actions&&oldstate==P2_IDLE_STATE&&!directional&&!(mask&0xc0u)&&
       psx_mod_read_word(s+P2_PLATFORM_SNAPSHOT_TICK)==tick&&
       psx_mod_read_word(s+P2_PLATFORM_PREV_ID)&&
       psx_mod_read_word(s+P2_PLATFORM_PREV_TICK)==tick&&psx_mod_read_word(s+P2_PLATFORM_DROP_TICK)==tick&&
       !psx_mod_read_word(s+P2_PLATFORM_SUPPORT_ID)&&psx_mod_read_byte(0x800739bcu)==0u&&native_ledge_ready()) {
        uint32_t actual_floor=0;
        const int32_t prior=(int32_t)psx_mod_read_word(s+P2_PLATFORM_PREV_Y);
        int32_t start=0;
        if((int32_t)psx_mod_read_word(s+P2_VERTICAL_BASE)==prior&&
           native_ground_height(cpu,fall_x,fall_z,&actual_floor)&&
           platform_drop_start(oldstate,prior,(int32_t)actual_floor,&start)) {
            act=(ActionStep){P2_FALL_LEDGE,0u,heading,1u,start};platform_drop=1;
            psx_mod_write_word(s+P2_LEDGE_DX,0u);psx_mod_write_word(s+P2_LEDGE_DZ,0u);
            psx_mod_write_word(s+P2_AIR_SAFE_VALID,0u);
        }
    }
#ifdef BTJ_COOP_TEST_PLATFORM_WALK_ONLY
    if(actions&&oldstate==P2_DIRECTION_STATE&&!(mask&0xc0u)&&
       psx_mod_read_word(s+P2_PLATFORM_SNAPSHOT_TICK)==tick&&
       psx_mod_read_word(s+P2_PLATFORM_PREV_ID)&&
       psx_mod_read_word(s+P2_PLATFORM_PREV_TICK)==tick&&psx_mod_read_word(s+P2_PLATFORM_DROP_TICK)==tick&&
       !psx_mod_read_word(s+P2_PLATFORM_SUPPORT_ID)&&native_ledge_ready()&&native_walk_drop_identity()&&
       psx_mod_read_word(s+P2_HISTORY_VALID)&&p2_history_identity()) {
        uint32_t actual_floor=0;
        const int32_t prior=(int32_t)psx_mod_read_word(s+P2_PLATFORM_PREV_Y);
        int32_t start=0;
        if((int32_t)psx_mod_read_word(s+P2_VERTICAL_BASE)==prior&&
           native_ground_height(cpu,fall_x,fall_z,&actual_floor)&&
           platform_walk_drop_start(oldstate,psx_mod_read_byte(0x800739bcu+oldstate),prior,(int32_t)actual_floor,&start)) {
            act=(ActionStep){P2_FALL_LEDGE,0u,heading,1u,start};platform_drop=1;
            psx_mod_write_word(s+P2_WALK_PLATFORM_FALL,1u);
            psx_mod_write_word(s+P2_AIR_SAFE_VALID,0u);
            fprintf(stderr,"BTJ_P2_WALK_DROP tick=%u prior=%d floor=%d mean=%d/%d\n",tick,prior,(int32_t)actual_floor,
              (int32_t)psx_mod_read_word(s+P2_HISTORY_USED_X),(int32_t)psx_mod_read_word(s+P2_HISTORY_USED_Z));
        }
    }
#endif
#endif
    uint32_t state=act.state;const uint32_t angle=act.angle,index=act.index;
    const int landing_from_air=is_fall(oldstate)&&is_land(state);
    uint32_t length=0,frame=frame_for(state,index,&length);
    if(!frame||!frame_valid(frame,NULL)) {
        psx_mod_counter_add("btj.ingress.p2_motion_frame_reject",1);
        if(trace() && !ready) fprintf(stderr,"BTJ_P2_MOTION_REJECT state=%u index=%u frame=%08x\n",(unsigned)state,(unsigned)index,frame);
        return;
    }
    if(!ready) {
        const uint32_t x=psx_mod_read_word(p1+0x18),z=psx_mod_read_word(p1+0x20);
        psx_mod_write_word(p2+0x18,x);psx_mod_write_word(p2+0x1c,psx_mod_read_word(p1+0x1c));
        psx_mod_write_word(p2+0x20,z);psx_mod_write_word(s+P2_SPAWN_X,x);psx_mod_write_word(s+P2_SPAWN_Z,z);
        psx_mod_write_word(s+P2_READY,1);
    }
    const uint32_t x0=psx_mod_read_word(p2+0x18),z0=psx_mod_read_word(p2+0x20);
    if(is_jump(state)&&!is_air(oldstate)) {
        int32_t at=0;uint32_t y=0;
        psx_mod_write_word(s+P2_AIR_SAFE_VALID,0u);
        if(p2_ground_query(cpu,x0,z0,&y)&&p2_attribute_query(cpu,x0,z0,&at)&&at<P2_SURFACE_NORMAL_LIMIT) {
            psx_mod_write_word(s+P2_AIR_SAFE_X,x0);psx_mod_write_word(s+P2_AIR_SAFE_Z,z0);
            psx_mod_write_word(s+P2_AIR_SAFE_Y,y);psx_mod_write_word(s+P2_AIR_SAFE_VALID,1u);
        }
    }
    if(fall_travel_state&&fall_step_valid&&fall_motion_applies(original_forward_order,is_fall(state),landing_from_air)) {
        psx_mod_write_word(p2+0x18,fall_x);psx_mod_write_word(p2+0x20,fall_z);
    } else if(state==P2_FALL_FORWARD&&oldstate!=P2_FALL_FORWARD) {
        uint32_t x=x0,z=z0;
        if(!native_fall_travel(cpu,angle,&x,&z))return;
        psx_mod_write_word(p2+0x18,x);psx_mod_write_word(p2+0x20,z);
    }
#ifdef BTJ_COOP_TEST_PLATFORM_WALK_ONLY
    if(platform_drop&&psx_mod_read_word(s+P2_WALK_PLATFORM_FALL)) {
        const uint32_t sx=x0+(uint32_t)platform_motion_fall_drift((int32_t)psx_mod_read_word(s+P2_HISTORY_USED_X)),
                       sz=z0+(uint32_t)platform_motion_fall_drift((int32_t)psx_mod_read_word(s+P2_HISTORY_USED_Z));
        uint32_t yy=0;
        if(!traversal_candidate(x0,z0,sx,sz)&&native_ground_height(cpu,sx,sz,&yy)) {
            psx_mod_write_word(p2+0x18u,sx);psx_mod_write_word(p2+0x20u,sz);
        }
    }
#endif
#ifdef BTJ_COOP_TEST_PLATFORM_DEPART_ONLY
    if(actions&&oldstate==P2_JUMP_FORWARD&&state==P2_JUMP_FORWARD&&directional&&native_forward_steer_identity()) {
        uint32_t sx=psx_mod_read_word(p2+0x18u),sz=psx_mod_read_word(p2+0x20u);
        if(native_motion_vector(cpu,dir_angle,16,&sx,&sz)) {
            psx_mod_write_word(p2+0x18u,sx);psx_mod_write_word(p2+0x20u,sz);
            if(trace())fprintf(stderr,"BTJ_P2_AIR_STEER tick=%u angle=%u speed=16\n",tick,dir_angle);
        }
    }
#endif
    if(trace()) {
        const uint32_t p1state=psx_mod_read_word(GP+0x1d0u);
        if(action_clip_length(p1state))
            fprintf(stderr,"BTJ_P1_ACTION tick=%u state=%u frame=%u base=%08x fall=%u x=%08x z=%08x\n",
             (unsigned)tick,(unsigned)p1state,(unsigned)psx_mod_read_word(GP+0x1ccu),
             psx_mod_read_word(GP+0x290u),(unsigned)psx_mod_read_word(GP+0x2b8u),
             psx_mod_read_word(p1+0x18u),psx_mod_read_word(p1+0x20u));
    }
    int charged=0;
    /* Same explicit-table original native call, private root motion.
     * The original P1 pose call follows normally when this hook returns. */
    const uint32_t anim_y=psx_mod_call_guest_uncharged(cpu,POSE_APPLY,cpu->gpr[31],
                            private_table,frame,angle,0,200000u,&charged);
    uint32_t x=psx_mod_read_word(p2+0x18),z=psx_mod_read_word(p2+0x20);
    const int proposed=x!=x0||z!=z0;
    unsigned reject=proposed?traversal_candidate(x0,z0,x,z):0u,rollback=0u;
    int ledge_entry=0;
    uint32_t floor_y=0;int32_t attribute=INT32_MAX;
    int ground=0;
    if(!reject) {
        ground=p2_ground_query(cpu,x,z,&floor_y);
        if(proposed||is_air(state)||landing_from_air) {
            if(!ground)reject=P2_MOVE_REJECT_GROUND;
            else if(!p2_attribute_query(cpu,x,z,&attribute))reject=P2_MOVE_REJECT_ATTRIBUTE;
            else if(is_air(state)) {
                /* Up is negative Y. Never admit a takeoff/fall step
                 * through terrain above the independent airborne base.
                 * Steep triangles are traversable only above them. */
                if((int64_t)act.base>(int32_t)floor_y)reject=P2_MOVE_REJECT_AIR_WALL;
            } else if(landing_from_air) {
                if(attribute>=P2_SURFACE_NORMAL_LIMIT)reject=P2_MOVE_REJECT_LANDING;
                else if((int64_t)act.base-(int32_t)floor_y>P2_STEP_GUARD||
                        (int64_t)(int32_t)floor_y-act.base>P2_STEP_GUARD)reject=P2_MOVE_REJECT_LANDING;
            } else {
                const int64_t delta=(int64_t)(int32_t)floor_y-(int32_t)psx_mod_read_word(s+P2_GROUND_Y);
#ifdef BTJ_COOP_TEST_PLATFORM_WALK_ONLY
                uint32_t old_support_y=0,new_support_y=0;
                if(actions&&state==P2_DIRECTION_STATE&&!is_air(oldstate)&&delta>P2_STEP_GUARD&&native_walk_drop_identity()&&
                   platform_support_floor(s,tick,x0,z0,&old_support_y)&&
                   !platform_support_floor(s,tick,x,z,&new_support_y)) {
                    floor_y=old_support_y;
                    if(trace())fprintf(stderr,"BTJ_P2_WALK_EDGE tick=%u from=%d/%d to=%d/%d retained=%d\n",
                      tick,(int32_t)x0,(int32_t)z0,(int32_t)x,(int32_t)z,(int32_t)floor_y);
                } else
#endif
                if(actions&&state==P2_DIRECTION_STATE&&!is_air(oldstate)&&delta>P2_STEP_GUARD&&native_ledge_ready()) {
                    uint32_t safe_y=0;int32_t safe_attr=0;
                    if(p2_ground_query(cpu,x0,z0,&safe_y)&&safe_y==psx_mod_read_word(s+P2_GROUND_Y)&&
                       p2_attribute_query(cpu,x0,z0,&safe_attr)&&safe_attr<P2_SURFACE_NORMAL_LIMIT) {
                        /* The native ledge drift is 15/16 of its horizontal
                         * motion vector. Capture our actual independent native
                         * pose delta, not the original P1 global vector. */
                        int32_t dx=(int32_t)((int64_t)(int32_t)x-(int32_t)x0);
                        int32_t dz=(int32_t)((int64_t)(int32_t)z-(int32_t)z0);
                        psx_mod_write_word(s+P2_LEDGE_DX,(uint32_t)(dx*15/16));
                        psx_mod_write_word(s+P2_LEDGE_DZ,(uint32_t)(dz*15/16));
                        psx_mod_write_word(s+P2_AIR_SAFE_X,x0);psx_mod_write_word(s+P2_AIR_SAFE_Z,z0);
                        psx_mod_write_word(s+P2_AIR_SAFE_Y,safe_y);psx_mod_write_word(s+P2_AIR_SAFE_VALID,1u);
                        state=P2_FALL_LEDGE;act.base=(int32_t)safe_y+5;act.fall_steps=1;ledge_entry=1;
                    } else reject=P2_MOVE_REJECT_HEIGHT;
                } else if(ready&&psx_mod_read_word(s+P2_GROUND_VALID)&&(delta>P2_STEP_GUARD||delta<-P2_STEP_GUARD))
                    reject=P2_MOVE_REJECT_HEIGHT;
                else if(attribute>=P2_SURFACE_NORMAL_LIMIT)reject=P2_MOVE_REJECT_SLOPE;
            }
        }
    }
    if(reject&&proposed) {
        x=x0;z=z0;psx_mod_write_word(p2+0x18,x);psx_mod_write_word(p2+0x20,z);
        ground=p2_ground_query(cpu,x,z,&floor_y);
        if((is_air(state)||landing_from_air)&&ground&&!p2_attribute_query(cpu,x,z,&attribute))attribute=INT32_MAX;
    }
    /* A missed prospective sample or a second animation translation may
     * move the actual collision surface. Clamp at the actual floor,
     * not the stale preceding one, without running a second native pose. */
    int late_land=is_fall(state)&&ground&&(int64_t)act.base>(int32_t)floor_y;
    if(landing_from_air||late_land) {
        if(!ground||attribute>=P2_SURFACE_NORMAL_LIMIT||reject==P2_MOVE_REJECT_LANDING) {
            const uint32_t sx=psx_mod_read_word(s+P2_AIR_SAFE_X),sz=psx_mod_read_word(s+P2_AIR_SAFE_Z);
            uint32_t sy=0;int32_t sa=0;
            if(psx_mod_read_word(s+P2_AIR_SAFE_VALID)!=1u||!p2_ground_query(cpu,sx,sz,&sy)||
               sy!=psx_mod_read_word(s+P2_AIR_SAFE_Y)||!p2_attribute_query(cpu,sx,sz,&sa)||sa>=P2_SURFACE_NORMAL_LIMIT) {
                /* Do not invent a safe landing or a native death. */
                psx_mod_write_word(p2+0x18,x0);psx_mod_write_word(p2+0x20,z0);
                psx_mod_write_word(s+P2_READY,2u);
                if(trace())fprintf(stderr,"BTJ_P2_AIR_REJECT tick=%u invalid takeoff fallback\n",tick);
                return;
            }
            x=sx;z=sz;floor_y=sy;attribute=sa;ground=1;rollback=1;
            psx_mod_write_word(p2+0x18,x);psx_mod_write_word(p2+0x20,z);
            if(trace())fprintf(stderr,"BTJ_P2_AIR_ROLLBACK tick=%u x=%d z=%d floor=%d\n",tick,(int32_t)x,(int32_t)z,(int32_t)floor_y);
        }
        if(late_land)state=landing_state(state,directional,dir_angle,heading);
        act.base=(int32_t)floor_y;act.fall_steps=0u;
        psx_mod_write_word(s+P2_AIR_SAFE_VALID,0u);
        psx_mod_write_word(s+P2_LEDGE_DX,0u);psx_mod_write_word(s+P2_LEDGE_DZ,0u);
    }
    const int limited=reject!=0u;
    const int intact=psx_mod_read_word(ROOT_SLOT)==p1&&body_table_same(p1_table,P1_TABLE)&&
        body_snapshot(P1_TABLE,0,after)&&!memcmp(before,after,sizeof before)&&
        body_snapshot(private_table,1,other);
    if(!intact) {
        psx_mod_write_word(s+P2_READY,2);psx_mod_counter_add("btj.ingress.p2_motion_isolation_reject",1);
        if(trace())fprintf(stderr,"BTJ_P2_MOTION_REJECT isolation tick=%u\n",(unsigned)tick);
        return;
    }
    psx_mod_write_word(s+P2_GROUND_SAMPLE_OK,(uint32_t)ground);
    if(ground) {
        psx_mod_write_word(s+P2_GROUND_VALID,1u);
        psx_mod_write_word(s+P2_GROUND_Y,floor_y);
        psx_mod_write_word(s+P2_ANIM_Y,anim_y);
        const uint32_t base=is_air(state)?(uint32_t)act.base:floor_y;
        psx_mod_write_word(s+P2_VERTICAL_BASE,base);
        psx_mod_write_word(s+P2_FALL_STEPS,act.fall_steps);
        psx_mod_write_word(p2+0x1cu,base+anim_y);
        psx_mod_counter_add("btj.ingress.p2_native_ground",1);
    } else {
        psx_mod_counter_add("btj.ingress.p2_ground_unavailable",1);
    }
    if(trace()&&(!ready||x!=x0||z!=z0))
        fprintf(stderr,"BTJ_P2_GROUND tick=%u valid=%d floor=%08x anim=%08x p1floor=%08x\n",
                  (unsigned)tick,ground,floor_y,anim_y,psx_mod_read_word(GP+0x290u));
    psx_mod_write_word(s+P2_POSE_STATE,state);
    psx_mod_write_word(s+P2_POSE_FRAME,(late_land||ledge_entry)?0u:action_clip_length(state)?index+step:(index+step)%length);
    if(action_clip_length(state)) {
        psx_mod_counter_add("btj.ingress.p2_native_action_pose",1);
        if(trace())fprintf(stderr,"BTJ_P2_ACTION tick=%u state=%u frame=%u floor=%08x base=%08x anim=%08x fall=%u x=%08x z=%08x valid=%d\n",
           (unsigned)tick,(unsigned)state,(unsigned)index,floor_y,psx_mod_read_word(s+P2_VERTICAL_BASE),anim_y,
           (unsigned)act.fall_steps,x,z,ground);
    }
    psx_mod_write_word(s+P2_HEADING,angle);
    psx_mod_write_word(s+P2_POSE_TICK,tick);
#ifdef BTJ_COOP_TEST_PLATFORM_JUMP_ONLY
    if(!dead)p2_history_commit(s,tick,x,z);
#endif
    if(ground&&!dead) {
        p2_camera_target_update(s,tick,x,z);
        p2_view_update(cpu,s,tick,x,z,psx_mod_read_word(p2+0x1cu));
    }
    psx_mod_counter_add("btj.ingress.p2_native_motion_pose",1);
    const int moved=x!=x0||z!=z0;
    if(moved)psx_mod_counter_add("btj.ingress.p2_native_root_motion",1);
    if(trace()&&proposed)fprintf(stderr,"BTJ_P2_TRAVERSE tick=%u from=%d/%d to=%d/%d floor=%d attr=%d reject=%u native=%04x\n",
       tick,(int32_t)x0,(int32_t)z0,(int32_t)x,(int32_t)z,(int32_t)floor_y,attribute,reject,mask);
#ifdef BTJ_COOP_TEST_PLATFORM_SUPPORT_ONLY
    if(trace()&&platform_drop)fprintf(stderr,"BTJ_P2_PLATFORM_DROP tick=%u id=%u from=%d base=%d floor=%d state=%u fall=%u attr=%d reject=%u\n",
       tick,psx_mod_read_word(s+P2_PLATFORM_PREV_ID)-1u,(int32_t)psx_mod_read_word(s+P2_PLATFORM_PREV_Y),act.base,(int32_t)floor_y,state,act.fall_steps,attribute,reject);
#endif
    if(trace()&&ledge_entry)fprintf(stderr,"BTJ_P2_LEDGE_ENTRY tick=%u x=%d z=%d base=%d floor=%d dx=%d dz=%d\n",tick,(int32_t)x,(int32_t)z,act.base,(int32_t)floor_y,
          (int32_t)psx_mod_read_word(s+P2_LEDGE_DX),(int32_t)psx_mod_read_word(s+P2_LEDGE_DZ));
    if(trace()&&(is_air(state)||landing_from_air||late_land))
        fprintf(stderr,"BTJ_P2_AIR_SURFACE tick=%u state=%u x=%d z=%d base=%d floor=%d attr=%d reject=%u rollback=%u\n",
             tick,state,(int32_t)x,(int32_t)z,(int32_t)act.base,(int32_t)floor_y,attribute,reject,rollback);
#if defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_REGION_ONLY)
    fixture_region_observe(cpu,tick,x,z,state,ground,attribute,reject);
#endif
#if defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_LEDGE_ONLY)
    fixture_ledge_observe(cpu,tick,x,z,state,ground,attribute,reject,rollback,mask);
#endif
#if defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_AIR_TRAVERSAL_ONLY)
    fixture_air_observe(cpu,tick,x,z,state,ground,attribute,reject,rollback,mask);
#endif
#if defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_TRAVERSAL_ONLY)
    fixture_traverse_observe(tick,x0,z0,x,z,ground,attribute,reject,mask);
#endif
    if(trace()&&(!ready||state!=oldstate||moved))
        fprintf(stderr,"BTJ_P2_NATIVE_POSE tick=%u state=%u frame=%u native=%04x yaw=%03x x=%08x z=%08x moved=%d limited=%d charged=%d\n",
            (unsigned)tick,(unsigned)state,(unsigned)index,(unsigned)mask,(unsigned)angle,x,z,moved,limited,charged);
}

static void pose_entry(CPUState *cpu, uint32_t address) {
#ifdef BTJ_COOP_TEST_NATIVE_CONTEXT_ONLY
    if(native_projection_probe_active)return;
    if(private_storage&&psx_mod_read_word(private_storage+0x1068u))return;
#endif
    if(psx_netplay_active()){online_pose(cpu,address);return;}
    const char *opt=getenv("BTJ_COOP_ALLOCATE_P2");
    if (pose_attempted || !private_table || psx_netplay_active() || !opt || strcmp(opt,"1")) return;
    if(!cpu || cpu->gpr[4]!=P1_TABLE || cpu->gpr[7]!=0u ||
       cpu->gpr[31]!=0x8001f5ecu ||
       !guard(cpu,address,POSE_APPLY,pose_sha,0x8001f5d4u,pose_init_sha)) return;
    const uint32_t frame=cpu->gpr[5];
    if(!ram(frame,8u)) return;
    const uint32_t n=psx_mod_read_word(frame), records=psx_mod_read_word(frame+4u);
    if(!n || n>64u || !ram(records,8u*n)) {
        psx_mod_counter_add("btj.ingress.p2_pose_frame_reject",1); return;
    }
    for(unsigned i=0;i<n;++i) {
        const uint32_t index=(psx_mod_read_word(records+8u*i+4u)>>16)&0x7fffu;
        if(index>=BODY_PARTS) {
            psx_mod_counter_add("btj.ingress.p2_pose_index_reject",1);return;
        }
    }
    uint8_t p1_before[BODY_PARTS*NODE_BYTES],p2_before[BODY_PARTS*NODE_BYTES];
    uint8_t p1_after[BODY_PARTS*NODE_BYTES],p2_after[BODY_PARTS*NODE_BYTES];
    if(psx_mod_read_word(P1_TABLE)!=psx_mod_read_word(ROOT_SLOT) ||
       !body_snapshot(P1_TABLE,0,p1_before)||!body_snapshot(private_table,1,p2_before)) {
        psx_mod_counter_add("btj.ingress.p2_pose_pointer_reject",1);return;
    }
    pose_attempted=1;
    int charged=0;
    (void)psx_mod_call_guest_uncharged(cpu,POSE_APPLY,cpu->gpr[31],
                            private_table,frame,cpu->gpr[6],0,200000u,&charged);
    const int intact=body_snapshot(P1_TABLE,0,p1_after) &&
                     body_snapshot(private_table,1,p2_after) &&
                     !memcmp(p1_before,p1_after,sizeof p1_before);
    const int changed=intact && memcmp(p2_before,p2_after,sizeof p2_before)!=0;
    psx_mod_counter_add(intact?"btj.ingress.p2_pose_isolated":"btj.ingress.p2_pose_reject",1);
    if(changed) psx_mod_counter_add("btj.ingress.p2_pose_changed",1);
    if(trace()) fprintf(stderr,"BTJ_P2_POSE isolated=%d changed=%d records=%u charged=%d\n",
                         intact,changed,(unsigned)n,charged);
}

/* Original body renderer recursively draws one node per private part.
 * Each model's 24-byte polygon records end with 0xffff. The reviewed
 * mesh routine allocates at most one 0x28-byte packet per record.
 * Verify the P2 models are the actual P1 models, not arbitrary pointers.
 * The tree check ensures no recursive cycle/invalid node. */
static int draw_body_budget(uint32_t *max_bytes) {
    uint32_t nodes[BODY_PARTS], parent_count[BODY_PARTS]={0};
    uint16_t children[BODY_PARTS]={0};unsigned faces=0;
    draw_model_reason=0;draw_model_node=0;
    for(unsigned i=0;i<BODY_PARTS;++i)nodes[i]=psx_mod_read_word(private_table+4u*i);
    for(unsigned i=0;i<BODY_PARTS;++i) {
        draw_model_node=i;draw_model_reason=1;
        const uint32_t n=nodes[i],p1=psx_mod_read_word(P1_TABLE+4u*i);
        if(n<private_heap||(n&3u)||n>private_end-NODE_BYTES||!ram(p1,NODE_BYTES)||
           (psx_mod_read_word(n)&0xffffu)!=i||(psx_mod_read_word(p1)&0xffffu)!=i)return 0;
        draw_model_reason=2;
        const uint32_t model=psx_mod_read_word(n+8u);
        if(model!=psx_mod_read_word(p1+8u)||!ram(model,0x14u))return 0;
        draw_model_reason=3;
        const uint32_t list=psx_mod_read_word(model+0x10u);
        if(!ram(list,4u))return 0;
        unsigned j;
        for(j=0;j<=MAX_MODEL_FACES;++j) {
            if(!ram(list+j*24u,4u))return 0;
            const uint32_t type=psx_mod_read_word(list+j*24u)&0xffffu;
            if(type==0xffffu)break;
            /* The reviewed native switch skips unknown types; still count
             * every record against the worst-case packet budget. */
            if(!ram(list+j*24u,24u)||++faces>MAX_BODY_FACES)return 0;
        }
        if(j>MAX_MODEL_FACES)return 0;
        draw_model_reason=4;
        const uint32_t kids=psx_mod_read_word(n+0x38u);
        if(kids<private_heap||(kids&3u)||kids>private_end-4u)return 0;
        for(j=0;j<BODY_PARTS;++j) {
            if(kids+j*4u>private_end-4u)return 0;
            const uint32_t child=psx_mod_read_word(kids+j*4u);
            if(!child)break;
            unsigned k;for(k=0;k<BODY_PARTS;++k)if(nodes[k]==child)break;
            if(k==BODY_PARTS||k==i||(children[i]&(1u<<k))||++parent_count[k]>1u)return 0;
            children[i]|=(uint16_t)(1u<<k);
        }
        if(j==BODY_PARTS)return 0;
    }
    draw_model_reason=5;
    if(parent_count[0])return 0;
    for(unsigned i=1;i<BODY_PARTS;++i)if(parent_count[i]!=1u)return 0;
    uint32_t seen=1u;
    for(unsigned pass=0;pass<BODY_PARTS;++pass)
        for(unsigned i=0;i<BODY_PARTS;++i)if(seen&(1u<<i))seen|=children[i];
    if(seen!=((1u<<BODY_PARTS)-1u))return 0;
    *max_bytes=faces*0x28u;
    draw_model_reason=6;
    if(!faces||*max_bytes>GPU_BLOCK)return 0;
    draw_model_reason=0;return 1;
}
static int inside_gpu(uint32_t addr,uint32_t base,uint32_t used) {
    return !(addr&3u)&&addr>=base&&used>=4u&&addr<=base+used-4u;
}
/* Audit the original ordering-table changes. Every newly linked head must
 * resolve to a packet in this draw's private DMA block, with a bounded chain
 * ending at the old native head. Roll back OT modifications on failure. */
static int validate_gpu_links(uint32_t ot,const uint32_t *old_ot,uint32_t base,
                              uint32_t used,unsigned *linked) {
    unsigned char seen[GPU_BLOCK/32u]={0};unsigned count=0;
    for(unsigned i=0;i<OT_BYTES/4u;++i) {
        const uint32_t now=psx_mod_read_word(ot+i*4u),old=old_ot[i];
        if(now==old)continue;
        if((now&0xff000000u)!=(old&0xff000000u))return 0;
        uint32_t next=now&0xffffffu;
        while(next!=(old&0xffffffu)) {
            const uint32_t a=0x80000000u|next;
            if(!inside_gpu(a,base,used))return 0;
            const unsigned off=(a-base)/4u,byte=off/8u,bit=off%8u;
            if(seen[byte]&(1u<<bit))return 0;
            seen[byte]|=(unsigned char)(1u<<bit);
            const uint32_t tag=psx_mod_read_word(a),words=tag>>24;
            if(words<1u||words>9u||(words+1u)*4u>used-(a-base))return 0;
            next=tag&0xffffffu;if(++count>MAX_BODY_FACES)return 0;
        }
    }
    *linked=count;return 1;
}
#if defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_COMBAT_ONLY)
static void fixture_combat_draw(uint32_t tick);
static void fixture_combat_observe(CPUState *cpu,uint32_t tick);
#endif
#if defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_TRAP_ONLY)
static void fixture_trap_draw(uint32_t tick);
static void fixture_trap_observe(uint32_t tick,unsigned id,const uint32_t corners[4],uint32_t x,uint32_t z);
#ifdef BTJ_COOP_TEST_REMOTE_SWEPT_ONLY
static void fixture_sweep_observe(uint32_t tick,unsigned id,uint32_t a,uint32_t b,uint32_t x,uint32_t y,uint32_t z);
#ifdef BTJ_COOP_TEST_DUAL_MOVING_ONLY
static void fixture_dual_moving_begin(uint32_t tick);
#endif
#endif
#endif
#if defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_FATAL_ONLY)
static void fixture_fatal_draw(uint32_t tick);
static void fixture_fatal_observe(uint32_t tick,unsigned id,unsigned orientation,const uint32_t vertices[5],uint32_t x,uint32_t y,uint32_t z);
#endif
#if defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_REMOTE_ONLY)
static void fixture_remote_draw(uint32_t tick);
static void fixture_remote_observe(CPUState *cpu,uint32_t tick);
#endif
static inline int static_view_mesh_budget(uint32_t model,uint32_t *bytes);
/* Snapshot the actual native descriptor tree, not the global shared model
 * pose after another enemy has overwritten it. Immutable model geometry
 * remains native; validate every pointer and bounded child map first. */
static inline int enemy_view_tree(uint32_t root,EnemyViewPose *out) {
    if(!out)return 0;
    out->reject=1;out->bad_node=0;
    if(!ram(root,NODE_BYTES))return 0;
    unsigned depth[ENEMY_VIEW_NODES]={0};
    out->count=1;out->budget=0;out->nodes[0].addr=root;
    for(unsigned i=0;i<out->count;++i) {
        const uint32_t n=out->nodes[i].addr,m=psx_mod_read_word(n+8u);
        uint32_t budget=0;out->bad_node=i;out->reject=2;
        if(!ram(n,NODE_BYTES)||!ram(m,0x14u)||terrain_s16(m)==14||!static_view_mesh_budget(m,&budget)||
           budget>GPU_BLOCK-out->budget)return 0;
        out->budget+=budget;
        const unsigned verts=(unsigned)terrain_s16(m+2u);
        const uint32_t vertex=psx_mod_read_word(m+8u),kids=psx_mod_read_word(n+0x38u);
        out->reject=3;if(!ram(vertex,verts*8u)||!ram(kids,4u))return 0;
        for(unsigned k=0;k<NODE_BYTES/4u;++k)out->nodes[i].words[k]=psx_mod_read_word(n+4u*k);
        unsigned j=0;
        for(;j<=ENEMY_VIEW_CHILDREN;++j) {
            out->reject=4;if(!ram(kids+4u*j,4u))return 0;
            const uint32_t child=psx_mod_read_word(kids+4u*j);
            if(!child)break;
            if(j==ENEMY_VIEW_CHILDREN||depth[i]>=7u||out->count>=ENEMY_VIEW_NODES||!ram(child,NODE_BYTES))return 0;
            for(unsigned k=0;k<out->count;++k)if(out->nodes[k].addr==child)return 0;
            out->reject=5;const uint32_t anchors=psx_mod_read_word(n+0x3cu),maps=psx_mod_read_word(n+0x44u);
            if(!ram(anchors+4u*j,4u)||!ram(maps+4u*j,4u)||psx_mod_read_word(anchors+4u*j)>=verts)return 0;
            const uint32_t map=psx_mod_read_word(maps+4u*j),cm=psx_mod_read_word(child+8u);
            if(!ram(cm,0x14u))return 0;
            if(map) {
                out->reject=6;const unsigned links=psx_mod_read_word(child+0xcu),cv=(unsigned)terrain_s16(cm+2u);
                if(links>30u||(links&&!ram(map,links*4u)))return 0;
                for(unsigned k=0;k<links;++k) {
                    const int a=terrain_s16(map+4u*k),b=terrain_s16(map+4u*k+2u);
                    if(a<0||(unsigned)a>=verts||b<0||(unsigned)b>=cv||b>=30)return 0;
                }
            }
            depth[out->count]=depth[i]+1u;out->nodes[out->count++].addr=child;
        }
        if(j>ENEMY_VIEW_CHILDREN)return 0;
    }
    out->reject=0;return out->budget!=0;
}
/* Native animation can translate the root before BODY_DRAW. Validate
 * the wrapper's still-unmodified input position against the resident slot
 * and keep the original translated root within a bounded local radius. */
static inline int enemy_wrapped_position(uint32_t base_x,uint32_t base_z,
                                         uint32_t root_x,uint32_t root_z,
                                         uint32_t res_x,uint32_t res_z) {
    const int64_t dx=(int64_t)(int32_t)root_x-(int32_t)base_x,dz=(int64_t)(int32_t)root_z-(int32_t)base_z;
    return base_x==res_x&&base_z==res_z&&dx>=-4096&&dx<=4096&&dz>=-4096&&dz<=4096;
}
#if (defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_VIEW_ONLY)) || defined(BTJ_COOP_NATIVE_INTEGRATED)
static int enemy_view_identity(void) {
    return identity(0x8001bc08u,"0fa2391ac5280edfc0230573447220730cb3117ea9107f3d5bb0060b51d1511a")&&
      identity(0x8001c614u,"4ec5c52943ccc79bc06b222a4acb3ff5f2ebb39705a97b433b39bebe5845617d")&&
      identity(0x8001c698u,"91e22bfdf6e08ee918907eba35a0c1350c453d2a8e03798473af0a9a1f5b0f4a")&&
      identity(0x8001c734u,"c6cccf39336f71022d393c9950016dc6e81973e9c05619e7a3c18514ffe8a33a")&&
      identity(0x8001c770u,"6ac40b59bcc69c91302156d7c70eacc3175969249086c03f7f342b581576a640")&&
      identity(0x80052d50u,"5a53f89b6cbcc78dd7bdc0164d1bf0d120e8337b52b07c67560fd491d8f40fb0")&&
      identity(0x80052ee0u,"14eac151e8c5c06efb23f7559fdd6690c2b48635d3af7eb58cafca5027965c15")&&
      identity(0x80052f80u,"bd0ea80d5f9e1c052150cb3f5606e302e7662baccffb4adeabd324287f3427b0")&&
      identity(BODY_DRAW,draw_sha)&&identity(MESH_DRAW,mesh_sha);
}
static void enemy_view_capture(CPUState *cpu) {
    if(!cpu||!private_storage||!private_table||!psx_netplay_active()||psx_netplay_local_slot()!=1||psx_mod_local_view_scope())return;
    const unsigned r=cpu->gpr[19],j=cpu->gpr[20],index=psx_mod_read_word(GP+0x148u);
    const int diag=trace()&&r==25u&&j==1u&&psx_netplay_sim_tick()%24u<3u;
    if(cpu->gpr[28]!=GP||cpu->gpr[4]!=ENEMY_VIEW_ROOT||cpu->gpr[5]!=DRAW_MATRIX||cpu->gpr[7]!=0u||!enemy_view_identity()) {
        if(diag)fprintf(stderr,"BTJ_ENEMY_VIEW_CALL_REJECT gp=%08x root=%08x matrix=%08x yaw=%u\n",cpu->gpr[28],cpu->gpr[4],cpu->gpr[5],cpu->gpr[7]);return;
    }
    const uint32_t sp=cpu->gpr[29],ot=cpu->gpr[6],output=psx_mod_read_word(ENEMY_CENTER_PTR);
    if(r>=36u||j>=16u||j>=psx_mod_read_byte(ENEMY_COUNT+r)||index>1u||ot!=DRAW_OT_BASE+index*OT_BYTES||
       !ram(sp,32u)||!ram(output,16u)||psx_mod_read_word(sp+16u)!=output||psx_mod_read_word(sp+20u)||psx_mod_read_word(sp+24u)||psx_mod_read_word(sp+28u)) {
        if(diag)fprintf(stderr,"BTJ_ENEMY_VIEW_CONTEXT_REJECT index=%u ot=%08x sp=%08x output=%08x\n",index,ot,sp,output);return;
    }
    const unsigned id=r*16u+j;EnemyViewPose *p=&enemy_view_cache[id];p->count=0;
    const uint16_t flags=(uint16_t)terrain_s16(ENEMY_STATE+2u*id);
    if(psx_mod_read_byte(ENEMY_TYPE+id)!=2u||!(flags&0x8000u)||(flags&255u)>=0x22u)return;
    const uint32_t pos=ENEMY_POS+id*16u,root=ENEMY_VIEW_ROOT;
    const uint32_t x=psx_mod_read_word(pos),y=psx_mod_read_word(pos+4u),z=psx_mod_read_word(pos+8u);
    if(psx_mod_read_word(root+24u)+psx_mod_read_word(0x80073944u)!=x||
       psx_mod_read_word(root+28u)+psx_mod_read_word(0x80073948u)!=y||
       psx_mod_read_word(root+32u)+psx_mod_read_word(0x8007394cu)!=z) {
        if(diag)fprintf(stderr,"BTJ_ENEMY_VIEW_POSITION_REJECT id=%u world=%08x/%08x/%08x local=%08x/%08x/%08x\n",id,x,y,z,psx_mod_read_word(root+24u),psx_mod_read_word(root+28u),psx_mod_read_word(root+32u));return;
    }
    if(!enemy_view_tree(root,p)){p->count=0;if(diag)fprintf(stderr,"BTJ_ENEMY_VIEW_CAPTURE_REJECT tick=%u id=%u reason=%u node=%u model=%08x kids=%08x\n",psx_netplay_sim_tick(),id,p->reject,p->bad_node,psx_mod_read_word(root+8u),psx_mod_read_word(root+0x38u));return;}
    p->tick=psx_netplay_sim_tick();p->generation=generation;p->x=x;p->y=y;p->z=z;p->light=(flags>>8)&15u;
    p->type=2u;p->yaw=0;p->res_x=x;p->res_y=y;p->res_z=z;

}
static int enemy_wrapped_identity(void) {
    return identity(0x8001b7a8u,"6fe06ada242cfe1078845131ac8b77edfe52ec601ded1f1377c3cd47b0079d5f")&&
      identity(0x8001b938u,"fabae4413f7e64f1c71a83a01375fbb47f743d14de30b5ed5dd8ab7ec94d4054")&&
      identity(0x8001cfa8u,"dac8709736cfa069d5acd0de1cbae8a0e75513eeade6ebac152b83ca937d69bb")&&
      identity(0x8001d228u,"966d6ab9a6eed054e9eef83df7fe9ad313f29c27c0ae82a6c0157dd8373e6a51")&&
      identity(0x80054988u,"743a255c4f2819e96f803d775a7358045716b3ee1262bd646bbbbadd7d2006ea")&&
      identity(0x800549d4u,"630eb28299be5618586ef46faf8fe21d9a9f0347fa101d5e300ef38ae30ec8ac")&&
      identity(0x8005499cu,"720e52d5e5dcc29535b2ac1ab46450f8d1308be9b0a883810e362108618f10eb")&&
      identity(0x80054170u,"03d31bc43d5c12bb6658006a2ed2650e30f7fefd1bcbd808d323ae46abd8606b")&&
      identity(0x800541acu,"bf004b9e331ac7aa34ec8fa8b0f9e9974201ad0f7d4cd3197773a33d11abf70b")&&
      identity(0x80054a24u,"d5559441148e9e56c48c0247800f1f9f2bcc8cccf41f2f3237dacde133f2af60")&&
      identity(0x80054a54u,"b462e7e9511d3dfab477b1eb0afa501bfbee0335ee18d8869be82698d0380a3d")&&
      identity(BODY_DRAW,draw_sha)&&identity(MESH_DRAW,mesh_sha);
}
static void enemy_wrapped_capture(CPUState *cpu) {
    if(!cpu||!private_storage||!private_table||!psx_netplay_active()||psx_netplay_local_slot()!=1||psx_mod_local_view_scope())return;
    const uint32_t sp=cpu->gpr[29];if(!ram(sp,80u))return;
    const uint32_t outer=psx_mod_read_word(sp+0x48u);
    unsigned type,r,j;uint32_t actor;
    if(outer==0x8001b948u) {type=0;r=psx_mod_read_word(sp+0x44u);j=psx_mod_read_word(sp+0x40u);actor=0x800bd79cu;}
    else if(outer==0x8001d230u) {type=1;r=cpu->gpr[21];j=cpu->gpr[20];actor=0x800bd7d4u;}
    else return;
    const uint32_t tick=psx_netplay_sim_tick(),index=psx_mod_read_word(GP+0x148u),root=psx_mod_read_word(actor+16u),output=psx_mod_read_word(actor+0x30u);
    const int diag=trace()&&tick%24u<3u;
    const uint32_t yaw=(uint32_t)(int32_t)(int16_t)(0x1000u-(uint16_t)terrain_s16(actor+0x14u));
    if(cpu->gpr[28]!=GP||cpu->gpr[16]!=actor||cpu->gpr[4]!=root||!ram(root,NODE_BYTES)||cpu->gpr[5]!=sp+32u||
       cpu->gpr[7]!=yaw||index>1u||cpu->gpr[6]!=DRAW_OT_BASE+index*OT_BYTES||
       !ram(output,16u)||psx_mod_read_word(sp+16u)!=output||psx_mod_read_word(sp+20u)||psx_mod_read_word(sp+24u)||psx_mod_read_word(sp+28u)||
       r>=36u||j>=16u||j>=psx_mod_read_byte(ENEMY_COUNT+r)||!enemy_wrapped_identity()) {
        if(diag)fprintf(stderr,"BTJ_ENEMY_WRAP_CONTEXT_REJECT type=%u r=%u j=%u root=%08x actual=%08x matrix=%08x sp=%08x yaw=%08x/%08x\n",type,r,j,root,cpu->gpr[4],cpu->gpr[5],sp,cpu->gpr[7],yaw);return;
    }
    const unsigned id=r*16u+j;EnemyViewPose *p=&enemy_view_cache[id];p->count=0;
    if(psx_mod_read_byte(ENEMY_TYPE+id)!=type||(type==1u&&psx_mod_read_byte(ENEMY_STATE+2u*id)==8u))return;
    const uint32_t pos=ENEMY_POS+id*16u;
    const uint32_t x=psx_mod_read_word(root+24u)+psx_mod_read_word(0x80073944u),y=psx_mod_read_word(root+28u)+psx_mod_read_word(0x80073948u),z=psx_mod_read_word(root+32u)+psx_mod_read_word(0x8007394cu);
    const uint32_t bx=psx_mod_read_word(actor)+psx_mod_read_word(0x80073944u),bz=psx_mod_read_word(actor+8u)+psx_mod_read_word(0x8007394cu);
    if(!enemy_wrapped_position(bx,bz,x,z,psx_mod_read_word(pos),psx_mod_read_word(pos+8u))||psx_mod_read_word(actor+0x18u)>15u) {
        if(diag)fprintf(stderr,"BTJ_ENEMY_WRAP_POSITION_REJECT tick=%u id=%u type=%u input=%d/%d root=%d/%d native=%d/%d light=%u\n",
            tick,id,type,(int32_t)bx,(int32_t)bz,(int32_t)x,(int32_t)z,(int32_t)psx_mod_read_word(pos),(int32_t)psx_mod_read_word(pos+8u),psx_mod_read_word(actor+0x18u));
        return;
    }
    if(!enemy_view_tree(root,p)) {p->count=0;if(diag)fprintf(stderr,"BTJ_ENEMY_WRAP_CAPTURE_REJECT tick=%u id=%u type=%u reason=%u node=%u root=%08x model=%08x\n",tick,id,type,p->reject,p->bad_node,root,psx_mod_read_word(root+8u));return;}
    p->tick=tick;p->generation=generation;p->type=type;p->yaw=yaw;p->x=x;p->y=y;p->z=z;p->light=psx_mod_read_word(actor+0x18u);
    p->res_x=psx_mod_read_word(pos);p->res_y=psx_mod_read_word(pos+4u);p->res_z=psx_mod_read_word(pos+8u);
    uint32_t h=2166136261u;for(unsigned i=0;i<p->count;++i){h=digest_word(h,p->nodes[i].words[4]);h=digest_word(h,p->nodes[i].words[5]&0xffffu);}
    h=digest_word(h,x-bx);h=digest_word(h,z-bz);p->pose_hash=h;
    if(diag)fprintf(stderr,"BTJ_ENEMY_WRAP_CAPTURE tick=%u id=%u type=%u nodes=%u pose=%08x\n",tick,id,type,p->count,p->pose_hash);
}
#endif
static void draw_entry(CPUState *cpu,uint32_t address) {
#if (defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_VIEW_ONLY)) || defined(BTJ_COOP_NATIVE_INTEGRATED)
    if(cpu&&address==BODY_DRAW&&cpu->gpr[31]==0x8001c778u){enemy_view_capture(cpu);return;}
    if(cpu&&address==BODY_DRAW&&cpu->gpr[31]==0x80054a5cu){enemy_wrapped_capture(cpu);return;}
#endif
    if(!psx_netplay_active()||!private_table||!cpu||cpu->gpr[31]!=DRAW_CALL+8u||
       !guard(cpu,address,BODY_DRAW,draw_sha,0x80021cf4u,draw_call_sha)||
       !identity(MESH_DRAW,mesh_sha))return;
    const uint32_t s=private_storage,tick=psx_netplay_sim_tick();
    if(psx_mod_read_word(s+P2_READY)!=1u||draw_tick==tick)return;
    const uint32_t p1=psx_mod_read_word(ROOT_SLOT),p2=psx_mod_read_word(s);
    const uint32_t index=psx_mod_read_word(GP+0x148u),sp=cpu->gpr[29],ot=cpu->gpr[6];
    if(trace()&&!draw_probe_logged) {
        ++draw_probe_logged;
        fprintf(stderr,"BTJ_P2_DRAW_EDGE tick=%u p1=%08x p2=%08x a0=%08x matrix=%08x ot=%08x index=%u stack5=%08x\n",
            (unsigned)tick,p1,p2,cpu->gpr[4],cpu->gpr[5],ot,(unsigned)index,ram(sp,32u)?psx_mod_read_word(sp+16u):0u);
    }
    if(cpu->gpr[4]!=p1||!ram(p1,NODE_BYTES)||cpu->gpr[5]!=DRAW_MATRIX||
       index>=GPU_BLOCKS||ot!=DRAW_OT_BASE+index*OT_BYTES||!ram(ot,OT_BYTES)||
       !ram(sp,32u)||sp<0x80008000u||psx_mod_read_word(sp+16u)!=DRAW_OUTPUT||
       psx_mod_read_word(sp+20u)||psx_mod_read_word(sp+24u)||psx_mod_read_word(sp+28u)||
       private_end+80u>s+P2_OUTPUT_OFFSET||P2_OUTPUT_OFFSET+P2_OUTPUT_BYTES>ARENA_BYTES)return;
    unsigned budget=0;
    if(!draw_body_budget(&budget)) {
        psx_mod_counter_add("btj.ingress.p2_draw_model_reject",1);
        if(trace()&&draw_probe_logged==1){++draw_probe_logged;fprintf(stderr,"BTJ_P2_DRAW_REJECT model tick=%u reason=%u node=%u\n",(unsigned)tick,draw_model_reason,draw_model_node);}
        return;
    }
    if(!gpu_storage) {
#ifdef BTJ_COOP_EXPERIMENTAL_SNAPSHOT_PROVIDER
        const uint32_t a=btj_snapshot_gpu_arena();
#else
        const uint32_t a=psx_mod_alloc_gpu_dma_memory(GPU_BLOCK*GPU_BLOCKS,16);
#endif
        if(a<GPU_BASE_MIN||a>GPU_BASE_END-GPU_BLOCK*GPU_BLOCKS||(a&15u)) {
            psx_mod_counter_add("btj.ingress.p2_draw_arena_reject",1);return;
        }
        gpu_storage=a;
    }
    const uint32_t block=gpu_storage+index*GPU_BLOCK;
    uint8_t before[BODY_PARTS*NODE_BYTES],after[BODY_PARTS*NODE_BYTES];
    uint32_t original_table[BODY_PARTS];
    if(!body_snapshot(P1_TABLE,0,before))return;
    for(unsigned i=0;i<BODY_PARTS;++i)original_table[i]=psx_mod_read_word(P1_TABLE+i*4u);
    uint32_t old_ot[OT_BYTES/4u];
    for(unsigned i=0;i<OT_BYTES/4u;++i)old_ot[i]=psx_mod_read_word(ot+i*4u);
    /* Reviewed mesh/body scratch and cursor GP words. P2 writes its own
     * per-part output array instead of P1's original output table. */
    static const unsigned offsets[]={0x404u,0x408u,0x48cu,0x4acu,0x548u,0x774u,0x7dcu};
    uint32_t saved[sizeof offsets/sizeof offsets[0]],gte_data[32],gte_ctrl[32];
    for(unsigned i=0;i<sizeof offsets/sizeof offsets[0];++i)saved[i]=psx_mod_read_word(GP+offsets[i]);
    memcpy(gte_data,cpu->gte_data,sizeof gte_data);memcpy(gte_ctrl,cpu->gte_ctrl,sizeof gte_ctrl);
    /* The original P1 loop applies world-origin offsets to its root
     * before this draw call. P2's bounded world root is not the render
     * root. The P2 ground query supplies its independent height when valid.
     * Never persist the temporary render-space coordinates. */
#if defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_COMBAT_ONLY)
    fixture_combat_draw(tick);
#endif
#if defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_TRAP_ONLY)
    fixture_trap_draw(tick);
#endif
#if defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_FATAL_ONLY)
    fixture_fatal_draw(tick);
#endif
#if defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_REMOTE_ONLY)
    fixture_remote_draw(tick);
#endif
    const uint32_t px=psx_mod_read_word(p2+0x18),py=psx_mod_read_word(p2+0x1c),pz=psx_mod_read_word(p2+0x20);
    const uint32_t ox=psx_mod_read_word(0x80073944u),oy=psx_mod_read_word(0x80073948u),oz=psx_mod_read_word(0x8007394cu);
#ifdef BTJ_COOP_TEST_PLATFORM_DEPART_ONLY
    const uint32_t departure_stage=psx_mod_read_word(s+P2_DEPART_DRAW_STAGE);
    if(departure_stage>=46u&&departure_stage<=48u&&psx_mod_read_word(s+P2_PLATFORM_JUMP_READY_TICK)&&
       identity(0x80021c10u,p1_draw_projection_sha)) {
        const unsigned path=departure_stage==46u?1u:2u;
#ifdef BTJ_COOP_TEST_PLATFORM_WALK_ONLY
        fprintf(stderr,"BTJ_PLATFORM_WALK_POSTPOSE tick=%u p1=%d/%d p2=%d/%d\n",
          tick,(int32_t)(psx_mod_read_word(p1+24u)+ox),(int32_t)(psx_mod_read_word(p1+32u)+oz),(int32_t)px,(int32_t)pz);
#endif
        fprintf(stderr,"BTJ_PLATFORM_DEPART_POSTPOSE tick=%u path=%u p1=%d/%d p2=%d/%d\n",
          tick,path,(int32_t)(psx_mod_read_word(p1+24u)+ox),(int32_t)(psx_mod_read_word(p1+32u)+oz),(int32_t)px,(int32_t)pz);
    }
#endif
    if(psx_mod_read_word(GP+0x1d0u)==0u&&identity(0x80021c10u,p1_draw_projection_sha)) {
        const int32_t anim=(int32_t)psx_mod_read_word(GP+0x288u);
        const int32_t ground=(int32_t)psx_mod_read_word(GP+0x290u);
        if(anim>=-4096&&anim<=4096&&ground>=-32768&&ground<=32767&&
           psx_mod_read_word(p1+0x1cu)==(uint32_t)anim+(uint32_t)ground-oy) {
            psx_mod_write_word(s+P1_IDLE_Y,(uint32_t)anim);
            psx_mod_write_word(s+P1_IDLE_VALID,1u);
        }
    }
    /* A real P2 world height is projected independently. If native terrain
     * was never qualified, retain the old render-only diagnostic plane.
     * A failed later sample keeps the last independently validated height;
     * invalid terrain never admits further P2 root movement. */
    const uint32_t local_x=px-ox,local_y=psx_mod_read_word(s+P2_GROUND_VALID)?py-oy:
                        psx_mod_read_word(p1+0x1c),local_z=pz-oz;
    const uint32_t original_flags=psx_mod_read_word(p2+4u),original_scale=psx_mod_read_word(p2+0x40u);
    psx_mod_write_word(p2+0x18,local_x);psx_mod_write_word(p2+0x1c,local_y);psx_mod_write_word(p2+0x20,local_z);
    psx_mod_write_word(p2+4u,psx_mod_read_word(p1+4u));
    psx_mod_write_word(p2+0x40u,psx_mod_read_word(p1+0x40u));
    if(trace()&&draw_tick==UINT32_MAX)
        fprintf(stderr,"BTJ_P2_DRAW_PROJECTION p1=%08x/%08x/%08x p2world=%08x/%08x/%08x offset=%08x/%08x p2local=%08x/%08x/%08x flags=%08x/%08x\n",
            psx_mod_read_word(p1+0x18),local_y,psx_mod_read_word(p1+0x20),px,py,pz,ox,oz,local_x,local_y,local_z,
            psx_mod_read_word(p1+4u),original_flags);
    psx_mod_write_word(GP+0x7dcu,block);
    psx_mod_write_word(sp+16u,s+P2_OUTPUT_OFFSET);
    const unsigned prior_valid=psx_mod_read_word(s+P2_COMBAT_VALID);
    const uint32_t prior_tick=psx_mod_read_word(s+P2_COMBAT_DRAW);
    const uint32_t prior_x=psx_mod_read_word(s+P2_COMBAT_ROOT),prior_z=psx_mod_read_word(s+P2_COMBAT_ROOT+8u);
    psx_mod_write_word(s+P2_COMBAT_VALID,0u);
    psx_mod_write_word(s+P2_PREVIOUS_TICK,0u);
    for(unsigned k=0;k<3;++k) {
        psx_mod_write_word(s+P2_OUTPUT_OFFSET+k*4u,COMBAT_SENTINEL);
        psx_mod_write_word(s+P2_OUTPUT_OFFSET+0xb0u+k*4u,COMBAT_SENTINEL);
    }
    int charged=0;
    const uint32_t yaw=psx_mod_read_word(s+P2_HEADING)&0xfffu;
    const uint32_t result=psx_mod_call_guest_uncharged(cpu,BODY_DRAW,cpu->gpr[31],
                                p2,DRAW_MATRIX,ot,0x1000u-yaw,2000000u,&charged);
    const uint32_t end=psx_mod_read_word(GP+0x7dcu);
    for(unsigned i=0;i<sizeof offsets/sizeof offsets[0];++i)psx_mod_write_word(GP+offsets[i],saved[i]);
    psx_mod_write_word(sp+16u,DRAW_OUTPUT);
    psx_mod_write_word(p2+0x18,px);psx_mod_write_word(p2+0x1c,py);psx_mod_write_word(p2+0x20,pz);
    psx_mod_write_word(p2+4u,original_flags);psx_mod_write_word(p2+0x40u,original_scale);
    memcpy(cpu->gte_data,gte_data,sizeof gte_data);memcpy(cpu->gte_ctrl,gte_ctrl,sizeof gte_ctrl);
    draw_tick=tick;
    const uint32_t used=end>=block?end-block:UINT32_MAX;
    unsigned packets=0;
    const int intact=psx_mod_read_word(ROOT_SLOT)==p1&&body_table_same(original_table,P1_TABLE)&&
        body_snapshot(P1_TABLE,0,after)&&!memcmp(before,after,sizeof before);
    const int valid=result&&intact&&used<=budget&&used<=GPU_BLOCK&&!(used&3u)&&validate_gpu_links(ot,old_ot,block,used,&packets);
    if(!valid) {
        for(unsigned i=0;i<OT_BYTES/4u;++i)if(psx_mod_read_word(ot+i*4u)!=old_ot[i])
            psx_mod_write_word(ot+i*4u,old_ot[i]);
        gpu_used[index]=0;
        psx_mod_counter_add("btj.ingress.p2_draw_reject",1);
        if(trace())fprintf(stderr,"BTJ_P2_DRAW_REJECT tick=%u bytes=%u budget=%u result=%u intact=%d charged=%d\n",
            (unsigned)tick,(unsigned)used,budget,(unsigned)result,intact,charged);
        return;
    }
    gpu_used[index]=used;
    /* The native renderer must actually write both body and attack anchors.
     * Do not use stale/cull-skipped output or guess a root-space hitbox. */
    unsigned anchors_ok=!charged;
    for(unsigned k=0;k<3;++k) {
        const int32_t body=(int32_t)psx_mod_read_word(s+P2_OUTPUT_OFFSET+k*4u);
        const int32_t attack=(int32_t)psx_mod_read_word(s+P2_OUTPUT_OFFSET+0xb0u+k*4u);
        if(body < -131072 || body > 131072 || attack < -131072 || attack > 131072)anchors_ok=0;
    }
    if(anchors_ok) {
        if(prior_valid==1u&&prior_tick&&tick-prior_tick>=1u&&tick-prior_tick<=6u) {
            psx_mod_write_word(s+P2_PREVIOUS_X,prior_x);
            psx_mod_write_word(s+P2_PREVIOUS_Z,prior_z);
            psx_mod_write_word(s+P2_PREVIOUS_TICK,prior_tick);
        }
        psx_mod_write_word(s+P2_COMBAT_ORIGIN,ox);
        psx_mod_write_word(s+P2_COMBAT_ORIGIN+4u,oy);
        psx_mod_write_word(s+P2_COMBAT_ORIGIN+8u,oz);
        psx_mod_write_word(s+P2_COMBAT_ROOT,px);
        psx_mod_write_word(s+P2_COMBAT_ROOT+4u,py);
        psx_mod_write_word(s+P2_COMBAT_ROOT+8u,pz);
        psx_mod_write_word(s+P2_COMBAT_POSE,psx_mod_read_word(s+P2_POSE_TICK));
        psx_mod_write_word(s+P2_COMBAT_DRAW,tick);
        psx_mod_write_word(s+P2_COMBAT_VALID,1u);
    }
    psx_mod_counter_add("btj.ingress.p2_native_draw",1);
    if(packets)psx_mod_counter_add("btj.ingress.p2_native_draw_packets",packets);
    if(trace())fprintf(stderr,"BTJ_P2_DRAW tick=%u buffer=%u packets=%u bytes=%u x=%08x z=%08x local=%08x/%08x/%08x p1=%08x/%08x/%08x charged=%d\n",
         (unsigned)tick,(unsigned)index,packets,(unsigned)used,px,pz,local_x,local_y,local_z,
         psx_mod_read_word(p1+0x18),psx_mod_read_word(p1+0x1c),psx_mod_read_word(p1+0x20),charged);
}

/* Original type2 movement and broad-phase use a horizontal distance to
 * Harry. Only change the per-call temporary registers, not the native P1
 * root, camera, inputs, global target, enemy routine or its event count.
 * This extends on-screen/visited-region targeting, not the region list. */
static uint32_t enemy_target_root(uint32_t tick) {
    const uint32_t s=private_storage;
    if(!psx_netplay_active()||!s||psx_mod_read_word(s+P2_READY)!=1u||
       psx_mod_read_word(s+P2_PICKUP_INIT)!=1u||!psx_mod_read_word(s+P2_HEALTH)||
       psx_mod_read_word(s+P2_HEALTH)>255u||psx_mod_read_word(GP+0x804u)!=1u||
       psx_mod_read_word(GP+0x258u)!=UINT32_MAX||
       psx_mod_read_word(s+P2_GROUND_VALID)!=1u||
       psx_mod_read_word(s+P2_COMBAT_VALID)!=1u||
       tick-psx_mod_read_word(s+P2_COMBAT_DRAW)>6u||
       psx_mod_read_word(s+P2_COMBAT_POSE)!=psx_mod_read_word(s+P2_POSE_TICK))return 0;
    const uint32_t root=psx_mod_read_word(s);
    if(root<private_heap||root>private_end-NODE_BYTES)return 0;
    for(unsigned k=0;k<3;++k)if(psx_mod_read_word(root+0x18u+k*4u)!=
        psx_mod_read_word(s+P2_COMBAT_ROOT+k*4u))return 0;
    return root;
}
static uint32_t horizontal_distance(uint32_t root,uint32_t x,uint32_t z) {
    const int64_t dx=(int64_t)(int32_t)psx_mod_read_word(root+0x18u)-(int32_t)x;
    const int64_t dz=(int64_t)(int32_t)psx_mod_read_word(root+0x20u)-(int32_t)z;
    if(dx<-46340||dx>46340||dz<-46340||dz>46340)return UINT32_MAX;
    const uint64_t d=(uint64_t)(dx*dx)+(uint64_t)(dz*dz);
    return d<=INT32_MAX?(uint32_t)d:UINT32_MAX;
}
static int type2_live(unsigned r,unsigned j) {
    if(r>=36u||j>=16u||psx_mod_read_byte(ENEMY_COUNT+r)>16u||
       j>=psx_mod_read_byte(ENEMY_COUNT+r))return 0;
    const unsigned id=r*16u+j;
    return psx_mod_read_byte(ENEMY_TYPE+id)==2u&&
        psx_mod_read_byte(ENEMY_STATE+id*2u)<0x22u&&
        (psx_mod_read_byte(ENEMY_STATE+id*2u+1u)&0x80u);
}
static uint32_t target2_nearer(uint32_t p1,uint32_t p2,uint32_t x,uint32_t z) {
    if(!ram(p1,NODE_BYTES)||p1!=psx_mod_read_word(ROOT_SLOT))return UINT32_MAX;
    const uint32_t d1=horizontal_distance(p1,x,z),d2=horizontal_distance(p2,x,z);
    return d2<d1&&d2<=44999999u?d2:UINT32_MAX;
}
static void count_target(unsigned off) {
    const uint32_t a=private_storage+off,n=psx_mod_read_word(a);
    if(n!=UINT32_MAX)psx_mod_write_word(a,n+1u);
}
/* Extend only the original enemy-region pass, after the camera's
 * original region list has been generated and before its count load.
 * Restore the native list byte-for-byte before later gameplay/render/
 * pickup passes. Appended regions run only original nearby type2 slots. */
static int native_region_mask(uint64_t *mask,unsigned *count) {
    *mask=0;*count=psx_mod_read_byte(REGION_COUNT);
    if(*count>36u)return 0;
    for(unsigned i=0;i<*count;++i) {
        const unsigned r=psx_mod_read_byte(REGION_LIST+i);
        if(r>=36u||(*mask&(UINT64_C(1)<<r)))return 0;
        *mask|=UINT64_C(1)<<r;
    }
    return 1;
}
static int remote_projection_ok(uint32_t pos) {
    for(unsigned k=0;k<3;++k) {
        const int64_t d=(int64_t)(int32_t)psx_mod_read_word(pos+4u*k)-
                        (int32_t)psx_mod_read_word(0x80073944u+4u*k);
        if(d<-30000||d>30000)return 0;
    }
    uint32_t region;unsigned tx,tz;
    return terrain_region(psx_mod_read_word(pos),psx_mod_read_word(pos+8u),&region,&tx,&tz);
}
static int remote_type2_candidate(uint32_t root,unsigned r,unsigned j) {
    if(r>=36u||j>=16u||psx_mod_read_byte(ENEMY_COUNT+r)>16u||j>=psx_mod_read_byte(ENEMY_COUNT+r))return 0;
    const unsigned id=r*16u+j;
    const uint32_t pos=ENEMY_POS+id*16u;
    /* Include native death states still in the live slot table so their
     * original animation/cleanup can progress; no artificial removal. */
    return psx_mod_read_byte(ENEMY_TYPE+id)==2u&&remote_projection_ok(pos)&&
       horizontal_distance(root,psx_mod_read_word(pos),psx_mod_read_word(pos+8u))<=44999999u;
}
static int remote_region_active(unsigned r) {
    if(!private_storage||r>=36u||!psx_mod_read_word(private_storage+P2_REMOTE_ACTIVE))return 0;
    const uint32_t mask=psx_mod_read_word(private_storage+(r<32u?P2_REMOTE_MASK_LO:P2_REMOTE_MASK_HI));
    return (mask>>(r&31u))&1u;
}
static int remote_loop_identity(void) {
    return identity(0x80020f7cu,remote_list_init_sha)&&identity(0x80020f98u,remote_list_store_sha)&&
           identity(0x80021364u,remote_loop_begin_sha)&&identity(0x800213a0u,remote_loop_pass_sha)&&
           identity(0x800213d0u,remote_loop_end_sha)&&identity(0x8003fca4u,enemy_region_sha);
}
static void remote_region_begin(CPUState *cpu,uint32_t address) {
    const uint32_t s=private_storage,tick=psx_netplay_sim_tick(),p2=enemy_target_root(tick);
    if(address!=REMOTE_REGION_BEGIN||!p2||!cpu||cpu->gpr[28]!=GP||
       psx_mod_read_word(s+P2_REMOTE_ACTIVE)||psx_mod_read_word(s+P2_REMOTE_ERROR)||psx_mod_read_byte(GP+0x280u)||
       !remote_loop_identity()||!remote_projection_ok(p2+0x18u))return;
    uint64_t visited=0,appended=0;unsigned count=0,added=0,total=0;
    if(!native_region_mask(&visited,&count))return;
    for(unsigned r=0;r<36u;++r) {
        const unsigned n=psx_mod_read_byte(ENEMY_COUNT+r);
        if(n>16u)return;
        total+=n;
    }
    if(total>255u)return;
    for(unsigned r=0;r<36u;++r) {
        if(visited&(UINT64_C(1)<<r))continue;
        for(unsigned j=0;j<psx_mod_read_byte(ENEMY_COUNT+r);++j)
            if(remote_type2_candidate(p2,r,j)){appended|=UINT64_C(1)<<r;++added;break;}
    }
    if(!added||count+added>36u)return;
    for(unsigned i=0;i<36u;++i)psx_mod_write_byte(s+P2_REMOTE_SAVED+i,psx_mod_read_byte(REGION_LIST+i));
    unsigned k=0;
    for(unsigned r=0;r<36u;++r)if(appended&(UINT64_C(1)<<r)) {
        psx_mod_write_byte(REGION_LIST+count+k,(uint8_t)r);++k;
    }
    psx_mod_write_word(s+P2_REMOTE_ORIG_COUNT,count);
    psx_mod_write_word(s+P2_REMOTE_ADDED,added);
    psx_mod_write_word(s+P2_REMOTE_TICK,tick);
    psx_mod_write_word(s+P2_REMOTE_MASK_LO,(uint32_t)appended);
    psx_mod_write_word(s+P2_REMOTE_MASK_HI,(uint32_t)(appended>>32));
    psx_mod_write_word(s+P2_REMOTE_ACTIVE,1u);
    psx_mod_write_byte(REGION_COUNT,(uint8_t)(count+added));
    count_target(P2_REMOTE_PASSES);
    if(trace())fprintf(stderr,"BTJ_P2_REMOTE_BEGIN tick=%u original=%u added=%u mask=%09llx\n",
                  tick,count,added,(unsigned long long)appended);
}
static void restore_remote_list(uint32_t s,unsigned mode) {
    const unsigned count=psx_mod_read_word(s+P2_REMOTE_ORIG_COUNT),added=psx_mod_read_word(s+P2_REMOTE_ADDED);
    if(count>36u||!added||added>36u-count) {
        psx_mod_write_word(s+P2_REMOTE_ERROR,1u);return;
    }
    int intact=psx_mod_read_byte(REGION_COUNT)==count+added;
    for(unsigned i=0;i<36u;++i)if((i<count||i>=count+added)&&
       psx_mod_read_byte(REGION_LIST+i)!=psx_mod_read_byte(s+P2_REMOTE_SAVED+i))intact=0;
    unsigned k=0;
    for(unsigned r=0;r<36u;++r)if(remote_region_active(r)) {
        if(k>=added||psx_mod_read_byte(REGION_LIST+count+k)!=r)intact=0;
        ++k;
    }
    if(k!=added)intact=0;
    for(unsigned i=0;i<36u;++i)psx_mod_write_byte(REGION_LIST+i,psx_mod_read_byte(s+P2_REMOTE_SAVED+i));
    psx_mod_write_byte(REGION_COUNT,(uint8_t)count);
    psx_mod_write_word(s+P2_REMOTE_ACTIVE,0u);
    psx_mod_write_word(s+P2_REMOTE_MASK_LO,0u);psx_mod_write_word(s+P2_REMOTE_MASK_HI,0u);
    if(!intact) {
        psx_mod_write_word(s+P2_REMOTE_ERROR,1u);
        if(trace())fprintf(stderr,"BTJ_P2_REMOTE_REJECT tick=%u mode=%u list changed\n",psx_netplay_sim_tick(),mode);
        return;
    }
    count_target(mode==2u?P2_REMOTE_MECH_RESTORES:P2_REMOTE_RESTORES);
    if(trace())fprintf(stderr,mode==2u?"BTJ_P2_REMOTE_MECH_RESTORE tick=%u original=%u removed=%u\n":
                                      "BTJ_P2_REMOTE_RESTORE tick=%u original=%u removed=%u\n",
                  psx_netplay_sim_tick(),count,added);
}
static void remote_region_end(CPUState *cpu,uint32_t address) {
    const uint32_t s=private_storage;
    if(address!=REMOTE_REGION_END||!psx_netplay_active()||!s||!cpu||cpu->gpr[28]!=GP||
       psx_mod_read_word(s+P2_REMOTE_ACTIVE)!=1u||!remote_loop_identity())return;
    restore_remote_list(s,1u);
}

static void enemy_region_compare(CPUState *cpu,uint32_t address) {
    const uint32_t tick=psx_netplay_sim_tick(),p2=enemy_target_root(tick);
    if(address!=ENEMY_REGION_COMPARE||!cpu||cpu->gpr[28]!=GP||
       !ram(cpu->gpr[29],40u)||psx_mod_read_word(cpu->gpr[29]+0x20u)!=0x800213bcu||
       !identity(0x8003fca4u,enemy_region_sha)||!identity(0x8003fd5cu,enemy_region_distance_sha)||
       !identity(0x8003fdc4u,enemy_dispatch_sha))return;
    const unsigned r=cpu->gpr[17],j=cpu->gpr[16];
    if(r>=36u||j>=16u||j>=psx_mod_read_byte(ENEMY_COUNT+r))return;
    const unsigned id=r*16u+j;
    if(cpu->gpr[19]!=ENEMY_TYPE+id||cpu->gpr[18]!=0x800a0cd0u+id*4u)return;
    const uint32_t p1=cpu->gpr[5],x=psx_mod_read_word(ENEMY_POS+id*16u),
       z=psx_mod_read_word(ENEMY_POS+id*16u+8u);
    if(remote_region_active(r)) {
        /* No non-type2 interactions from an appended region. Preserve
         * the original range-check branch rather than calling twice. */
        if(!p2||!remote_type2_candidate(p2,r,j)||!ram(p1,NODE_BYTES)||p1!=psx_mod_read_word(ROOT_SLOT)) {
            cpu->gpr[2]=45000000u;return;
        }
        const uint32_t d1=horizontal_distance(p1,x,z),d2=horizontal_distance(p2,x,z);
        cpu->gpr[2]=d1<d2?d1:d2;
        count_target(P2_REMOTE_DISPATCH);
        if(trace())fprintf(stderr,"BTJ_P2_REMOTE_DISPATCH tick=%u region=%u slot=%u p1dist=%u p2dist=%u\n",
                           tick,r,j,d1,d2);
        return;
    }
    if(!p2||!type2_live(r,j)||!ram(p1,NODE_BYTES)||p1!=psx_mod_read_word(ROOT_SLOT)||
       cpu->gpr[2]!=horizontal_distance(p1,x,z))return;
    const uint32_t d=target2_nearer(p1,p2,x,z);
    if(d==UINT32_MAX)return;
    const uint32_t old=cpu->gpr[2];cpu->gpr[2]=d;
    count_target(P2_ENEMY_DISPATCH);
    if(trace()&&old>44999999u)
        fprintf(stderr,"BTJ_P2_ENEMY_DISPATCH tick=%u region=%u slot=%u p1dist=%u p2dist=%u\n",
                  tick,r,j,old,d);
}
static int enemy_target_context(CPUState *cpu,uint32_t tick,uint32_t *p2) {
    *p2=enemy_target_root(tick);
    return *p2&&cpu&&cpu->gpr[28]==GP&&ram(cpu->gpr[29],144u)&&
       psx_mod_read_word(cpu->gpr[29]+0x8cu)==0x8003fdccu&&
       type2_live(cpu->gpr[19],cpu->gpr[20])&&
       identity(0x8001bc08u,enemy_entry_sha)&&identity(0x8003fdc4u,enemy_dispatch_sha)&&
       identity(0x8001c570u,enemy_target_distance_sha)&&
       identity(0x8001c814u,enemy_charge_x_sha)&&identity(0x8001c850u,enemy_charge_y_sha)&&
       identity(0x8001c880u,enemy_charge_z_sha);
}
static void enemy_target_distance(CPUState *cpu,uint32_t address) {
    uint32_t p2;const uint32_t tick=psx_netplay_sim_tick();
    if(address!=ENEMY_TARGET_DISTANCE||!enemy_target_context(cpu,tick,&p2))return;
    const uint32_t sp=cpu->gpr[29],p1=cpu->gpr[4],x=psx_mod_read_word(sp+0x20u),
       z=psx_mod_read_word(sp+0x28u),d=target2_nearer(p1,p2,x,z);
    if(d==UINT32_MAX)return;
    cpu->gpr[4]=p2; /* original X and Z reads, then a0 gets overwritten */
    count_target(P2_ENEMY_TARGETS);
}
static void enemy_charge_x(CPUState *cpu,uint32_t address) {
    uint32_t p2;const uint32_t tick=psx_netplay_sim_tick();
    if(address!=ENEMY_CHARGE_X||!enemy_target_context(cpu,tick,&p2))return;
    const uint32_t sp=cpu->gpr[29],p1=cpu->gpr[5],x=psx_mod_read_word(sp+0x20u),
       z=psx_mod_read_word(sp+0x28u),d=target2_nearer(p1,p2,x,z);
    if(d==UINT32_MAX||d>1999999u)return;
    cpu->gpr[5]=p2; /* native X/Z charge vector, Y converted below */
}
static void enemy_charge_y(CPUState *cpu,uint32_t address) {
    uint32_t p2;const uint32_t tick=psx_netplay_sim_tick();
    if(address!=ENEMY_CHARGE_Y||!enemy_target_context(cpu,tick,&p2)||cpu->gpr[5]!=p2||
       cpu->gpr[3]!=psx_mod_read_word(p2+0x1cu))return;
    /* P2's root is world Y, but the original P1 charge reads local Y. */
    cpu->gpr[3]-=psx_mod_read_word(0x80073948u);
}
static void enemy_charge_z(CPUState *cpu,uint32_t address) {
    uint32_t p2;const uint32_t tick=psx_netplay_sim_tick();
    if(address!=ENEMY_CHARGE_Z||!enemy_target_context(cpu,tick,&p2)||cpu->gpr[5]!=p2)return;
    const unsigned id=cpu->gpr[19]*16u+cpu->gpr[20];
    if(cpu->gpr[2]!=0x800b3624u+id*2u)return;
    const uint32_t sp=cpu->gpr[29];
    const int32_t dx=(int32_t)(psx_mod_read_word(p2+0x18u)-psx_mod_read_word(sp+0x20u)),
       dy=(int32_t)(psx_mod_read_word(p2+0x1cu)-psx_mod_read_word(0x80073948u)-psx_mod_read_word(0x8008c9f4u)),
       dz=(int32_t)(psx_mod_read_word(p2+0x20u)-psx_mod_read_word(sp+0x28u));
    if(terrain_s16(0x800b2d24u+id*2u)!=(dx>>2)||
       terrain_s16(0x800b31a4u+id*2u)!=(dy>>2)||(int32_t)cpu->gpr[3]!=(dz>>2))return;
    count_target(P2_ENEMY_CHARGES);
    if(trace())fprintf(stderr,"BTJ_P2_ENEMY_CHARGE tick=%u region=%u slot=%u vector=%d/%d/%d\n",
         tick,id/16u,id%16u,dx>>2,dy>>2,dz>>2);
}
/* Narrow native Level01 type2 enemy contact. The native enemy function
 * executes once, on both peers. Let its existing kill branch update shared
 * state, score, particle and sound effects; do not simulate a second enemy. */
static int combat_context(CPUState *cpu,uint32_t tick,unsigned *id,uint32_t *center) {
    const uint32_t s=private_storage;
    if(!psx_netplay_active()||!s||!cpu||cpu->gpr[28]!=GP||
       psx_mod_read_word(s+P2_READY)!=1u||psx_mod_read_word(s+P2_PICKUP_INIT)!=1u||
       psx_mod_read_word(GP+0x804u)!=1u||psx_mod_read_word(GP+0x258u)!=UINT32_MAX||
       !psx_mod_read_word(s+P2_HEALTH)||psx_mod_read_word(s+P2_HEALTH)>255u||
       psx_mod_read_word(s+P2_COMBAT_VALID)!=1u||
       tick-psx_mod_read_word(s+P2_COMBAT_DRAW)>6u||
       psx_mod_read_word(s+P2_COMBAT_POSE)!=psx_mod_read_word(s+P2_POSE_TICK))return 0;
    const uint32_t root=psx_mod_read_word(s),sp=cpu->gpr[29];
    if(root<private_heap||root>private_end-NODE_BYTES||!ram(sp,144u)||
       psx_mod_read_word(sp+0x8cu)!=0x8003fdccu)return 0;
    for(unsigned k=0;k<3;++k)if(psx_mod_read_word(root+0x18u+k*4u)!=
        psx_mod_read_word(s+P2_COMBAT_ROOT+k*4u))return 0;
    const unsigned r=cpu->gpr[19],j=cpu->gpr[20];
    if(r>=36u||j>=16u||psx_mod_read_byte(ENEMY_COUNT+r)>16u||
       j>=psx_mod_read_byte(ENEMY_COUNT+r))return 0;
    *id=r*16u+j;
    const uint32_t st=ENEMY_STATE+*id*2u;
    if(cpu->gpr[21]!=st||psx_mod_read_byte(ENEMY_TYPE+*id)!=2u||
       psx_mod_read_byte(st)>=0x22u||!(psx_mod_read_byte(st+1u)&0x80u))return 0;
    *center=psx_mod_read_word(ENEMY_CENTER_PTR);
    if(!ram(*center,12u)||!identity(0x8001bc08u,enemy_entry_sha)||
       !identity(0x8003fdc4u,enemy_dispatch_sha)||
       !identity(0x8001c89cu,enemy_attack_sha)||
       !identity(0x8001c96cu,enemy_compare_sha)||
       !identity(0x8001c980u,enemy_kill_sha)||
       !identity(0x8001cb90u,enemy_damage_sha)||
       !identity(0x8001cbe0u,enemy_debit_sha))return 0;
    return 1;
}
static uint32_t combat_distance(uint32_t center,unsigned anchor) {
    const uint32_t s=private_storage;
    uint64_t total=0;
    for(unsigned k=0;k<3;++k) {
        const int64_t p=(int32_t)psx_mod_read_word(s+P2_OUTPUT_OFFSET+anchor+k*4u);
        const int64_t previous=(int32_t)psx_mod_read_word(s+P2_COMBAT_ORIGIN+k*4u);
        const int64_t now=(int32_t)psx_mod_read_word(0x80073944u+k*4u);
        const int64_t e=(int32_t)psx_mod_read_word(center+k*4u);
        const int64_t d=p+previous-now-e;
        if(d < -4096 || d > 4096)return UINT32_MAX;
        total+=(uint64_t)(d*d);
    }
    return (uint32_t)total;
}
static int native_melee_active(uint32_t state,uint32_t frame) {
    return (state==12u&&frame>=1u&&frame<=13u)||state==7u||state==32u||state==51u;
}
static int p2_melee_active(void) {
    const uint32_t s=private_storage;
    return native_melee_active(psx_mod_read_word(s+P2_POSE_STATE),
                               psx_mod_read_word(s+P2_POSE_FRAME));
}
static void enemy_attack_gate(CPUState *cpu,uint32_t address) {
    const uint32_t s=private_storage,tick=psx_netplay_sim_tick();
    unsigned id;uint32_t center;
#if defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_COMBAT_ONLY)
    if(address==ENEMY_ATTACK_GATE&&s&&cpu)fixture_combat_observe(cpu,tick);
#endif
#if defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_REMOTE_ONLY)
    if(address==ENEMY_ATTACK_GATE&&s&&cpu)fixture_remote_observe(cpu,tick);
#endif
    if(address!=ENEMY_ATTACK_GATE||!combat_context(cpu,tick,&id,&center))return;
    psx_mod_write_word(s+P2_COMBAT_FORCED,0u);
    psx_mod_write_word(s+P2_COMBAT_PENDING,0u);
    if(p2_melee_active()&&combat_distance(center,0xb0u)<=149999u&&
       !native_melee_active(psx_mod_read_word(GP+0x1d0u),psx_mod_read_word(GP+0x1ccu))) {
        /* Only the native branch register, never P1's actual animation. */
        cpu->gpr[3]=7u;
        psx_mod_write_word(s+P2_COMBAT_FORCED,id+1u);
    }
}
static void enemy_attack_compare(CPUState *cpu,uint32_t address) {
    const uint32_t s=private_storage,tick=psx_netplay_sim_tick();
    unsigned id;uint32_t center;
    if(address!=ENEMY_ATTACK_COMPARE||!combat_context(cpu,tick,&id,&center)||
       !p2_melee_active())return;
    const uint32_t d=combat_distance(center,0xb0u);
    if(d>149999u)return;
    /* Preserve an original valid P1 kill; otherwise let P2's exact native
     * anchor distance through the original compare/death path once. */
    if(psx_mod_read_word(s+P2_COMBAT_FORCED)==id+1u||(int32_t)cpu->gpr[16]>149999) {
        cpu->gpr[16]=d;
        psx_mod_write_word(s+P2_COMBAT_PENDING,id+1u);
    }
}
static void enemy_kill_store(CPUState *cpu,uint32_t address) {
    const uint32_t s=private_storage,tick=psx_netplay_sim_tick();
    unsigned id;uint32_t center;
    if(address!=ENEMY_KILL_STORE||!combat_context(cpu,tick,&id,&center)||
       psx_mod_read_word(s+P2_COMBAT_PENDING)!=id+1u||
       cpu->gpr[3]!=ENEMY_STATE+id*2u||(cpu->gpr[2]&0xffu)!=0x22u)return;
    psx_mod_write_word(s+P2_COMBAT_PENDING,0u);
    psx_mod_write_word(s+P2_COMBAT_FORCED,0u);
    const uint32_t n=psx_mod_read_word(s+P2_COMBAT_KILLS);
    if(n!=UINT32_MAX)psx_mod_write_word(s+P2_COMBAT_KILLS,n+1u);
    if(remote_region_active(id/16u))count_target(P2_REMOTE_KILLS);
    if(trace())fprintf(stderr,"BTJ_P2_ENEMY_KILL tick=%u region=%u slot=%u native_state=22 count=%u\n",
       (unsigned)tick,id/16u,id%16u,(unsigned)(n+1u));
}
#ifdef BTJ_COOP_NATIVE_INTEGRATED
static int native_effect_queue(unsigned kind,unsigned id,unsigned flags,uint32_t tick);
#endif
static void enemy_damage_gate(CPUState *cpu,uint32_t address) {
    const uint32_t s=private_storage,tick=psx_netplay_sim_tick();
    unsigned id;uint32_t center;
    if(address!=ENEMY_DAMAGE_GATE||!combat_context(cpu,tick,&id,&center)||
       psx_mod_read_word(s+P2_POSE_STATE)==P2_HURT_STATE||
       !identity(0x80032c2cu,hurt_fallback_sha)||!action_clip_length(P2_HURT_STATE))return;
    uint32_t length=0,frame=frame_for(P2_HURT_STATE,1u,&length);
    if(!frame||!frame_valid(frame,NULL))return;
    const uint32_t d=combat_distance(center,0u);
    if(d>79999u)return;
#ifdef BTJ_COOP_NATIVE_INTEGRATED
    (void)native_effect_queue(1u,id,remote_region_active(id/16u)?1u:0u,tick);
    return; /* instruction boundary: never re-enter guest execution */
#else
    const unsigned hp=psx_mod_read_word(s+P2_HEALTH);
    const unsigned next=hp>24u?hp-24u:0u;
    psx_mod_write_word(s+P2_HEALTH,next);
    psx_mod_write_word(s+P2_POSE_STATE,P2_HURT_STATE);
    psx_mod_write_word(s+P2_POSE_FRAME,1u);
    psx_mod_write_byte(ENEMY_STATE+id*2u,0x1du);
    /* P1's own original contact branch still executes afterward. */
    const uint32_t n=psx_mod_read_word(s+P2_COMBAT_HITS);
    if(n!=UINT32_MAX)psx_mod_write_word(s+P2_COMBAT_HITS,n+1u);
    if(remote_region_active(id/16u))count_target(P2_REMOTE_DAMAGE);
    if(trace())fprintf(stderr,"BTJ_P2_ENEMY_DAMAGE tick=%u region=%u slot=%u distance=%u hp=%u/%u p1hp=%d count=%u\n",
       (unsigned)tick,id/16u,id%16u,d,hp,next,terrain_s16(GP+0x2bcu),(unsigned)(n+1u));
#endif
}
#ifdef BTJ_COOP_TEST_NATIVE_CONTEXT_ONLY
#include "btj_native_context_probe.h"
#endif
#ifdef BTJ_COOP_NATIVE_INTEGRATED
#include "btj_native_effects.h"
#ifdef BTJ_COOP_EXPERIMENTAL_CAMPAIGN
#include "btj_native_heal_binding.h"
#endif
#endif
#ifdef BTJ_COOP_NATIVE_INTEGRATED
static int campaign_copy_native_body(uint32_t root,uint32_t table,uint32_t s) {
    uint32_t a[BODY_PARTS],b[BODY_PARTS],ac[BODY_PARTS],bc[BODY_PARTS],candidate[BODY_PARTS][NODE_BYTES/4u];
    for(unsigned i=0;i<BODY_PARTS;++i){
        a[i]=psx_mod_read_word(table+i*4u);b[i]=psx_mod_read_word(private_table+i*4u);
        if(!ram(a[i],NODE_BYTES)||b[i]<private_heap||b[i]>private_end-NODE_BYTES||
           (psx_mod_read_word(a[i])&0xffffu)!=i||(psx_mod_read_word(b[i])&0xffffu)!=i)return 0;
        ac[i]=psx_mod_read_word(a[i]+0x38u);bc[i]=psx_mod_read_word(b[i]+0x38u);
        if(psx_mod_read_word(a[i]+8u)!=psx_mod_read_word(b[i]+8u))return 0;
    }
    if(a[0]!=psx_mod_read_word(root)||b[0]!=psx_mod_read_word(s))return 0;
    for(unsigned i=0;i<BODY_PARTS;++i)for(unsigned j=0;j<NODE_BYTES/4u;++j){
        uint32_t v=psx_mod_read_word(a[i]+j*4u);
        for(unsigned n=0;n<BODY_PARTS;++n){if(v>=a[n]&&v-a[n]<NODE_BYTES){v=b[n]+v-a[n];break;}if(ac[n]&&v==ac[n]){v=bc[n];break;}}
        candidate[i][j]=v;
    }
    for(unsigned i=0;i<BODY_PARTS;++i){
        if(candidate[i][0x38u/4u]!=bc[i])return 0;
        for(unsigned j=0;j<NODE_BYTES/4u;++j)psx_mod_write_word(b[i]+j*4u,candidate[i][j]);
    }
    return 1;
}
#endif
#ifdef BTJ_COOP_EXPERIMENTAL_CAMPAIGN
static int campaign_bootstrap(const NativeActorRuntimeContract *d,uint32_t tick) {
    const uint32_t s=private_storage;
    if(!s||!private_table||ctor_failed||psx_mod_read_word(s+P2_CAMPAIGN_LEVEL)!=d->level)return 0;
    if(psx_mod_read_word(s+P2_READY)==1u)return 1;
    const uint32_t step=native_stage_read(d,0x804u),mode=native_stage_read(d,0x258u);
    if(step!=1u||mode!=UINT32_MAX){
        if(trace()&&!(tick&31u))fprintf(stderr,"BTJ_CAMPAIGN_BOOTSTRAP_WAIT level=%u tick=%u step=%u mode=%08x\n",d->level,tick,step,mode);
        return 0;
    }
    if(!campaign_copy_native_body(d->root,d->table,s)){
        if(trace()&&!(tick&31u))fprintf(stderr,"BTJ_CAMPAIGN_BOOTSTRAP_WAIT level=%u tick=%u reason=native_body_identity root=%08x\n",d->level,tick,psx_mod_read_word(d->root));
        return 0;
    }
    const uint32_t p2=psx_mod_read_word(s),x=psx_mod_read_word(p2+24u),z=psx_mod_read_word(p2+32u),base=native_stage_read(d,0x290u),anim=native_stage_read(d,0x288u);
    const uint32_t hp=native_stage_read(d,0x2bcu),lives=native_actor_lives(d);
    if(!hp||hp>255u||!lives||lives>99u){
        if(trace()&&!(tick&31u))fprintf(stderr,"BTJ_CAMPAIGN_BOOTSTRAP_WAIT level=%u tick=%u reason=native_personal hp=%u lives=%u\n",d->level,tick,hp,lives);
        return 0;
    }
    psx_mod_write_word(s+P2_SPAWN_X,x);psx_mod_write_word(s+P2_SPAWN_Z,z);
    psx_mod_write_word(s+P2_VERTICAL_BASE,base);psx_mod_write_word(s+P2_GROUND_Y,base);
    psx_mod_write_word(s+P2_ANIM_Y,anim);psx_mod_write_word(s+P2_HEADING,native_stage_read(d,0x284u)&4095u);
    psx_mod_write_word(s+P2_POSE_STATE,native_stage_read(d,0x1d0u));psx_mod_write_word(s+P2_POSE_FRAME,native_stage_read(d,0x1ccu));
    psx_mod_write_word(s+P2_HEALTH,hp);psx_mod_write_word(s+INTEGRATED_RAW_Y,psx_mod_read_word(p2+28u));
    if(!psx_mod_read_word(s+P2_PICKUP_INIT)){psx_mod_write_word(s+P2_LIVES,lives);psx_mod_write_word(s+P2_CRYSTAL_BALANCE,native_stage_read(d,0x380u));}
    psx_mod_write_word(s+P2_PICKUP_INIT,1u);psx_mod_write_word(s+P2_READY,1u);
    psx_mod_write_word(s+P2_GROUND_VALID,1u);psx_mod_write_word(s+P2_GROUND_SAMPLE_OK,1u);
    fprintf(stderr,"BTJ_CAMPAIGN_BOOTSTRAP level=%u tick=%u p2=%d/%d/%d hp=%u lives=%u\n",d->level,tick,(int32_t)x,(int32_t)base,(int32_t)z,hp,psx_mod_read_word(s+P2_LIVES));
    return 1;
}
#endif
#ifdef BTJ_COOP_TEST_BOSS_HANDOFF
#include "btj_native_boss_observe.h"
#endif
static void update_entry(CPUState *cpu, uint32_t address) {
#ifdef BTJ_COOP_TEST_NATIVE_CONTEXT_ONLY
    if(native_projection_probe_active)return;
#endif
#ifdef BTJ_COOP_NATIVE_INTEGRATED
    const NativeActorRuntimeContract *d=native_stage_actor(cpu,address);
    if(!d)return;
#ifndef BTJ_COOP_EXPERIMENTAL_CAMPAIGN
    if(d->level!=1u)return;
#endif
    const uint32_t original_root=d->root;
#else
    if (!guard(cpu,address,ACTOR_UPDATE,update_sha,UPDATE_CALL,call_sha)) {
        psx_mod_counter_add("btj.ingress.update_guard_reject",1);return;
    }
    const uint32_t original_root=ROOT_SLOT;
#endif
#ifdef BTJ_COOP_TEST_PLATFORM_MODE5_ONLY
    if(private_storage&&psx_netplay_active())platform_effect_consumer_observe(psx_netplay_sim_tick());
#endif
    const uint32_t object=psx_mod_read_word(original_root);
    if (!ram(object,0x4c)) {
        psx_mod_counter_add("btj.ingress.update_pointer_reject",1); return;
    }
    const uint32_t position_x=psx_mod_read_word(object+0x18);
    const uint32_t position_z=psx_mod_read_word(object+0x20);
#ifdef BTJ_COOP_NATIVE_INTEGRATED
    const uint32_t animation=native_stage_read(d,0x1d0u),frame=native_stage_read(d,0x1ccu);
#else
    const uint32_t animation=psx_mod_read_word(GP+0x1d0),frame=psx_mod_read_word(GP+0x1cc);
#endif
    psx_mod_counter_add("btj.ingress.harry_update",1);
    PsxNetPad second;
    if (psx_netplay_actor_pad_for_port(1,&second)) {
        /* Actual canonical input is available here for the eventual P2 actor
         * update. Do not feed it into the original P1 globals or old debug pad. */
        psx_mod_counter_add("btj.ingress.p2_actor_row",1);
        if (second.buttons!=0xffffu) psx_mod_counter_add("btj.ingress.p2_actor_pressed",1);
        if(private_table && psx_netplay_active()) {
            const uint32_t tick=psx_netplay_sim_tick();
#ifdef BTJ_COOP_EXPERIMENTAL_CAMPAIGN
            if(d->level!=1u&&!campaign_bootstrap(d,tick))return;
#endif
            const uint32_t last=psx_mod_read_word(private_storage+P2_TICK);
            if(last!=tick) {
                const uint32_t old=psx_mod_read_word(private_storage+P2_HELD);
                const uint32_t held=(uint32_t)(~second.buttons)&0xffffu;
                const uint32_t pressed=held&~old;
                psx_mod_write_word(private_storage+P2_HELD,held);
                psx_mod_write_word(private_storage+P2_PRESSED,pressed);
#if defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_VIEW_ONLY)
                /* Test-only target selection through the same canonical P2
                 * input stream; do not turn the selector into gameplay. */
                const unsigned fixture_stage=psx_mod_read_word(private_storage+0xde0u);
                const int fixture_selector=fixture_stage>=33u&&(held&0x800fu)==0x8005u;
                psx_mod_write_word(private_storage+P2_NATIVE_HELD,fixture_selector?0u:native_mask(held));
                psx_mod_write_word(private_storage+P2_NATIVE_PRESSED,fixture_selector?0u:native_mask(pressed));
#else
                psx_mod_write_word(private_storage+P2_NATIVE_HELD,native_mask(held));
                psx_mod_write_word(private_storage+P2_NATIVE_PRESSED,native_mask(pressed));
#endif
                psx_mod_write_word(private_storage+P2_TICK,tick);
#ifdef BTJ_COOP_NATIVE_INTEGRATED
                if(d->level==1u)native_effect_drain(cpu,tick);
#ifdef BTJ_COOP_EXPERIMENTAL_CAMPAIGN
                else campaign_heal_drain(cpu,tick,d);
#endif
#endif
#ifdef BTJ_COOP_TEST_NATIVE_CONTEXT_ONLY
                native_context_probe(cpu,tick);
#endif
                /* The first instruction of the exact native actor update
                 * reads GP+704 and tests GP+108; GP+258 == -1 takes the
                 * original shared pause toggle GP+244. Send only P2's
                 * rising Start edge through that native path, not gameplay
                 * buttons or legacy editor. Simultaneous Starts are one bit
                 * and one native toggle, never two. Closed outside play. */
#ifdef BTJ_COOP_NATIVE_INTEGRATED
                if((pressed&WIRE_START)&&native_stage_read(d,0x108u)==NATIVE_START&&native_stage_read(d,0x258u)==UINT32_MAX){
                    const uint32_t p1_pressed=native_stage_read(d,0x704u);
                    native_stage_write(d,0x704u,p1_pressed|NATIVE_START);
                    if(trace())fprintf(stderr,"BTJ_SHARED_PAUSE tick=%u p1=%d p2=1 old=%u\n",tick,(p1_pressed&NATIVE_START)!=0,native_stage_read(d,0x244u));
                }
#else
                if((pressed&WIRE_START)&&cpu->gpr[31]==UPDATE_CALL+8u&&
                   psx_mod_read_word(GP+0x108u)==NATIVE_START&&
                   psx_mod_read_word(GP+0x258u)==UINT32_MAX) {
                    const uint32_t p1_pressed=psx_mod_read_word(GP+0x704u);
                    psx_mod_write_word(GP+0x704u,p1_pressed|NATIVE_START);
                    psx_mod_counter_add("btj.ingress.shared_pause_edge",1);
                    if(trace())fprintf(stderr,"BTJ_SHARED_PAUSE tick=%u p1=%d p2=1 old=%u\n",
                      (unsigned)tick,(p1_pressed&NATIVE_START)!=0,(unsigned)psx_mod_read_word(GP+0x244u));
                }
 #endif
                if(trace() && (old!=held || last==UINT32_MAX))
                    fprintf(stderr,"BTJ_P2_ACTOR_INPUT tick=%u held=%04x pressed=%04x root=%08x\n",
                            (unsigned)tick,(unsigned)held,(unsigned)pressed,
                            psx_mod_read_word(private_storage));
            }
        }
    }
    /* Bounded diagnostic samples, not simulation state. */
    static unsigned samples;
    if (trace() && samples<8) {
        ++samples;
        fprintf(stderr,"BTJ_ACTOR_UPDATE root=%08x x=%08x z=%08x state=%u frame=%u\n",
                object,position_x,position_z,(unsigned)animation,(unsigned)frame);
    }
}
/* Exact original Level 01 pickup tables. Counts and low-7-bit types are
 * immutable per loaded level, and the census hash is derived from the
 * owner's POWERUP.BIN, not from copied assets. All 36 groups/32 slots are
 * canonical shared IDs; P2 contact is independent of P1 camera culling. */
static int pickup_census(void) {
    uint8_t bytes[PICKUP_REGIONS*(PICKUP_SLOTS+1u)],hash[32];unsigned n=0;
    static const char hex[]="0123456789abcdef";
    for(unsigned r=0;r<PICKUP_REGIONS;++r) {
        const unsigned count=psx_mod_read_byte(PICKUP_COUNT+r);
        if(count>PICKUP_SLOTS)return 0;
        bytes[n++]=(uint8_t)count;
        for(unsigned j=0;j<count;++j)bytes[n++]=psx_mod_read_byte(PICKUP_TYPE+r*PICKUP_SLOTS+j)&0x7fu;
    }
    psx_sha256_compute(bytes,n,hash);
    for(unsigned i=0;i<32;++i)if(pickup_census_sha[2*i]!=hex[hash[i]>>4]||
                                  pickup_census_sha[2*i+1]!=hex[hash[i]&15u])return 0;
    return 1;
}
static unsigned pickup_units(unsigned id) {
    const unsigned type=psx_mod_read_byte(PICKUP_TYPE+id)&0x7fu;
    return type==0?1u:(type==3?5u:0u);
}
static int pickup_contact(uint32_t root,unsigned id) {
    const uint32_t pos=PICKUP_POS+id*16u;
    const int64_t dx=(int64_t)(int32_t)psx_mod_read_word(root+0x18u)-(int32_t)psx_mod_read_word(pos);
    const int64_t dy=(int64_t)(int32_t)psx_mod_read_word(root+0x1cu)-(int32_t)psx_mod_read_word(pos+4u);
    const int64_t dz=(int64_t)(int32_t)psx_mod_read_word(root+0x20u)-(int32_t)psx_mod_read_word(pos+8u);
    /* Native original uses square of XYZ distance <= 0x1387f. Root Y is
     * already world-space for P2; the original P1 renderer adds origin Y
     * after its temporary render-space projection. Bound before squaring. */
    if(dx<-282||dx>282||dy<-282||dy>282||dz<-282||dz>282)return 0;
    return dx*dx+dy*dy+dz*dz<=PICKUP_RADIUS2;
}
static uint32_t pickup_campaign(void) {
    const uint32_t p=psx_mod_read_word(GP+0x18u);
    return ram(p,0x1a4u)?p:0;
}
/* Type 4 increases the original life byte (GP+27c, cap 99). The
 * original death path decrements this byte before consuming a separate
 * campaign continue counter. Never conflate the two. */
static int pickup_is_life(unsigned id) {
    return (psx_mod_read_byte(PICKUP_TYPE+id)&0x7fu)==4u;
}
static unsigned life_add(unsigned lives,unsigned n) {
    return lives+n>99u?99u:lives+n;
}
/* Lucense crystals are a single world pickup/score event, but both
 * actors receive their own spendable healing balance. P1 native GP+380
 * remains original, P2 uses only its private balance at a pillar.
 * The current original score display still uses P1 remaining stock; final
 * symmetric results accounting after individual spend remains a gate. */
static int pickup_grant(unsigned id,unsigned seat,uint32_t tick) {
    const uint32_t s=private_storage, ledger=s+P2_PICKUP_LEDGER+id;
    if(id>=PICKUP_REGIONS*PICKUP_SLOTS||
       (seat!=PICKUP_P1&&seat!=PICKUP_P2&&seat!=PICKUP_P2_NATIVE))return 0;
    const unsigned units=pickup_units(id),life=pickup_is_life(id);
    if(!units&&!life)return 0;
    const unsigned flags=psx_mod_read_byte(ledger);
    if(flags==3u)return 1;
    if(flags)return 0;
    const unsigned native=psx_mod_read_byte(PICKUP_STATE+id);
    if(native!=(seat==PICKUP_P2?0u:2u))return 0;
    const uint32_t p1stock=psx_mod_read_word(GP+0x380u);
    const uint32_t p2stock=psx_mod_read_word(s+P2_CRYSTAL_BALANCE);
    const uint32_t shared=psx_mod_read_word(s+P2_SHARED_CRYSTAL_UNITS);
    const uint32_t lifepicks=psx_mod_read_word(s+P2_SHARED_LIFE_PICKUPS);
    const unsigned p1lives=psx_mod_read_byte(GP+0x27cu);
    const unsigned p2lives=psx_mod_read_word(s+P2_LIVES);
    if(p1stock>INT32_MAX-(seat==PICKUP_P2?units:0u)||p2stock>INT32_MAX-units||
       shared>INT32_MAX-units||p1lives>99u||p2lives>99u||
       lifepicks>INT32_MAX-life)return 0;
    if(seat==PICKUP_P2) {
        /* Native type0/3/4 grant tail: consumed state and native timer.
         * Do not replay the entire P1 region/particle/render routine. */
        psx_mod_write_byte(PICKUP_STATE+id,2u);
        psx_mod_write_byte(PICKUP_TIMER+id*2u,100u);
        psx_mod_write_byte(PICKUP_TIMER+id*2u+1u,0u);
        if(units)psx_mod_write_word(GP+0x380u,p1stock+units);
        if(life)psx_mod_write_byte(GP+0x27cu,(uint8_t)life_add(p1lives,1));
    }
    if(units) {
        psx_mod_write_word(s+P2_CRYSTAL_BALANCE,p2stock+units);
        psx_mod_write_word(s+P2_SHARED_CRYSTAL_UNITS,shared+units);
    }
    if(life) {
        psx_mod_write_word(s+P2_LIVES,life_add(p2lives,1));
        psx_mod_write_word(s+P2_SHARED_LIFE_PICKUPS,lifepicks+1);
    }
    psx_mod_write_byte(ledger,3u);
    psx_mod_counter_add(units?"btj.ingress.shared_crystal_pickup":"btj.ingress.shared_life_pickup",1);
    if(trace())fprintf(stderr,"BTJ_SHARED_PICKUP tick=%u region=%u slot=%u seat=%u type=%u units=%u flags=3 p1crystals=%u p2crystals=%u p1lives=%u p2lives=%u collected=%u sharedlife=%u base=%u\n",
       (unsigned)tick,id/PICKUP_SLOTS,id%PICKUP_SLOTS,seat==PICKUP_P2_NATIVE?PICKUP_P2:seat,
       psx_mod_read_byte(PICKUP_TYPE+id)&0x7fu,units,
       (unsigned)psx_mod_read_word(GP+0x380u),(unsigned)psx_mod_read_word(s+P2_CRYSTAL_BALANCE),
       (unsigned)psx_mod_read_byte(GP+0x27cu),(unsigned)psx_mod_read_word(s+P2_LIVES),
       (unsigned)psx_mod_read_word(s+P2_SHARED_CRYSTAL_UNITS),(unsigned)psx_mod_read_word(s+P2_SHARED_LIFE_PICKUPS),
       (unsigned)psx_mod_read_word(pickup_campaign()));
    return 1;
}
static int pickup_gate(CPUState *cpu,uint32_t tick) {
    return psx_netplay_active()&&private_table&&cpu&&cpu->gpr[28]==GP&&
      psx_mod_read_word(private_storage+P2_READY)==1u&&
      psx_mod_read_word(private_storage+P2_POSE_TICK)!=UINT32_MAX&&
      tick-psx_mod_read_word(private_storage+P2_POSE_TICK)<=3u&&
      psx_mod_read_word(GP+0x804u)==1u&&psx_mod_read_word(GP+0x258u)==UINT32_MAX;
}
/* Original Level01 MECHANIC group census, independently identified as
 * the two actual energy pillars. No inferred infinite-heal button.
 * Level-specific guard: other overlays may have different regeneration. */
static int regen_census(void) {
    uint8_t bytes[PICKUP_REGIONS*(PICKUP_SLOTS+1u)],hash[32];unsigned n=0;
    static const char hex[]="0123456789abcdef";
    for(unsigned r=0;r<PICKUP_REGIONS;++r) {
        const unsigned count=psx_mod_read_byte(MECHANIC_COUNT+r);
        if(count>PICKUP_SLOTS)return 0;
        bytes[n++]=(uint8_t)count;
        for(unsigned j=0;j<count;++j)bytes[n++]=psx_mod_read_byte(MECHANIC_TYPE+r*PICKUP_SLOTS+j);
    }
    psx_sha256_compute(bytes,n,hash);
    for(unsigned i=0;i<32;++i)if(regen_census_sha[2*i]!=hex[hash[i]>>4]||
                                  regen_census_sha[2*i+1]!=hex[hash[i]&15u])return 0;
    return 1;
}
/* Scoped augmentation for type0 moving and type2 fatal mechanisms. The original loop
 * calls two additional region handlers; their verified invalid-region
 * guards are used to skip those on appended regions. */
static int remote_mech_identity(void) {
    return identity(0x80020f7cu,remote_list_init_sha)&&identity(0x80020f98u,remote_list_store_sha)&&
       identity(REMOTE_MECH_BEGIN,remote_mech_begin_sha)&&identity(0x80021034u,trap_call_sha)&&
       identity(REMOTE_MECH_END,remote_mech_end_sha)&&identity(0x80042948u,trap_entry_sha)&&
       identity(0x80042a80u,remote_mech_range_sha)&&
       identity(0x800434f0u,remote_move_swept_sha)&&identity(0x80043a10u,remote_move_pose_sha)&&
       identity(0x80043c80u,remote_move_tail_sha)&&identity(0x800438c0u,remote_move_swept_tail_sha)&&
       identity(0x80043508u,swept_pose_sha)&&identity(0x800436c0u,swept_old_sha)&&
       identity(0x80043844u,swept_new_sha)&&identity(0x80043880u,swept_branch_sha)&&
       identity(0x800438b0u,swept_last_sha)&&identity(0x800438d8u,swept_debit_sha)&&
       identity(0x80040918u,remote_aux1_entry_sha)&&identity(0x80040928u,remote_aux1_guard_sha)&&
       identity(0x80041c30u,remote_aux2_entry_sha)&&identity(0x80041c48u,remote_aux2_guard_sha);
}
static int remote_mech_candidate(uint32_t root,unsigned r,unsigned j) {
    if(r>=36u||j>=32u||j>=psx_mod_read_byte(MECHANIC_COUNT+r))return 0;
    const unsigned id=r*32u+j;
    const uint32_t pos=MECHANIC_POS+id*16u;
    const unsigned type=psx_mod_read_byte(MECHANIC_TYPE+id);
    return (type==0u||type==2u)&&remote_projection_ok(pos)&&
       horizontal_distance(root,psx_mod_read_word(pos),psx_mod_read_word(pos+8u))<=65000000u;
}
static void remote_mech_begin(CPUState *cpu,uint32_t address) {
    const uint32_t s=private_storage,tick=psx_netplay_sim_tick();
#ifdef BTJ_COOP_TEST_PLATFORM_SUPPORT_ONLY
    if(address==REMOTE_MECH_BEGIN&&cpu&&s&&cpu->gpr[28]==GP&&remote_mech_identity())platform_support_begin(cpu,tick);
#endif
#if defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_DUAL_MOVING_ONLY)
    if(address==REMOTE_MECH_BEGIN&&s&&cpu&&cpu->gpr[28]==GP&&psx_netplay_active()&&remote_mech_identity())
        fixture_dual_moving_begin(tick);
#endif
    const uint32_t p2=enemy_target_root(tick);
    if(address!=REMOTE_MECH_BEGIN||!p2||!cpu||cpu->gpr[28]!=GP||
       psx_mod_read_word(s+P2_REMOTE_ACTIVE)||psx_mod_read_word(s+P2_REMOTE_ERROR)||
       psx_mod_read_byte(GP+0x280u)||!remote_projection_ok(p2+0x18u)||
       !regen_census()||!remote_mech_identity())return;
    uint64_t visited=0,appended=0;unsigned count=0,added=0;
    if(!native_region_mask(&visited,&count))return;
    for(unsigned r=0;r<36u;++r)if(!(visited&(UINT64_C(1)<<r))) {
        for(unsigned j=0;j<psx_mod_read_byte(MECHANIC_COUNT+r);++j)
            if(remote_mech_candidate(p2,r,j)){appended|=UINT64_C(1)<<r;++added;break;}
    }
    if(!added||count+added>36u)return;
    for(unsigned i=0;i<36u;++i)psx_mod_write_byte(s+P2_REMOTE_SAVED+i,psx_mod_read_byte(REGION_LIST+i));
    unsigned k=0;
    for(unsigned r=0;r<36u;++r)if(appended&(UINT64_C(1)<<r))
        psx_mod_write_byte(REGION_LIST+count+k++,(uint8_t)r);
    psx_mod_write_word(s+P2_REMOTE_ORIG_COUNT,count);psx_mod_write_word(s+P2_REMOTE_ADDED,added);
    psx_mod_write_word(s+P2_REMOTE_TICK,tick);psx_mod_write_word(s+P2_REMOTE_MASK_LO,(uint32_t)appended);
    psx_mod_write_word(s+P2_REMOTE_MASK_HI,(uint32_t)(appended>>32));
    psx_mod_write_word(s+P2_REMOTE_ACTIVE,2u);psx_mod_write_byte(REGION_COUNT,(uint8_t)(count+added));
    count_target(P2_REMOTE_MECH_PASSES);
    if(trace())fprintf(stderr,"BTJ_P2_REMOTE_MECH_BEGIN tick=%u original=%u added=%u mask=%09llx\n",
                  tick,count,added,(unsigned long long)appended);
}
static void remote_mech_end(CPUState *cpu,uint32_t address) {
    const uint32_t s=private_storage;
    if(address!=REMOTE_MECH_END||!psx_netplay_active()||!s||!cpu||cpu->gpr[28]!=GP||!remote_mech_identity())return;
    psx_mod_write_word(s+P2_LOCAL_MECH_TAG,0u);
    if(psx_mod_read_word(s+P2_REMOTE_ACTIVE)==2u)restore_remote_list(s,2u);
#ifdef BTJ_COOP_TEST_PLATFORM_SUPPORT_ONLY
    platform_support_end(cpu,psx_netplay_sim_tick());
#endif
}
/* Original mechanism slot context for either original listed or appended
 * regions. Only a verified movement slot may override local scratch. */
static int mechanic_slot_context(CPUState *cpu,unsigned *r,unsigned *j) {
    if(!private_storage||!psx_netplay_active()||!cpu||cpu->gpr[28]!=GP||
       !ram(cpu->gpr[29],856u)||psx_mod_read_word(cpu->gpr[29]+0x354u)!=0x80021048u||
       !identity(0x80042948u,trap_entry_sha)||!identity(0x80021034u,trap_call_sha))return 0;
    const uint32_t sp=cpu->gpr[29];*r=psx_mod_read_word(sp+0x298u);*j=psx_mod_read_word(sp+0x2a0u);
    return *r<36u&&*j<32u&&psx_mod_read_byte(MECHANIC_COUNT+*r)<=32u&&
           *j<psx_mod_read_byte(MECHANIC_COUNT+*r);
}
static int remote_mech_context(CPUState *cpu,unsigned *r,unsigned *j) {
    return mechanic_slot_context(cpu,r,j)&&psx_mod_read_word(private_storage+P2_REMOTE_ACTIVE)==2u&&remote_region_active(*r);
}
static int original_moving_context(CPUState *cpu,unsigned *r,unsigned *j) {
    uint64_t visited;unsigned count;
    return mechanic_slot_context(cpu,r,j)&&cpu->gpr[22]==0u&&psx_mod_read_byte(MECHANIC_TYPE+*r*32u+*j)==0u&&
           !remote_region_active(*r)&&native_region_mask(&visited,&count)&&(visited&(UINT64_C(1)<<*r));
}
static int local_moving_context(CPUState *cpu) {
    unsigned r,j;
    return original_moving_context(cpu,&r,&j)&&
       psx_mod_read_word(private_storage+P2_LOCAL_MECH_TAG)==r*32u+j+1u&&
       psx_mod_read_word(private_storage+P2_LOCAL_MECH_TICK)==psx_netplay_sim_tick();
}
static void remote_mech_range(CPUState *cpu,uint32_t address) {
    unsigned r,j;
    if(address!=REMOTE_MECH_RANGE||!mechanic_slot_context(cpu,&r,&j)||
       !identity(0x80042a80u,remote_mech_range_sha))return;
    const uint32_t s=private_storage,p2=enemy_target_root(psx_netplay_sim_tick());
    psx_mod_write_word(s+P2_LOCAL_MECH_TAG,0u);psx_mod_write_word(s+P2_SWEEP_TAG,0u);
    const int remote=remote_mech_context(cpu,&r,&j);
    const int candidate=p2&&(cpu->gpr[22]==0u||cpu->gpr[22]==2u)&&
       cpu->gpr[22]==psx_mod_read_byte(MECHANIC_TYPE+r*32u+j)&&remote_mech_candidate(p2,r,j);
    if(!candidate) {
        if(remote)cpu->gpr[8]=65000001u;
        return;
    }
    const uint32_t pos=MECHANIC_POS+(r*32u+j)*16u,d=horizontal_distance(p2,psx_mod_read_word(pos),psx_mod_read_word(pos+8u));
    const uint32_t p1distance=cpu->gpr[8];
    if(!remote) {
        /* Original region stays in its native list. Do not steal P1's
         * valid contact path; only admit P2 when the native P1 radius,
         * height or hurt gate would reject P1, and P2 is in range.
         * Use exact P1 native distance agreement to reject wrapped
         * or stale native scratch. */
        const uint32_t p1=psx_mod_read_word(ROOT_SLOT);
        const int32_t p1dy=(int32_t)psx_mod_read_word(cpu->gpr[29]+0x2b0u);
        if(!original_moving_context(cpu,&r,&j)||!remote_mech_identity()||!regen_census()||
           !ram(p1,NODE_BYTES)||horizontal_distance(p1,psx_mod_read_word(pos),psx_mod_read_word(pos+8u))!=p1distance||
           d>799999u||(p1distance<=799999u&&p1dy>=-389&&p1dy<=199&&psx_mod_read_word(GP+0x1d0u)!=57u))return;
    }
    if(cpu->gpr[22]==0u) {
        const int64_t dy=(int64_t)(int32_t)psx_mod_read_word(p2+0x1cu)-(int32_t)psx_mod_read_word(pos+4u);
        if(dy<INT32_MIN||dy>INT32_MAX){if(remote)cpu->gpr[8]=65000001u;return;}
        if(!remote&&(dy<-389||dy>199||psx_mod_read_word(s+P2_POSE_STATE)==P2_TRAP_HURT_STATE))return;
        psx_mod_write_word(cpu->gpr[29]+0x2b0u,(uint32_t)dy);
    }
    cpu->gpr[8]=d;
    if(!remote) {
        psx_mod_write_word(s+P2_LOCAL_MECH_TAG,r*32u+j+1u);
        psx_mod_write_word(s+P2_LOCAL_MECH_TICK,psx_netplay_sim_tick());
    }
    if(trace())fprintf(stderr,remote?"BTJ_P2_REMOTE_MECH_DISPATCH tick=%u region=%u slot=%u p1dist=%u p2dist=%u\n":
        "BTJ_P2_LOCAL_MECH_DISPATCH tick=%u region=%u slot=%u p1dist=%u p2dist=%u\n",
       psx_netplay_sim_tick(),r,j,p1distance,d);
}
/* The appended region runs native movement once. Both native contact
 * branches are scoped to private P2; native P1 debit tails stay blocked. */
static int remote_moving_context(CPUState *cpu) {
    unsigned r,j;
    return remote_mech_context(cpu,&r,&j)&&cpu->gpr[22]==0u&&
           psx_mod_read_byte(MECHANIC_TYPE+r*32u+j)==0u;
}
static int moving_p2_only_context(CPUState *cpu) {
    return remote_moving_context(cpu)||local_moving_context(cpu);
}
static int p2_moving_contact_ready(CPUState *cpu,uint32_t p2) {
    if(!p2||psx_mod_read_word(private_storage+P2_POSE_STATE)==P2_TRAP_HURT_STATE)return 0;
    const uint32_t sp=cpu->gpr[29],x=psx_mod_read_word(sp+0x280u),y=psx_mod_read_word(sp+0x284u),z=psx_mod_read_word(sp+0x288u);
    const int64_t dy=(int64_t)(int32_t)psx_mod_read_word(p2+0x1cu)-(int32_t)y;
    return horizontal_distance(p2,x,z)<=799999u&&dy>=-389&&dy<=199;
}
static void remote_moving_guard(CPUState *cpu,uint32_t address) {
    if(!moving_p2_only_context(cpu)) {
        /* Native P1 may become hurt in the earlier swept branch. If
         * P2 still qualifies, let native second geometry execute; P1's
         * later native pose57 debit gate still rejects a second hit. */
        unsigned r,j;
        if(address==REMOTE_MOVE_POSE_GATE&&original_moving_context(cpu,&r,&j)&&
           identity(0x80043a10u,remote_move_pose_sha)&&psx_mod_read_word(GP+0x1d0u)==57u&&
           cpu->gpr[3]==57u&&p2_moving_contact_ready(cpu,enemy_target_root(psx_netplay_sim_tick())))
            cpu->gpr[3]=0u;
        return;
    }
    if(address==REMOTE_MOVE_SWEPT_GATE&&identity(0x800434f0u,remote_move_swept_sha)) {
        const uint32_t s=private_storage,prev=psx_mod_read_word(s+P2_PREVIOUS_TICK);
        const uint32_t p2=enemy_target_root(psx_netplay_sim_tick()),draw=psx_mod_read_word(s+P2_COMBAT_DRAW);
        psx_mod_write_word(s+P2_SWEEP_TAG,0u);
        if(!p2||!prev||draw-prev<1u||draw-prev>6u||
           horizontal_distance(p2,psx_mod_read_word(s+P2_PREVIOUS_X),psx_mod_read_word(s+P2_PREVIOUS_Z))>1048576u)
            cpu->gpr[2]=0u; /* no qualified adjacent P2 draw history */
    }
    else if(address==SWEEP_POSE_GATE&&identity(0x80043508u,swept_pose_sha))
        cpu->gpr[2]=psx_mod_read_word(private_storage+P2_POSE_STATE)==P2_TRAP_HURT_STATE?57u:0u;
    else if(address==REMOTE_MOVE_POSE_GATE&&identity(0x80043a10u,remote_move_pose_sha))
        cpu->gpr[3]=psx_mod_read_word(private_storage+P2_POSE_STATE)==P2_TRAP_HURT_STATE?57u:0u;
    else if(address==REMOTE_MOVE_TAIL&&identity(0x80043c80u,remote_move_tail_sha))cpu->gpr[2]=57u;
    else if(address==REMOTE_MOVE_SWEPT_TAIL&&identity(0x800438c0u,remote_move_swept_tail_sha))cpu->gpr[2]=57u;
}
static void remote_mech_aux(CPUState *cpu,uint32_t address) {
    const uint32_t s=private_storage;
    if((address!=REMOTE_MECH_AUX1&&address!=REMOTE_MECH_AUX2)||!psx_netplay_active()||!s||!cpu||
       cpu->gpr[28]!=GP||psx_mod_read_word(s+P2_REMOTE_ACTIVE)!=2u||!remote_mech_identity()||
       cpu->gpr[31]!=(address==REMOTE_MECH_AUX1?0x80021054u:0x80021060u))return;
    const unsigned r=cpu->gpr[4];
    if(!remote_region_active(r))return;
    /* AUX2's original JAL delay slot increments s0 before callee
     * entry; AUX1's delay slot does not. Recover the exact current entry. */
    const uint32_t cursor=cpu->gpr[16]-(address==REMOTE_MECH_AUX2?1u:0u);
    if(cursor<REGION_LIST||cursor>=REGION_LIST+36u||psx_mod_read_byte(cursor)!=r)return;
    cpu->gpr[4]=36u; /* native target's proven invalid-region early return */
    if(trace())fprintf(stderr,"BTJ_P2_REMOTE_MECH_AUX_SKIP tick=%u region=%u handler=%u\n",
       psx_netplay_sim_tick(),r,address==REMOTE_MECH_AUX1?1u:2u);
}
static void remote_mech_fatal_tail(CPUState *cpu,uint32_t address) {
    unsigned r,j;
    if(address==REMOTE_MECH_FATAL_TAIL&&remote_mech_context(cpu,&r,&j)&&
       cpu->gpr[22]==2u&&psx_mod_read_byte(MECHANIC_TYPE+r*32u+j)==2u&&
       identity(0x80044b90u,fatal_tail_sha))cpu->gpr[2]=1u;
}
/* Original Level01 type0 mechanism's second contact test uses four
 * native transformed model vertices and GTE NCLIP orientation tests.
 * Reuse the actual resident polygon and original root/height window;
 * leave the original P1 branch and original mechanism movement intact.
 * Scope: only already-evaluated native polygons; the swept branch and
 * P1-gated/remote polygon generation require later integration. */
static uint32_t trap_local_point(uint32_t x,uint32_t z) {
    return (uint16_t)((x&0x3fffu)-8192u)|((uint32_t)(uint16_t)((z&0x3fffu)-8192u)<<16);
}
static int64_t trap_cross(uint32_t p,uint32_t a,uint32_t b) {
    const int64_t x=(int16_t)p,z=(int16_t)(p>>16);
    return ((int64_t)(int16_t)a-x)*((int64_t)(int16_t)(b>>16)-z)-
           ((int64_t)(int16_t)(a>>16)-z)*((int64_t)(int16_t)b-x);
}
static int trap_inside_n(uint32_t p,const uint32_t *vertices,unsigned count) {
    if(count!=4u&&count!=5u)return 0;
    int pos=0,neg=0;
    int64_t area=0;
    for(unsigned k=0;k<count;++k) {
        const int64_t a=trap_cross(p,vertices[k],vertices[(k+1u)%count]);
        if(a<INT32_MIN||a>INT32_MAX)return 0;
        pos|=a>0;neg|=a<0;
        area+=trap_cross(vertices[0],vertices[k],vertices[(k+1u)%count]);
    }
    return area!=0&&!(pos&&neg);
}
static int trap_inside(uint32_t p,const uint32_t vertices[4]) {return trap_inside_n(p,vertices,4u);}
/* Native swept branch has two actual transformed line segments.
 * For P2-only appended slots, supply the P2 previous/current draw
 * points to the original NCLIP calls and subsequent native sign tests.
 * No global P1 position, native geometry or damage result is seeded. */
static void dual_swept_gate(CPUState *cpu,uint32_t address) {
    unsigned r,j;
    if(moving_p2_only_context(cpu)||!original_moving_context(cpu,&r,&j)||
       !regen_census()||!identity(0x80060b2cu,trap_nclip_sha)||!identity(0x800436c0u,swept_old_sha)||
       !identity(0x80043844u,swept_new_sha)||!identity(0x80043880u,swept_branch_sha)||
       !identity(0x800438d8u,swept_debit_sha))return;
    const uint32_t s=private_storage,tick=psx_netplay_sim_tick(),sp=cpu->gpr[29],id=r*32u+j;
    const uint32_t p2=enemy_target_root(tick),p1=psx_mod_read_word(ROOT_SLOT),prev=psx_mod_read_word(s+P2_PREVIOUS_TICK),
        draw=psx_mod_read_word(s+P2_COMBAT_DRAW);
    if(!p2_moving_contact_ready(cpu,p2)||!ram(p1,NODE_BYTES)||!prev||draw-prev<1u||draw-prev>6u||
       horizontal_distance(p2,psx_mod_read_word(s+P2_PREVIOUS_X),psx_mod_read_word(s+P2_PREVIOUS_Z))>1048576u)return;
    const uint32_t oldp=trap_local_point(psx_mod_read_word(s+P2_PREVIOUS_X),psx_mod_read_word(s+P2_PREVIOUS_Z)),
        newp=trap_local_point(psx_mod_read_word(p2+0x18u),psx_mod_read_word(p2+0x20u)),
        a=psx_mod_read_word(sp+0x228u),b=psx_mod_read_word(sp+0x230u),tag=SWEEP_DUAL_TAG|(id+1u);
    if(address==SWEEP_OLD_GATE) {
        psx_mod_write_word(s+P2_SWEEP_TAG,0u);
        const uint32_t p1prev=trap_local_point(psx_mod_read_word(0x800b3afcu),psx_mod_read_word(0x800b3b04u));
        const int64_t c=trap_cross(oldp,a,b),d=trap_cross(p1prev,a,b);
        if(cpu->gpr[4]!=p1prev||psx_mod_read_word(sp+0x240u)!=p1prev||a==b||
           c<INT32_MIN||c>INT32_MAX||d<INT32_MIN||d>INT32_MAX)return;
        psx_mod_write_word(s+P2_SWEEP_OLD,(uint32_t)c);
        psx_mod_write_word(s+P2_SWEEP_NEW,(uint32_t)d); /* expected original P1 old result */
        psx_mod_write_word(s+P2_SWEEP_TAG,tag);psx_mod_write_word(s+P2_SWEEP_TICK,tick);
        return; /* never change P1 native input */
    }
    if(psx_mod_read_word(s+P2_SWEEP_TAG)!=tag||psx_mod_read_word(s+P2_SWEEP_TICK)!=tick)return;
    const uint32_t p1now=trap_local_point(psx_mod_read_word(p1+0x18u),psx_mod_read_word(p1+0x20u));
    const int64_t c=trap_cross(newp,a,b),d=trap_cross(p1now,a,b);
    if(address==SWEEP_NEW_GATE) {
        if(cpu->gpr[30]!=psx_mod_read_word(s+P2_SWEEP_NEW)||cpu->gpr[4]!=p1now||
           psx_mod_read_word(sp+0x248u)!=p1now||a==b||c<INT32_MIN||c>INT32_MAX||d<INT32_MIN||d>INT32_MAX){
            psx_mod_write_word(s+P2_SWEEP_TAG,0u);return;
        }
        psx_mod_write_word(s+P2_SWEEP_NEW,(uint32_t)c);
#if defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_DUAL_MOVING_ONLY)
        fixture_sweep_observe(tick,id,a,b,psx_mod_read_word(sp+0x280u),psx_mod_read_word(sp+0x284u),psx_mod_read_word(sp+0x288u));
#endif
        return;
    }
    if(address!=SWEEP_DUAL_DECISION)return;
    psx_mod_write_word(s+P2_SWEEP_TAG,0u);
    const uint32_t old=psx_mod_read_word(s+P2_SWEEP_OLD),now=psx_mod_read_word(s+P2_SWEEP_NEW);
    const int64_t ca=trap_cross(oldp,newp,a),cb=trap_cross(oldp,newp,b);
    /* Both exact original P1 NCLIP results were checked, using the
     * actual native old/new endpoints. Evaluate identical signed
     * predicates independently for P2; preserve P1 registers/branch. */
    if(c<INT32_MIN||c>INT32_MAX||d<INT32_MIN||d>INT32_MAX||now!=(uint32_t)c||cpu->gpr[18]!=(uint32_t)d||
       psx_mod_read_word(sp+0x248u)!=p1now||!((old^now)&0x80000000u)||
       ca<INT32_MIN||ca>INT32_MAX||cb<INT32_MIN||cb>INT32_MAX||!(((uint32_t)ca^(uint32_t)cb)&0x80000000u)||
       !identity(0x80032c2cu,hurt_fallback_sha))return;
    uint32_t length=0,frame=frame_for(P2_TRAP_HURT_STATE,0u,&length);
    if(!frame||!frame_valid(frame,NULL))return;
#ifdef BTJ_COOP_NATIVE_INTEGRATED
    (void)native_effect_queue(3u,r*32u+j,0u,tick);
    return;
#else
    const unsigned hp=psx_mod_read_word(s+P2_HEALTH),next=hp>16u?hp-16u:0u;
    psx_mod_write_word(s+P2_HEALTH,next);
    psx_mod_write_word(s+P2_POSE_STATE,P2_TRAP_HURT_STATE);psx_mod_write_word(s+P2_POSE_FRAME,0u);
    count_target(P2_TRAP_HITS);count_target(P2_SWEPT_HITS);
    if(trace())fprintf(stderr,"BTJ_P2_DUAL_SWEPT_DAMAGE tick=%u region=%u slot=%u hp=%u/%u p1hp=%d signs=%08x/%08x/%08x p1signs=%08x/%08x pose=%u clip=%u\n",
       tick,r,j,hp,next,terrain_s16(GP+0x2bcu),old,now,(uint32_t)ca^(uint32_t)cb,cpu->gpr[30],cpu->gpr[18],P2_TRAP_HURT_STATE,length);
#endif
}
static void remote_swept_gate(CPUState *cpu,uint32_t address) {
    unsigned r,j;
    if(!moving_p2_only_context(cpu)) {
        if(address==SWEEP_OLD_GATE||address==SWEEP_NEW_GATE)dual_swept_gate(cpu,address);
        return;
    }
    if(!mechanic_slot_context(cpu,&r,&j)||
       !identity(0x80060b2cu,trap_nclip_sha)||!identity(0x800436c0u,swept_old_sha)||
       !identity(0x80043844u,swept_new_sha)||!identity(0x80043880u,swept_branch_sha)||
       !identity(0x800438b0u,swept_last_sha)||!identity(0x800438d8u,swept_debit_sha))return;
    const uint32_t s=private_storage,tick=psx_netplay_sim_tick(),sp=cpu->gpr[29],id=r*32u+j;
    const uint32_t p2=enemy_target_root(tick),prev=psx_mod_read_word(s+P2_PREVIOUS_TICK),
        draw=psx_mod_read_word(s+P2_COMBAT_DRAW);
    if(!p2||!prev||draw-prev<1u||draw-prev>6u||
       horizontal_distance(p2,psx_mod_read_word(s+P2_PREVIOUS_X),psx_mod_read_word(s+P2_PREVIOUS_Z))>1048576u) {
        psx_mod_write_word(s+P2_SWEEP_TAG,0u);
        if(address==SWEEP_CONTACT_GATE)cpu->gpr[2]=0u;
        return;
    }
    const uint32_t oldp=trap_local_point(psx_mod_read_word(s+P2_PREVIOUS_X),psx_mod_read_word(s+P2_PREVIOUS_Z)),
        newp=trap_local_point(psx_mod_read_word(p2+0x18u),psx_mod_read_word(p2+0x20u));
    const uint32_t a=psx_mod_read_word(sp+0x228u),b=psx_mod_read_word(sp+0x230u);
    if(address==SWEEP_OLD_GATE) {
        psx_mod_write_word(s+P2_SWEEP_TAG,0u);
        const int64_t c=trap_cross(oldp,a,b);
        if(a==b||c<INT32_MIN||c>INT32_MAX)return;
        psx_mod_write_word(s+P2_SWEEP_OLD,(uint32_t)c);
        psx_mod_write_word(s+P2_SWEEP_TAG,id+1u);psx_mod_write_word(s+P2_SWEEP_TICK,tick);
        cpu->gpr[4]=oldp; /* original first NCLIP's point argument */
        return;
    }
    if(psx_mod_read_word(s+P2_SWEEP_TAG)!=id+1u||psx_mod_read_word(s+P2_SWEEP_TICK)!=tick) {
        if(address==SWEEP_CONTACT_GATE)cpu->gpr[2]=0u;
        return;
    }
    if(address==SWEEP_NEW_GATE) {
        const int64_t c=trap_cross(newp,a,b);
        if(cpu->gpr[30]!=psx_mod_read_word(s+P2_SWEEP_OLD)||a==b||c<INT32_MIN||c>INT32_MAX) {
            psx_mod_write_word(s+P2_SWEEP_TAG,0u);return;
        }
        psx_mod_write_word(s+P2_SWEEP_NEW,(uint32_t)c);
        /* Original later pair of NCLIPs reads these two local stack
         * words. The second polygon branch rewrites both independently. */
        psx_mod_write_word(sp+0x240u,oldp);psx_mod_write_word(sp+0x248u,newp);
        cpu->gpr[4]=newp;
#if defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_REMOTE_SWEPT_ONLY)
        fixture_sweep_observe(tick,id,a,b,psx_mod_read_word(sp+0x280u),psx_mod_read_word(sp+0x284u),psx_mod_read_word(sp+0x288u));
#endif
        return;
    }
    if(address!=SWEEP_CONTACT_GATE)return;
    const int64_t c=trap_cross(oldp,newp,a),d=trap_cross(oldp,newp,b);
    const uint32_t result=cpu->gpr[2],first=cpu->gpr[17],old=cpu->gpr[30],now=cpu->gpr[18];
    cpu->gpr[2]=0u; /* use original bgez to skip P1 debit, always */
    psx_mod_write_word(s+P2_SWEEP_TAG,0u);
    const uint32_t x=psx_mod_read_word(sp+0x280u),y=psx_mod_read_word(sp+0x284u),z=psx_mod_read_word(sp+0x288u);
    const int64_t dy=(int64_t)(int32_t)psx_mod_read_word(p2+0x1cu)-(int32_t)y;
    if(c<INT32_MIN||c>INT32_MAX||d<INT32_MIN||d>INT32_MAX||
       first!=(uint32_t)c||result!=((uint32_t)c^(uint32_t)d)||
       old!=psx_mod_read_word(s+P2_SWEEP_OLD)||now!=psx_mod_read_word(s+P2_SWEEP_NEW)||
       !((old^now)&0x80000000u)||!(result&0x80000000u)||
       psx_mod_read_word(sp+0x240u)!=oldp||psx_mod_read_word(sp+0x248u)!=newp||
       horizontal_distance(p2,x,z)>799999u||dy<-389||dy>199||
       psx_mod_read_word(s+P2_POSE_STATE)==P2_TRAP_HURT_STATE||
       !identity(0x80032c2cu,hurt_fallback_sha))return;
    uint32_t length=0,frame=frame_for(P2_TRAP_HURT_STATE,0u,&length);
    if(!frame||!frame_valid(frame,NULL))return;
#ifdef BTJ_COOP_NATIVE_INTEGRATED
    (void)native_effect_queue(3u,r*32u+j,remote_moving_context(cpu)?2u:0u,tick);
    return;
#else
    const unsigned hp=psx_mod_read_word(s+P2_HEALTH),next=hp>16u?hp-16u:0u;
    psx_mod_write_word(s+P2_HEALTH,next);
    psx_mod_write_word(s+P2_POSE_STATE,P2_TRAP_HURT_STATE);psx_mod_write_word(s+P2_POSE_FRAME,0u);
    count_target(P2_TRAP_HITS);count_target(P2_SWEPT_HITS);
    if(remote_moving_context(cpu))count_target(P2_REMOTE_MOVING_HITS);
    if(local_moving_context(cpu)&&trace())fprintf(stderr,"BTJ_P2_LOCAL_SWEPT_DAMAGE tick=%u region=%u slot=%u hp=%u/%u p1hp=%d\n",
       tick,r,j,hp,next,terrain_s16(GP+0x2bcu));
    if(trace())fprintf(stderr,"BTJ_P2_SWEPT_DAMAGE tick=%u region=%u slot=%u hp=%u/%u p1hp=%d signs=%08x/%08x/%08x dy=%d pose=%u clip=%u\n",
       tick,r,j,hp,next,terrain_s16(GP+0x2bcu),old,now,result,(int)dy,P2_TRAP_HURT_STATE,length);
#endif
}
static void trap_polygon_apply(CPUState *cpu,uint32_t address) {
    const uint32_t s=private_storage,tick=psx_netplay_sim_tick(),p2=enemy_target_root(tick);
    if(address!=TRAP_POLYGON_GATE||!p2||!cpu||cpu->gpr[28]!=GP||
       cpu->gpr[22]!=0u||!ram(cpu->gpr[29],856u)||
       psx_mod_read_word(cpu->gpr[29]+0x354u)!=0x80021048u||
       !regen_census()||!identity(0x80021034u,trap_call_sha)||!identity(0x80042948u,trap_entry_sha)||
       !identity(0x800439e4u,trap_distance_sha)||!identity(0x80043a00u,trap_height_sha)||
       !identity(0x80043c1cu,trap_polygon_sha)||!identity(0x80043c70u,trap_hit_guard_sha)||
       !identity(0x80043c94u,trap_debit_sha)||!identity(0x80060b2cu,trap_nclip_sha))return;
    const uint32_t sp=cpu->gpr[29],p1=psx_mod_read_word(ROOT_SLOT);
    const unsigned r=psx_mod_read_word(sp+0x298u),j=psx_mod_read_word(sp+0x2a0u);
    if(r>=36u||j>=32u||j>=psx_mod_read_byte(MECHANIC_COUNT+r)||
       !ram(p1,NODE_BYTES)||psx_mod_read_byte(MECHANIC_TYPE+r*32u+j)!=0u)return;
    const uint32_t p1local=psx_mod_read_word(sp+0x248u);
    if(p1local!=trap_local_point(psx_mod_read_word(p1+0x18u),psx_mod_read_word(p1+0x20u)))return;
    const uint32_t vertices[4]={psx_mod_read_word(sp+0x228u),psx_mod_read_word(sp+0x230u),
                                psx_mod_read_word(sp+0x238u),psx_mod_read_word(sp+0x240u)};
    const unsigned regs[4]={30u,18u,17u,2u};
    for(unsigned k=0;k<4;++k)if(trap_cross(p1local,vertices[k],vertices[(k+1u)%4u])!=(int32_t)cpu->gpr[regs[k]])return;
    const uint32_t x=psx_mod_read_word(sp+0x280u),y=psx_mod_read_word(sp+0x284u),z=psx_mod_read_word(sp+0x288u);
#if defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_TRAP_ONLY)
    fixture_trap_observe(tick,r*32u+j,vertices,x,z);
#endif
    const int64_t dy=(int64_t)(int32_t)psx_mod_read_word(p2+0x1cu)-(int32_t)y;
    if(horizontal_distance(p2,x,z)>799999u||dy<-389||dy>199||
       psx_mod_read_word(s+P2_POSE_STATE)==P2_TRAP_HURT_STATE||
       !trap_inside(trap_local_point(psx_mod_read_word(p2+0x18u),psx_mod_read_word(p2+0x20u)),vertices)||
       !identity(0x80032c2cu,hurt_fallback_sha))return;
    uint32_t length=0,frame=frame_for(P2_TRAP_HURT_STATE,0u,&length);
    if(!frame||!frame_valid(frame,NULL))return;
#ifdef BTJ_COOP_NATIVE_INTEGRATED
    (void)native_effect_queue(2u,r*32u+j,remote_moving_context(cpu)?2u:0u,tick);
    return;
#else
    const unsigned hp=psx_mod_read_word(s+P2_HEALTH),next=hp>16u?hp-16u:0u;
    psx_mod_write_word(s+P2_HEALTH,next);
    psx_mod_write_word(s+P2_POSE_STATE,P2_TRAP_HURT_STATE);
    psx_mod_write_word(s+P2_POSE_FRAME,0u);
    count_target(P2_TRAP_HITS);
    if(remote_moving_context(cpu))count_target(P2_REMOTE_MOVING_HITS);
    if(local_moving_context(cpu)&&trace())fprintf(stderr,"BTJ_P2_LOCAL_TRAP_DAMAGE tick=%u region=%u slot=%u hp=%u/%u p1hp=%d\n",
       tick,r,j,hp,next,terrain_s16(GP+0x2bcu));
    if(trace())fprintf(stderr,"BTJ_P2_TRAP_DAMAGE tick=%u region=%u slot=%u hp=%u/%u p1hp=%d dy=%d pose=%u clip=%u\n",
       tick,r,j,hp,next,terrain_s16(GP+0x2bcu),(int)dy,P2_TRAP_HURT_STATE,length);
#endif
}
static void trap_polygon_gate(CPUState *cpu,uint32_t address) {
    trap_polygon_apply(cpu,address);
    if(address==TRAP_POLYGON_GATE&&moving_p2_only_context(cpu)&&identity(0x80043c1cu,trap_polygon_sha)) {
        cpu->gpr[30]=1u;cpu->gpr[18]=UINT32_MAX;
    }
}
/* Original Level01 type2 fatal mechanism: four five-vertex polygons
 * rotated in quarter-turn steps, native open phase byte zero. Keep the
 * one original mechanism pass and each native P1 branch untouched. A
 * qualified grounded P2 contact enters its existing personal death/
 * checkpoint path (no original P1/global death flag or health write). */
static void fatal_polygon_apply(CPUState *cpu,uint32_t address) {
    unsigned orientation;
    switch(address) {
        case FATAL_GATE_0:orientation=0u;break;
        case FATAL_GATE_1:orientation=1u;break;
        case FATAL_GATE_2:orientation=2u;break;
        case FATAL_GATE_3:orientation=3u;break;
        default:return;
    }
    const uint32_t s=private_storage,tick=psx_netplay_sim_tick(),p2=enemy_target_root(tick);
    if(!p2||!cpu||cpu->gpr[28]!=GP||cpu->gpr[22]!=2u||
       !ram(cpu->gpr[29],856u)||psx_mod_read_word(cpu->gpr[29]+0x354u)!=0x80021048u||
       !regen_census()||!identity(0x80021034u,trap_call_sha)||!identity(0x80042948u,trap_entry_sha)||
       !identity(0x80043174u,fatal_dispatch_sha)||!identity(0x80043f2cu,fatal_range_sha)||
       !identity(0x80043f40u,fatal_open_sha)||!identity(0x80044b90u,fatal_tail_sha)||
       !identity(0x80044bf8u,fatal_death_sha)||!identity(0x80060b2cu,trap_nclip_sha))return;
    static const uint32_t starts[4]={0x80044254u,0x80044534u,0x80044818u,0x80044b00u};
    const char *sha=orientation==0u?fatal_polygon0_sha:orientation==3u?fatal_polygon3_sha:fatal_polygon12_sha;
    if(!identity(starts[orientation],sha))return;
    const uint32_t sp=cpu->gpr[29],p1=psx_mod_read_word(ROOT_SLOT);
    const unsigned r=psx_mod_read_word(sp+0x298u),j=psx_mod_read_word(sp+0x2a0u);
    if(r>=36u||j>=32u||j>=psx_mod_read_byte(MECHANIC_COUNT+r)||!ram(p1,NODE_BYTES))return;
    const unsigned id=r*32u+j;
    if(psx_mod_read_byte(MECHANIC_TYPE+id)!=2u||
       psx_mod_read_word(sp+0x310u)!=MECHANIC_PHASE+id||
       psx_mod_read_byte(MECHANIC_PHASE+id)!=0u)return;
    const uint32_t p1local=psx_mod_read_word(sp+0x250u);
    if(p1local!=trap_local_point(psx_mod_read_word(p1+0x18u),psx_mod_read_word(p1+0x20u)))return;
    const uint32_t vertices[5]={psx_mod_read_word(sp+0x228u),psx_mod_read_word(sp+0x230u),
        psx_mod_read_word(sp+0x238u),psx_mod_read_word(sp+0x240u),psx_mod_read_word(sp+0x248u)};
    const unsigned regs[5]={30u,18u,17u,16u,2u};
    /* Five original NCLIP results: jal delay slots preserve the four
     * preceding results in fp/s2/s1/s0, final result in v0. */
    for(unsigned k=0;k<5;++k)if(trap_cross(p1local,vertices[k],vertices[(k+1u)%5u])!=(int32_t)cpu->gpr[regs[k]])return;
    const uint32_t pos=MECHANIC_POS+id*16u,x=psx_mod_read_word(pos),z=psx_mod_read_word(pos+8u);
#if defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_FATAL_ONLY)
    fixture_fatal_observe(tick,id,orientation,vertices,x,psx_mod_read_word(pos+4u),z);
#endif
    const unsigned state=psx_mod_read_word(s+P2_POSE_STATE);
    if((state!=P2_IDLE_STATE&&state!=P2_DIRECTION_STATE)||psx_mod_read_word(s+P2_FALL_STEPS)||
       psx_mod_read_word(s+P2_DEATH_HANDLED)||
       !psx_mod_read_word(s+P2_LIVES)||horizontal_distance(p2,x,z)>1599999u||
       !trap_inside_n(trap_local_point(psx_mod_read_word(p2+0x18u),psx_mod_read_word(p2+0x20u)),vertices,5u))return;
#ifdef BTJ_COOP_NATIVE_INTEGRATED
    if(!psx_mod_read_word(s+INTEGRATED_DEATH_PENDING))
        (void)native_effect_queue(4u,id,psx_mod_read_word(s+P2_REMOTE_ACTIVE)==2u&&remote_region_active(r)?4u:0u,tick);
    return;
#else
    const uint32_t hp=psx_mod_read_word(s+P2_HEALTH);
    psx_mod_write_word(s+P2_HEALTH,0u);
    count_target(P2_FATAL_HITS);
    if(psx_mod_read_word(s+P2_REMOTE_ACTIVE)==2u&&remote_region_active(r))count_target(P2_REMOTE_MECH_FATAL);
    psx_mod_write_word(s+P2_FATAL_LAST_ID,id+1u);
    psx_mod_write_word(s+P2_FATAL_TICK,tick);
    if(trace())fprintf(stderr,"BTJ_P2_FATAL_TRAP tick=%u region=%u slot=%u orientation=%u hp=%u/%u lives=%u p1hp=%d\n",
       tick,r,j,orientation,hp,psx_mod_read_word(s+P2_HEALTH),(unsigned)psx_mod_read_word(s+P2_LIVES),terrain_s16(GP+0x2bcu));
#endif
}
static void fatal_polygon_gate(CPUState *cpu,uint32_t address) {
    /* First consume the actual five original NCLIP results for P2.
     * Appended geometry exists solely for P2: prohibit P1 false
     * contacts from its wrapped region-local coordinates. Opposing
     * scratch signs make the original P1 polygon branch reject. */
    fatal_polygon_apply(cpu,address);
    unsigned r,j;
    if(!remote_mech_context(cpu,&r,&j)||cpu->gpr[22]!=2u||
       psx_mod_read_byte(MECHANIC_TYPE+r*32u+j)!=2u)return;
    const int exact=(address==FATAL_GATE_0&&identity(0x80044254u,fatal_polygon0_sha))||
       (address==FATAL_GATE_1&&identity(0x80044534u,fatal_polygon12_sha))||
       (address==FATAL_GATE_2&&identity(0x80044818u,fatal_polygon12_sha))||
       (address==FATAL_GATE_3&&identity(0x80044b00u,fatal_polygon3_sha));
    if(exact){cpu->gpr[30]=1u;cpu->gpr[18]=UINT32_MAX;}
}
static void regen_p2(CPUState *cpu,uint32_t tick) {
    const uint32_t s=private_storage,root=psx_mod_read_word(s);
#ifdef BTJ_COOP_NATIVE_INTEGRATED
    if(!effect_scope_ready(cpu)||!psx_mod_read_word(s+P2_HEALTH)||
       root<private_heap||root>private_end-NODE_BYTES||!regen_census())return;
    /* Candidate selection uses real native station table; full contact,
     * eligibility, stock decrement, HP cap and HUD run in the original spans. */
    for(unsigned r=0;r<PICKUP_REGIONS;++r)for(unsigned j=0;j<psx_mod_read_byte(MECHANIC_COUNT+r);++j) {
        const unsigned id=r*PICKUP_SLOTS+j;
        if(psx_mod_read_byte(MECHANIC_TYPE+id)!=1u)continue;
        const uint32_t pos=MECHANIC_POS+id*16u;
        if(horizontal_distance(root,psx_mod_read_word(pos),psx_mod_read_word(pos+8u))>1000000u)continue;
        NativeEffect out={0};const uint32_t before=psx_mod_read_word(s+P2_CRYSTAL_BALANCE);
        if(!native_station_effect(cpu,r,j,&out))return;
        if(out.stock<before)psx_mod_counter_add("btj.ingress.p2_native_regeneration",1);
    }
    (void)tick;
#else
    (void)cpu;
    const uint32_t hp=psx_mod_read_word(s+P2_HEALTH),crystals=psx_mod_read_word(s+P2_CRYSTAL_BALANCE);
    const uint32_t spent=psx_mod_read_word(s+P2_CRYSTAL_SPENT);
    if(!hp||hp>=255u||!crystals||crystals>INT32_MAX||spent==UINT32_MAX||
       (psx_mod_read_word(GP+0x2e8u)&3u)||psx_mod_read_word(s+P2_GROUND_VALID)!=1u||
       psx_mod_read_word(s+P2_GROUND_SAMPLE_OK)!=1u||
       root<private_heap||root>private_end-NODE_BYTES)return;
    if(!regen_census()||!identity(0x80042988u,regen_table_sha)||
       !identity(0x80042a04u,regen_pos_sha)||!identity(0x80043174u,regen_type_sha)||
       !identity(0x80043e24u,regen_contact_sha)||!identity(0x80043e94u,regen_use_sha)||
       !identity(0x80043ebcu,regen_debit_sha))return;
    /* The original station uses horizontal squared XZ <= 65535, not
     * an inventory action or an arbitrary radial health pickup. P2
     * uses its actual world X/Z; P1's native mechanic loop already ran.
     * Only one station debit per native step even under overlapping
     * contacts; the two Level01 stations are far apart. */
    for(unsigned r=0;r<PICKUP_REGIONS;++r)for(unsigned j=0;j<psx_mod_read_byte(MECHANIC_COUNT+r);++j) {
        const unsigned id=r*PICKUP_SLOTS+j;
        if(psx_mod_read_byte(MECHANIC_TYPE+id)!=1u)continue;
        const uint32_t pos=MECHANIC_POS+id*16u;
        const int64_t dx=(int64_t)(int32_t)psx_mod_read_word(root+0x18u)-(int32_t)psx_mod_read_word(pos);
        const int64_t dz=(int64_t)(int32_t)psx_mod_read_word(root+0x20u)-(int32_t)psx_mod_read_word(pos+8u);
        if(dx<-255||dx>255||dz<-255||dz>255||dx*dx+dz*dz>REGEN_RADIUS2)continue;
        const uint32_t healed=hp+8u>255u?255u:hp+8u;
        psx_mod_write_word(s+P2_CRYSTAL_BALANCE,crystals-1u);
        psx_mod_write_word(s+P2_HEALTH,healed);
        psx_mod_write_word(s+P2_CRYSTAL_SPENT,spent+1u);
        psx_mod_counter_add("btj.ingress.p2_native_regeneration",1);
        if(trace())fprintf(stderr,"BTJ_P2_REGEN tick=%u region=%u slot=%u hp=%u/%u crystals=%u/%u spent=%u\n",
            (unsigned)tick,r,j,(unsigned)hp,(unsigned)healed,(unsigned)crystals,(unsigned)(crystals-1u),(unsigned)(spent+1u));
        return;
    }
#endif
}
/* Original checkpoint state is canonical native memory, used by P1's
 * real respawn. P2 never runs the original whole-world respawn routine. */
static int checkpoint_ready(void) {
    return identity(0x80045640u,checkpoint_entry_sha)&&
           identity(0x80045780u,checkpoint_commit_sha)&&
           identity(0x800228c0u,checkpoint_restore_sha)&&
           identity(0x8002292cu,checkpoint_health_sha);
}
/* The original region render/interaction loop advances state1 timers only
 * in P1's current region list. In a shared online world, a remote marker
 * cannot wait indefinitely for P1's camera: advance only type1 timers that
 * the native pass did NOT visit, exactly once at the admitted post-edge.
 * Reuse the native decrement-to-zero rule; never force an available state. */
/* P1's original checkpoint stores local-root Y, whereas P2 stores
 * sampled world floor Y. Cache an actual terrain sample by common X/Z,
 * never interpret NATIVE_CHECKPOINT+4 as a universal floor. */
static void set_p1_checkpoint_cache(uint32_t x,uint32_t y,uint32_t z) {
    const uint32_t s=private_storage;
    uint32_t region;
    if((int32_t)y<-32768||(int32_t)y>32767||!terrain_tile_safe(x,z,&region))return;
    psx_mod_write_word(s+P1_CP_X,x);psx_mod_write_word(s+P1_CP_GROUND,y);
    psx_mod_write_word(s+P1_CP_Z,z);psx_mod_write_word(s+P1_CP_VALID,1u);
}
static void cache_p1_checkpoint(CPUState *cpu) {
    const uint32_t s=private_storage,x=psx_mod_read_word(NATIVE_CHECKPOINT),
      z=psx_mod_read_word(NATIVE_CHECKPOINT+8u);
    if(!checkpoint_ready())return;
    if(psx_mod_read_word(s+P1_CP_VALID)==1u&&psx_mod_read_word(s+P1_CP_X)==x&&
       psx_mod_read_word(s+P1_CP_Z)==z)return;
    psx_mod_write_word(s+P1_CP_VALID,0u);
    uint32_t floor;
    if(native_ground_height(cpu,x,z,&floor))set_p1_checkpoint_cache(x,floor,z);
}
static void write_u16(uint32_t address,unsigned value) {
    psx_mod_write_byte(address,(uint8_t)value);
    psx_mod_write_byte(address+1u,(uint8_t)(value>>8));
}
/* The native death branch is the last safe edge before its single-player
 * life/continue debit, camera/death sequence and whole-world reset. Restore
 * P1 only, then let its existing zero-flag branch skip the global path.
 * No guest re-entry or PC redirection from the instruction callback. */
static void p1_death_gate(CPUState *cpu,uint32_t address) {
    const uint32_t s=private_storage,tick=psx_netplay_sim_tick();
    if(address!=P1_DEATH_GATE||!psx_netplay_active()||!s||!cpu||cpu->gpr[28]!=GP||
       cpu->gpr[2]!=1u||psx_mod_read_byte(GP+0x280u)!=1u||
       psx_mod_read_word(GP+0x804u)!=1u||psx_mod_read_word(GP+0x258u)!=UINT32_MAX||
       psx_mod_read_word(GP+0x194u)||psx_mod_read_word(GP+0x16cu)||
       psx_mod_read_word(s+P2_READY)!=1u||psx_mod_read_word(s+P2_PICKUP_INIT)!=1u)return;
    const unsigned lives=psx_mod_read_byte(GP+0x27cu);
    if(lives<=1u||lives>99u)return; /* common continue/last-life policy later */
    if(!checkpoint_ready()||!identity(0x80022338u,p1_death_branch_sha)||
       !identity(0x8002235cu,p1_death_debit_sha)||!identity(0x800224d8u,p1_death_skip_sha)||
       !identity(0x80021c10u,p1_draw_projection_sha)||!identity(0x8002290cu,p1_reset_fields_sha)||
       !identity(0x80022994u,p1_reset_pose_sha))return;
    const uint32_t root=psx_mod_read_word(ROOT_SLOT),x=psx_mod_read_word(NATIVE_CHECKPOINT),
                   z=psx_mod_read_word(NATIVE_CHECKPOINT+8u);
    uint32_t region;
    if(!ram(root,NODE_BYTES)||psx_mod_read_word(P1_TABLE)!=root||
       psx_mod_read_word(s+P1_CP_VALID)!=1u||psx_mod_read_word(s+P1_CP_X)!=x||
       psx_mod_read_word(s+P1_CP_Z)!=z||psx_mod_read_word(s+P1_IDLE_VALID)!=1u||
       !terrain_tile_safe(x,z,&region)) {
        if(trace())fprintf(stderr,"BTJ_P1_RESPAWN_REJECT tick=%u cache=%u idle=%u\n",
            (unsigned)tick,(unsigned)psx_mod_read_word(s+P1_CP_VALID),(unsigned)psx_mod_read_word(s+P1_IDLE_VALID));
        return;
    }
    const uint32_t floor=psx_mod_read_word(s+P1_CP_GROUND),anim=psx_mod_read_word(s+P1_IDLE_Y);
    if((int32_t)floor<-32768||(int32_t)floor>32767||(int32_t)anim<-4096||(int32_t)anim>4096)return;
    const uint32_t ox=psx_mod_read_word(0x80073944u),oy=psx_mod_read_word(0x80073948u),oz=psx_mod_read_word(0x8007394cu);
    const uint32_t oldlocal[3]={psx_mod_read_word(root+0x18u)-ox,
                               psx_mod_read_word(root+0x1cu),psx_mod_read_word(root+0x20u)-oz};
    const uint32_t newlocal[3]={x-ox,floor+anim-oy,z-oz};
    /* Enemy pass runs before the next original player draw. Translate
     * only the existing actual body anchor table from its verified root,
     * so enemies cannot hit stale coordinates at the dead location. */
    for(unsigned k=0;k<3;++k)if(psx_mod_read_word(DRAW_OUTPUT+k*4u)!=oldlocal[k]) {
        if(trace())fprintf(stderr,"BTJ_P1_RESPAWN_REJECT tick=%u stale_p1_anchor=%u\n",(unsigned)tick,k);
        return;
    }
    for(unsigned i=0;i<BODY_PARTS;++i)for(unsigned k=0;k<3;++k) {
        const int64_t d=(int64_t)(int32_t)psx_mod_read_word(DRAW_OUTPUT+i*16u+k*4u)-
                        (int32_t)oldlocal[k];
        if(d<-4096||d>4096)return;
    }
    const unsigned oldhp=(unsigned)(uint16_t)terrain_s16(GP+0x2bcu);
    const uint32_t old_count=psx_mod_read_word(s+P1_RESPAWNS);
    if(old_count==UINT32_MAX)return;
    for(unsigned i=0;i<BODY_PARTS;++i)for(unsigned k=0;k<3;++k) {
        const uint32_t a=DRAW_OUTPUT+i*16u+k*4u;
        psx_mod_write_word(a,psx_mod_read_word(a)+newlocal[k]-oldlocal[k]);
    }
    psx_mod_write_word(root+0x18u,x);psx_mod_write_word(root+0x1cu,newlocal[1]);
    psx_mod_write_word(root+0x20u,z);psx_mod_write_word(root+0x40u,0x1000u);
    psx_mod_write_word(GP+0x290u,floor);psx_mod_write_word(GP+0x298u,region);
    psx_mod_write_word(GP+0x288u,anim);
    psx_mod_write_byte(GP+0x27cu,(uint8_t)(lives-1u));
    psx_mod_write_byte(GP+0x280u,0u);write_u16(GP+0x27eu,0u);
    write_u16(GP+0x2bcu,255u);write_u16(GP+0x2c4u,255u);
    write_u16(GP+0x2a8u,0xffffu);write_u16(GP+0x6f8u,0u);
    psx_mod_write_word(GP+0x2fc,0x6du);
    static const unsigned reset[]={0x2b4u,0x2b8u,0x2a4u,0x29cu,0x1d0u,0x1ccu,0x84cu,0x824u};
    for(unsigned j=0;j<sizeof reset/sizeof reset[0];++j)psx_mod_write_word(GP+reset[j],0u);
    psx_mod_write_byte(GP+0x34cu,0u);
    psx_mod_write_word(s+P1_RESPAWNS,old_count+1u);psx_mod_write_word(s+P1_RESPAWN_TICK,tick);
    cpu->gpr[2]=0u; /* native beq uses its ordinary non-death destination */
    psx_mod_counter_add("btj.ingress.p1_isolated_respawn",1);
    if(trace())fprintf(stderr,"BTJ_P1_RESPAWN tick=%u hp=%u/255 lives=%u/%u checkpoint=%u xyz=%08x/%08x/%08x p2hp=%u p2lives=%u\n",
       (unsigned)tick,oldhp,lives,lives-1u,(unsigned)psx_mod_read_word(s+P2_CHECKPOINT_ID),x,floor,z,
       (unsigned)psx_mod_read_word(s+P2_HEALTH),(unsigned)psx_mod_read_word(s+P2_LIVES));
}
/* The native loader puts all slots in state1; non-type5 items start
 * timer1. Original pickup pass decrements only P1 visible regions, so a
 * first visit by P2 alone otherwise leaves the item inactive indefinitely.
 * Apply only the exact stock/life initial transition, after contact grants
 * for this update, never reanimate a consumed item or touch P1-owned rows. */
static void pickup_remote_initial_ready(uint32_t root,uint32_t tick) {
    const uint32_t s=private_storage;
    if(!s||root<private_heap||root>private_end-NODE_BYTES||!psx_netplay_active()||
       psx_mod_read_word(GP+0x804u)!=1u||psx_mod_read_word(GP+0x258u)!=UINT32_MAX||
       psx_mod_read_word(0x8007c8d0u)!=1u|| /* actual native countdown delta */
       !psx_mod_read_word(s+P2_HEALTH)||psx_mod_read_word(s+P2_PICKUP_INIT)!=1u||
       !identity(0x80025c08u,"3060b4f448f42ffa3c0d66db6ba3da223f4d1e23a2b09ab8664ce5385877bb2e")||
       !identity(0x80025c44u,"4c2da819a7b9e78ca4bba1b79777d05ece0c3afd89046a874f417c274446cbef")||
       !identity(0x80025c64u,"85741e250c138d107fccbc4c99cfe2367d241a8bac4ae3e02814283a6124910c")||
       !identity(0x80021fc4u,checkpoint_region_loop_sha)||
       !identity(0x80044fdcu,checkpoint_timer_branch_sha)||
       !identity(0x80045004u,checkpoint_timer_store_sha))return;
    const unsigned count=psx_mod_read_byte(REGION_COUNT);
    if(!count||count>PICKUP_REGIONS)return;
    uint64_t visited=0;
    for(unsigned i=0;i<count;++i) {
        const unsigned r=psx_mod_read_byte(REGION_LIST+i);
        if(r>=PICKUP_REGIONS||(visited&(UINT64_C(1)<<r)))return;
        visited|=UINT64_C(1)<<r;
    }
    for(unsigned r=0;r<PICKUP_REGIONS;++r)if(psx_mod_read_byte(PICKUP_COUNT+r)>PICKUP_SLOTS)return;
    for(unsigned r=0;r<PICKUP_REGIONS;++r) {
        if(visited&(UINT64_C(1)<<r))continue;
        for(unsigned j=0;j<psx_mod_read_byte(PICKUP_COUNT+r);++j) {
            const unsigned id=r*PICKUP_SLOTS+j;
            const uint32_t pos=PICKUP_POS+id*16u;
            if((!pickup_units(id)&&!pickup_is_life(id))||psx_mod_read_byte(PICKUP_STATE+id)!=1u||
               psx_mod_read_byte(s+P2_PICKUP_LEDGER+id)||terrain_s16(PICKUP_TIMER+2u*id)!=1||
               horizontal_distance(root,psx_mod_read_word(pos),psx_mod_read_word(pos+8u))>65000000u)continue;
            write_u16(PICKUP_TIMER+2u*id,0u);psx_mod_write_byte(PICKUP_STATE+id,0u);
            psx_mod_counter_add("btj.ingress.remote_pickup_initial_ready",1);
            if(trace())fprintf(stderr,"BTJ_REMOTE_PICKUP_READY tick=%u region=%u slot=%u type=%u timer=1/0\n",tick,r,j,psx_mod_read_byte(PICKUP_TYPE+id)&127u);
        }
    }
}
static void checkpoint_remote_cooldowns(uint32_t tick) {
    if(psx_mod_read_word(GP+0x804u)!=1u||
       !identity(0x80021fc4u,checkpoint_region_loop_sha)||
       !identity(0x80044fdcu,checkpoint_timer_branch_sha)||
       !identity(0x80045004u,checkpoint_timer_store_sha))return;
    const unsigned count=psx_mod_read_byte(GP+0x21du);
    if(!count||count>PICKUP_REGIONS)return;
    uint64_t visited=0;
    for(unsigned i=0;i<count;++i) {
        const unsigned r=psx_mod_read_byte(0x800888d8u+i);
        if(r>=PICKUP_REGIONS||(visited&(UINT64_C(1)<<r)))return;
        visited|=UINT64_C(1)<<r;
    }
    for(unsigned r=0;r<PICKUP_REGIONS;++r) {
        if(visited&(UINT64_C(1)<<r))continue;
        const unsigned n=psx_mod_read_byte(PICKUP_COUNT+r);
        if(n>PICKUP_SLOTS)return; /* caller already checked the full census */
        for(unsigned j=0;j<n;++j) {
            const unsigned id=r*PICKUP_SLOTS+j;
            if((psx_mod_read_byte(PICKUP_TYPE+id)&0x7fu)!=1u||
               psx_mod_read_byte(PICKUP_STATE+id)!=1u)continue;
            const unsigned timer=psx_mod_read_byte(PICKUP_TIMER+2u*id)|
                ((unsigned)psx_mod_read_byte(PICKUP_TIMER+2u*id+1u)<<8);
            /* Original entry/reset timer 80; type1 activation timer 128.
             * Fail closed on malformed or unrelated live state. */
            if(!timer||timer>128u)continue;
            const unsigned next=timer-1u;
            psx_mod_write_byte(PICKUP_TIMER+2u*id,(uint8_t)next);
            psx_mod_write_byte(PICKUP_TIMER+2u*id+1u,(uint8_t)(next>>8));
            if(!next) {
                psx_mod_write_byte(PICKUP_STATE+id,0u);
                psx_mod_counter_add("btj.ingress.remote_checkpoint_ready",1);
                if(trace())fprintf(stderr,"BTJ_CHECKPOINT_READY tick=%u region=%u slot=%u remote=1\n",
                  (unsigned)tick,r,j);
            }
        }
    }
}
static void checkpoint_p2(unsigned id,uint32_t root,uint32_t tick) {
    const uint32_t s=private_storage;
    if((psx_mod_read_byte(PICKUP_TYPE+id)&0x7fu)!=1u||
       psx_mod_read_byte(PICKUP_STATE+id)!=0u||!pickup_contact(root,id)||
       !checkpoint_ready())return;
    /* Native type1 functional tail: a cooldown (not permanent item
     * destruction) and a single canonical respawn XYZ/camera snapshot.
     * P2 floor is independently sampled world Y; P1's existing shared
     * camera values are provisional until peer-local cameras exist. */
    const uint32_t x=psx_mod_read_word(root+0x18u),z=psx_mod_read_word(root+0x20u);
    const uint32_t y=psx_mod_read_word(s+P2_GROUND_Y);
    psx_mod_write_byte(PICKUP_STATE+id,1u);
    psx_mod_write_byte(PICKUP_TIMER+id*2u,128u);
    psx_mod_write_byte(PICKUP_TIMER+id*2u+1u,0u);
    psx_mod_write_word(NATIVE_CHECKPOINT,x);
    psx_mod_write_word(NATIVE_CHECKPOINT+4u,y);
    psx_mod_write_word(NATIVE_CHECKPOINT+8u,z);
    set_p1_checkpoint_cache(x,y,z);
    psx_mod_write_word(GP+0x5acu,psx_mod_read_word(GP+0x740u));
    psx_mod_write_word(GP+0x6b0u,psx_mod_read_word(GP+0x340u));
    psx_mod_write_word(GP+0x590u,psx_mod_read_word(GP+0x35cu));
    psx_mod_write_word(GP+0x5b0u,psx_mod_read_word(GP+0x744u));
    psx_mod_write_word(GP+0x858u,psx_mod_read_word(GP+0x150u));
    psx_mod_write_word(s+P2_CHECKPOINT_ID,id+1u);
    psx_mod_counter_add("btj.ingress.shared_checkpoint_p2",1);
    if(trace())fprintf(stderr,"BTJ_CHECKPOINT tick=%u seat=2 region=%u slot=%u xyz=%08x/%08x/%08x\n",
       (unsigned)tick,id/PICKUP_SLOTS,id%PICKUP_SLOTS,x,y,z);
}
static void observe_checkpoint_p1(uint32_t tick) {
    const uint32_t s=private_storage,x=psx_mod_read_word(NATIVE_CHECKPOINT),
      y=psx_mod_read_word(NATIVE_CHECKPOINT+4u),z=psx_mod_read_word(NATIVE_CHECKPOINT+8u);
    if(x==psx_mod_read_word(s+P2_CHECKPOINT_BEFORE_X)&&
       y==psx_mod_read_word(s+P2_CHECKPOINT_BEFORE_Y)&&
       z==psx_mod_read_word(s+P2_CHECKPOINT_BEFORE_Z))return;
    if(!checkpoint_ready())return;
    /* P1's actual original grant sets state1, timer128. Identify the
     * selected world object, not just any changed position scratch. */
    for(unsigned r=0;r<PICKUP_REGIONS;++r)for(unsigned j=0;j<psx_mod_read_byte(PICKUP_COUNT+r);++j) {
        const unsigned id=r*PICKUP_SLOTS+j;
        if((psx_mod_read_byte(PICKUP_TYPE+id)&0x7fu)!=1u||
           psx_mod_read_byte(PICKUP_STATE+id)!=1u||
           psx_mod_read_byte(PICKUP_TIMER+id*2u)!=128u||
           psx_mod_read_byte(PICKUP_TIMER+id*2u+1u)!=0u)continue;
        const uint32_t pos=PICKUP_POS+id*16u;
        const int64_t dx=(int64_t)(int32_t)x-(int32_t)psx_mod_read_word(pos),
                      dz=(int64_t)(int32_t)z-(int32_t)psx_mod_read_word(pos+8u);
        if(dx<-282||dx>282||dz<-282||dz>282||dx*dx+dz*dz>PICKUP_RADIUS2)continue;
        psx_mod_write_word(s+P2_CHECKPOINT_ID,id+1u);
        psx_mod_counter_add("btj.ingress.shared_checkpoint_p1",1);
        if(trace())fprintf(stderr,"BTJ_CHECKPOINT tick=%u seat=1 region=%u slot=%u xyz=%08x/%08x/%08x\n",
             (unsigned)tick,r,j,x,y,z);
        return;
    }
}
static void respawn_p2(CPUState *cpu,uint32_t tick) {
    const uint32_t s=private_storage,root=psx_mod_read_word(s);
    if(psx_mod_read_word(s+P2_HEALTH)||psx_mod_read_word(s+P2_DEATH_HANDLED)||
       root<private_heap||root>private_end-NODE_BYTES||!checkpoint_ready())return;
    const unsigned lives=psx_mod_read_word(s+P2_LIVES);
    if(!lives||lives>99u)return;
    if(lives==1u) {
        /* Original campaign continue choice needs both-player consensus;
         * stop at zero, no fake auto-continue or global game over. */
        psx_mod_write_word(s+P2_LIVES,0);
        psx_mod_write_word(s+P2_DEATH_HANDLED,1);
        psx_mod_counter_add("btj.ingress.p2_last_life_wait",1);
        return;
    }
    const uint32_t x=psx_mod_read_word(NATIVE_CHECKPOINT),z=psx_mod_read_word(NATIVE_CHECKPOINT+8u);
    uint32_t y=0;
    if(!native_ground_height(cpu,x,z,&y))return;
    const uint32_t count=psx_mod_read_word(s+P2_RESPAWNS);
    if(count==UINT32_MAX)return;
    psx_mod_write_word(root+0x18u,x);
    psx_mod_write_word(root+0x1cu,y+psx_mod_read_word(s+P2_ANIM_Y));
    psx_mod_write_word(root+0x20u,z);
#ifdef BTJ_COOP_TEST_PLATFORM_JUMP_ONLY
    p2_history_reset(s,x,z);
#endif
    psx_mod_write_word(s+P2_SPAWN_X,x);psx_mod_write_word(s+P2_SPAWN_Z,z);
    psx_mod_write_word(s+P2_GROUND_Y,y);psx_mod_write_word(s+P2_VERTICAL_BASE,y);
    psx_mod_write_word(s+P2_GROUND_VALID,1);psx_mod_write_word(s+P2_GROUND_SAMPLE_OK,1);
    psx_mod_write_word(s+P2_POSE_STATE,P2_IDLE_STATE);psx_mod_write_word(s+P2_POSE_FRAME,0);
    psx_mod_write_word(s+P2_FALL_STEPS,0);
    psx_mod_write_word(s+P2_LEDGE_DX,0u);psx_mod_write_word(s+P2_LEDGE_DZ,0u);
    psx_mod_write_word(s+P2_CAMERA_VALID,0u);psx_mod_write_word(s+P2_CAMERA_TICK,0u);psx_mod_write_word(s+P2_VIEW_VALID,0u);psx_mod_write_word(s+P2_VIEW_TICK,0u);
    psx_mod_write_word(s+P2_HEALTH,255);psx_mod_write_word(s+P2_LIVES,lives-1u);
    psx_mod_write_word(s+P2_RESPAWNS,count+1u);
    psx_mod_write_word(s+P2_COMBAT_VALID,0u);psx_mod_write_word(s+P2_PREVIOUS_TICK,0u);psx_mod_write_word(s+P2_SWEEP_TAG,0u);psx_mod_write_word(s+P2_AIR_SAFE_VALID,0u);
    psx_mod_counter_add("btj.ingress.p2_checkpoint_respawn",1);
    if(trace())fprintf(stderr,"BTJ_P2_RESPAWN tick=%u checkpoint=%u lives=%u/%u xyz=%08x/%08x/%08x\n",
       (unsigned)tick,(unsigned)psx_mod_read_word(s+P2_CHECKPOINT_ID),lives,lives-1u,x,y,z);
}
#ifdef BTJ_COOP_TEST_FIXTURE
#ifdef BTJ_COOP_TEST_PLATFORM_SUPPORT_ONLY
static int platform_support_test_near(CPUState *cpu,uint32_t tick);
static int platform_support_test_place(CPUState *cpu,uint32_t tick,int both);
#ifdef BTJ_COOP_TEST_PLATFORM_JUMP_ONLY
static void platform_jump_fixture_observe(CPUState *cpu,uint32_t tick,int ground);
#endif
#ifdef BTJ_COOP_TEST_PLATFORM_MODE5_ONLY
static void platform_effect_fixture_observe(CPUState *cpu,uint32_t tick,int ground);
#endif
#endif
#include "btj_live_fixture.h"
#endif
#ifdef BTJ_COOP_TEST_NATIVE_PICKUP_ONLY
#include "btj_native_pickup_probe.h"
#endif
#ifdef BTJ_COOP_TEST_NATIVE_WORLD_ONLY
#include "btj_native_checkpoint_probe.h"
#endif
static void pickup_begin(CPUState *cpu,uint32_t address) {
    const uint32_t tick=psx_netplay_sim_tick();
    if(!pickup_gate(cpu,tick)||address!=PICKUP_NATIVE_BEGIN||cpu->gpr[31]!=0x80021fe8u||
       cpu->gpr[4]>=PICKUP_REGIONS||!identity(PICKUP_NATIVE_BEGIN,pickup_begin_sha))return;
    const uint32_t s=private_storage,pose_tick=psx_mod_read_word(s+P2_POSE_TICK);
    /* One actual native gameplay update can span several admitted ticks.
     * Bracket the original region loop by the P2 pose generation, never by
     * equality with a later wall-frame/simulation boundary. */
    if(psx_mod_read_word(s+P2_PICKUP_BEGIN_TICK)==pose_tick||psx_mod_read_word(s+P2_PICKUP_INIT)>1u)return;
    const uint32_t campaign=pickup_campaign();
    if(!campaign||!pickup_census()||!identity(0x80045050u,pickup_contact_sha)||
       !identity(0x80045920u,pickup_one_sha)||!identity(0x80045a7cu,pickup_five_sha)||
       !identity(0x80045bd8u,pickup_life_sha)||!identity(0x80022364u,pickup_life_debit_sha)||
       !identity(0x80044f78u,pickup_timer_sha))return;
    if(!psx_mod_read_word(s+P2_PICKUP_INIT)) {
        /* Fresh P2 namespace; initialize starting health/lives once, never
         * mirror P1 damage or spent stock. Record any original consumed
         * slots already present without retroactively crediting their score. */
        const unsigned lives=psx_mod_read_byte(GP+0x27cu);
        const unsigned continues=psx_mod_read_byte(campaign+0x1a2u)|
                             ((unsigned)psx_mod_read_byte(campaign+0x1a3u)<<8);
        if(lives>99u)return;
        psx_mod_write_word(s+P2_CONTINUES,continues);
        psx_mod_write_word(s+P2_HEALTH,255u);psx_mod_write_word(s+P2_LIVES,lives);
        for(unsigned r=0;r<PICKUP_REGIONS;++r)for(unsigned j=0;j<psx_mod_read_byte(PICKUP_COUNT+r);++j) {
            const unsigned id=r*PICKUP_SLOTS+j;
            if((pickup_units(id)||pickup_is_life(id))&&psx_mod_read_byte(PICKUP_STATE+id)==2u)
                psx_mod_write_byte(s+P2_PICKUP_LEDGER+id,3u);
        }
        psx_mod_write_word(s+P2_PICKUP_INIT,1);
        if(trace())fprintf(stderr,"BTJ_COOP_HEALTH_INIT tick=%u p1crystals=%u p2crystals=0 health=255 lives=%u continues=%u base=%u\n",
           (unsigned)tick,(unsigned)psx_mod_read_word(GP+0x380u),lives,continues,(unsigned)psx_mod_read_word(campaign));
    }
    /* P1 original mechanic pass precedes this region loop; process P2
     * once, before bracketing the original pickup grants. Either can heal
     * independently from their own balance, without touching the other. */
#ifdef BTJ_COOP_TEST_FIXTURE
    btj_fixture_before(cpu,tick);
#endif
#ifdef BTJ_COOP_TEST_NATIVE_BATCH_ONLY
    native_batch_place(tick);
#endif
    regen_p2(cpu,tick);
    psx_mod_write_word(s+P2_CHECKPOINT_BEFORE_X,psx_mod_read_word(NATIVE_CHECKPOINT));
    psx_mod_write_word(s+P2_CHECKPOINT_BEFORE_Y,psx_mod_read_word(NATIVE_CHECKPOINT+4u));
    psx_mod_write_word(s+P2_CHECKPOINT_BEFORE_Z,psx_mod_read_word(NATIVE_CHECKPOINT+8u));
    psx_mod_write_word(s+P2_P1_STOCK_BEFORE,psx_mod_read_word(GP+0x380u));
    psx_mod_write_word(s+P2_P1_LIVES_BEFORE,psx_mod_read_byte(GP+0x27cu));
    psx_mod_write_word(s+P2_PICKUP_BEGIN_TICK,pose_tick);
}
static void pickup_end(CPUState *cpu,uint32_t address) {
    const uint32_t tick=psx_netplay_sim_tick();
#ifdef BTJ_COOP_TEST_FIXTURE
    if(private_storage&&cpu)fixture_checkpoint_probe(cpu,tick,"post-entry");
#endif
    if(trace()&&private_storage&&cpu&&pickup_end_samples<5u) {
        ++pickup_end_samples;
        fprintf(stderr,"BTJ_HEAL_POST_EDGE tick=%u pose=%u begin=%u ra=%08x arg=%u step=%u mode=%08x gate=%d\n",
          (unsigned)tick,(unsigned)psx_mod_read_word(private_storage+P2_POSE_TICK),
          (unsigned)psx_mod_read_word(private_storage+P2_PICKUP_BEGIN_TICK),
          cpu->gpr[31],(unsigned)cpu->gpr[4],(unsigned)psx_mod_read_word(GP+0x804u),
          psx_mod_read_word(GP+0x258u),pickup_gate(cpu,tick));
    }
    if(!pickup_gate(cpu,tick)||address!=PICKUP_NATIVE_END||cpu->gpr[31]!=0x80022004u||
       cpu->gpr[4]!=0u||!identity(PICKUP_NATIVE_END,pickup_end_sha)||
       !identity(0x80021ffcu,pickup_end_edge_sha))return;
    const uint32_t s=private_storage,campaign=pickup_campaign(),root=psx_mod_read_word(s),
        pose_tick=psx_mod_read_word(s+P2_POSE_TICK);
    if(!campaign||psx_mod_read_word(s+P2_PICKUP_INIT)!=1u||
       psx_mod_read_word(s+P2_PICKUP_BEGIN_TICK)!=pose_tick||
       psx_mod_read_word(s+P2_PICKUP_END_TICK)==pose_tick||
       root<private_heap||root>private_end-NODE_BYTES||!pickup_census())return;
    psx_mod_write_word(s+P2_PICKUP_END_TICK,pose_tick);
    unsigned delta=0,life_delta=0;
    for(unsigned r=0;r<PICKUP_REGIONS;++r)for(unsigned j=0;j<psx_mod_read_byte(PICKUP_COUNT+r);++j) {
        const unsigned id=r*PICKUP_SLOTS+j;
        if(!psx_mod_read_byte(s+P2_PICKUP_LEDGER+id)&&psx_mod_read_byte(PICKUP_STATE+id)==2u) {
            delta+=pickup_units(id);
            life_delta+=pickup_is_life(id);
        }
    }
    const uint32_t before=psx_mod_read_word(s+P2_P1_STOCK_BEFORE),after=psx_mod_read_word(GP+0x380u);
    const unsigned lives_before=psx_mod_read_word(s+P2_P1_LIVES_BEFORE),lives_after=psx_mod_read_byte(GP+0x27cu);
    /* Observe original native transitions before granting any P2 balance.
     * Life count saturates at 99, including native pickup at the cap. */
    if(before>INT32_MAX||after>INT32_MAX||(uint64_t)before+delta!=after||
       lives_before>99u||lives_after!=life_add(lives_before,life_delta)||
       psx_mod_read_word(s+P2_CRYSTAL_BALANCE)>INT32_MAX-delta||
       psx_mod_read_word(s+P2_SHARED_CRYSTAL_UNITS)>INT32_MAX-delta||
       psx_mod_read_word(s+P2_SHARED_LIFE_PICKUPS)>INT32_MAX-life_delta) {
        psx_mod_write_word(s+P2_PICKUP_INIT,2);
        psx_mod_counter_add("btj.ingress.pickup_transition_reject",1);
        if(trace())fprintf(stderr,"BTJ_PICKUP_REJECT stock=%u/%u expected=%u lives=%u/%u expected=%u\n",
                            (unsigned)before,(unsigned)after,delta,lives_before,lives_after,life_delta);
        return;
    }
    for(unsigned r=0;r<PICKUP_REGIONS;++r)for(unsigned j=0;j<psx_mod_read_byte(PICKUP_COUNT+r);++j) {
        const unsigned id=r*PICKUP_SLOTS+j;
        if((pickup_units(id)||pickup_is_life(id))&&psx_mod_read_byte(PICKUP_STATE+id)==2u&&
           !pickup_grant(id,
#ifdef BTJ_COOP_TEST_NATIVE_PICKUP_ONLY
               psx_mod_read_byte(s+NP_WITNESSED+id)?PICKUP_P2_NATIVE:PICKUP_P1,
#else
               PICKUP_P1,
#endif
               tick))goto reject;
#ifdef BTJ_COOP_TEST_NATIVE_PICKUP_ONLY
        if(psx_mod_read_byte(s+NP_WITNESSED+id)==1u&&!native_pickup_commit(id,tick))goto reject;
#endif
    }
#ifdef BTJ_COOP_TEST_NATIVE_WORLD_ONLY
    if(!native_checkpoint_after(cpu,tick))observe_checkpoint_p1(tick);
#else
    observe_checkpoint_p1(tick);
#endif
#ifdef BTJ_COOP_TEST_NATIVE_PICKUP_ONLY
    /* The original region pass is the sole authority: never use the old
     * synthetic P2 grant fallback in this qualification. */
    native_pickup_after(tick);return;
#endif
    checkpoint_remote_cooldowns(tick);
#if defined(BTJ_COOP_TEST_FIXTURE) && (defined(BTJ_COOP_TEST_COMBAT_ONLY) || defined(BTJ_COOP_TEST_REMOTE_ONLY))
    btj_fixture_after(cpu,tick);
#endif
    const unsigned action=psx_mod_read_word(s+P2_POSE_STATE);
    if(action==P2_ATTACK_STAND||action==P2_ATTACK_MOVING||
       psx_mod_read_word(s+P2_GROUND_VALID)!=1u||psx_mod_read_word(s+P2_GROUND_SAMPLE_OK)!=1u||
       !psx_mod_read_word(s+P2_HEALTH)||psx_mod_read_word(GP+0x2ccu)) {pickup_remote_initial_ready(root,tick);return;}
    /* Shared consumed slot disappears for both, and simultaneous contact
     * resolves once in canonical order (original P1 phase before P2). */
    for(unsigned r=0;r<PICKUP_REGIONS;++r)for(unsigned j=0;j<psx_mod_read_byte(PICKUP_COUNT+r);++j) {
        const unsigned id=r*PICKUP_SLOTS+j;
        if((psx_mod_read_byte(PICKUP_TYPE+id)&0x7fu)==1u)checkpoint_p2(id,root,tick);
        if((!pickup_units(id)&&!pickup_is_life(id))||
           psx_mod_read_byte(PICKUP_STATE+id)!=0u||psx_mod_read_byte(s+P2_PICKUP_LEDGER+id))continue;
        if(pickup_contact(root,id)&&!pickup_grant(id,PICKUP_P2,tick))goto reject;
    }
    pickup_remote_initial_ready(root,tick);
#if defined(BTJ_COOP_TEST_FIXTURE) && !defined(BTJ_COOP_TEST_COMBAT_ONLY) && !defined(BTJ_COOP_TEST_REMOTE_ONLY)
    btj_fixture_after(cpu,tick);
#endif
    return;
reject:
    psx_mod_write_word(s+P2_PICKUP_INIT,2);
    psx_mod_counter_add("btj.ingress.shared_pickup_grant_reject",1);
    if(trace())fprintf(stderr,"BTJ_PICKUP_REJECT grant tick=%u\n",(unsigned)tick);
}
static void activate(void) {
#ifdef BTJ_COOP_EXPERIMENTAL_SNAPSHOT_PROVIDER
    if(!btj_snapshot_reserve_session()) {
        fprintf(stderr,"BTJ snapshot session arena reservation failed\n");abort();
    }
    fprintf(stderr,"BTJ_SNAPSHOT_RESERVATION actor=%08x gpu=%08x actor_bytes=%u gpu_bytes=%u\n",
        btj_snapshot_actor_arena(),btj_snapshot_gpu_arena(),ARENA_BYTES,GPU_BLOCK*GPU_BLOCKS);
#endif
    psx_mod_counter_add("btj.ingress.profile_active",1);
}

typedef struct {uint32_t hp,lives,stock;} PrivateHudValues;
static inline int private_hud_values(uint32_t s,PrivateHudValues *out) {
    if(!s||!out||psx_mod_read_word(s+P2_PICKUP_INIT)!=1u)return 0;
    PrivateHudValues v={psx_mod_read_word(s+P2_HEALTH),psx_mod_read_word(s+P2_LIVES),psx_mod_read_word(s+P2_CRYSTAL_BALANCE)};
    if(v.hp>255u||v.lives>99u||v.stock>9999u)return 0;
    *out=v;return 1;
}
/* Only types whose original dispatch goes straight to the native draw tail.
 * Special types have not yet been qualified for replay. */
static inline int static_view_type(unsigned type) {
    return type==24u || (type<24u && psx_mod_read_word(0x80019c98u+4u*type)==0x80041a70u);
}
static inline int static_view_distance(uint32_t x,uint32_t z,uint32_t px,uint32_t pz) {
    const int64_t dx=(int64_t)(int32_t)x-(int32_t)px,dz=(int64_t)(int32_t)z-(int32_t)pz;
    return dx>=-8063 && dx<=8063 && dz>=-8063 && dz<=8063 && dx*dx+dz*dz<=65000000;
}
static inline int static_view_mesh_budget(uint32_t model,uint32_t *bytes) {
    if(!bytes||!ram(model,0x14u))return 0;
    const int32_t vertices=terrain_s16(model+2u),normals=terrain_s16(model+4u);
    if(vertices<1||vertices>512||normals<0||normals>512)return 0;
    const uint32_t list=psx_mod_read_word(model+0x10u);
    for(unsigned n=0;n<=MAX_MODEL_FACES;++n) {
        if(!ram(list+n*24u,4u))return 0;
        if((psx_mod_read_word(list+n*24u)&0xffffu)==0xffffu) {if(!n)return 0;*bytes=n*0x28u;return 1;}
        if(!ram(list+n*24u,24u))return 0;
    }
    return 0;
}
/* Active canonical pickup state is the sole source of visibility. Native
 * codes 1 (cooldown) and 2 (consumed) do not draw in the original loop. */
static inline int pickup_view_active(unsigned id) {
    return id<PICKUP_REGIONS*PICKUP_SLOTS && psx_mod_read_byte(PICKUP_STATE+id)==0u &&
      (psx_mod_read_byte(PICKUP_TYPE+id)&0x7fu)<=4u;
}
static inline int pickup_view_leaf_budget(uint32_t node,uint32_t *bytes) {
    if(!ram(node,NODE_BYTES))return 0;
    const uint32_t kids=psx_mod_read_word(node+0x38u),model=psx_mod_read_word(node+8u);
    /* Reviewed first native pickup models are leaf descriptors. Never run
     * the body renderer's special model14 path or an unknown child tree. */
    return ram(kids,4u)&&!psx_mod_read_word(kids)&&ram(model,0x14u)&&
      terrain_s16(model)!=14&&static_view_mesh_budget(model,bytes);
}
/* Native Level01 PLATFORM.BIN resident fields. The original code changes
 * the runtime positions/rotations as it updates the platform/obstacle;
 * rendering must use those live fields, never a second update call. */
#define PLATFORM_VIEW_COUNT 0x800d84e0u
#define PLATFORM_VIEW_TYPE 0x800c0ae8u
#define PLATFORM_VIEW_POS 0x800ef9d4u
#define PLATFORM_VIEW_ROT 0x800c1a8cu
#define PLATFORM_VIEW_FLAGS 0x80111e90u
#define PLATFORM_VIEW_ROOT 0x800d7884u
typedef struct {uint32_t x,y,z;uint16_t rotation[3],flags;unsigned type;} PlatformViewSlot;
static inline int platform_view_slot(unsigned r,unsigned j,PlatformViewSlot *out) {
    if(!out||r>=36u||j>=32u)return 0;
    const unsigned n=psx_mod_read_byte(PLATFORM_VIEW_COUNT+r);
    if(n>32u||j>=n)return 0;
    const unsigned id=r*32u+j;
    const uint32_t pos=PLATFORM_VIEW_POS+id*16u,rot=PLATFORM_VIEW_ROT+id*8u;
    PlatformViewSlot v={psx_mod_read_word(pos),psx_mod_read_word(pos+4u),psx_mod_read_word(pos+8u),
      {(uint16_t)terrain_s16(rot),(uint16_t)terrain_s16(rot+2u),(uint16_t)terrain_s16(rot+4u)},
      (uint16_t)terrain_s16(PLATFORM_VIEW_FLAGS+2u*id),psx_mod_read_byte(PLATFORM_VIEW_TYPE+id)};
    *out=v;return 1;
}
static inline int platform_view_census(uint32_t *hash) {
    if(!hash)return 0;
    uint32_t h=2166136261u;
    for(unsigned r=0;r<36u;++r) {
        const unsigned n=psx_mod_read_byte(PLATFORM_VIEW_COUNT+r);
        const unsigned expected=r==18u?9u:(r==24u||r==25u)?4u:0u;
        if(n!=expected)return 0;
        h=digest_word(h,n);
        for(unsigned j=0;j<n;++j) {
            PlatformViewSlot v;
            if(!platform_view_slot(r,j,&v)||v.type!=0u)return 0;
            h=digest_word(h,v.type);h=digest_word(h,v.flags);
            h=digest_word(h,v.x);h=digest_word(h,v.y);h=digest_word(h,v.z);
            for(unsigned k=0;k<3;++k)h=digest_word(h,v.rotation[k]);
        }
    }
    *hash=h;return 1;
}
static inline int platform_view_distance(uint32_t x,uint32_t z,uint32_t px,uint32_t pz) {
    const int64_t dx=(int64_t)(int32_t)x-(int32_t)px,dz=(int64_t)(int32_t)z-(int32_t)pz;
    return dx>=-6708&&dx<=6708&&dz>=-6708&&dz<=6708&&dx*dx+dz*dz<=45000000;
}
static inline int platform_contact_y(int32_t floor,int32_t base,uint32_t state,uint32_t steps,int32_t py) {
    /* Original P1 retains its world collision base throughout the
     * takeoff animation (state14/1). Only the later fall transition
     * sets GP+2B4/2B8; the native platform tests that flag, not the
     * visual jump clip. Preserve exact base/contact and carry here. */
    if(is_jump(state)) {
        const int64_t d=(int64_t)base-py;
        return steps==0u&&d>-101&&d<101;
    }
    if(is_fall(state)) {
        if(steps>=64u)return 0;
        const int64_t after=(int64_t)base+5*(int64_t)(steps+1u)*(steps+1u);
        return base<=py&&after>=py;
    }
    const int64_t d=(int64_t)floor-py;
    return d>-101&&d<101;
}
/* Native phase uses the original global step counter and immutable
 * per-slot base phase, masked according to the original mode. */
static inline unsigned platform_phase_value(unsigned mode,unsigned base,uint32_t clock) {
    /* MIPS branch at 0x80041e2c: the 63-mask delay slot runs
     * for all modes, but only modes4/5 take the branch. All other
     * modes then overwrite it with mask127 at 0x80041e34. */
    return (base+clock)&((mode==4u||mode==5u)?63u:127u);
}
/* Only an exact adjacent native period-end -> 0 sample may exceed the ordinary motion
 * limit. Verify the previous canonical XYZ against the same immutable
 * placed base and the original last-phase sample on every axis. */
static inline int platform_effect_duration(int32_t n,int32_t frames,uint16_t *duration) {
    const int64_t product=(int64_t)n*frames;
    if(!duration||n<=0||frames<=0||product<1||product>32768)return 0;
    *duration=(uint16_t)(product-1);return 1;
}
static inline int platform_wrap_transition(unsigned mode,unsigned oldphase,unsigned phase,
                                          const int32_t base[3],const int32_t old[3],const int32_t prev[3],const int32_t next[3]) {
    if((mode!=2u&&mode!=3u&&mode!=5u)||oldphase!=(mode==5u?63u:127u)||phase!=0u)return 0;
    for(unsigned k=0;k<3u;++k) {
        const int64_t a=(int64_t)base[k]+prev[k],b=(int64_t)base[k]+next[k];
        if(prev[k]<-4096||prev[k]>4096||next[k]<-4096||next[k]>4096||a!=old[k]||b<INT32_MIN||b>INT32_MAX)return 0;
    }
    return 1;
}
static inline int platform_index(unsigned r,unsigned j) {
    if(r==18u&&j<9u)return (int)j;
    if(r==24u&&j<4u)return (int)(9u+j);
    if(r==25u&&j<4u)return (int)(13u+j);
    return -1;
}
#ifdef BTJ_COOP_TEST_PLATFORM_SUPPORT_ONLY
/* A canonical support query uses the exact original native matrix and
 * vertex-transform helpers, not a reconstruction of model geometry.
 * The native world pass runs once; only our private actor may be carried. */
static int platform_contact_identity(void) {
    return identity(0x80042360u,"73fa7538c1da447d552189a56de0d427c8e33875cad103ed1a6a215b4951fe64")&&
      identity(0x80042398u,"bcc1b4ef516341df4b4f324fc70a9ff0d3cc72a22cfbabf74062529d42bd266f")&&
      identity(0x8002fb88u,"b461d8fcd54d9de89b1451785e855ecef1f843544ac502babf1b23fa77b8d0f7")&&
      identity(0x80042450u,"4b2bfd9f8514284b3a869db7398f016a2d6a53d65fac07ab317a4fbaa34f8fbd")&&
      identity(0x80042490u,"36171033bb6b633cb0c50575e884f9a0b45dd88d58415cb9892d81138924e408")&&
      identity(0x800424b4u,"955e2374605428ebea3281b3d0978ea0d68fa5848a6248072b7ac31b61812892")&&
      identity(0x80042558u,"0b33443a7642c77639f248086016178190d2ffaac6f2305290383b46c9ef90d6")&&
      identity(0x800425ccu,"99f83ae3d32bb95f5822a588daecfd8c99821d891782bb071f15aca29865e242")&&
      identity(0x8004260cu,"a7bd6fb528889bb50b7ab20a97a029c23ff387fd0a813bce506d6db56418ce0c")&&
      identity(0x80042660u,"6fc2af7bb443cbda2c61491f24d4e5628a705514fcd404e35475f0968529c013")&&
      identity(0x80060d90u,"c640a464450fb84d5f3ba35f2679e4bbd80e5565868c9bdaf1ae3e41bf47a9aa")&&
      identity(0x8005fb34u,"391f70344942074e758b60ca564485c477505f7560a360b5d1154e022c220916")&&
      identity(0x8005fb58u,"b9710b2930338d501709a8b55e048855e326a39c5e6e5d7e88b3224c46622455")&&
      identity(0x8005fc7cu,"77cc7d2bab09a1b92f20d1b5e034e515144b5a754c7d0132ffc15afae58abb77")&&
      identity(0x8005fd0cu,"2f228789930df0a6d6db76e145ba3301694d7c01b9df2dbf45d2f48ad7aaee1e")&&
      identity(0x80060950u,"007b298ac25c6f18ff76c23a65b17a35d1de99f65c4ea65c49040c6a5da786ee")&&
      identity(0x8001f6d4u,"9f1b9566c31b2cbf8553adae5e14bb2220db9d5135c73830b9b9913d86eeb411");
}
static int platform_guest_math(CPUState *cpu,uint32_t fn,uint32_t a,uint32_t b,uint32_t c) {
    int charged=0;
    psx_mod_call_guest_uncharged(cpu,fn,cpu->gpr[31],a,b,c,0,200000u,&charged);
    return !charged;
}
static int platform_native_polygon(CPUState *cpu,unsigned r,unsigned j,const PlatformViewSlot *v,uint32_t poly[4]) {
    const uint32_t s=private_storage,model=psx_mod_read_word(PLATFORM_VIEW_ROOT+8u);
    if(!s||!cpu||cpu->gpr[28]!=GP||!v||!poly||v->type!=0u||platform_index(r,j)<0||
       !(v->flags&0x7fffu)||!ram(model,0x14u)||!platform_contact_identity())return 0;
    const unsigned n=(unsigned)terrain_s16(model+2u);const uint32_t vertices=psx_mod_read_word(model+8u);
    if(n<14u||n>512u||!ram(vertices,n*8u))return 0;
    const uint32_t origin=REGION_ORIGIN+r*16u;
    const uint32_t ox=psx_mod_read_word(origin),oz=psx_mod_read_word(origin+8u);
    const int32_t ex=((int32_t)(r%6u)-3)*16384+8192,ez=((int32_t)(r/6u)-3)*16384+8192;
    if(ox!=(uint32_t)ex||oz!=(uint32_t)ez)return 0;
    const int64_t lx=(int64_t)(int32_t)v->x-ex,lz=(int64_t)(int32_t)v->z-ez;
    if(lx< -30000||lx>30000||lz< -30000||lz>30000||(int32_t)v->y<INT16_MIN||(int32_t)v->y>INT16_MAX)return 0;
    const uint32_t a=s+P2_PLATFORM_SCRATCH,m=a,rot=a+32u,trans=a+40u,scale=a+56u,out=a+72u,flag=a+88u;
    uint32_t save[P2_PLATFORM_SCRATCH_BYTES/4u],gd[32],gc[32];
    for(unsigned k=0;k<P2_PLATFORM_SCRATCH_BYTES/4u;++k){save[k]=psx_mod_read_word(a+4u*k);psx_mod_write_word(a+4u*k,0);}
    memcpy(gd,cpu->gte_data,sizeof gd);memcpy(gc,cpu->gte_ctrl,sizeof gc);
    for(unsigned k=0;k<3;++k){psx_mod_write_half(rot+2u*k,v->rotation[k]);psx_mod_write_word(scale+4u*k,v->flags&0x7fffu);}
    psx_mod_write_word(trans,(uint32_t)lx);psx_mod_write_word(trans+4u,v->y);psx_mod_write_word(trans+8u,(uint32_t)lz);
    int ok=platform_guest_math(cpu,0x80060d90u,rot,m,0)&&platform_guest_math(cpu,0x8005fb34u,m,trans,0)&&
      platform_guest_math(cpu,0x8005fb58u,m,scale,0)&&platform_guest_math(cpu,0x8005fc7cu,m,0,0)&&platform_guest_math(cpu,0x8005fd0cu,m,0,0);
    for(unsigned k=0;k<4u&&ok;++k) {
        ok=platform_guest_math(cpu,0x80060950u,vertices+(10u+k)*8u,out,flag);
        const int32_t x=(int32_t)psx_mod_read_word(out),z=(int32_t)psx_mod_read_word(out+8u);
        if(x<INT16_MIN||x>INT16_MAX||z<INT16_MIN||z>INT16_MAX)ok=0;
        poly[k]=(uint16_t)x|((uint32_t)(uint16_t)z<<16);
    }
    for(unsigned k=0;k<P2_PLATFORM_SCRATCH_BYTES/4u;++k)psx_mod_write_word(a+4u*k,save[k]);
    memcpy(cpu->gte_data,gd,sizeof gd);memcpy(cpu->gte_ctrl,gc,sizeof gc);
    return ok;
}
static uint32_t platform_actor(uint32_t tick) {
    const uint32_t s=private_storage;
    if(!s||!psx_netplay_active()||psx_mod_read_word(GP+0x804u)!=1u||psx_mod_read_word(s+P2_READY)!=1u||
       psx_mod_read_word(s+P2_PICKUP_INIT)!=1u||!psx_mod_read_word(s+P2_HEALTH)||psx_mod_read_word(s+P2_GROUND_VALID)!=1u||
       tick-psx_mod_read_word(s+P2_POSE_TICK)>6u)return 0;
    const uint32_t root=psx_mod_read_word(s);
    return root>=private_heap&&root<=private_end-NODE_BYTES?root:0;
}
static int platform_support_floor(uint32_t s,uint32_t tick,uint32_t x,uint32_t z,uint32_t *y) {
    if(!s||!y||psx_mod_read_word(s+P2_PLATFORM_SUPPORT_TICK)!=tick)return 0;
    const uint32_t raw=psx_mod_read_word(s+P2_PLATFORM_SUPPORT_ID);
    uint32_t r;unsigned tx,tz;
    if(!raw||!terrain_region(x,z,&r,&tx,&tz)||(raw-1u)/32u!=r)return 0;
    uint32_t poly[4];for(unsigned k=0;k<4u;++k)poly[k]=psx_mod_read_word(s+P2_PLATFORM_SUPPORT_POLY+4u*k);
    if(!trap_inside(trap_local_point(x,z),poly))return 0;
    *y=psx_mod_read_word(s+P2_PLATFORM_SUPPORT_Y);return 1;
}

#ifdef BTJ_COOP_TEST_PLATFORM_MODE5_ONLY
typedef struct {uint32_t x,y,z;uint16_t duration,rotation;} PlatformEffect;
static int platform_effect_identity(void) {
    return identity(0x80041e38u,"d616b13d0b09ba82308bbd7b1cc7480ad8c76f6d3f6fb66d9e194b8cbd51102a")&&
      identity(0x80041e5cu,"5c2c73de67c2942d4e0e909c77ec96e5bebed9d057a0d53acbef542a19284449")&&
      identity(0x80041e78u,"97f7c94e37fef95b2368b8cc5b5ec3ea42d75e82f3a6b45e8c8d5080e2234e4a")&&
      identity(0x80041e90u,"f3872d27812a81e11e1a4a136ed14a36bdde1826007ba580c4925ebb20fe17f3")&&
      identity(0x80041eb0u,"c557d178a1bc05ac449dce0870231335a04bb79a56884b21229a942e08c0e9eb")&&
      identity(0x80041ee0u,"c711ef068df37472154e4a3cbf96c87d8591a621dce9595113e2d5f9f5386271")&&
      identity(0x80041f10u,"61eb030761f1824dd5740a5f14a1b9674923f7ca152b22bc570b6bd5ca3aee92")&&
      identity(0x80041f30u,"d1c15d6751ecbdf8d0071000fdcaaba77a994c8dcfaacd82eb9db98991864dde")&&
      identity(0x80041f50u,"42f9d601e9996e0d9480cc8581f492a98f9c5a3b5c8fb95965d4a5a38d861e99")&&
      identity(0x80041f70u,"4e7c1b26f617746984ceab883bb1df5b85cde7cca5d9bc3b42ed0bf581192e21")&&
      identity(0x80041f90u,"5eb639a69061c3ac2acd0c7f8ba16acb785df5bc53645ab8b6d44f8778c6e193")&&
      identity(0x80021a7cu,"bc9fb039446940fdce78c633da6dddef792256d48a92946fd84906f5d0d73378")&&
      identity(0x8004b0c4u,"c03cef927a7abe5283bf772dbd7d78d322c8c5d82afdca75c315736273154a38")&&
      identity(0x8004b148u,"a3c8ff578bf5304d77c436da3ee93e99704faf9dde9e46f81ba28171087a3fb1");
}
static int platform_effect_shape(const PlatformViewSlot *v,PlatformEffect *e) {
    if(!v||!e||v->type!=0u||psx_mod_read_byte(0x8008fd04u+PLATFORM_MODE5_ID)!=5u||
       !psx_mod_read_word(0x8007c8d0u)||!platform_effect_identity()||
       !platform_effect_duration((int32_t)psx_mod_read_word(0x80072788u+44u),
                                (int32_t)psx_mod_read_word(0x8007276cu+44u),&e->duration))return 0;
    e->x=v->x;e->y=v->y;e->z=v->z;e->rotation=(uint16_t)(v->rotation[1]+0x200u);
    return 1;
}
static int platform_effect_match(unsigned i,const PlatformEffect *e,int exact_duration) {
    return i<EFFECT_GUARD_CAP&&psx_mod_read_byte(EFFECT_TYPE+i)==11u&&
      psx_mod_read_byte(EFFECT_REGION+i)==PLATFORM_MODE5_ID/32u&&
      (uint16_t)terrain_s16(EFFECT_ROT+2u*i)==e->rotation&&
      (!exact_duration||(uint16_t)terrain_s16(EFFECT_DURATION+2u*i)==e->duration)&&
      psx_mod_read_word(EFFECT_POS+16u*i)==e->x&&psx_mod_read_word(EFFECT_POS+16u*i+4u)==e->y&&
      psx_mod_read_word(EFFECT_POS+16u*i+8u)==e->z;
}
static uint32_t platform_effect_queue_digest(unsigned count) {
    uint32_t h=0x811c9dc5u;
    for(unsigned i=0;i<count&&i<EFFECT_GUARD_CAP;++i) {
        h=digest_word(h,psx_mod_read_byte(EFFECT_TYPE+i));
        h=digest_word(h,(uint16_t)terrain_s16(EFFECT_DURATION+2u*i));
        h=digest_word(h,(uint16_t)terrain_s16(EFFECT_ROT+2u*i));
        h=digest_word(h,psx_mod_read_byte(EFFECT_REGION+i));
        for(unsigned k=0;k<3u;++k)h=digest_word(h,psx_mod_read_word(EFFECT_POS+16u*i+4u*k));
    }
    return h;
}
static void platform_effect_record(uint32_t tick,unsigned path,const PlatformEffect *e,unsigned before,unsigned after) {
    const uint32_t s=private_storage;
    psx_mod_write_word(s+P2_EFFECT_PENDING_TICK,tick);psx_mod_write_word(s+P2_EFFECT_PENDING_PATH,path);
    psx_mod_write_word(s+P2_EFFECT_PENDING_DURATION,e->duration);psx_mod_write_word(s+P2_EFFECT_PENDING_ROT,e->rotation);
    psx_mod_write_word(s+P2_EFFECT_PENDING_X,e->x);psx_mod_write_word(s+P2_EFFECT_PENDING_Y,e->y);psx_mod_write_word(s+P2_EFFECT_PENDING_Z,e->z);
    count_target(path==1u?P2_EFFECT_FIX_REF_EVENTS:P2_EFFECT_FIX_REMOTE_EVENTS);
    fprintf(stderr,"BTJ_PLATFORM_EFFECT tick=%u path=%u id=%u type=11 duration=%u rotation=%u pos=%d/%d/%d region=%u before=%u after=%u flag=%u\n",
      tick,path,PLATFORM_MODE5_ID,e->duration,e->rotation,(int32_t)e->x,(int32_t)e->y,(int32_t)e->z,PLATFORM_MODE5_ID/32u,before,after,
      (uint16_t)terrain_s16(0x800d0c44u+2u*PLATFORM_MODE5_ID));
}
static void platform_effect_reference(uint32_t tick) {
    const uint32_t s=private_storage;
    if(psx_mod_read_word(s+FIX_STAGE)!=46u||psx_mod_read_word(s+P2_EFFECT_BEGIN_TICK)!=tick||
       psx_mod_read_word(s+P2_EFFECT_BEGIN_PHASE)!=63u||psx_mod_read_byte(0x800a2c50u+PLATFORM_MODE5_ID)!=0u)return;
    const unsigned before=psx_mod_read_word(s+P2_EFFECT_BEGIN_COUNT),after=psx_mod_read_byte(EFFECT_COUNT);
    PlatformViewSlot v;PlatformEffect e;
    if(before>after||after>EFFECT_GUARD_CAP||!platform_view_slot(PLATFORM_MODE5_ID/32u,PLATFORM_MODE5_ID%32u,&v))return;
    v.x=psx_mod_read_word(s+P2_EFFECT_BEGIN_X);v.y=psx_mod_read_word(s+P2_EFFECT_BEGIN_Y);v.z=psx_mod_read_word(s+P2_EFFECT_BEGIN_Z);
    if(!platform_effect_shape(&v,&e)||(uint16_t)terrain_s16(0x800d0c44u+2u*PLATFORM_MODE5_ID)!=1u)return;
    unsigned matches=0;for(unsigned i=before;i<after;++i)matches+=(unsigned)platform_effect_match(i,&e,1);
    if(matches==1u)platform_effect_record(tick,1u,&e,before,after);
}
static int platform_effect_append(uint32_t tick,const PlatformViewSlot *v) {
    const uint32_t s=private_storage;
    PlatformEffect e;
    if(psx_mod_read_word(s+FIX_STAGE)!=PLATFORM_REMOTE_STAGE||psx_mod_read_word(s+P2_EFFECT_BEGIN_TICK)!=tick||
       psx_mod_read_word(s+P2_EFFECT_BEGIN_PHASE)!=63u||!platform_effect_shape(v,&e))return 0;
    const unsigned before=psx_mod_read_word(s+P2_EFFECT_BEGIN_COUNT),i=psx_mod_read_byte(EFFECT_COUNT);
    if(before>i||i>=EFFECT_GUARD_CAP||psx_mod_read_word(s+P2_EFFECT_PENDING_PATH))return 0;
    /* Existing original append this tick must never be duplicated. */
    for(unsigned k=before;k<i;++k)if(platform_effect_match(k,&e,1))return 0;
    const uint32_t hash=platform_effect_queue_digest(i);
    psx_mod_write_half(0x800d0c44u+2u*PLATFORM_MODE5_ID,1u);
    psx_mod_write_byte(EFFECT_TYPE+i,11u);psx_mod_write_half(EFFECT_DURATION+2u*i,e.duration);
    psx_mod_write_half(EFFECT_ROT+2u*i,e.rotation);psx_mod_write_word(EFFECT_POS+16u*i,e.x);
    psx_mod_write_word(EFFECT_POS+16u*i+4u,e.y);psx_mod_write_word(EFFECT_POS+16u*i+8u,e.z);
    psx_mod_write_byte(EFFECT_REGION+i,PLATFORM_MODE5_ID/32u);
    psx_mod_write_byte(EFFECT_COUNT,(uint8_t)(i+1u));
    if(platform_effect_queue_digest(i)!=hash||!platform_effect_match(i,&e,1))return 0;
    platform_effect_record(tick,2u,&e,i,i+1u);return 1;
}
static void platform_effect_consumer_observe(uint32_t tick) {
    const uint32_t s=private_storage,path=psx_mod_read_word(s+P2_EFFECT_PENDING_PATH);
    if(!path||psx_mod_read_word(s+P2_EFFECT_PENDING_TICK)!=tick||!platform_effect_identity())return;
    const unsigned count=psx_mod_read_byte(EFFECT_COUNT);
    PlatformEffect e={psx_mod_read_word(s+P2_EFFECT_PENDING_X),psx_mod_read_word(s+P2_EFFECT_PENDING_Y),
       psx_mod_read_word(s+P2_EFFECT_PENDING_Z),(uint16_t)psx_mod_read_word(s+P2_EFFECT_PENDING_DURATION),
       (uint16_t)psx_mod_read_word(s+P2_EFFECT_PENDING_ROT)};
    if(count>EFFECT_GUARD_CAP)return;
    unsigned matches=0;int remaining=-1;
    for(unsigned i=0;i<count;++i)if(platform_effect_match(i,&e,0)){++matches;remaining=terrain_s16(EFFECT_DURATION+2u*i);}
    /* Original consumer after this canonical append, not a private draw
     * replay. Observe its actual lifetime/compaction; compare both paths. */
    fprintf(stderr,"BTJ_PLATFORM_EFFECT_CONSUMER tick=%u path=%u id=%u duration=%u remaining=%d matches=%u count=%u\n",
      tick,path,PLATFORM_MODE5_ID,e.duration,remaining,matches,count);
    count_target(path==1u?P2_EFFECT_FIX_REF_CONSUMED:P2_EFFECT_FIX_REMOTE_CONSUMED);
    psx_mod_write_word(s+P2_EFFECT_PENDING_PATH,0u);
}
#endif
static void platform_support_begin(CPUState *cpu,uint32_t tick) {
    (void)cpu;const uint32_t s=private_storage;uint32_t hash=0;
    if(!platform_actor(tick)||!platform_view_census(&hash)||!platform_contact_identity())return;
    if(psx_mod_read_word(s+P2_PLATFORM_SNAPSHOT_TICK)==tick)return;
    for(unsigned r=0;r<36u;++r)for(unsigned j=0;j<psx_mod_read_byte(PLATFORM_VIEW_COUNT+r);++j) {
        const int k=platform_index(r,j);PlatformViewSlot v;
        if(k<0||!platform_view_slot(r,j,&v))return;
        psx_mod_write_word(s+P2_PLATFORM_SNAPSHOT+8u*(unsigned)k,v.x);
        psx_mod_write_word(s+P2_PLATFORM_SNAPSHOT+8u*(unsigned)k+4u,v.z);
    }
#ifdef BTJ_COOP_TEST_PLATFORM_MODE5_ONLY
    PlatformViewSlot ev;
    if(platform_view_slot(PLATFORM_MODE5_ID/32u,PLATFORM_MODE5_ID%32u,&ev)) {
        psx_mod_write_word(s+P2_EFFECT_BEGIN_TICK,tick);
        psx_mod_write_word(s+P2_EFFECT_BEGIN_COUNT,psx_mod_read_byte(EFFECT_COUNT));
        psx_mod_write_word(s+P2_EFFECT_BEGIN_PHASE,psx_mod_read_byte(0x800a2c50u+PLATFORM_MODE5_ID));
        psx_mod_write_word(s+P2_EFFECT_BEGIN_X,ev.x);psx_mod_write_word(s+P2_EFFECT_BEGIN_Y,ev.y);psx_mod_write_word(s+P2_EFFECT_BEGIN_Z,ev.z);
    }
#endif
    psx_mod_write_word(s+P2_PLATFORM_SNAPSHOT_TICK,tick);
    const uint32_t prev=psx_mod_read_word(s+P2_PLATFORM_SUPPORT_ID);
    const uint32_t prior_tick=psx_mod_read_word(s+P2_PLATFORM_SUPPORT_TICK);
    psx_mod_write_word(s+P2_PLATFORM_PREV_ID,prev&&tick-prior_tick<=6u?prev:0u);
    psx_mod_write_word(s+P2_PLATFORM_PREV_Y,psx_mod_read_word(s+P2_PLATFORM_SUPPORT_Y));
    psx_mod_write_word(s+P2_PLATFORM_PREV_TICK,tick);
    psx_mod_write_word(s+P2_PLATFORM_DROP_TICK,UINT32_MAX);
    psx_mod_write_word(s+P2_PLATFORM_SUPPORT_ID,0);
}
static int platform_track_sample(CPUState *cpu,unsigned r,unsigned j,unsigned phase,int32_t out[3]);
/* Canonical union of original P1 and P2-only type0 platform updates.
 * Modes2/3 use the original pure translation sampler. The mode5-only
 * fixture additionally qualifies one exact original phase-zero effect
 * append before the original shared consumer; ordinary builds exclude
 * all of this. P1 must be outside native radius and exact already-done
 * phase/XYZ updates are never repeated. */
static void platform_remote_update(CPUState *cpu,uint32_t tick,uint32_t p1,uint32_t p2) {
    const uint32_t s=private_storage;
    if(psx_mod_read_word(s+P2_PLATFORM_REMOTE_TICK)==tick||
       !identity(0x80041e18u,"23773726af17fc1fd753b2e8ff449df79652dc2d2e45326d9cf94ac3dd08e9df")||
       !identity(0x80041fa0u,"44a87acad354d117c0f27574d791efae508eecd59696fce7cd2c9fed1d20713a")||
       !identity(0x80042024u,"dc892cb7e546c31d2c274b8be7f6baead0571d1f5c160d588a01b1b630a857d5"))return;
    psx_mod_write_word(s+P2_PLATFORM_REMOTE_TICK,tick);
    const uint32_t clock=psx_mod_read_word(GP+0x2e8u);
    for(unsigned r=0;r<36u;++r)for(unsigned j=0;j<psx_mod_read_byte(PLATFORM_VIEW_COUNT+r);++j) {
        PlatformViewSlot v;const unsigned id=r*32u+j,mode=psx_mod_read_byte(0x8008fd04u+id);
#ifdef BTJ_COOP_TEST_PLATFORM_MODE5_ONLY
        if(mode!=2u&&mode!=3u&&!(mode==5u&&id==PLATFORM_MODE5_ID))continue;
#else
        if(mode!=2u&&mode!=3u)continue;
#endif
        if(!platform_view_slot(r,j,&v)||v.type!=0u||
           horizontal_distance(p1,v.x,v.z)<=45000000u||horizontal_distance(p2,v.x,v.z)>45000000u)continue;
        const unsigned phase=platform_phase_value(mode,psx_mod_read_byte(0x800a3a6cu+id),clock);
        int32_t delta[3];
        if(!platform_track_sample(cpu,r,j,phase,delta))continue;
        const uint32_t base=0x800c68ecu+id*16u,pos=PLATFORM_VIEW_POS+id*16u;
        const unsigned oldphase=psx_mod_read_byte(0x800a2c50u+id);
        uint32_t xyz[3];int valid=1,large=0;
        int32_t placed[3],old[3],prev[3];
        for(unsigned k=0;k<3;++k) {
            placed[k]=(int32_t)psx_mod_read_word(base+4u*k);
            old[k]=(int32_t)psx_mod_read_word(pos+4u*k);
            const int64_t value=(int64_t)placed[k]+delta[k],change=value-old[k];
            if(value<INT32_MIN||value>INT32_MAX||delta[k]< -4096||delta[k]>4096)valid=0;
            if(change< -1024||change>1024)large=1;
            xyz[k]=(uint32_t)value;
        }
        /* A phase reset is an original world-position change, NOT a
         * guaranteed standing carry. Contact below still tests the actual
         * new polygon, so a distant reset cannot drag a player across it. */
        const int wrap=valid&&oldphase==(mode==5u?63u:127u)&&phase==0u&&platform_track_sample(cpu,r,j,oldphase,prev)&&
            platform_wrap_transition(mode,oldphase,phase,placed,old,prev,delta);
        if(large&&!wrap)valid=0;
        uint32_t rr;unsigned tx,tz;
        if(!valid||!terrain_region(xyz[0],xyz[2],&rr,&tx,&tz)||rr!=r||
           horizontal_distance(p1,xyz[0],xyz[2])<=45000000u||horizontal_distance(p2,xyz[0],xyz[2])>45000000u)continue;
        if(oldphase==phase&&xyz[0]==v.x&&xyz[1]==v.y&&xyz[2]==v.z)continue;
#ifdef BTJ_COOP_TEST_PLATFORM_MODE5_ONLY
        if(mode==5u&&phase==0u&&psx_mod_read_word(0x8007c8d0u)) {
            if(!wrap||!platform_effect_append(tick,&v))continue;
        }
#endif
        /* Same original writes, once per canonical tick. No P1 root,
         * actor state, native audio or unrelated slot writes. */
        psx_mod_write_byte(0x800a2c50u+id,(uint8_t)phase);
        for(unsigned k=0;k<3;++k)psx_mod_write_word(pos+4u*k,xyz[k]);
        count_target(P2_PLATFORM_REMOTE_COUNT);
        if(psx_mod_read_word(s+FIX_STAGE)==PLATFORM_REMOTE_STAGE&&psx_mod_read_word(s+P2_PLATFORM_FIX_TARGET)==id+1u) {
            count_target(P2_PLATFORM_FIX_TRACK_COUNT);
            if(wrap)count_target(P2_PLATFORM_FIX_WRAP_COUNT);
        }
        if(wrap&&trace())fprintf(stderr,"BTJ_P2_PLATFORM_NATIVE_WRAP tick=%u id=%u mode=%u exact=1 large=%d\n",tick,id,mode,large);
        if(trace())fprintf(stderr,"BTJ_P2_PLATFORM_REMOTE_UPDATE tick=%u id=%u mode=%u phase=%u/%u old=%d/%d/%d new=%d/%d/%d p1dist=%u p2dist=%u\n",
          tick,id,mode,oldphase,phase,(int32_t)v.x,(int32_t)v.y,(int32_t)v.z,(int32_t)xyz[0],(int32_t)xyz[1],(int32_t)xyz[2],
          horizontal_distance(p1,xyz[0],xyz[2]),horizontal_distance(p2,xyz[0],xyz[2]));
    }
}
static void platform_support_end(CPUState *cpu,uint32_t tick) {
    const uint32_t s=private_storage,p2=platform_actor(tick);uint32_t hash=0;
    if(!p2||psx_mod_read_word(s+P2_PLATFORM_SNAPSHOT_TICK)!=tick||
       psx_mod_read_word(s+P2_PLATFORM_SUPPORT_TICK)==tick||!platform_view_census(&hash))return;
    const uint32_t state=psx_mod_read_word(s+P2_POSE_STATE),x=psx_mod_read_word(p2+24u),z=psx_mod_read_word(p2+32u);
    const uint32_t p1=psx_mod_read_word(ROOT_SLOT);
    if(!ram(p1,NODE_BYTES))return;
    const uint32_t p1x=psx_mod_read_word(p1+24u),p1y=psx_mod_read_word(p1+28u),p1z=psx_mod_read_word(p1+32u),p1floor=psx_mod_read_word(GP+0x290u);
#ifdef BTJ_COOP_TEST_PLATFORM_MODE5_ONLY
    platform_effect_reference(tick);
#endif
    platform_remote_update(cpu,tick,p1,p2);
    if(!platform_view_census(&hash)||p1x!=psx_mod_read_word(p1+24u)||p1y!=psx_mod_read_word(p1+28u)||p1z!=psx_mod_read_word(p1+32u)||p1floor!=psx_mod_read_word(GP+0x290u))return;
    uint32_t r;unsigned tx,tz;
    if(!terrain_region(x,z,&r,&tx,&tz))return;
    for(unsigned j=0;j<psx_mod_read_byte(PLATFORM_VIEW_COUNT+r);++j) {
        PlatformViewSlot v;uint32_t poly[4];const int k=platform_index(r,j);
        if(k<0||!platform_view_slot(r,j,&v)||horizontal_distance(p2,v.x,v.z)>999999u||
           !platform_contact_y((int32_t)psx_mod_read_word(s+P2_GROUND_Y),(int32_t)psx_mod_read_word(s+P2_VERTICAL_BASE),state,psx_mod_read_word(s+P2_FALL_STEPS),(int32_t)v.y)||
           !platform_native_polygon(cpu,r,j,&v,poly)||!trap_inside(trap_local_point(x,z),poly))continue;
        const int64_t dx=(int64_t)(int32_t)v.x-(int32_t)psx_mod_read_word(s+P2_PLATFORM_SNAPSHOT+8u*(unsigned)k),dz=(int64_t)(int32_t)v.z-(int32_t)psx_mod_read_word(s+P2_PLATFORM_SNAPSHOT+8u*(unsigned)k+4u);
        if(dx< -1024||dx>1024||dz< -1024||dz>1024)continue;
        const uint32_t nx=x+(uint32_t)dx,nz=z+(uint32_t)dz;
        if(!trap_inside(trap_local_point(nx,nz),poly))continue;
        uint32_t after_hash=0;
        if(!platform_view_census(&after_hash)||after_hash!=hash||p1x!=psx_mod_read_word(p1+24u)||p1y!=psx_mod_read_word(p1+28u)||p1z!=psx_mod_read_word(p1+32u)||p1floor!=psx_mod_read_word(GP+0x290u))return;
        psx_mod_write_word(p2+24u,nx);psx_mod_write_word(p2+32u,nz);psx_mod_write_word(p2+28u,v.y+psx_mod_read_word(s+P2_ANIM_Y));
        psx_mod_write_word(s+P2_PLATFORM_SUPPORT_TICK,tick);psx_mod_write_word(s+P2_PLATFORM_SUPPORT_ID,r*32u+j+1u);
        psx_mod_write_word(s+P2_PLATFORM_SUPPORT_Y,v.y);
        for(unsigned i=0;i<4u;++i)psx_mod_write_word(s+P2_PLATFORM_SUPPORT_POLY+4u*i,poly[i]);
        psx_mod_write_word(s+P2_GROUND_Y,v.y);psx_mod_write_word(s+P2_VERTICAL_BASE,v.y);
        if(is_fall(state)) {
            const uint32_t heading=psx_mod_read_word(s+P2_HEADING);uint32_t dir=heading;
            const int directional=native_heading(psx_mod_read_word(s+P2_NATIVE_HELD),actor_camera_yaw(s,tick),&dir);
            psx_mod_write_word(s+P2_POSE_STATE,landing_state(state,directional,dir,heading));
            psx_mod_write_word(s+P2_POSE_FRAME,0);psx_mod_write_word(s+P2_FALL_STEPS,0);
        }
        count_target(P2_PLATFORM_SUPPORT_COUNT);if(dx||dz)count_target(P2_PLATFORM_MOVE_COUNT);
        psx_mod_write_word(s+P2_COMBAT_VALID,0);psx_mod_write_word(s+P2_PREVIOUS_TICK,0);
        if(trace())fprintf(stderr,"BTJ_P2_PLATFORM_SUPPORT tick=%u id=%u from=%d/%d to=%d/%d delta=%d/%d floor=%d state=%u p1_unchanged=1\n",
              tick,r*32u+j,(int32_t)x,(int32_t)z,(int32_t)nx,(int32_t)nz,(int32_t)dx,(int32_t)dz,(int32_t)v.y,state);
        return;
    }
    /* A rejected/unfinished query is NOT proven support loss. Require
     * the actual former platform still identifiable and its current
     * transformed polygon now excluding the private actor, with exact
     * world census and P1 isolation after native matrix queries. */
    const uint32_t prev=psx_mod_read_word(s+P2_PLATFORM_PREV_ID);
    if(prev&&(prev-1u)/32u==r) {
        const unsigned j=(prev-1u)%32u;PlatformViewSlot v;uint32_t poly[4],after_hash=0;
        if(platform_view_slot(r,j,&v)&&platform_native_polygon(cpu,r,j,&v,poly)&&
           !trap_inside(trap_local_point(x,z),poly)&&platform_view_census(&after_hash)&&after_hash==hash&&
           p1x==psx_mod_read_word(p1+24u)&&p1y==psx_mod_read_word(p1+28u)&&p1z==psx_mod_read_word(p1+32u)&&p1floor==psx_mod_read_word(GP+0x290u))
            psx_mod_write_word(s+P2_PLATFORM_DROP_TICK,tick);
    }
}
/* Test-only placement at the center of the actual transformed support
 * polygon, after the original P1 camera/region has settled. */
/* Select genuinely moving native tracks, not an arbitrary PLATFORM.BIN
 * slot. Use original translation sampler and metadata only, without
 * changing the canonical phase or slot. */
static int platform_track_sample(CPUState *cpu,unsigned r,unsigned j,unsigned phase,int32_t out[3]) {
    const uint32_t s=private_storage,id=r*32u+j;PlatformViewSlot v;
    if(!platform_view_slot(r,j,&v)||v.type||!platform_contact_identity()||
       !identity(0x80048420u,"a92f0c5b75a31d1e9c878c4a3cd78e3bdd936a7ae0915d670ceeb9c759e836be")||
       !identity(0x80048460u,"ee347ab5d16cc27e8ee2be39104f2f68d4f3aecdf7ee755b5e8fee5e10967ac1")||
       !identity(0x80048578u,"857b253fbaf29ff5d9c91b6d713e70379e7bd2ae2cd91bec3ca05c0a929d87b1")||
       !identity(0x80041ffcu,"c3f2bdc1f2e37b69b24eeb3ebfe248019aa0fc12b477ffc6a13d645944144483"))return 0;
    const unsigned mode=psx_mod_read_byte(0x8008fd04u+id);
    if(mode>6u||phase>=(mode==4u||mode==5u?64u:128u))return 0;
    const uint32_t table=psx_mod_read_word(0x800d868cu+4u*mode);
    if(!ram(table,8u*(phase+1u)))return 0;
    const uint32_t frame=table+8u*phase,n=psx_mod_read_word(frame),entries=psx_mod_read_word(frame+4u);
    if(!n||n>32u||!ram(entries,n*8u))return 0;
    unsigned translated=0;for(unsigned i=0;i<n;++i)if(terrain_s16(entries+i*8u+6u)<0)++translated;
    if(translated!=1u)return 0;
    const uint32_t a=s+P2_PLATFORM_SCRATCH,save0=psx_mod_read_word(a),save1=psx_mod_read_word(a+4u);
    uint32_t gd[32],gc[32];memcpy(gd,cpu->gte_data,sizeof gd);memcpy(gc,cpu->gte_ctrl,sizeof gc);
    psx_mod_write_word(a,0);psx_mod_write_word(a+4u,0);
    int ok=platform_guest_math(cpu,0x80048420u,frame,a,(uint32_t)(int32_t)(int16_t)(0x1000u-v.rotation[1]));
    for(unsigned k=0;k<3;++k)out[k]=terrain_s16(a+k*2u);
    psx_mod_write_word(a,save0);psx_mod_write_word(a+4u,save1);memcpy(cpu->gte_data,gd,sizeof gd);memcpy(cpu->gte_ctrl,gc,sizeof gc);
    return ok;
}
static int platform_horizontal_track(CPUState *cpu,unsigned r,unsigned j) {
    int32_t first[3],other[3];
    if(!platform_track_sample(cpu,r,j,0,first))return 0;
    for(unsigned f=8;f<64;f+=8)if(platform_track_sample(cpu,r,j,f,other)&&(first[0]!=other[0]||first[2]!=other[2])) {
        fprintf(stderr,"BTJ_FIXTURE_PLATFORM_TRACK id=%u mode=%u phase=%u first=%d/%d/%d sampled=%d/%d/%d\n",r*32u+j,psx_mod_read_byte(0x8008fd04u+r*32u+j),f,first[0],first[1],first[2],other[0],other[1],other[2]);return 1;
    }
    return 0;
}
static int platform_support_test_near(CPUState *cpu,uint32_t tick) {
    const uint32_t s=private_storage,p1=psx_mod_read_word(ROOT_SLOT),p2=psx_mod_read_word(s);
    if(!ram(p1,NODE_BYTES)||p2<private_heap||p2>private_end-NODE_BYTES)return 0;
    unsigned r=0;
    /* Native original mode2/3/5 slots first, but qualify actual horizontal
     * translation from the original motion track instead of assuming it. */
#ifdef BTJ_COOP_TEST_PLATFORM_MODE5_ONLY
    const unsigned order[]={PLATFORM_MODE5_ID};
#elif defined(BTJ_COOP_TEST_PLATFORM_MODE3_ONLY) || defined(BTJ_COOP_TEST_PLATFORM_DEPART_ONLY)
    const unsigned order[]={18u*32u+7u};
#else
    const unsigned order[]={24u*32u+3u,18u*32u+7u};
#endif
    const int32_t offsets[][2]={
#ifdef BTJ_COOP_TEST_PLATFORM_MODE5_ONLY
      /* Adjacent region25 actual-data candidates: flat ground close to
       * platform height, original ordinary type0 camera. */
      {2816,-1280},{2816,-1536},{3072,-1280},
#elif defined(BTJ_COOP_TEST_PLATFORM_MODE3_ONLY) || defined(BTJ_COOP_TEST_PLATFORM_DEPART_ONLY)
      /* Best verified conservative original data candidate is on adjacent
       * region19 flat ground; native queries below still decide. */
      {1280,0},{1280,256},{1280,-256},
#endif
      {1024,-1280},{1280,-1280},{1280,0},{1280,256},{500,0},{0,-500},{0,500},{750,0},{500,-500},{500,500},{1000,0},{0,-1000},{0,1000},{-500,0},{-500,-500},{-500,500},{1200,-600},{1200,600},{1500,0},{0,-1500},{0,1500},
      {2000,0},{-2000,0},{0,-2000},{0,2000},{2000,-1000},{2000,1000},{-2000,-1000},{-2000,1000},
      {3000,0},{-3000,0},{0,-3000},{0,3000},{3000,-1500},{3000,1500},{-3000,-1500},{-3000,1500},
      {4000,0},{-4000,0},{0,-4000},{0,4000},{4000,-2000},{4000,2000},{-4000,-2000},{-4000,2000},
      {5000,0},{-5000,0},{0,-5000},{0,5000},{5000,-1500},{5000,1500},{-5000,-1500},{-5000,1500}};
    uint32_t x=0,z=0,y=0,ground_region=0;unsigned target=UINT32_MAX;
    for(unsigned a=0;a<sizeof order/sizeof order[0]&&target==UINT32_MAX;++a) {
        r=order[a]/32u;const unsigned j=order[a]%32u;PlatformViewSlot v;uint32_t poly[4];
        if(!platform_view_slot(r,j,&v)||!platform_horizontal_track(cpu,r,j)||!platform_native_polygon(cpu,r,j,&v,poly))continue;
        for(unsigned k=0;k<sizeof offsets/sizeof offsets[0];++k) {
            uint32_t xx=v.x+(uint32_t)offsets[k][0],zz=v.z+(uint32_t)offsets[k][1],yy=0,rr=0;unsigned tx=0,tz=0;int32_t attr=0;CameraTarget cam;
            if(!terrain_region(xx,zz,&rr,&tx,&tz)||!native_ground_height(cpu,xx,zz,&yy)||!native_ground_attribute(cpu,xx,zz,&attr)||attr>=P2_SURFACE_NORMAL_LIMIT||
               (int64_t)(int32_t)yy-(int32_t)v.y>2200||(int64_t)(int32_t)v.y-(int32_t)yy>2200||
               (rr==r&&trap_inside(trap_local_point(xx,zz),poly))||!camera_target(xx,zz,&cam)||(cam.slot!=UINT32_MAX&&cam.type!=0u))continue;
            x=xx;y=yy;z=zz;ground_region=rr;target=r*32u+j;break;
        }
    }
    if(target==UINT32_MAX)return 0;
    psx_mod_write_word(s+P2_PLATFORM_FIX_SPAWN_X,psx_mod_read_word(p1+24u));
    psx_mod_write_word(s+P2_PLATFORM_FIX_SPAWN_Z,psx_mod_read_word(p1+32u));
    const uint32_t ox=psx_mod_read_word(0x80073944u),oy=psx_mod_read_word(0x80073948u),oz=psx_mod_read_word(0x8007394cu),anim=psx_mod_read_word(GP+0x288u);
    const uint32_t before[3]={psx_mod_read_word(p1+24u)-ox,psx_mod_read_word(p1+28u),psx_mod_read_word(p1+32u)-oz};
    const uint32_t after[3]={x-ox,y+anim-oy,z-oz};
    for(unsigned i=0;i<BODY_PARTS;++i)for(unsigned k=0;k<3;++k){const uint32_t a=DRAW_OUTPUT+i*16u+k*4u;psx_mod_write_word(a,psx_mod_read_word(a)+after[k]-before[k]);}
    psx_mod_write_word(p1+24u,x);psx_mod_write_word(p1+28u,y+anim-oy);psx_mod_write_word(p1+32u,z);psx_mod_write_word(GP+0x290u,y);psx_mod_write_word(GP+0x298u,ground_region);
    psx_mod_write_word(p2+24u,x);psx_mod_write_word(p2+28u,y+psx_mod_read_word(s+P2_ANIM_Y));psx_mod_write_word(p2+32u,z);
#ifdef BTJ_COOP_TEST_PLATFORM_JUMP_ONLY
    p2_history_reset(s,x,z);
#endif
    psx_mod_write_word(s+P2_SPAWN_X,x);psx_mod_write_word(s+P2_SPAWN_Z,z);psx_mod_write_word(s+P2_GROUND_Y,y);psx_mod_write_word(s+P2_VERTICAL_BASE,y);
    psx_mod_write_word(s+P2_POSE_STATE,P2_IDLE_STATE);psx_mod_write_word(s+P2_POSE_FRAME,0);psx_mod_write_word(s+P2_VIEW_VALID,0);
    psx_mod_write_word(s+P2_COMBAT_VALID,0);psx_mod_write_word(s+P2_PREVIOUS_TICK,0);psx_mod_write_word(s+P2_PLATFORM_FIX_TARGET,target+1u);psx_mod_write_word(s+FIX_ANIM_AT,tick);
    fprintf(stderr,"BTJ_FIXTURE_PLATFORM_NEAR tick=%u id=%u x=%d z=%d floor=%d ground_region=%u\n",tick,target,(int32_t)x,(int32_t)z,(int32_t)y,ground_region);
    return 1;
}

#ifdef BTJ_COOP_TEST_PLATFORM_MODE5_ONLY
static void platform_effect_fixture_observe(CPUState *cpu,uint32_t tick,int ground) {
    const uint32_t s=private_storage,st=psx_mod_read_word(s+FIX_STAGE);
    if(psx_mod_read_word(s+FIX_FAILED)||st>=48u||psx_mod_read_word(s+P2_PICKUP_INIT)!=1u)return;
    if(!st) {
        const uint32_t first=psx_mod_read_word(s+FIX_START_TICK);
        if(!first){psx_mod_write_word(s+FIX_START_TICK,tick);return;}
        if(!ground||tick-first<24u)return;
        if(!platform_support_test_near(cpu,tick)){fixture_fail(45u,"mode5 actual safe approach unavailable");return;}
        psx_mod_write_word(s+FIX_STAGE,45u);return;
    }
    PlatformViewSlot v;
    if(!platform_view_slot(PLATFORM_MODE5_ID/32u,PLATFORM_MODE5_ID%32u,&v)||v.type||
       psx_mod_read_byte(0x8008fd04u+PLATFORM_MODE5_ID)!=5u){fixture_fail(st,"actual mode5 original slot unavailable");return;}
    const unsigned phase=psx_mod_read_byte(0x800a2c50u+PLATFORM_MODE5_ID);
    if(st==45u) {
        const uint32_t dt=tick-psx_mod_read_word(s+FIX_ANIM_AT);uint64_t visited=0;unsigned count=0;
        if(dt<90u)return;
        if(!native_region_mask(&visited,&count)||!(visited&(UINT64_C(1)<<(PLATFORM_MODE5_ID/32u)))) {
            if(dt>240u)fixture_fail(45u,"mode5 native region unavailable");return;
        }
        psx_mod_write_word(s+P2_PLATFORM_FIX_START,tick);
        psx_mod_write_word(s+P2_PLATFORM_FIX_REF_PHASE,phase);psx_mod_write_word(s+P2_PLATFORM_FIX_REF_COUNT,0u);
        psx_mod_write_word(s+P2_PLATFORM_FIX_REF_WRAP,0u);
        psx_mod_write_word(s+P2_EFFECT_FIX_REF_EVENTS,0u);psx_mod_write_word(s+P2_EFFECT_FIX_REMOTE_EVENTS,0u);
        psx_mod_write_word(s+P2_EFFECT_FIX_REF_CONSUMED,0u);psx_mod_write_word(s+P2_EFFECT_FIX_REMOTE_CONSUMED,0u);
        psx_mod_write_word(s+P2_EFFECT_PENDING_PATH,0u);
        fprintf(stderr,"BTJ_FIXTURE_PASS stage=45 tick=%u actual_platform=%u\n",tick,PLATFORM_MODE5_ID);
        psx_mod_write_word(s+FIX_STAGE,46u);return;
    }
    const uint32_t start=psx_mod_read_word(s+P2_PLATFORM_FIX_START);
    if(st==46u) {
        const uint32_t previous=psx_mod_read_word(s+P2_PLATFORM_FIX_REF_PHASE);
        fprintf(stderr,"BTJ_MODE5_REFERENCE tick=%u phase=%u pos=%d/%d/%d hp=%u/%u\n",tick,phase,(int32_t)v.x,(int32_t)v.y,(int32_t)v.z,fixture_hp1(),psx_mod_read_word(s+P2_HEALTH));
        if(phase!=(previous+1u)%64u){fixture_fail(46u,"native mode5 reference phase discontinuity");return;}
        psx_mod_write_word(s+P2_PLATFORM_FIX_REF_PHASE,phase);count_target(P2_PLATFORM_FIX_REF_COUNT);
        if(previous==63u&&phase==0u)count_target(P2_PLATFORM_FIX_REF_WRAP);
        if(psx_mod_read_word(s+P2_PLATFORM_FIX_REF_COUNT)==64u) {
            if(psx_mod_read_word(s+P2_PLATFORM_FIX_REF_WRAP)!=1u||psx_mod_read_word(s+P2_EFFECT_FIX_REF_EVENTS)!=1u||
               psx_mod_read_word(s+P2_EFFECT_FIX_REF_CONSUMED)!=1u){fixture_fail(46u,"native mode5 reference phase-zero event not observed exactly once");return;}
            if(!platform_support_test_place(cpu,tick,0)){fixture_fail(46u,"actual mode5 polygon/P1 safe spawn unavailable after reference");return;}
            fprintf(stderr,"BTJ_FIXTURE_PASS stage=46 tick=%u id=%u reference=64 wrap=1 events=1 consumed=1\n",tick,PLATFORM_MODE5_ID);
            psx_mod_write_word(s+FIX_STAGE,47u);return;
        }
        if(tick-start>240u)fixture_fail(46u,"native mode5 reference timeout");
        return;
    }
    if(psx_mod_read_word(s+P2_PLATFORM_FIX_TRACK_COUNT)>=64u&&psx_mod_read_word(s+P2_PLATFORM_FIX_WRAP_COUNT)==1u&&
       psx_mod_read_word(s+P2_EFFECT_FIX_REMOTE_EVENTS)==1u&&psx_mod_read_word(s+P2_EFFECT_FIX_REMOTE_CONSUMED)==1u&&
       psx_mod_read_word(s+P2_PLATFORM_SUPPORT_COUNT)>=64u&&psx_mod_read_word(s+P2_PLATFORM_MOVE_COUNT)>0u&&
       psx_mod_read_word(s+P2_PLATFORM_SUPPORT_TICK)==tick&&psx_mod_read_word(s+P2_PLATFORM_SUPPORT_ID)==PLATFORM_MODE5_ID+1u&&
       psx_mod_read_word(s+P2_GROUND_Y)==psx_mod_read_word(s+P2_PLATFORM_SUPPORT_Y)) {
        fprintf(stderr,"BTJ_FIXTURE_PASS stage=47 tick=%u id=%u track=%u wrap=1 events=1 consumed=1 support=%u moving=%u floor=%d hp=%u/%u\n",
          tick,PLATFORM_MODE5_ID,psx_mod_read_word(s+P2_PLATFORM_FIX_TRACK_COUNT),psx_mod_read_word(s+P2_PLATFORM_SUPPORT_COUNT),
          psx_mod_read_word(s+P2_PLATFORM_MOVE_COUNT),(int32_t)psx_mod_read_word(s+P2_GROUND_Y),fixture_hp1(),psx_mod_read_word(s+P2_HEALTH));
        psx_mod_write_word(s+FIX_STAGE,48u);fprintf(stderr,"BTJ_FIXTURE_COMPLETE\n");return;
    }
    if(tick-start>240u)fixture_fail(47u,"remote mode5 cycle, shared effect or native standing contact not matched");
}
#endif
static int platform_support_test_place(CPUState *cpu,uint32_t tick,int both) {
    const uint32_t s=private_storage,p2=psx_mod_read_word(s);
    const uint32_t target=psx_mod_read_word(s+P2_PLATFORM_FIX_TARGET);
    if(!target||target>36u*32u)return 0;
    const unsigned r=(target-1u)/32u;
    for(unsigned j=0;j<psx_mod_read_byte(PLATFORM_VIEW_COUNT+r);++j) {
        PlatformViewSlot v;uint32_t poly[4];
        if(target!=r*32u+j+1u||!platform_view_slot(r,j,&v)||!platform_native_polygon(cpu,r,j,&v,poly))continue;
        int32_t cx=0,cz=0;for(unsigned k=0;k<4;++k){cx+=(int16_t)poly[k];cz+=(int16_t)(poly[k]>>16);}
        cx/=4;cz/=4;
        const uint32_t x=psx_mod_read_word(REGION_ORIGIN+r*16u)+(uint32_t)cx,z=psx_mod_read_word(REGION_ORIGIN+r*16u+8u)+(uint32_t)cz;
        if(!trap_inside(trap_local_point(x,z),poly))continue;
        const uint32_t p1=psx_mod_read_word(ROOT_SLOT);
        uint32_t sx=x,sz=z,sy=v.y,sr=r;
        if(!ram(p1,NODE_BYTES))return 0;
        if(both) {
            /* Diagnostic placement on actual transformed support, not a
             * synthetic platform. Native P1 remains reference actor. */
            if(psx_mod_read_word(GP+0x1d0u)!=P2_IDLE_STATE)return 0;
        } else {
            sx=psx_mod_read_word(s+P2_PLATFORM_FIX_SPAWN_X);sz=psx_mod_read_word(s+P2_PLATFORM_FIX_SPAWN_Z);
            unsigned tx,tz;int32_t attr=0;
            if(!terrain_region(sx,sz,&sr,&tx,&tz)||!native_ground_height(cpu,sx,sz,&sy)||!native_ground_attribute(cpu,sx,sz,&attr)||attr>=P2_SURFACE_NORMAL_LIMIT)return 0;
            const int64_t dx=(int64_t)(int32_t)sx-(int32_t)v.x,dz=(int64_t)(int32_t)sz-(int32_t)v.z;
            if(dx*dx+dz*dz<=45000000)return 0;
        }
        const uint32_t ox=psx_mod_read_word(0x80073944u),oy=psx_mod_read_word(0x80073948u),oz=psx_mod_read_word(0x8007394cu),anim=psx_mod_read_word(GP+0x288u);
        const uint32_t before[3]={psx_mod_read_word(p1+24u)-ox,psx_mod_read_word(p1+28u),psx_mod_read_word(p1+32u)-oz};
        const uint32_t after[3]={sx-ox,sy+anim-oy,sz-oz};
        for(unsigned i=0;i<BODY_PARTS;++i)for(unsigned k=0;k<3;++k){const uint32_t a=DRAW_OUTPUT+i*16u+k*4u;psx_mod_write_word(a,psx_mod_read_word(a)+after[k]-before[k]);}
        psx_mod_write_word(p1+24u,sx);psx_mod_write_word(p1+28u,sy+anim-oy);psx_mod_write_word(p1+32u,sz);
        psx_mod_write_word(GP+0x290u,sy);psx_mod_write_word(GP+0x298u,sr);
        if(both) {
            fprintf(stderr,"BTJ_FIXTURE_PLATFORM_P1_REFERENCE tick=%u x=%d z=%d floor=%d region=%u\n",tick,(int32_t)sx,(int32_t)sz,(int32_t)sy,sr);
            psx_mod_write_word(s+P2_PLATFORM_FIX_P1_SEEN,0u);
            psx_mod_write_word(s+P2_PLATFORM_FIX_FALL_COUNT,0u);
            psx_mod_write_word(s+P2_PLATFORM_FIX_LOSS_TICK,0u);
            psx_mod_write_word(s+P2_PLATFORM_FIX_REF_COUNT,0u);
            psx_mod_write_word(s+P2_PLATFORM_FIX_REF_PHASE,psx_mod_read_byte(0x800a2c50u+target-1u));
            psx_mod_write_word(s+P2_PLATFORM_FIX_REF_WRAP,0u);
        } else fprintf(stderr,"BTJ_FIXTURE_PLATFORM_REMOTE_P1 tick=%u x=%d z=%d floor=%d region=%u\n",tick,(int32_t)sx,(int32_t)sz,(int32_t)sy,sr);
        psx_mod_write_word(s+P2_PLATFORM_REMOTE_COUNT,0u);
        psx_mod_write_word(s+P2_PLATFORM_FIX_TRACK_COUNT,0u);psx_mod_write_word(s+P2_PLATFORM_FIX_WRAP_COUNT,0u);
        psx_mod_write_word(p2+24u,x);psx_mod_write_word(p2+32u,z);psx_mod_write_word(p2+28u,v.y+psx_mod_read_word(s+P2_ANIM_Y));
#ifdef BTJ_COOP_TEST_PLATFORM_JUMP_ONLY
        p2_history_reset(s,x,z);
#endif
        psx_mod_write_word(s+P2_GROUND_Y,v.y);psx_mod_write_word(s+P2_VERTICAL_BASE,v.y);
        psx_mod_write_word(s+P2_POSE_STATE,P2_IDLE_STATE);psx_mod_write_word(s+P2_POSE_FRAME,0);
        psx_mod_write_word(s+P2_PLATFORM_FIX_TARGET,r*32u+j+1u);psx_mod_write_word(s+P2_PLATFORM_FIX_START,tick);
        psx_mod_write_word(s+P2_PLATFORM_SUPPORT_COUNT,0);psx_mod_write_word(s+P2_PLATFORM_MOVE_COUNT,0);
        /* Diagnostic teleport is not ordinary gameplay movement. Invalidate
         * its previous camera snapshot exactly like the other placement
         * fixtures; do not render old-origin data before native recenter. */
        psx_mod_write_word(s+P2_VIEW_VALID,0u);
        psx_mod_write_word(s+P2_COMBAT_VALID,0);psx_mod_write_word(s+P2_PREVIOUS_TICK,0);
        fprintf(stderr,"BTJ_FIXTURE_PLATFORM_PLACE tick=%u id=%u x=%d z=%d y=%d poly=%08x/%08x/%08x/%08x\n",
          tick,r*32u+j,(int32_t)x,(int32_t)z,(int32_t)v.y,poly[0],poly[1],poly[2],poly[3]);return 1;
    }
    return 0;
}
#ifdef BTJ_COOP_TEST_PLATFORM_JUMP_ONLY
static void platform_jump_reset(uint32_t s) {
    psx_mod_write_word(s+P2_PLATFORM_JUMP_READY_TICK,0u);
    psx_mod_write_word(s+P2_PLATFORM_JUMP_SEEN,0u);psx_mod_write_word(s+P2_PLATFORM_JUMP_FALL_SEEN,0u);
    psx_mod_write_word(s+P2_PLATFORM_JUMP_STEP_COUNT,0u);psx_mod_write_word(s+P2_PLATFORM_JUMP_START_TICK,0u);
}
#ifdef BTJ_COOP_TEST_PLATFORM_DEPART_ONLY
#define DEPART_PLATFORM_ID 583u
/* Find a plausible genuine walkable endpoint with the original native
 * height/normal queries, current transformed platform polygon and the
 * actor's actual camera. This only selects the controller input; it never
 * moves an actor, alters a platform or approves a landing. */
static int departure_route(CPUState *cpu,uint32_t actor,uint32_t yaw,uint32_t base,
                           uint32_t *mask,uint32_t *heading,int32_t *endpoint) {
    const unsigned r=DEPART_PLATFORM_ID/32u,j=DEPART_PLATFORM_ID%32u;
    PlatformViewSlot v;uint32_t poly[4];
    if((!ram(actor,NODE_BYTES)&&(actor<private_heap||actor>private_end-NODE_BYTES))||!platform_view_slot(r,j,&v)||!platform_native_polygon(cpu,r,j,&v,poly))return 0;
    const uint32_t x=psx_mod_read_word(actor+24u),z=psx_mod_read_word(actor+32u);
    static const uint32_t dirs[]={0x1000u,0x3000u,0x2000u,0x6000u,0x4000u,0xc000u,0x8000u,0x9000u};
    for(unsigned k=0;k<8u;++k) {
        uint32_t a=0,dx=0,dz=0;
        if(!native_heading(dirs[k],yaw,&a)||!native_fall_travel(cpu,a,&dx,&dz))continue;
        /* The genuine adjacent safe terrace is east of this original slot.
         * Direction is still decided using the native camera & pad mapping. */
        if((int32_t)dx<45)continue;
        int valid=1,land=0;uint32_t end=0;
        for(unsigned n=1;n<=17u;++n) {
            uint32_t xx=x+n*dx,zz=z+n*dz,yy=0,rr=0;unsigned tx=0,tz=0;int32_t attr=0;
            if(!terrain_region(xx,zz,&rr,&tx,&tz)){valid=0;break;}
            if(rr==r&&trap_inside(trap_local_point(xx,zz),poly))continue;
            if(!native_ground_height(cpu,xx,zz,&yy)||(int64_t)(int32_t)yy-(int32_t)base< -100){valid=0;break;}
            if(n>=12u&&n<=16u&&native_ground_attribute(cpu,xx,zz,&attr)&&attr<P2_SURFACE_NORMAL_LIMIT&&
               (int64_t)(int32_t)yy-(int32_t)base<=320) {++land;end=yy;}
        }
        if(valid&&land>=3){*mask=dirs[k]>>8;*heading=a;*endpoint=(int32_t)end;return 1;}
    }
    return 0;
}
#ifdef BTJ_COOP_TEST_PLATFORM_WALK_ONLY
static void platform_walk_fixture_observe(CPUState *cpu,uint32_t tick,int ground) {
    const uint32_t s=private_storage,st=psx_mod_read_word(s+FIX_STAGE);
    if(psx_mod_read_word(s+FIX_FAILED)||st>=48u||psx_mod_read_word(s+P2_PICKUP_INIT)!=1u)return;
    if(!st) {
        const uint32_t first=psx_mod_read_word(s+FIX_START_TICK);
        if(!first){psx_mod_write_word(s+FIX_START_TICK,tick);return;}
        if(!ground||tick-first<24u)return;
        if(!platform_support_test_near(cpu,tick)){fixture_fail(45u,"actual walk departure approach unavailable");return;}
        psx_mod_write_word(s+FIX_STAGE,45u);return;
    }
    const uint32_t target=psx_mod_read_word(s+P2_PLATFORM_FIX_TARGET);
    if(target!=DEPART_PLATFORM_ID+1u){fixture_fail(st,"original walk platform unavailable");return;}
    if(st==45u) {
        const uint32_t dt=tick-psx_mod_read_word(s+FIX_ANIM_AT);uint64_t visited=0;unsigned count=0;
        if(dt<90u)return;
        if(!native_region_mask(&visited,&count)||!(visited&(UINT64_C(1)<<(DEPART_PLATFORM_ID/32u)))) {
            if(dt>240u)fixture_fail(st,"native walk region unavailable");return;
        }
        if(!platform_support_test_place(cpu,tick,1)){fixture_fail(st,"original walk polygon unavailable");return;}
        platform_jump_reset(s);
        psx_mod_write_word(s+P2_PLATFORM_JUMP_P1_HP,fixture_hp1());psx_mod_write_word(s+P2_PLATFORM_JUMP_P2_HP,psx_mod_read_word(s+P2_HEALTH));
        fprintf(stderr,"BTJ_FIXTURE_PASS stage=45 tick=%u actual_platform=%u\n",tick,DEPART_PLATFORM_ID);
        psx_mod_write_word(s+FIX_STAGE,46u);return;
    }
    const uint32_t p1=psx_mod_read_word(ROOT_SLOT),p2=psx_mod_read_word(s);
    const uint32_t phase=psx_mod_read_byte(0x800a2c50u+DEPART_PLATFORM_ID),f1=psx_mod_read_byte(GP+0x798u),
      f2=psx_mod_read_word(s+P2_PLATFORM_SUPPORT_TICK)==tick&&psx_mod_read_word(s+P2_PLATFORM_SUPPORT_ID)==target;
    const uint32_t st1=psx_mod_read_word(GP+0x1d0u),st2=psx_mod_read_word(s+P2_POSE_STATE),
      n1=psx_mod_read_word(GP+0x2b8u),n2=psx_mod_read_word(s+P2_FALL_STEPS);
    const uint32_t b1=psx_mod_read_word(GP+0x290u),b2=psx_mod_read_word(s+P2_VERTICAL_BASE);
    if(fixture_hp1()!=psx_mod_read_word(s+P2_PLATFORM_JUMP_P1_HP)||psx_mod_read_word(s+P2_HEALTH)!=psx_mod_read_word(s+P2_PLATFORM_JUMP_P2_HP)) {
        fixture_fail(st,"walk test health changed before fall qualification");return;
    }
    if(st==46u) {
        uint32_t pad=0,heading=0;int32_t end=0;
        const uint32_t yaw=psx_mod_read_word(GP+0x740u)&4095u;
        if(!(phase&3u)&&st1==P2_IDLE_STATE&&st2==P2_IDLE_STATE&&f1&&f2&&b1==b2&&
           actor_camera_yaw(s,tick)==yaw&&departure_route(cpu,p1,yaw,b1,&pad,&heading,&end)) {
            psx_mod_write_word(s+P2_PLATFORM_JUMP_READY_TICK,tick);
            psx_mod_write_word(s+P2_PLATFORM_JUMP_START_BASE,b1);
            psx_mod_write_word(s+P2_DEPART_DRAW_STAGE,47u);
            fprintf(stderr,"BTJ_PLATFORM_WALK_READY tick=%u phase=%u pad=%u heading=%u base=%d\n",tick,phase,pad,heading,(int32_t)b1);
            fprintf(stderr,"BTJ_FIXTURE_PASS stage=46 tick=%u actual_platform=%u ready_walk=1\n",tick,DEPART_PLATFORM_ID);
            psx_mod_write_word(s+FIX_STAGE,47u);
        } else if(tick-psx_mod_read_word(s+P2_PLATFORM_FIX_START)>780u)fixture_fail(st,"no original walk approach");
        return;
    }
    if(st1==P2_DIRECTION_STATE)psx_mod_write_word(s+P2_WALK_SEEN_P1,1u);
    if(st2==P2_DIRECTION_STATE)psx_mod_write_word(s+P2_WALK_SEEN_P2,1u);
    if(psx_mod_read_word(s+P2_WALK_SEEN_P1)&&st1==P2_FALL_LEDGE&&!f1&&n1)
        psx_mod_write_word(s+P2_WALK_FALL_P1,n1);
    if(psx_mod_read_word(s+P2_WALK_SEEN_P2)&&st2==P2_FALL_LEDGE&&!f2&&n2)
        psx_mod_write_word(s+P2_WALK_FALL_P2,n2);
    uint32_t y1=0,y2=0;const uint32_t x1=psx_mod_read_word(p1+24u),z1=psx_mod_read_word(p1+32u),x2=psx_mod_read_word(p2+24u),z2=psx_mod_read_word(p2+32u);
    const int q1=native_ground_height(cpu,x1,z1,&y1),q2=native_ground_height(cpu,x2,z2,&y2);
    fprintf(stderr,"BTJ_PLATFORM_WALK_STEP tick=%u phase=%u state=%u/%u support=%u/%u base=%d/%d steps=%u/%u x=%d/%d z=%d/%d terrain=%d/%d valid=%d/%d drift=%d/%d private=%d/%d\n",
      tick,phase,st1,st2,f1,f2,(int32_t)b1,(int32_t)b2,n1,n2,(int32_t)x1,(int32_t)x2,(int32_t)z1,(int32_t)z2,
      (int32_t)y1,(int32_t)y2,q1,q2,(int32_t)psx_mod_read_word(0x800a6884u),(int32_t)psx_mod_read_word(0x800a688cu),
      (int32_t)psx_mod_read_word(s+P2_HISTORY_USED_X),(int32_t)psx_mod_read_word(s+P2_HISTORY_USED_Z));
    if(psx_mod_read_word(s+P2_WALK_FALL_P1)>=5u&&psx_mod_read_word(s+P2_WALK_FALL_P2)>=5u) {
        fprintf(stderr,"BTJ_FIXTURE_PASS stage=47 tick=%u id=%u fall=%u/%u hp=%u/%u\n",tick,DEPART_PLATFORM_ID,
          psx_mod_read_word(s+P2_WALK_FALL_P1),psx_mod_read_word(s+P2_WALK_FALL_P2),fixture_hp1(),psx_mod_read_word(s+P2_HEALTH));
        psx_mod_write_word(s+FIX_STAGE,48u);fprintf(stderr,"BTJ_FIXTURE_COMPLETE\n");return;
    }
    if(tick-psx_mod_read_word(s+P2_PLATFORM_JUMP_READY_TICK)>180u)fixture_fail(st,"actual walk-off falls not both observed");
}
#endif
static void platform_depart_fixture_observe(CPUState *cpu,uint32_t tick,int ground) {
#ifdef BTJ_COOP_TEST_PLATFORM_WALK_ONLY
    platform_walk_fixture_observe(cpu,tick,ground);return;
#endif
    const uint32_t s=private_storage,st=psx_mod_read_word(s+FIX_STAGE);
    if(psx_mod_read_word(s+FIX_FAILED)||st>=48u||psx_mod_read_word(s+P2_PICKUP_INIT)!=1u)return;
    if(!st) {
        const uint32_t first=psx_mod_read_word(s+FIX_START_TICK);
        if(!first){psx_mod_write_word(s+FIX_START_TICK,tick);return;}
        if(!ground||tick-first<24u)return;
        if(!platform_support_test_near(cpu,tick)){fixture_fail(45u,"actual departure approach unavailable");return;}
        psx_mod_write_word(s+FIX_STAGE,45u);return;
    }
    const uint32_t target=psx_mod_read_word(s+P2_PLATFORM_FIX_TARGET);
    if(target!=DEPART_PLATFORM_ID+1u){fixture_fail(st,"original departure slot unavailable");return;}
    if(st==45u) {
        const uint32_t dt=tick-psx_mod_read_word(s+FIX_ANIM_AT);uint64_t visited=0;unsigned count=0;
        if(dt<90u)return;
        if(!native_region_mask(&visited,&count)||!(visited&(UINT64_C(1)<<(DEPART_PLATFORM_ID/32u)))) {
            if(dt>240u)fixture_fail(st,"native departure region unavailable");return;
        }
        if(!platform_support_test_place(cpu,tick,1)){fixture_fail(st,"original departure polygon unavailable");return;}
        platform_jump_reset(s);
        psx_mod_write_word(s+P2_PLATFORM_JUMP_P1_HP,fixture_hp1());psx_mod_write_word(s+P2_PLATFORM_JUMP_P2_HP,psx_mod_read_word(s+P2_HEALTH));
        fprintf(stderr,"BTJ_FIXTURE_PASS stage=45 tick=%u actual_platform=%u\n",tick,DEPART_PLATFORM_ID);
        psx_mod_write_word(s+FIX_STAGE,46u);return;
    }
    const unsigned path=st==46u?1u:2u;
    psx_mod_write_word(s+P2_DEPART_DRAW_STAGE,st);
    const uint32_t p1=psx_mod_read_word(ROOT_SLOT),p2=psx_mod_read_word(s),actor=path==1u?p1:p2;
    const uint32_t phase=psx_mod_read_byte(0x800a2c50u+DEPART_PLATFORM_ID),f1=psx_mod_read_byte(GP+0x798u);
    const uint32_t f2=psx_mod_read_word(s+P2_PLATFORM_SUPPORT_TICK)==tick&&psx_mod_read_word(s+P2_PLATFORM_SUPPORT_ID)==target;
    const uint32_t st1=psx_mod_read_word(GP+0x1d0u),st2=psx_mod_read_word(s+P2_POSE_STATE);
    const uint32_t n1=psx_mod_read_word(GP+0x2b8u),n2=psx_mod_read_word(s+P2_FALL_STEPS);
    const uint32_t active_state=path==1u?st1:st2,steps=path==1u?n1:n2,support=path==1u?f1:f2;
    const uint32_t base=path==1u?psx_mod_read_word(GP+0x290u):psx_mod_read_word(s+P2_VERTICAL_BASE);
    const uint32_t x=psx_mod_read_word(actor+24u),z=psx_mod_read_word(actor+32u);
    const uint32_t yaw=path==1u?(psx_mod_read_word(GP+0x740u)&4095u):actor_camera_yaw(s,tick);
    const uint32_t ready=psx_mod_read_word(s+P2_PLATFORM_JUMP_READY_TICK);
    const int64_t host_dx=(int64_t)(int32_t)psx_mod_read_word(p1+24u)-(int32_t)psx_mod_read_word(s+P2_PLATFORM_FIX_SPAWN_X),
                  host_dz=(int64_t)(int32_t)psx_mod_read_word(p1+32u)-(int32_t)psx_mod_read_word(s+P2_PLATFORM_FIX_SPAWN_Z);
    const int host_neutral=native_idle_variants_identity()&&native_idle_variant(st1)&&
       !(psx_mod_read_word(GP+0x620u)&0xf0c0u)&&!(psx_mod_read_word(GP+0x704u)&0xf0c0u)&&
       host_dx*host_dx+host_dz*host_dz<=INT64_C(256)*256;
    if(fixture_hp1()!=psx_mod_read_word(s+P2_PLATFORM_JUMP_P1_HP)||psx_mod_read_word(s+P2_HEALTH)!=psx_mod_read_word(s+P2_PLATFORM_JUMP_P2_HP)) {
        fixture_fail(st,"health changed during departure");return;
    }
    if(!ready) {
        uint32_t mask=0,heading=0;int32_t end=0;
        /* P1 chooses an actual safe native phase, P2 waits one native
         * step before the observed P1 takeoff phase to account for input
         * delivery. Never force the platform phase. */
        const int phase_ready=path==1u?!(phase&3u):phase==((psx_mod_read_word(s+P2_PLATFORM_JUMP_REF_PHASE)+127u)&127u);
        if(phase_ready&&active_state==P2_IDLE_STATE&&support&&
           (path!=1u||(f2&&st2==P2_IDLE_STATE))&&
           (path!=2u||(psx_mod_read_word(s+P2_VIEW_VALID)==1u&&psx_mod_read_word(s+P2_CAMERA_VALID)==1u&&
              tick-psx_mod_read_word(s+P2_VIEW_TICK)<=6u&&host_neutral&&
              x!=psx_mod_read_word(p1+24u)))&&
           departure_route(cpu,actor,yaw,base,&mask,&heading,&end)) {
            psx_mod_write_word(s+P2_PLATFORM_JUMP_READY_TICK,tick);
            psx_mod_write_word(s+P2_PLATFORM_JUMP_START_BASE,base);
            psx_mod_write_word(s+P2_DEPART_PAD,mask);psx_mod_write_word(s+P2_DEPART_HEADING,heading);
            psx_mod_write_word(s+P2_DEPART_START_X,x);psx_mod_write_word(s+P2_DEPART_START_Z,z);
            psx_mod_write_word(s+P2_DEPART_LOST,0);
            fprintf(stderr,"BTJ_PLATFORM_DEPART_READY tick=%u path=%u phase=%u pad=%u yaw=%u heading=%u x=%d z=%d base=%d end=%d\n",
             tick,path,phase,mask,yaw,heading,(int32_t)x,(int32_t)z,(int32_t)base,end);
        } else if(tick-psx_mod_read_word(s+P2_PLATFORM_FIX_START)>780u)fixture_fail(st,"no safe original directional route during two native cycles");
        return;
    }
    if(path==1u&&(!f2||st2!=P2_IDLE_STATE||n2)){fixture_fail(st,"P2 changed during original departure");return;}
    const uint32_t landed=psx_mod_read_word(s+P2_DEPART_LANDED_TICK);
    if(path==1u&&landed) {
        if(st1==P2_IDLE_STATE&&!n1&&!f1) {
            if(!platform_support_test_place(cpu,tick,0)){fixture_fail(st,"remote departure placement unavailable");return;}
            fprintf(stderr,"BTJ_FIXTURE_PASS stage=46 tick=%u id=%u depart_steps=%u path=1 landing=1 settled=%u\n",
             tick,DEPART_PLATFORM_ID,psx_mod_read_word(s+P2_PLATFORM_JUMP_STEP_COUNT),tick-landed);
            platform_jump_reset(s);psx_mod_write_word(s+P2_DEPART_LANDED_TICK,0u);
            psx_mod_write_word(s+FIX_STAGE,47u);
        } else if(tick-landed>120u)fixture_fail(st,"original landing did not settle to idle");
        return;
    }
    if(path==2u&&!host_neutral) {fixture_fail(st,"remote departure changed original host input/state or exceeded idle motion bound");return;}
    if(path==2u)fprintf(stderr,"BTJ_PLATFORM_DEPART_HOST_IDLE tick=%u state=%u held=%u pressed=%u dx=%d dz=%d\n",
      tick,st1,psx_mod_read_word(GP+0x620u)&0xf0c0u,psx_mod_read_word(GP+0x704u)&0xf0c0u,(int32_t)host_dx,(int32_t)host_dz);
    if(active_state==P2_JUMP_FORWARD&&!psx_mod_read_word(s+P2_PLATFORM_JUMP_SEEN)) {
        psx_mod_write_word(s+P2_PLATFORM_JUMP_SEEN,1u);psx_mod_write_word(s+P2_PLATFORM_JUMP_START_TICK,tick);
        if(path==1u)psx_mod_write_word(s+P2_PLATFORM_JUMP_REF_PHASE,phase);
    }
    if(!psx_mod_read_word(s+P2_PLATFORM_JUMP_SEEN)) {
        if(tick-ready>60u)fixture_fail(st,"actual directional Cross input not observed");return;
    }
    if(!support)psx_mod_write_word(s+P2_DEPART_LOST,1u);
    if(active_state==P2_FALL_FORWARD)psx_mod_write_word(s+P2_PLATFORM_JUMP_FALL_SEEN,1u);
    uint32_t floor=0;int32_t attr=0;
    const int native_floor=native_ground_height(cpu,x,z,&floor)&&native_ground_attribute(cpu,x,z,&attr);
    fprintf(stderr,"BTJ_PLATFORM_DEPART_STEP tick=%u path=%u phase=%u state=%u base=%d steps=%u support=%u x=%d z=%d other_state=%u other_support=%u floor=%d attr=%d valid=%d yaw=%u heading=%u\n",
      tick,path,phase,active_state,(int32_t)base,steps,support,(int32_t)x,(int32_t)z,path==1u?st2:st1,path==1u?f2:f1,
      (int32_t)floor,attr,native_floor,yaw,path==1u?(psx_mod_read_word(GP+0x284u)&4095u):psx_mod_read_word(s+P2_HEADING));
    count_target(P2_PLATFORM_JUMP_STEP_COUNT);
    if(psx_mod_read_word(s+P2_PLATFORM_JUMP_FALL_SEEN)&&psx_mod_read_word(s+P2_DEPART_LOST)&&is_land(active_state)&&!support&&!steps) {
        const int64_t dx=(int64_t)(int32_t)x-(int32_t)psx_mod_read_word(s+P2_DEPART_START_X),
                      dz=(int64_t)(int32_t)z-(int32_t)psx_mod_read_word(s+P2_DEPART_START_Z);
        if(!native_floor||base!=floor||attr>=P2_SURFACE_NORMAL_LIMIT||dx*dx+dz*dz<INT64_C(800)*800) {
            fixture_fail(st,"no genuine walkable terrain landing");return;
        }
        const unsigned n=psx_mod_read_word(s+P2_PLATFORM_JUMP_STEP_COUNT);
        if(path==1u) {
            psx_mod_write_word(s+P2_DEPART_LANDED_TICK,tick);
            fprintf(stderr,"BTJ_PLATFORM_DEPART_LANDED tick=%u path=1 waiting_native_idle=1\n",tick);
        } else {
            fprintf(stderr,"BTJ_FIXTURE_PASS stage=47 tick=%u id=%u depart_steps=%u path=2 landing=1 hp=%u/%u\n",tick,DEPART_PLATFORM_ID,n,fixture_hp1(),psx_mod_read_word(s+P2_HEALTH));
            psx_mod_write_word(s+FIX_STAGE,48u);fprintf(stderr,"BTJ_FIXTURE_COMPLETE\n");
        }
        return;
    }
    if(tick-ready>180u)fixture_fail(st,"directional departure did not reach actual terrain");
}
#endif
static void platform_jump_fixture_observe(CPUState *cpu,uint32_t tick,int ground) {
#ifdef BTJ_COOP_TEST_PLATFORM_DEPART_ONLY
    platform_depart_fixture_observe(cpu,tick,ground);return;
#endif
    const uint32_t s=private_storage,st=psx_mod_read_word(s+FIX_STAGE);
    if(psx_mod_read_word(s+FIX_FAILED)||st>=48u||psx_mod_read_word(s+P2_PICKUP_INIT)!=1u)return;
    if(!st) {
        const uint32_t first=psx_mod_read_word(s+FIX_START_TICK);
        if(!first){psx_mod_write_word(s+FIX_START_TICK,tick);return;}
        if(!ground||tick-first<24u)return;
        if(!platform_support_test_near(cpu,tick)){fixture_fail(45u,"actual approach for platform jump unavailable");return;}
        psx_mod_write_word(s+FIX_STAGE,45u);return;
    }
    const uint32_t target=psx_mod_read_word(s+P2_PLATFORM_FIX_TARGET);
    if(target!=772u){fixture_fail(st,"original mode2 jump target unavailable");return;}
    if(st==45u) {
        const uint32_t dt=tick-psx_mod_read_word(s+FIX_ANIM_AT);uint64_t visited=0;unsigned count=0;
        if(dt<90u)return;
        if(!native_region_mask(&visited,&count)||!(visited&(UINT64_C(1)<<24))) {
            if(dt>240u)fixture_fail(45u,"original platform region unavailable");return;
        }
        if(!platform_support_test_place(cpu,tick,1)){fixture_fail(45u,"original shared jump platform unavailable");return;}
        platform_jump_reset(s);
        psx_mod_write_word(s+P2_PLATFORM_JUMP_P1_HP,fixture_hp1());psx_mod_write_word(s+P2_PLATFORM_JUMP_P2_HP,psx_mod_read_word(s+P2_HEALTH));
        fprintf(stderr,"BTJ_FIXTURE_PASS stage=45 tick=%u actual_platform=771\n",tick);
        psx_mod_write_word(s+FIX_STAGE,46u);return;
    }
    const unsigned path=st==46u?1u:2u;
    const uint32_t p1=psx_mod_read_word(ROOT_SLOT),p2=psx_mod_read_word(s);
    const uint32_t phase=psx_mod_read_byte(0x800a2c50u+771u),f1=psx_mod_read_byte(GP+0x798u);
    const uint32_t f2=psx_mod_read_word(s+P2_PLATFORM_SUPPORT_TICK)==tick&&psx_mod_read_word(s+P2_PLATFORM_SUPPORT_ID)==target;
    const uint32_t st1=psx_mod_read_word(GP+0x1d0u),st2=psx_mod_read_word(s+P2_POSE_STATE);
    const uint32_t n1=psx_mod_read_word(GP+0x2b8u),n2=psx_mod_read_word(s+P2_FALL_STEPS);
    const int32_t b1=(int32_t)psx_mod_read_word(GP+0x290u),b2=(int32_t)psx_mod_read_word(s+P2_VERTICAL_BASE);
    const uint32_t active_state=path==1u?st1:st2,active_steps=path==1u?n1:n2,active_support=path==1u?f1:f2;
    const int32_t active_base=path==1u?b1:b2;
    const uint32_t ready=psx_mod_read_word(s+P2_PLATFORM_JUMP_READY_TICK);
    if(fixture_hp1()!=psx_mod_read_word(s+P2_PLATFORM_JUMP_P1_HP)||psx_mod_read_word(s+P2_HEALTH)!=psx_mod_read_word(s+P2_PLATFORM_JUMP_P2_HP)){
        fixture_fail(st,"health changed during isolated jump");return;
    }
    if(!ready) {
        /* Actual native track is almost stationary at phase52..72. Wait
         * for this geometry using original phase, never force a phase. */
        const unsigned ready_phase=path==1u?52u:(psx_mod_read_word(s+P2_PLATFORM_JUMP_REF_PHASE)+127u)%128u;
        if(phase==ready_phase&&active_state==P2_IDLE_STATE&&active_support&&
           (path!=1u||(f2&&st2==P2_IDLE_STATE&&b1==b2))) {
            psx_mod_write_word(s+P2_PLATFORM_JUMP_READY_TICK,tick);
            psx_mod_write_word(s+P2_PLATFORM_JUMP_START_BASE,(uint32_t)active_base);
            fprintf(stderr,"BTJ_PLATFORM_JUMP_READY tick=%u path=%u phase=%u base=%d\n",tick,path,phase,active_base);
        } else if(tick-psx_mod_read_word(s+P2_PLATFORM_FIX_START)>480u)fixture_fail(st,"native jump ready plateau not reached");
        return;
    }
    if(path==1u&&(!f2||st2!=P2_IDLE_STATE||n2)) {fixture_fail(st,"other player not standing during original P1 jump");return;}
    if(path==2u&&(psx_mod_read_word(p1+24u)!=psx_mod_read_word(s+P2_PLATFORM_FIX_SPAWN_X)||
                  psx_mod_read_word(p1+32u)!=psx_mod_read_word(s+P2_PLATFORM_FIX_SPAWN_Z))) {fixture_fail(st,"remote P2 jump moved P1");return;}
    if(active_state==P2_JUMP_STAND&&!psx_mod_read_word(s+P2_PLATFORM_JUMP_SEEN)) {
        psx_mod_write_word(s+P2_PLATFORM_JUMP_SEEN,1u);psx_mod_write_word(s+P2_PLATFORM_JUMP_START_TICK,tick);
        psx_mod_write_word(s+P2_PLATFORM_JUMP_START_PHASE,phase);
        if(path==1u)psx_mod_write_word(s+P2_PLATFORM_JUMP_REF_PHASE,phase);
    }
    if(!psx_mod_read_word(s+P2_PLATFORM_JUMP_SEEN)) {
        if(tick-ready>60u)fixture_fail(st,"real standing jump input not observed");return;
    }
    if(active_state==P2_FALL_STAND)psx_mod_write_word(s+P2_PLATFORM_JUMP_FALL_SEEN,1u);
    const uint32_t active=path==1u?p1:p2;
    fprintf(stderr,"BTJ_PLATFORM_JUMP_STEP tick=%u path=%u phase=%u state=%u base=%d steps=%u support=%u x=%d z=%d other_state=%u other_support=%u native_drift=%d/%d private_drift=%d/%d platform_xz=%d/%d\n",
      tick,path,phase,active_state,active_base,active_steps,active_support,(int32_t)psx_mod_read_word(active+24u),(int32_t)psx_mod_read_word(active+32u),
      path==1u?st2:st1,path==1u?f2:f1,(int32_t)psx_mod_read_word(0x800a6884u),(int32_t)psx_mod_read_word(0x800a688cu),
      (int32_t)psx_mod_read_word(s+P2_HISTORY_USED_X),(int32_t)psx_mod_read_word(s+P2_HISTORY_USED_Z),
      (int32_t)psx_mod_read_word(PLATFORM_VIEW_POS+771u*16u),(int32_t)psx_mod_read_word(PLATFORM_VIEW_POS+771u*16u+8u));
    count_target(P2_PLATFORM_JUMP_STEP_COUNT);
    if(psx_mod_read_word(s+P2_PLATFORM_JUMP_FALL_SEEN)&&active_support&&!active_steps&&active_state==P2_LAND_STAND) {
        const uint32_t n=psx_mod_read_word(s+P2_PLATFORM_JUMP_STEP_COUNT);
        if(active_base!=(int32_t)psx_mod_read_word(s+P2_PLATFORM_JUMP_START_BASE)||n<12u){fixture_fail(st,"original landing base or jump duration mismatch");return;}
        if(path==1u) {
            if(!platform_support_test_place(cpu,tick,0)){fixture_fail(st,"actual remote jump placement unavailable");return;}
            fprintf(stderr,"BTJ_FIXTURE_PASS stage=46 tick=%u id=771 jump_steps=%u path=1 landing=1\n",tick,n);
            platform_jump_reset(s);psx_mod_write_word(s+FIX_STAGE,47u);
        } else {
            fprintf(stderr,"BTJ_FIXTURE_PASS stage=47 tick=%u id=771 jump_steps=%u path=2 landing=1 hp=%u/%u\n",tick,n,fixture_hp1(),psx_mod_read_word(s+P2_HEALTH));
            psx_mod_write_word(s+FIX_STAGE,48u);fprintf(stderr,"BTJ_FIXTURE_COMPLETE\n");
        }
        return;
    }
    if(tick-ready>120u)fixture_fail(st,"real jump did not reacquire native platform");
}
#endif
#endif
#if (defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_VIEW_ONLY)) || defined(BTJ_COOP_NATIVE_INTEGRATED)
#include "gpu.h"
/* Fixture-only rendering experiment. The ordinary executable never
 * substitutes an incomplete local image for the actual shared frame. */
#define VIEW_FLIP 0x8002a9a8u
#define VIEW_TERRAIN_OT 0x800ae898u
static unsigned local_view_attempts,local_view_commits;
static uint32_t local_view_last_tick=UINT32_MAX;
static int local_view_identity(void) {
    return identity(VIEW_FLIP,"3ddc3ee348349415780bfc37e9e1c1680b0f1cc0cccd35f6b0b978e39ee9c6ad")&&
      identity(0x80020da8u,"05491040d2dce0ad930f18b774e6f9c09db04e619c2080d0c837599f6f908ede")&&
      identity(0x80026c70u,"853b2ead78790be04f7579f8425a9ceb33c3dec554aeed9ffc319776c9325a36")&&
      identity(0x8002847cu,"77a9389b4df4450915865526136f193aee2bf785da6ecf0123912ba652b7995a")&&
      identity(0x80060d90u,"c640a464450fb84d5f3ba35f2679e4bbd80e5565868c9bdaf1ae3e41bf47a9aa")&&
      identity(0x8005fb34u,"391f70344942074e758b60ca564485c477505f7560a360b5d1154e022c220916")&&
      identity(0x8005fb58u,"b9710b2930338d501709a8b55e048855e326a39c5e6e5d7e88b3224c46622455")&&
      identity(0x8005fc7cu,"77cc7d2bab09a1b92f20d1b5e034e515144b5a754c7d0132ffc15afae58abb77")&&
      identity(0x8005fd0cu,"2f228789930df0a6d6db76e145ba3301694d7c01b9df2dbf45d2f48ad7aaee1e")&&
      identity(0x80054418u,"0160e09b3239cbde6daba02bbdf9e8f443c8a9a8d9a95e3a7a9ab7a41183fc6d")&&
      identity(0x800548fcu,"591a83960a68f82e1ce3c086cbf0ec0a2a1478138cad2e77d9582f07da427cfa")&&
      identity(0x8005a39cu,"95c38668152263382e10cadbee34cb049c1c5c7bb2bda1e9e970b6cfa5c8a1a1")&&
      identity(BODY_DRAW,draw_sha)&&identity(MESH_DRAW,mesh_sha);
}
static uint32_t view_call(CPUState *c,uint32_t fn,uint32_t a0,uint32_t a1,uint32_t a2,uint32_t a3) {
    return psx_mod_call_guest(c,fn,0x80020db0u,a0,a1,a2,a3);
}
static void view_clear_ot(uint32_t ot) {
    psx_mod_write_word(ot,0x00ffffffu);
    for(unsigned i=1;i<OT_BYTES/4u;++i)psx_mod_write_word(ot+i*4u,(ot+(i-1u)*4u)&0xffffffu);
}
/* Verify every traversal packet is in the transaction's native packet
 * storage and chain runs through the cleared ordering table to its end. */
static unsigned view_ot_packets(uint32_t ot,uint32_t start,uint32_t end) {
    uint32_t p=(ot+OT_BYTES-4u)&0xffffffu;
    unsigned packets=0;
    for(unsigned n=0;n<OT_BYTES/4u+GPU_BLOCK*GPU_BLOCKS/4u;++n) {
        if(p==0xffffffu)return packets;
        if(p&3u)return 0;
        const uint32_t a=p|0x80000000u;
        uint32_t h=0;
        if(a>=ot&&a<ot+OT_BYTES) {
            h=psx_mod_read_word(a);if(h>>24)return 0;
        } else if(a>=start&&a<end) {
            h=psx_mod_read_word(a);unsigned words=h>>24;
            if(!words||words>32u||a+4u*(words+1u)>end)return 0;
            ++packets;
        } else return 0;
        p=h&0xffffffu;
    }
    return 0;
}
static void view_body(CPUState *cpu,uint32_t root,uint32_t ot,uint32_t output,uint32_t yaw,
                      uint32_t world_y,uint32_t ox,uint32_t oy,uint32_t oz) {
    const uint32_t sp=cpu->gpr[29];
    psx_mod_write_word(root+0x18u,psx_mod_read_word(root+0x18u)-ox);
    psx_mod_write_word(root+0x1cu,world_y-oy);
    psx_mod_write_word(root+0x20u,psx_mod_read_word(root+0x20u)-oz);
    psx_mod_write_word(sp+16u,output);psx_mod_write_word(sp+20u,0u);
    psx_mod_write_word(sp+24u,0u);psx_mod_write_word(sp+28u,0u);
    psx_mod_write_word(GP+0x26cu,1u);
    view_call(cpu,BODY_DRAW,root,DRAW_MATRIX,ot,0x1000u-(yaw&4095u));
    psx_mod_write_word(GP+0x26cu,0u);
}
/* The static draw tail is replayed only for dispatch types with no
 * special handler. The world positions/rotations/types and visibility
 * are the current native resident data, not a reconstruction. */
static int static_view_identity(void) {
    return identity(0x80040918u,"43b7ea4995f35aebbacb7de937de47c5ce9a3afea2ac6083970b3c42608efca3")&&
      identity(0x80040b54u,"8535b4324f07c8d1cb7da49bfc429c9515367c816a50bdc19e1da08ec8696e6d")&&
      identity(0x80040bd8u,"6016af1c1c925d8f5516ca5ddac32f75cb1b7f65eedf0666da233f4d5fe584be")&&
      identity(0x80041a70u,"53f172c3267ec8419df36c9cf0f9cd97f570f256e7a95716bad0a98f870a7958")&&
      identity(0x80041bccu,"7a4788e49ec0a696c7dfe166ce2faa3868c99c9a5a1e67a1f3d680d10e53aa91")&&
      identity(0x8005300cu,"704514f29a73ab66157012e520f845b26a05ce36a02445ea91e6414b977ba47c")&&
      identity(0x800608d0u,"f19116b25c14cf3c86d3d69538a6a313767a962604ac3bef3d8c945d2625c592")&&
      identity(0x8006052cu,"2b5bbea922b464e4c7c7fb83603a1a5f5e5313c6ae86aa780cc0418c246e9fa3")&&
      identity(0x800605ccu,"e0b40e58be45b2d9d5ca70015a1c0ccbf276b5624c2109de1d6cf1e8d58b1f12")&&
      identity(0x8002104cu,"8052b7e4abda2da403e39f556aeb1f9f61d3d92bcf55c8c36a08894ac4f7ca96")&&
      identity(0x80025170u,"4a98e5397941a7ad404cc4ac726d4df1f216f7c3226ed8f07adc3cc0f73d1032");
}
static int view_static_draw(CPUState *cpu,uint32_t ot,uint32_t px,uint32_t pz,
                           uint32_t ox,uint32_t oy,uint32_t oz,uint32_t end,unsigned *drawn) {
    const uint32_t sp=cpu->gpr[29],stack=0x800755d4u;
    unsigned candidates=0,visible=0,special=0;
    uint32_t start=psx_mod_read_word(GP+0x7dcu);
    *drawn=0;
    if(!static_view_identity()||!ram(sp,56u)||!ram(sp-0x2100u,0x2100u)||end<start||end-start<0x20000u)return 0;
    const uint32_t depth=psx_mod_read_word(stack),light=psx_mod_read_word(GP+0x188u);
    if(depth>0x240u||(depth&31u)||light>31u)return 0;
    /* Restore camera transform before native screen projection. */
    view_call(cpu,0x8005fc7cu,DRAW_MATRIX,0,0,0);
    view_call(cpu,0x8005fd0cu,DRAW_MATRIX,0,0,0);
    for(unsigned r=0;r<36u;++r) {
        if(psx_mod_read_byte(0x80094c04u+r)!=1u)continue;
        const unsigned n=psx_mod_read_byte(0x80112a60u+r);
        if(n>32u)return 0;
        for(unsigned j=0;j<n;++j) {
            const unsigned id=r*32u+j;
            const uint32_t pos=0x80083790u+id*16u,rot=0x800d8fd0u+id*8u;
            const uint32_t x=psx_mod_read_word(pos),y=psx_mod_read_word(pos+4u),z=psx_mod_read_word(pos+8u);
            if(!static_view_distance(x,z,px,pz))continue;
            const unsigned type=psx_mod_read_byte(0x800a15d0u+id);
            if(!static_view_type(type)){++special;continue;}
            ++candidates;
            const int64_t lx=(int64_t)(int32_t)x-(int32_t)ox,ly=(int64_t)(int32_t)y-(int32_t)oy,lz=(int64_t)(int32_t)z-(int32_t)oz;
            if(lx<INT16_MIN||lx>INT16_MAX||ly<INT16_MIN||ly>INT16_MAX||lz<INT16_MIN||lz>INT16_MAX)continue;
            psx_mod_write_half(sp+32u,(uint16_t)lx);psx_mod_write_half(sp+34u,(uint16_t)ly);psx_mod_write_half(sp+36u,(uint16_t)lz);
            psx_mod_write_half(sp+38u,0u);
            view_call(cpu,0x800608d0u,sp+32u,sp+40u,sp+44u,sp+48u);
            const int sx=terrain_s16(sp+40u),sy=terrain_s16(sp+42u);
            if(sx< -120||sx>440||sy< -100||sy>340)continue;
            ++visible;
            const uint32_t d=0x8010a964u+type*76u,model=psx_mod_read_word(d+8u);
            uint32_t budget=0,cur=psx_mod_read_word(GP+0x7dcu);
            if(cur>end||end-cur<0x20000u||!static_view_mesh_budget(model,&budget)||budget>end-cur-0x20000u) {
                fprintf(stderr,"BTJ_LOCAL_STATIC_REJECT type=%u region=%u slot=%u model=%08x budget=%u\n",type,r,j,model,budget);return 0;
            }
            const uint16_t flags=(uint16_t)terrain_s16(0x8008b94cu+id*2u);
            if(!(flags&0x7fffu))return 0;
            view_call(cpu,0x800548fcu,flags&0x8000u?3u:light,0,0,0);
            for(unsigned k=0;k<3u;++k)psx_mod_write_half(d+16u+k*2u,(uint16_t)terrain_s16(rot+k*2u));
            psx_mod_write_word(d+24u,(uint32_t)lx);psx_mod_write_word(d+28u,(uint32_t)ly);psx_mod_write_word(d+32u,(uint32_t)lz);
            psx_mod_write_word(d+64u,flags&0x7fffu);
            for(unsigned k=0;k<4u;++k)psx_mod_write_word(sp+16u+k*4u,0u);
            view_call(cpu,0x8005300cu,d,DRAW_MATRIX,ot,(uint32_t)terrain_s16(GP+0x1f8u));
            const uint32_t after=psx_mod_read_word(GP+0x7dcu),newdepth=psx_mod_read_word(stack);
            if(after<cur||after-cur>budget||(after&3u)||newdepth<depth||newdepth>depth+32u)return 0;
            if(newdepth==depth+32u)view_call(cpu,0x800605ccu,0,0,0,0);
            if(psx_mod_read_word(stack)!=depth)return 0;
            if(after>cur)++*drawn;
            view_call(cpu,0x8005fc7cu,DRAW_MATRIX,0,0,0);
            view_call(cpu,0x8005fd0cu,DRAW_MATRIX,0,0,0);
        }
    }
    view_call(cpu,0x800548fcu,light,0,0,0);
    fprintf(stderr,"BTJ_LOCAL_STATIC candidates=%u visible=%u drawn=%u bytes=%u special=%u\n",candidates,visible,*drawn,psx_mod_read_word(GP+0x7dcu)-start,special);
    return 1;
}
/* Render only the original pickup model, with the original resident
 * rotation/scale and canonical consumption gate. No pickup dispatcher,
 * particle update, sound, score or timer increment is replayed. */
static int pickup_view_identity(void) {
    return identity(0x80044f14u,"fbbcd32c41d8876ea75c6af97eda5f3f8f9de36b8a38d81f0ebcdefc9861223d")&&
      identity(0x80044fd0u,"7f6d908b23a7905228ef2fa9d393d821a0696683bff71fb3681ec5b7da5b2194")&&
      identity(0x80045050u,"fd69bcb35ff792fe4fbbac83f36d0e1b49f4bb6a557583140eaef1a04ee32109")&&
      identity(0x80045170u,"dc038bd79bea1f5c00f388452b2daf3d97849bdcd1573c90f4710ffe2627bc72")&&
      identity(0x800453c8u,"ff652212dbb9afacf11efc099fc93bc325f42eaf6c729e38d0a51aff08ad252b")&&
      identity(0x80045448u,"f946e227fb7a8f06e7ae28c8ec8d63dbd208860e355bff920278b36d2dcf3f8f")&&
      identity(0x80045490u,"76fffdd1605050e6ff950002b7e7b18059802cd28a8893b2924e92fafba320b6")&&
      identity(0x80052d20u,"bccbbe2b5fa3482c8ece94ed17c143eee6398f2100c7356be49c236984edef50")&&
      identity(0x80052e14u,"016744d771f11cc41ad877d18d0a49da7d6af415afa6a4e58969c4e40526a2ad")&&
      identity(0x80052fd0u,"a0d9a0b084e8af0825443c1c7278f66b6955de5fa99f80fba7196d39e322ad02");
}
static int view_pickup_draw(CPUState *cpu,uint32_t ot,uint32_t px,uint32_t pz,
                           uint32_t ox,uint32_t oy,uint32_t oz,uint32_t end,unsigned *drawn) {
    const uint32_t sp=cpu->gpr[29],stack=0x800755d4u,first=psx_mod_read_word(GP+0x7dcu);
    unsigned candidates=0,visible=0,hidden=0,unsupported=0,target_drawn=0;
#ifdef BTJ_COOP_NATIVE_INTEGRATED
    const uint32_t selected=0u;
#else
    const uint32_t selected=psx_mod_read_word(private_storage+FIX_VIEW_PICKUP_SELECTED);
#endif
    const unsigned target=selected?selected-1u:UINT32_MAX;
    *drawn=0;
    if(!pickup_view_identity()||!ram(sp,56u)||!ram(sp-0x2100u,0x2100u)||end<first||end-first<0x20000u)return 0;
    const uint32_t depth=psx_mod_read_word(stack),light=psx_mod_read_word(GP+0x188u);
    if(depth>0x240u||(depth&31u)||light>31u)return 0;
    view_call(cpu,0x8005fc7cu,DRAW_MATRIX,0,0,0);view_call(cpu,0x8005fd0cu,DRAW_MATRIX,0,0,0);
    view_call(cpu,0x800548fcu,11u,0,0,0);
    for(unsigned r=0;r<PICKUP_REGIONS;++r) {
        if(psx_mod_read_byte(0x80094c04u+r)!=1u)continue;
        const unsigned n=psx_mod_read_byte(PICKUP_COUNT+r);
        if(n>PICKUP_SLOTS)return 0;
        for(unsigned j=0;j<n;++j) {
            const unsigned id=r*PICKUP_SLOTS+j;
            const uint32_t pos=PICKUP_POS+id*16u,x=psx_mod_read_word(pos),y=psx_mod_read_word(pos+4u),z=psx_mod_read_word(pos+8u);
            if(!static_view_distance(x,z,px,pz))continue;
            if(!pickup_view_active(id)){++hidden;continue;}
            ++candidates;
            const int64_t lx=(int64_t)(int32_t)x-(int32_t)ox,ly=(int64_t)(int32_t)y-(int32_t)oy,lz=(int64_t)(int32_t)z-(int32_t)oz;
            if(lx<INT16_MIN||lx>INT16_MAX||ly<INT16_MIN||ly>INT16_MAX||lz<INT16_MIN||lz>INT16_MAX)continue;
            psx_mod_write_half(sp+32u,(uint16_t)lx);psx_mod_write_half(sp+34u,(uint16_t)ly);psx_mod_write_half(sp+36u,(uint16_t)lz);psx_mod_write_half(sp+38u,0u);
            view_call(cpu,0x800608d0u,sp+32u,sp+40u,sp+44u,sp+48u);
            const int sx=terrain_s16(sp+40u);if(sx< -80||sx>400)continue;
            ++visible;
            const unsigned type=psx_mod_read_byte(PICKUP_TYPE+id)&127u;
            const uint32_t d=0x800bf720u+type*76u;
            uint32_t budget=0,cur=psx_mod_read_word(GP+0x7dcu);
            if(!pickup_view_leaf_budget(d,&budget)){++unsupported;continue;}
            if(cur>end||end-cur<0x20000u||budget>end-cur-0x20000u)return 0;
            psx_mod_write_half(d+16u,0u);psx_mod_write_half(d+18u,(uint16_t)terrain_s16(0x800a3154u+id*2u));psx_mod_write_half(d+20u,0u);
            psx_mod_write_word(d+24u,(uint32_t)lx);psx_mod_write_word(d+28u,(uint32_t)ly);psx_mod_write_word(d+32u,(uint32_t)lz);
            psx_mod_write_word(d+64u,(uint32_t)terrain_s16(0x800d86d0u+id*2u));
            for(unsigned k=0;k<4u;++k)psx_mod_write_word(sp+16u+k*4u,0u);
            view_call(cpu,BODY_DRAW,d,DRAW_MATRIX,ot,psx_mod_read_word(GP+0x1f8u));
            const uint32_t after=psx_mod_read_word(GP+0x7dcu),newdepth=psx_mod_read_word(stack);
            if(after<cur||after-cur>budget||(after&3u)||newdepth<depth||newdepth>depth+32u)return 0;
            if(newdepth==depth+32u)view_call(cpu,0x800605ccu,0,0,0,0);
            if(psx_mod_read_word(stack)!=depth)return 0;
            if(after>cur){++*drawn;if(id==target)target_drawn=1;
                fprintf(stderr,"BTJ_LOCAL_PICKUP_ITEM tick=%u id=%u type=%u bytes=%u\n",psx_netplay_sim_tick(),id,type,after-cur);
            }
            view_call(cpu,0x8005fc7cu,DRAW_MATRIX,0,0,0);view_call(cpu,0x8005fd0cu,DRAW_MATRIX,0,0,0);
        }
    }
    view_call(cpu,0x800548fcu,light,0,0,0);
    fprintf(stderr,"BTJ_LOCAL_PICKUP candidates=%u visible=%u drawn=%u bytes=%u hidden=%u unsupported=%u target=%u/%u/%u\n",candidates,visible,*drawn,psx_mod_read_word(GP+0x7dcu)-first,hidden,unsupported,target,target<PICKUP_REGIONS*PICKUP_SLOTS?psx_mod_read_byte(PICKUP_STATE+target):255u,target_drawn);
    return 1;
}
/* Reproduce only the native platform draw tail. The original routine
 * 0x80041C30 mixes movement, sound and collision; none of those are
 * invoked here. Use the actual Level01 type0 model and canonical live
 * position/rotation/scale, with an independent camera projection. */
static int platform_view_identity(void) {
    return identity(0x800252b4u,"98582b76f030dce689c26234fbd86f31e0f873d57d72912506f0691ecffb7ed7")&&
      identity(0x80025360u,"d4cc79b5910d8a3e9d1273e03d637d6c767859540586722c7ea04a1a9113c30f")&&
      identity(0x800253e4u,"46491961d6432bf6356b04528f513e286249adb5347584126568c32c4f18a190")&&
      identity(0x80025504u,"317f847b52fd6e304d60e18cb3b3b9e9659d234c7aeaa26e69af2eeb284212e4")&&
      identity(0x80041c30u,"1b7fb88d8eb4f46437db585a28d8c3d960b5dbd0478028218fbab5d28c71dd2e")&&
      identity(0x80041c74u,"9bbab1e66a1dc931a2f6fc9a62ae89c0158ca82b3a5ccf4ad8089633eff97db3")&&
      identity(0x80041d00u,"bd868bc5234e212f47ef197a4c1e7042d0403ccf72760d4fa6f114fe42d9b65f")&&
      identity(0x80041d5cu,"62dcd41caa0dc4e5794359a8be3a963ba4144097ffa661b2380194bfd2c4b9a4")&&
      identity(0x80042190u,"1aeb0b028fada73511b28771cc9c3fd70c86d1d097e7d1c16c310d2480940169")&&
      identity(0x800421c4u,"0a836d4c0cb0e55b4bf81d9df623ee00b7a491a12eb43e5a123dd3df8b9a00b9")&&
      identity(0x80042214u,"265ed3272f13797332911ab063e16a8af2e56ed116cec8ac5a26b4b4246781a5")&&
      identity(0x8004225cu,"7b481c6fab3907c95f7250b70ba96eb039304d1aa1aa115abe1015492a541be9")&&
      identity(0x80042294u,"b0fa0e028ae944f820528d72d5e011226d810549f82af58c5b2ec6e1108c83f2")&&
      identity(0x800422ecu,"c69869474de6db5ea70d6583c2910eef5e0ef11b79939dce54aa6f4b31487d92")&&
      identity(0x80042314u,"e015f26ae49307462f3db5eaad464e59cb0c0f577d0aec4e43275cef48e78501")&&
      identity(0x80042330u,"0062e61b7561d75692907117a5aa13111c03ecb6d97704d9a204b213eb6e6ff8")&&
      identity(BODY_DRAW,draw_sha)&&identity(MESH_DRAW,mesh_sha);
}
static int view_platform_draw(CPUState *cpu,uint32_t ot,uint32_t px,uint32_t pz,
                              uint32_t ox,uint32_t oy,uint32_t oz,uint32_t end,unsigned *drawn) {
    const uint32_t sp=cpu->gpr[29],stack=0x800755d4u,first=psx_mod_read_word(GP+0x7dcu);
    unsigned candidates=0,visible=0;uint32_t before=0,after_table=0;*drawn=0;
    if(!platform_view_identity()||!platform_view_census(&before)||!ram(sp,56u)||!ram(sp-0x6000u,0x6000u)||end<first||end-first<0x20000u)return 0;
    const uint32_t depth=psx_mod_read_word(stack),light=psx_mod_read_word(GP+0x188u);
    if(depth>0x240u||(depth&31u)||light>31u)return 0;
    view_call(cpu,0x8005fc7cu,DRAW_MATRIX,0,0,0);view_call(cpu,0x8005fd0cu,DRAW_MATRIX,0,0,0);
    for(unsigned r=0;r<36u;++r) {
        if(psx_mod_read_byte(0x80094c04u+r)!=1u)continue;
        const unsigned n=psx_mod_read_byte(PLATFORM_VIEW_COUNT+r);
        for(unsigned j=0;j<n;++j) {
            PlatformViewSlot v;
            if(!platform_view_slot(r,j,&v)||v.type!=0u)return 0;
            if(!platform_view_distance(v.x,v.z,px,pz))continue;
            ++candidates;
            const int64_t lx=(int64_t)(int32_t)v.x-(int32_t)ox,ly=(int64_t)(int32_t)v.y-(int32_t)oy,lz=(int64_t)(int32_t)v.z-(int32_t)oz;
            if(lx<INT16_MIN||lx>INT16_MAX||ly<INT16_MIN||ly>INT16_MAX||lz<INT16_MIN||lz>INT16_MAX)continue;
            psx_mod_write_half(sp+32u,(uint16_t)lx);psx_mod_write_half(sp+34u,(uint16_t)ly);psx_mod_write_half(sp+36u,(uint16_t)lz);psx_mod_write_half(sp+38u,0u);
            view_call(cpu,0x800608d0u,sp+32u,sp+40u,sp+44u,sp+48u);
            const int sx=terrain_s16(sp+40u);if(sx< -80||sx>400)continue;
            ++visible;const uint32_t root=PLATFORM_VIEW_ROOT,cur=psx_mod_read_word(GP+0x7dcu);
            EnemyViewPose pose={0};
            if(!enemy_view_tree(root,&pose)||!(v.flags&0x7fffu)||cur>end||end-cur<0x20000u||pose.budget>end-cur-0x20000u) {
                fprintf(stderr,"BTJ_LOCAL_PLATFORM_REJECT region=%u slot=%u root=%08x reason=%u node=%u budget=%u\n",r,j,root,pose.reject,pose.bad_node,pose.budget);return 0;
            }
            view_call(cpu,0x800548fcu,v.flags&0x8000u?4u:light,0,0,0);
            for(unsigned k=0;k<3;++k)psx_mod_write_half(root+16u+k*2u,v.rotation[k]);
            psx_mod_write_word(root+24u,(uint32_t)lx);psx_mod_write_word(root+28u,(uint32_t)ly);psx_mod_write_word(root+32u,(uint32_t)lz);
            psx_mod_write_word(root+64u,v.flags&0x7fffu);
            for(unsigned k=0;k<4u;++k)psx_mod_write_word(sp+16u+k*4u,0u);
            view_call(cpu,BODY_DRAW,root,DRAW_MATRIX,ot,psx_mod_read_word(GP+0x1f8u));
            const uint32_t after=psx_mod_read_word(GP+0x7dcu),newdepth=psx_mod_read_word(stack);
            if(after<cur||after-cur>pose.budget||(after&3u)||newdepth<depth||newdepth>0x280u||((newdepth-depth)&31u))return 0;
            for(uint32_t d=newdepth;d>depth;d-=32u)view_call(cpu,0x800605ccu,0,0,0,0);
            if(psx_mod_read_word(stack)!=depth)return 0;
            if(after>cur){++*drawn;
                fprintf(stderr,"BTJ_LOCAL_PLATFORM_ITEM tick=%u id=%u type=%u nodes=%u bytes=%u pos=%d/%d/%d rot=%u/%u/%u scale=%u\n",
                  psx_netplay_sim_tick(),r*32u+j,v.type,pose.count,after-cur,(int32_t)v.x,(int32_t)v.y,(int32_t)v.z,v.rotation[0],v.rotation[1],v.rotation[2],v.flags&0x7fffu);}
            view_call(cpu,0x8005fc7cu,DRAW_MATRIX,0,0,0);view_call(cpu,0x8005fd0cu,DRAW_MATRIX,0,0,0);
        }
    }
    view_call(cpu,0x800548fcu,light,0,0,0);
    if(!platform_view_census(&after_table)||before!=after_table)return 0;
    fprintf(stderr,"BTJ_LOCAL_PLATFORM tick=%u candidates=%u visible=%u drawn=%u bytes=%u table=%08x/%08x\n",
      psx_netplay_sim_tick(),candidates,visible,*drawn,psx_mod_read_word(GP+0x7dcu)-first,before,after_table);
    return 1;
}
/* Reflect the actual native enemy draw pose once, with a different
 * camera. Never call the enemy AI, animation update, collision/attack
 * path, or original output/collision anchor destination a second time. */
static int view_enemy_draw(CPUState *cpu,uint32_t ot,uint32_t px,uint32_t pz,
                           uint32_t ox,uint32_t oy,uint32_t oz,uint32_t end,unsigned *drawn) {
    const uint32_t sp=cpu->gpr[29],stack=0x800755d4u,tick=psx_netplay_sim_tick(),first=psx_mod_read_word(GP+0x7dcu);
    unsigned candidates=0,fresh=0,stale=0;*drawn=0;
    if(!enemy_view_identity()||!ram(sp,56u)||!ram(sp-0x6000u,0x6000u)||end<first||end-first<0x20000u)return 0;
    const uint32_t depth=psx_mod_read_word(stack),light=psx_mod_read_word(GP+0x188u);
    if(depth>0x240u||(depth&31u)||light>31u)return 0;
    for(unsigned r=0;r<36u;++r) {
        if(psx_mod_read_byte(0x80094c04u+r)!=1u)continue;
        const unsigned n=psx_mod_read_byte(ENEMY_COUNT+r);if(n>16u)return 0;
        for(unsigned j=0;j<n;++j) {
            const unsigned id=r*16u+j,type=psx_mod_read_byte(ENEMY_TYPE+id);
            if(type>2u||(type==2u&&!type2_live(r,j))||(type==1u&&psx_mod_read_byte(ENEMY_STATE+2u*id)==8u))continue;
            const uint32_t pos=ENEMY_POS+id*16u;
            const uint32_t x=psx_mod_read_word(pos),y=psx_mod_read_word(pos+4u),z=psx_mod_read_word(pos+8u);
            const int64_t dx=(int64_t)(int32_t)x-(int32_t)px,dz=(int64_t)(int32_t)z-(int32_t)pz;
            if(dx< -6708||dx>6708||dz< -6708||dz>6708||dx*dx+dz*dz>44999999)continue;
            ++candidates;const EnemyViewPose *p=&enemy_view_cache[id];
            const int64_t mx=(int64_t)(int32_t)x-(int32_t)p->res_x,my=(int64_t)(int32_t)y-(int32_t)p->res_y,mz=(int64_t)(int32_t)z-(int32_t)p->res_z;
            if(!p->count||p->count>ENEMY_VIEW_NODES||p->generation!=generation||p->type!=type||tick-p->tick>3u||
               (type==2u?(mx||my||mz):(mx< -1024||mx>1024||my< -1024||my>1024||mz< -1024||mz>1024))) {++stale;continue;}
            ++fresh;
            const int64_t lx=(int64_t)(int32_t)p->x-(int32_t)ox,ly=(int64_t)(int32_t)p->y-(int32_t)oy,lz=(int64_t)(int32_t)p->z-(int32_t)oz;
            if(lx<INT16_MIN||lx>INT16_MAX||ly<INT16_MIN||ly>INT16_MAX||lz<INT16_MIN||lz>INT16_MAX)continue;
            const uint32_t cur=psx_mod_read_word(GP+0x7dcu),root=p->nodes[0].addr;
            if((type==2u?root!=ENEMY_VIEW_ROOT:(!enemy_wrapped_identity()||root!=psx_mod_read_word((type==0u?0x800bd79cu:0x800bd7d4u)+16u)))||p->light>15u||cur>end||end-cur<0x20000u||p->budget>end-cur-0x20000u)return 0;
            for(unsigned k=0;k<p->count;++k) {
                const uint32_t a=p->nodes[k].addr;if(!ram(a,NODE_BYTES))return 0;
                for(unsigned w=0;w<NODE_BYTES/4u;++w)psx_mod_write_word(a+4u*w,p->nodes[k].words[w]);
            }
            EnemyViewPose check={0};if(!enemy_view_tree(root,&check)||check.count!=p->count||check.budget!=p->budget)return 0;
            psx_mod_write_word(root+24u,(uint32_t)lx);psx_mod_write_word(root+28u,(uint32_t)ly);psx_mod_write_word(root+32u,(uint32_t)lz);
            view_call(cpu,0x8005fc7cu,DRAW_MATRIX,0,0,0);view_call(cpu,0x8005fd0cu,DRAW_MATRIX,0,0,0);
            view_call(cpu,0x800548fcu,p->light,0,0,0);
            for(unsigned k=0;k<4u;++k)psx_mod_write_word(sp+16u+k*4u,0u);
            view_call(cpu,BODY_DRAW,root,DRAW_MATRIX,ot,p->yaw);
            const uint32_t after=psx_mod_read_word(GP+0x7dcu),newdepth=psx_mod_read_word(stack);
            if(after<cur||after-cur>p->budget||(after&3u)||newdepth<depth||newdepth>0x280u||((newdepth-depth)&31u))return 0;
            for(uint32_t d=newdepth;d>depth;d-=32u)view_call(cpu,0x800605ccu,0,0,0,0);
            if(psx_mod_read_word(stack)!=depth)return 0;
            if(after>cur){++*drawn;fprintf(stderr,"BTJ_LOCAL_ENEMY_ITEM tick=%u id=%u captured=%u nodes=%u bytes=%u\n",tick,id,p->tick,p->count,after-cur);
                if(type<2u)fprintf(stderr,"BTJ_LOCAL_ENEMY_ANIM tick=%u id=%u type=%u nodes=%u pose=%08x\n",tick,id,type,p->count,p->pose_hash);
            }
        }
    }
    view_call(cpu,0x800548fcu,light,0,0,0);
    view_call(cpu,0x8005fc7cu,DRAW_MATRIX,0,0,0);view_call(cpu,0x8005fd0cu,DRAW_MATRIX,0,0,0);
    fprintf(stderr,"BTJ_LOCAL_ENEMY candidates=%u fresh=%u drawn=%u bytes=%u stale=%u\n",candidates,fresh,*drawn,psx_mod_read_word(GP+0x7dcu)-first,stale);
    return 1;
}
/* The native HUD has its own persistent sprite packet structs, plus
 * original text primitives allocated from 0x8007C8A8. Follow only the
 * documented native packet addresses and the local scratch allocation. */
static int view_hud_identity(void) {
    return identity(0x800485c8u,"4da357044f7b2ff23e013c1007b02a8ad0587c1e5d37b80df8e82948fd1973ba")&&
      identity(0x80048698u,"55dddf9b3f3e20eef70cc4b4d17efb50737bee901466b452113aa0b9427d19e6")&&
      identity(0x8004946cu,"5852c799e34b25fb3a36674c8d88154820a7c754014aaa1c7cec00bf62ce1a61")&&
      identity(0x800496ecu,"573626939eaac12a74028450d41be1bf3881c07d709b8a0b9cef60b066bdfd33")&&
      identity(0x80049a4cu,"b99a4ed41522143c9a93cbcdb199bac470f68f5748c1ffb34f44dc2d55fb1ece")&&
      identity(0x80049c64u,"33d75efd0daa7b34818b4ca2fcef10e23ec738c1f9e09a68129c090311561a41")&&
      identity(0x8001b1a0u,"075aa5ff9c9553e77f385fb959cdc0525651f4331ef827bc21eceea5a994e9aa")&&
      identity(0x8001ab18u,"2c038fb5c9c58c87a5beeb9e511d485a4108b52c754eb220a928e0fde77cee99")&&
      identity(0x8001b01cu,"4fcfced3a1e72ff67f39b3859f1c48cb5594d0033dfa2640a7dc0afb559d9f33");
}
static int view_hud_static(uint32_t a,unsigned bytes) {
    static const uint32_t ranges[][2]={
      {0x800888a0u,40u},{0x800b3ad4u,40u},{0x800b3b10u,160u},
      {0x800b44b0u,40u},{0x800b4958u,40u},{0x800c3eb4u,40u},
      {0x800d2734u,40u},{0x800c68c4u,256u},{0x800d8614u,120u},
      {0x800d02d0u,40u},{0x800a0c88u,40u},{0x8010ddc0u,40u}
    };
    for(unsigned i=0;i<sizeof ranges/sizeof ranges[0];++i)
      if(a>=ranges[i][0]&&a<ranges[i][0]+ranges[i][1]&&bytes<=ranges[i][0]+ranges[i][1]-a)return 1;
    return 0;
}
static unsigned view_hud_packets(uint32_t ot,uint32_t text,uint32_t text_end,uint32_t extra,uint32_t extra_end) {
    uint32_t p=(ot+OT_BYTES-4u)&0xffffffu;unsigned packets=0;
    for(unsigned n=0;n<OT_BYTES/4u+1024u;++n) {
        if(p==0xffffffu)return packets;
        if(p&3u)return 0;
        const uint32_t a=p|0x80000000u;
        uint32_t h=0;
        if(a>=ot&&a<ot+OT_BYTES) {h=psx_mod_read_word(a);if(h>>24)return 0;}
        else {
            if(!ram(a,4u)&&!(a>=text&&a<text_end)&&!(a>=extra&&a<extra_end))return 0;
            h=psx_mod_read_word(a);const unsigned words=h>>24,bytes=4u*(words+1u);
            if(!words||words>32u||
               !((a>=text&&a<text_end&&bytes<=text_end-a)||(a>=extra&&a<extra_end&&bytes<=extra_end-a)||view_hud_static(a,bytes))) {
                fprintf(stderr,"BTJ_LOCAL_VIEW_HUD_PACKET_REJECT addr=%08x words=%u\n",a,words);return 0;
            }
            ++packets;
        }
        p=h&0xffffffu;
    }
    return 0;
}
static unsigned view_hud_draw(CPUState *cpu,uint32_t s,uint32_t ot,uint32_t cursor,uint32_t end) {
    PrivateHudValues v;
    /* Alive ordinary gameplay only, never dispatch the original zero-HP
     * death/audio path. This is a local native HUD replay, not one more
     * canonical character update. Shared score remains a separate gate. */
    if(!private_hud_values(s,&v)||!v.hp||!view_hud_identity()||
       psx_mod_read_word(GP+0x258u)!=UINT32_MAX||cursor>end||end-cursor<0x20000u)return 0;
    view_clear_ot(ot);
    const uint32_t text=cursor,extra=text+0x10000u;
    psx_mod_write_word(0x8007c8a8u,text);
    psx_mod_write_word(GP+0x7dcu,extra);
    psx_mod_write_half(GP+0x2bcu,(uint16_t)v.hp);
    psx_mod_write_half(GP+0x2c4u,(uint16_t)v.hp);
    psx_mod_write_byte(GP+0x27cu,(uint8_t)v.lives);
    psx_mod_write_word(GP+0x380u,v.stock);
    /* Preserve the original native health HUD refresh; integrated P2 uses its own timer. */
#ifdef BTJ_COOP_NATIVE_INTEGRATED
    psx_mod_write_word(GP+0x2fcu,psx_mod_read_word(s+P2_NATIVE_HELD)&4u?109u:psx_mod_read_word(s+INTEGRATED_HUD));
#else
    /* Fixture-specific visibility: show the original native bar at its
     * ordinary refresh timer, not a newly invented widget. */
    psx_mod_write_word(GP+0x2fcu,109u);
#endif
    view_call(cpu,0x800485c8u,0,0,0,0);
    const uint32_t text_end=psx_mod_read_word(0x8007c8a8u),extra_end=psx_mod_read_word(GP+0x7dcu);
    if(text_end<text||text_end>extra||extra_end<extra||extra_end>end)return 0;
    const unsigned packets=view_hud_packets(ot,text,text_end,extra,extra_end);
    if(!packets)return 0;
    view_call(cpu,0x8005a39cu,ot+OT_BYTES-4u,0,0,0);
    fprintf(stderr,"BTJ_LOCAL_VIEW_HUD hp=%u lives=%u stock=%u packets=%u textbytes=%u\n",v.hp,v.lives,v.stock,packets,text_end-text);
    return packets;
}
static int local_view_draw(CPUState *cpu,void *user,uint32_t alpha) {
    const PSXModRenderPass *rect=(const PSXModRenderPass*)user;
    const uint32_t s=private_storage,p1=psx_mod_read_word(ROOT_SLOT),p2=psx_mod_read_word(s);
    const uint32_t ox=psx_mod_read_word(s+P2_VIEW_ORIGIN_X),oy=psx_mod_read_word(s+P2_VIEW_ORIGIN_Y),
                   oz=psx_mod_read_word(s+P2_VIEW_ORIGIN_Z),yaw=psx_mod_read_word(s+P2_VIEW_YAW),pitch=psx_mod_read_word(s+P2_VIEW_PITCH);
    (void)alpha;
    if(!psx_mod_local_view_scope()||!gpu_storage||!ram(p1,NODE_BYTES)||!ram(cpu->gpr[29],32u))return 0;
    const uint32_t index=psx_mod_read_word(GP+0x148u);
    if(index>1u)return 0;
    const uint32_t ot=DRAW_OT_BASE+index*OT_BYTES;
    const uint32_t end=gpu_storage+GPU_BLOCK*GPU_BLOCKS;
    /* Native background colour, same current native 320x240 draw rect. */
    const uint32_t color=psx_mod_read_byte(GP+0x224u)|((uint32_t)psx_mod_read_byte(GP+0x228u)<<8)|
                         ((uint32_t)psx_mod_read_byte(GP+0x22cu)<<16);
    gpu_write_gp0(0x02000000u|color);
    gpu_write_gp0(rect->x|((uint32_t)rect->y<<16));
    gpu_write_gp0(rect->w|((uint32_t)rect->h<<16));
    psx_mod_write_word(0x80073944u,ox);psx_mod_write_word(0x80073948u,oy);psx_mod_write_word(0x8007394cu,oz);
    psx_mod_write_half(GP+0x1a0u,(uint16_t)yaw);psx_mod_write_half(GP+0x1a2u,(uint16_t)pitch);
    psx_mod_write_half(GP+0x1a4u,0u);psx_mod_write_half(GP+0x1a8u,(uint16_t)pitch);
    psx_mod_write_half(GP+0x1aau,(uint16_t)yaw);psx_mod_write_half(GP+0x1acu,0u);
    view_call(cpu,0x80060d90u,GP+0x1a8u,DRAW_MATRIX,0,0);
    view_call(cpu,0x8005fb34u,DRAW_MATRIX,0x80073954u,0,0);
    view_call(cpu,0x8005fb58u,DRAW_MATRIX,0x800b6e0cu,0,0);
    for(unsigned k=0;k<3u;++k){psx_mod_write_word(0x800b6e0cu+k*4u,0x1000u);psx_mod_write_word(DRAW_MATRIX+0x14u+k*4u,0u);}
    view_call(cpu,0x8005fc7cu,DRAW_MATRIX,0,0,0);
    view_call(cpu,0x8005fd0cu,DRAW_MATRIX,0,0,0);
    view_call(cpu,0x80054418u,0u,15u,0u,0u);
    view_call(cpu,0x800548fcu,13u,0,0,0);
    psx_mod_write_byte(GP+0x21cu,0u);
    for(unsigned r=0;r<36u;++r)psx_mod_write_byte(0x80094c04u+r,0u);
    view_clear_ot(VIEW_TERRAIN_OT);view_clear_ot(ot);
    psx_mod_write_half(GP+0x568u,0u);
    psx_mod_write_word(GP+0x7dcu,gpu_storage);
    view_call(cpu,0x80026c70u,0,0,0,0);
    uint32_t cursor=psx_mod_read_word(GP+0x7dcu);
    if(cursor<=gpu_storage||cursor>end-GPU_BLOCK*2u) {fprintf(stderr,"BTJ_LOCAL_VIEW_TERRAIN_REJECT cursor=%08x base=%08x\n",cursor,gpu_storage);return 0;}
    const unsigned terrain=view_ot_packets(VIEW_TERRAIN_OT,gpu_storage,cursor);
    if(!terrain){fprintf(stderr,"BTJ_LOCAL_VIEW_TERRAIN_REJECT empty_or_invalid_ot bytes=%u\n",cursor-gpu_storage);return 0;}
    view_call(cpu,0x800548fcu,psx_mod_read_word(GP+0x188u),0,0,0);
    const uint32_t p1y=psx_mod_read_word(GP+0x290u)+psx_mod_read_word(GP+0x288u);
    const uint32_t p2y=psx_mod_read_word(p2+0x1cu);
    const uint32_t px=psx_mod_read_word(p2+0x18u),pz=psx_mod_read_word(p2+0x20u);
    const uint32_t p1start=cursor;
    view_body(cpu,p1,ot,DRAW_OUTPUT,psx_mod_read_word(GP+0x1b8u)&4095u,p1y,ox,oy,oz);
    cursor=psx_mod_read_word(GP+0x7dcu);
    if(cursor<p1start||cursor>end-GPU_BLOCK)return 0;
    const uint32_t p2start=cursor;
    psx_mod_write_word(p2+4u,psx_mod_read_word(p1+4u));
    psx_mod_write_word(p2+0x40u,psx_mod_read_word(p1+0x40u));
    view_body(cpu,p2,ot,s+P2_OUTPUT_OFFSET,psx_mod_read_word(s+P2_HEADING),p2y,ox,oy,oz);
    cursor=psx_mod_read_word(GP+0x7dcu);
    if(cursor<=p2start||cursor>end)return 0;
    const unsigned bodies=view_ot_packets(ot,p1start,cursor);
    if(!bodies)return 0;
    unsigned static_drawn=0;
    const uint32_t p2bytes=cursor-p2start;
    /* Use the pre-projection P2 world position for the native radius. */
    if(!view_static_draw(cpu,ot,px,pz,ox,oy,oz,end,&static_drawn))return 0;
    cursor=psx_mod_read_word(GP+0x7dcu);
    const unsigned all_meshes=view_ot_packets(ot,p1start,cursor);
    if(all_meshes<bodies||(static_drawn&&all_meshes==bodies))return 0;
    unsigned pickup_drawn=0;
    if(!view_pickup_draw(cpu,ot,px,pz,ox,oy,oz,end,&pickup_drawn))return 0;
    cursor=psx_mod_read_word(GP+0x7dcu);
    const unsigned all_world=view_ot_packets(ot,p1start,cursor);
    if(all_world<all_meshes||(pickup_drawn&&all_world==all_meshes))return 0;
    unsigned platform_drawn=0;
    if(!view_platform_draw(cpu,ot,px,pz,ox,oy,oz,end,&platform_drawn))return 0;
    cursor=psx_mod_read_word(GP+0x7dcu);
    const unsigned all_platforms=view_ot_packets(ot,p1start,cursor);
    if(all_platforms<all_world||(platform_drawn&&all_platforms==all_world))return 0;
    unsigned enemy_drawn=0;
    if(!view_enemy_draw(cpu,ot,px,pz,ox,oy,oz,end,&enemy_drawn))return 0;
    cursor=psx_mod_read_word(GP+0x7dcu);
    const unsigned all_actors=view_ot_packets(ot,p1start,cursor);
    if(all_actors<all_platforms||(enemy_drawn&&all_actors==all_platforms))return 0;
    view_call(cpu,0x8005a39cu,VIEW_TERRAIN_OT+OT_BYTES-4u,0,0,0);
    view_call(cpu,0x8005a39cu,ot+OT_BYTES-4u,0,0,0);
    const unsigned hud=view_hud_draw(cpu,s,ot,cursor,end);
    if(!hud)fprintf(stderr,"BTJ_LOCAL_VIEW_HUD_REJECT\n");
    fprintf(stderr,"BTJ_LOCAL_VIEW_DRAW terrain=%u bodies=%u p2bytes=%u origin=%d/%d/%d hud=%u static=%u/%u pickup=%u/%u enemy=%u/%u\n",terrain,bodies,p2bytes,(int32_t)ox,(int32_t)oy,(int32_t)oz,hud,static_drawn,all_meshes-bodies,pickup_drawn,all_world-all_meshes,enemy_drawn,all_actors-all_platforms);
    return 1;
}
#ifdef BTJ_COOP_EXPERIMENTAL_SNAPSHOT_PROVIDER
#if !defined(BTJ_COOP_NATIVE_INTEGRATED) || defined(BTJ_COOP_TEST_FIXTURE)
#error "Snapshot provider requires non-fixture integrated co-op"
#endif
#if defined(BTJ_COOP_TEST_ROLLBACK) || defined(BTJ_COOP_CAMPAIGN_UNIFIED)
static int campaign_pickup_snapshot_safe(void);
#endif
#include "btj_native_snapshot.h"
typedef struct {const PSXModRenderPass *rect;BTJViewHostCheckpoint host;int escaped;} BTJGuardedView;
static int local_view_draw_guarded(CPUState *cpu,void *user,uint32_t alpha) {
    BTJGuardedView *v=(BTJGuardedView*)user;
    const int ok=local_view_draw(cpu,(void*)v->rect,alpha);
    if(!btj_snapshot_view_finish(&v->host)){v->escaped=1;return 0;}
    return ok;
}
#endif
#ifdef BTJ_COOP_EXPERIMENTAL_CAMPAIGN
#include "btj_native_render_binding.h"
#ifdef BTJ_COOP_TEST_BOSS_MOTION
#include "btj_native_boss_render.h"
#endif
#include "btj_native_world_binding.h"
#include "btj_native_enemy_binding.h"
#include "btj_native_mechanism_binding.h"
#ifdef BTJ_COOP_TEST_BOSS_MOTION
#include "btj_native_boss_result_contract.h"
static void boss_result_vote(CPUState *cpu,unsigned choice){
    const uint32_t s=private_storage;
    const uint32_t prior=psx_mod_read_word(s+P2_RESULT_STATE);
    uint32_t state0=(prior>>16)==choice?(prior&0xffffu):(RESULT_ACTIVE|(prior&RESULT_BONUS));
#ifdef BTJ_COOP_CHECKPOINT_AUTOSAVE
    /* Reuse the coordinated native result save on the authored victory
     * screen. The deterministic latch stays in the shared actor arena. */
    if(!(state0&RESULT_BONUS)){
        state0|=RESULT_BONUS;
        btj_autosave_note(2u,psx_mod_read_word(s+P2_CAMPAIGN_LEVEL),0u,psx_netplay_sim_tick());
        psx_mod_write_word(s+P2_RESULT_STATE,state0|(choice<<16));
    }
    btj_autosave_tick();
#endif
    const unsigned edge=cpu->gpr[2]!=0u;
    PsxNetPad second;
    if(!psx_netplay_actor_pad_for_port(1,&second)){cpu->gpr[2]=0u;return;}
    const unsigned held=(native_mask((uint32_t)(~second.buttons)&0xffffu)&0x40u)!=0u;
    const uint32_t state=native_result_intent(state0,edge,held);
    psx_mod_write_word(s+P2_RESULT_STATE,state|(choice<<16));
    cpu->gpr[2]=(state&RESULT_DONE)?0x40u:0u;
    if(trace()&&((state0&3u)!=(state&3u)||(state&RESULT_DONE)||!(state0&RESULT_P2_ARMED)))
        fprintf(stderr,"BTJ_BOSS_RESULT_READY tick=%u choice=%u mask=%u admit=%u p1edge=%u p2held=%u\n",psx_netplay_sim_tick(),choice,state&3u,(state&RESULT_DONE)!=0u,edge,held);
}
static void boss_other_result_site(CPUState *cpu,uint32_t address){
    const uint32_t s=private_storage;
    if(!cpu||!s||native_projection_probe_active||psx_mod_local_view_scope()||!psx_netplay_active())return;
    const unsigned level=psx_mod_read_word(s+P2_CAMPAIGN_LEVEL);
    for(unsigned i=0;i<sizeof native_other_boss_results/sizeof native_other_boss_results[0];++i){
        const NativeBossResult *r=&native_other_boss_results[i];
        if(level!=r->level||address!=r->pc||cpu->gpr[28]!=r->gp||!identity(r->pc,r->sha))continue;
        if(psx_mod_read_word(r->gp+r->menu)!=2u||psx_mod_read_word(r->gp+r->active)!=1u||
           psx_mod_read_word(r->gp+r->choice)!=r->selection||psx_mod_read_word(r->outcome)!=2u||
           psx_mod_read_word(r->hits)<r->required)return;
        boss_result_vote(cpu,r->selection);return;
    }
}
static void boss_result_confirm(CPUState *cpu,uint32_t address) {
    const uint32_t s=private_storage,gp=0x8005a268u;
    const unsigned choice=psx_mod_read_word(gp+0x1c4u);
    if(!psx_mod_read_word(s+BOSS_CHAIN_COMMIT)||psx_mod_read_word(gp+0x1c0u)!=1u||
       (address==0x80030dc0u?choice!=2u:choice!=3u))return;
    /* Same exact readiness logic for all three authored result paths. */
    boss_result_vote(cpu,choice);
}
#endif

#include "btj_native_pickup_binding.h"
#endif
#ifdef BTJ_COOP_CHECKPOINT_AUTOSAVE
#include "btj_native_result_autosave_contract.h"
static void btj_autosave_tick(void) {
    if(!btj_autosave.kind||!psx_netplay_is_host()||!private_storage||psx_mod_local_view_scope()||native_projection_probe_active||psx_netplay_rb_is_resimulating())return;
    PSXSavestateStatus st;savestate_get_status(&st);
    if(btj_autosave.inflight){
        if(st.generation!=btj_autosave.status_generation&&!st.pending&&!psx_netplay_in_load_barrier()){
            if(trace())fprintf(stderr,"BTJ_AUTOSAVE_COMPLETE level=%u id=%u kind=%u slot=0 ok=%d\n",btj_autosave.level,btj_autosave.id,btj_autosave.kind,st.last_ok&&!st.last_load&&st.last_slot==0);
            memset(&btj_autosave,0,sizeof btj_autosave);
        }
        return;
    }
    if(st.generation!=btj_autosave.status_generation&&st.last_load){memset(&btj_autosave,0,sizeof btj_autosave);return;}
    const uint32_t s=private_storage,tick=psx_netplay_sim_tick();
    if(generation!=btj_autosave.generation||psx_mod_read_word(s+P2_CAMPAIGN_LEVEL)!=btj_autosave.level||
       (btj_autosave.kind==1u&&(!psx_mod_read_word(s+CP_COMMITTED)||psx_mod_read_word(s+P2_CHECKPOINT_ID)!=btj_autosave.id||psx_mod_read_word(s+CP_COMMIT_TICK)!=btj_autosave.tick))||
       (btj_autosave.kind==2u&&!(psx_mod_read_word(s+P2_RESULT_STATE)&RESULT_BONUS))){memset(&btj_autosave,0,sizeof btj_autosave);return;}
    if(tick<=btj_autosave.tick||psx_netplay_resolved_through()<btj_autosave.tick||st.pending||psx_netplay_in_load_barrier()||psx_netplay_rb_active()||psx_netplay_rb_tip_holding()||psx_netplay_rb_load_pending()||(btj_autosave.kind==1u&&!btj_snapshot_ready()))return;
    btj_autosave.status_generation=st.generation;
    if(psx_netplay_request_save(0)&&psx_netplay_in_load_barrier()){
        btj_autosave.inflight=1u;
        if(trace())fprintf(stderr,"BTJ_AUTOSAVE_REQUEST level=%u id=%u kind=%u event=%u tick=%u slot=0\n",btj_autosave.level,btj_autosave.id,btj_autosave.kind,btj_autosave.tick,tick);
    }
 }
static void btj_result_autosave_frame(CPUState *cpu,uint32_t address){
    const uint32_t s=private_storage;if(!s||!cpu||!psx_netplay_is_host()||!btj_autosave.kind||btj_autosave.kind!=2u)return;
    const unsigned level=psx_mod_read_word(s+P2_CAMPAIGN_LEVEL);
    if(!level||level>NATIVE_ACTOR_RUNTIME_COUNT||!(psx_mod_read_word(s+P2_RESULT_STATE)&RESULT_BONUS))return;
    const NativeResultAutosave *r=&native_result_autosaves[level-1u];
    if(r->level==level&&address==r->entry&&cpu->gpr[28]==native_actor_runtimes[level-1u].gp&&identity(r->entry,r->sha))btj_autosave_tick();
}
#endif
static void local_view_flip(CPUState *cpu,uint32_t addr) {
#ifdef BTJ_COOP_CHECKPOINT_AUTOSAVE
    btj_autosave_tick();
#endif
    const uint32_t s=private_storage,tick=psx_netplay_sim_tick();
#ifdef BTJ_COOP_EXPERIMENTAL_CAMPAIGN
    if(s&&cpu){const unsigned level=psx_mod_read_word(s+P2_CAMPAIGN_LEVEL);
        if(level>1u&&level<=NATIVE_ACTOR_RUNTIME_COUNT){const NativeRenderBinding *v=&native_render_bindings[level-1u];if(addr==v->flip)campaign_render_flip(cpu,&native_actor_runtimes[level-1u],v,tick);return;}}
#endif
    if(addr!=VIEW_FLIP||!s||!cpu||cpu->gpr[28]!=GP||cpu->gpr[31]!=0x80020db0u||
       psx_netplay_local_slot()!=1||!psx_netplay_active()||!psx_mod_read_word(s+P2_VIEW_VALID)||
#ifdef BTJ_COOP_NATIVE_INTEGRATED
       psx_mod_read_word(GP+0x258u)!=UINT32_MAX||psx_mod_read_word(s+P2_READY)!=1u||
#else
#ifdef BTJ_COOP_TEST_PLATFORM_SUPPORT_ONLY
       psx_mod_read_word(s+FIX_STAGE)!=PLATFORM_REMOTE_STAGE||
#elif defined(BTJ_COOP_TEST_ANIMATED_VIEW_ONLY)
       (psx_mod_read_word(s+FIX_STAGE)!=41u&&psx_mod_read_word(s+FIX_STAGE)!=43u)||
#else
       psx_mod_read_word(s+FIX_STAGE)<31u||
#endif
#if defined(BTJ_COOP_TEST_PLATFORM_JUMP_ONLY)
       !psx_mod_read_word(s+P2_PLATFORM_JUMP_READY_TICK)||local_view_attempts>=64u||
#elif defined(BTJ_COOP_TEST_PLATFORM_MODE5_ONLY)
       local_view_attempts>=64u||
#elif defined(BTJ_COOP_TEST_PLATFORM_SUPPORT_ONLY) && !defined(BTJ_COOP_TEST_PLATFORM_FALL_ONLY)
       local_view_attempts>=128u||
#else
       local_view_attempts>=48u||
#endif
#endif
       local_view_last_tick==tick||!local_view_identity())return;
    local_view_last_tick=tick;
    if(tick-psx_mod_read_word(s+P2_VIEW_TICK)>6u) {
        fprintf(stderr,"BTJ_LOCAL_VIEW_STALE tick=%u\n",tick);return;
    }
    const unsigned status=psx_mod_render_local_view_status();
    if(status!=PSX_MOD_RENDER_PASS_READY) {
        fprintf(stderr,"BTJ_LOCAL_VIEW_UNAVAILABLE tick=%u status=%u\n",tick,status);return;
    }
    const uint32_t ri=psx_mod_read_word(GP+0x13cu);
    if(ri>1u)return;
    const uint32_t rr=0x8007c640u+ri*8u;
    PSXModRenderPass rect={sizeof rect,0,(uint16_t)terrain_s16(rr),(uint16_t)terrain_s16(rr+2u),
       (uint16_t)terrain_s16(rr+4u),(uint16_t)terrain_s16(rr+6u)};
    GpuDrawArea area;gpu_get_draw_area(&area);
    if(rect.w!=320u||rect.h!=240u||rect.x+rect.w>1024u||rect.y+rect.h>512u||
       area.left>rect.x||area.top>rect.y||area.right+1u<rect.x+rect.w||area.bottom+1u<rect.y+rect.h) {
        ++local_view_attempts;fprintf(stderr,"BTJ_LOCAL_VIEW_RECT_REJECT tick=%u rect=%u/%u/%u/%u area=%u/%u/%u/%u\n",tick,rect.x,rect.y,rect.w,rect.h,area.left,area.top,area.right,area.bottom);return;
    }
    ++local_view_attempts;
    const uint32_t before=actor_digest();
#ifdef BTJ_COOP_EXPERIMENTAL_SNAPSHOT_PROVIDER
    if(!btj_snapshot_ready()){
        fprintf(stderr,"BTJ_LOCAL_VIEW_SNAPSHOT_UNREADY tick=%u\n",tick);return;
    }
    BTJGuardedView checked={.rect=&rect,.host=btj_snapshot_view_begin(),.escaped=0};
    int ok=psx_mod_render_local_view(cpu,&rect,local_view_draw_guarded,&checked);
    if(!btj_snapshot_view_finish(&checked.host)||checked.escaped){
        fprintf(stderr,"BTJ_NATIVE_INTEGRATED_REJECT tick=%u reason=local view host escape\n",tick);ok=0;
    }
#else
    const int ok=psx_mod_render_local_view(cpu,&rect,local_view_draw,&rect);
#endif
    const uint32_t after=actor_digest();
    if(ok&&before==after){
        ++local_view_commits;
#ifdef BTJ_COOP_EXPERIMENTAL_SNAPSHOT_PROVIDER
        fprintf(stderr,"BTJ_SNAPSHOT_VIEW_CHECK tick=%u ok=1\n",tick);
#endif
    }
    fprintf(stderr,"BTJ_LOCAL_VIEW_RESULT tick=%u ok=%d digest=%08x/%08x rect=%u/%u/%u/%u\n",tick,ok,before,after,rect.x,rect.y,rect.w,rect.h);
}
#endif
#ifdef BTJ_COOP_EXPERIMENTAL_CAMPAIGN
/* On a newly constructed co-op level, the prior shared results choice is
 * already the authoritative continuation. The legacy PASSWORD screen
 * cannot own an independent memory card transaction for each seat.
 * Admit actual Cross through the source no-card continue branch; original
 * code alone restores its normal mode, active flag, frame step and inputs.
 * Do not change any manual save or in-level pause branch. */
typedef struct {uint32_t level,pc,word,mode_reg,minus_reg,restore_mode_reg,restore_active_reg;const char *sha;} NativePasswordContinue;
#include "btj_native_password_continue_contract.h"
static void campaign_password_continue(CPUState *cpu,uint32_t address) {
    if(!cpu||!private_storage||!private_table||!psx_netplay_active()||native_projection_probe_active||
       psx_mod_local_view_scope()||psx_mod_read_word(private_storage+P2_READY))return;
    const unsigned level=psx_mod_read_word(private_storage+P2_CAMPAIGN_LEVEL);
    if(!level||level>NATIVE_ACTOR_RUNTIME_COUNT)return;
    const NativeActorRuntimeContract *d=&native_actor_runtimes[level-1u];
    const NativePasswordContinue *r=&native_password_continue[level-1u];
    if(r->level!=level||r->pc!=address||cpu->gpr[28]!=d->gp||!identity(r->pc,r->sha)||
       native_stage_read(d,0x258u)!=0xffffffe2u||native_stage_read(d,0x804u)!=0u||
       !(native_stage_read(d,0x704u)&0x40u)||cpu->gpr[r->mode_reg]!=0xffffffe2u||
       cpu->gpr[r->minus_reg]!=0xfffffff1u)return;
    if(r->restore_mode_reg!=2u&&(cpu->gpr[r->restore_mode_reg]!=UINT32_MAX||
       cpu->gpr[r->restore_active_reg]!=1u))return;
    cpu->gpr[r->mode_reg]=cpu->gpr[r->minus_reg];
    if(trace())fprintf(stderr,"BTJ_NATIVE_PASSWORD_CONTINUE level=%u tick=%u source_branch=%08x\n",level,psx_netplay_sim_tick(),address);
}
#endif
#ifdef BTJ_COOP_TEST_SCENE_ROUTE
/* Qualification only: direct the original shell's genuine New Game
 * invocation to one of the source password table's scene IDs (3..16).
 * The original loader still reads the original disc and initializes
 * the complete world/player state; no level RAM or mechanics are seeded. */
static void campaign_source_scene_route(CPUState *cpu,uint32_t address) {
    if(!cpu||address!=0x80020780u||!psx_netplay_active()||private_storage||
       cpu->gpr[4]!=3u||!identity(address,"d9e63484933315144483374e6fe7883d474c6cc494184051c927c3e5bd826b27"))return;
    const uint32_t ra=cpu->gpr[31];
    if(ra==0x80025c14u){
        if(!identity(ra-8u,"2f7f9fccd846151e789eadf24d6973ddd4ed1482e343fe963ceaf2a9490d97e5"))return;
    }else if(ra==0x8002df68u){
        if(!identity(ra-8u,"c42dae4a04ef4e158537d55ed51333de7901af9b152250a6f01be50391687603"))return;
    }else return;
    if(cpu->gpr[5]!=UINT32_MAX&&cpu->gpr[5]!=UINT32_MAX-1u)return;
    const char *v=getenv("BTJ_COOP_TEST_SCENE");char *end=NULL;
    if(!v||!*v)return;
    const unsigned long level=strtoul(v,&end,10);
    if(!end||*end||level<1ul||level>14ul)return;
    cpu->gpr[4]=(uint32_t)level+2u;
    /* Same source loader arguments as the original successful password. */
    cpu->gpr[5]=UINT32_MAX;cpu->gpr[6]=0u;
    fprintf(stderr,"BTJ_NATIVE_SOURCE_SCENE_ROUTE level=%lu scene=%u tick=%u source_call=%08x\n",
            level,cpu->gpr[4],psx_netplay_sim_tick(),ra-8u);
}
#endif
PSX_MOD_CONSTRUCTOR(btj_register_native_ingress) {
#ifdef BTJ_COOP_EXPERIMENTAL_SNAPSHOT_PROVIDER
    if(!btj_register_snapshot_provider()) {
        fprintf(stderr,"BTJ snapshot provider registration failed\n");abort();
    }
#endif
    /* Fail visibly if registration is rejected, do not silently advertise a
     * playable co-op build. This is a private experimental compatibility ID. */
    static const PSXModNetplayProfile profile = {
        .plugin_id=ID,
#ifdef BTJ_COOP_EXPERIMENTAL_CAMPAIGN
#if defined(BTJ_COOP_TEST_BOSS_SURVIVOR_FIXTURE)
        .compatibility_id="btj-native-coop-integrated-v78-boss-survivor-qa",
#elif defined(BTJ_COOP_TEST_BOSS_LIFECYCLE_FIXTURE)
        .compatibility_id="btj-native-coop-integrated-v75-boss-lifecycle-qa",
#elif defined(BTJ_COOP_TEST_SCENE_ROUTE)
        .compatibility_id="btj-native-coop-integrated-v75-scene-route-qa",
#elif defined(BTJ_COOP_TEST_ROLLBACK)
        .compatibility_id="btj-native-coop-integrated-v73-rollback-qualification",
#elif defined(BTJ_COOP_TEST_BOSS_VALVE)
        .compatibility_id="btj-native-coop-integrated-v71-boss-chain-shared-fixture",
#elif defined(BTJ_COOP_TEST_BOSS_MOTION) && !defined(BTJ_COOP_CAMPAIGN_UNIFIED)
        .compatibility_id="btj-native-coop-integrated-v73-boss-contact-fixture",
#elif defined(BTJ_COOP_TEST_BOSS_HANDOFF) && !defined(BTJ_COOP_CAMPAIGN_UNIFIED)
        .compatibility_id="btj-native-coop-integrated-v69-boss-handoff-fixture",
#elif defined(BTJ_COOP_TEST_CAMPAIGN_EXIT_ROUTE)
        .compatibility_id="btj-native-coop-integrated-v68-campaign-exit-fixture",
#elif defined(BTJ_COOP_TEST_CAMPAIGN_DUAL_ACTION_ROUTE)
        .compatibility_id="btj-native-coop-integrated-v68-campaign-dual-action-fixture",
#elif defined(BTJ_COOP_TEST_CAMPAIGN_ACTION_ROUTE)
        .compatibility_id="btj-native-coop-integrated-v68-campaign-action-fixture",
#elif defined(BTJ_COOP_TEST_CAMPAIGN_OVERLAP_ROUTE)
        .compatibility_id="btj-native-coop-integrated-v68-campaign-overlap-fixture",
#elif defined(BTJ_COOP_TEST_CAMPAIGN_MECHANISM_ROUTE)
        .compatibility_id="btj-native-coop-integrated-v68-campaign-mechanism-fixture",
#elif defined(BTJ_COOP_TEST_CAMPAIGN_ENEMY_ATTACK_ROUTE)
        .compatibility_id="btj-native-coop-integrated-v68-campaign-enemy-attack-fixture",
#elif defined(BTJ_COOP_TEST_CAMPAIGN_ENEMY_ROUTE)
        .compatibility_id="btj-native-coop-integrated-v68-campaign-enemy-fixture",
#elif defined(BTJ_COOP_TEST_CAMPAIGN_HEAL_ROUTE)
        .compatibility_id="btj-native-coop-integrated-v68-campaign-fixture",
#elif defined(BTJ_COOP_TEST_CAMPAIGN_PICKUP_ROUTE)
        .compatibility_id="btj-native-coop-integrated-v68-campaign-pickup-only-fixture",
#else
#if defined(BTJ_COOP_TEST_SCOURGE_HIT_FIXTURE)
        .compatibility_id="btj-native-coop-integrated-v85-scourge-hit-fixture",
#elif defined(BTJ_COOP_TEST_KRYLL_GUN_FIXTURE)
        .compatibility_id="btj-native-coop-integrated-v85-kryll-gun-fixture",
#else
        .compatibility_id="btj-native-coop-integrated-v85-campaign-probe",
#endif
#endif
#elif defined(BTJ_COOP_EXPERIMENTAL_RECOVERY)
        .compatibility_id="btj-native-coop-integrated-v57-recovery-probe",
#elif defined(BTJ_COOP_EXPERIMENTAL_SNAPSHOT_PROVIDER)
        .compatibility_id="btj-native-coop-integrated-v57-snapshot-probe-v3",
#elif defined(BTJ_COOP_NATIVE_INTEGRATED)
        .compatibility_id="btj-native-coop-integrated-v57",
#elif defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_NATIVE_WORLD_ONLY)
        .compatibility_id="btj-native-coop-context-v48-fixture-world",
#elif defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_NATIVE_BATCH_ONLY)
        .compatibility_id="btj-native-coop-context-v47b-fixture-batch",
#elif defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_NATIVE_PICKUP_ONLY)
        .compatibility_id="btj-native-coop-context-v47-fixture-pickup",
#elif defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_NATIVE_PERSISTENT_ONLY)
        .compatibility_id="btj-native-coop-context-v46-fixture-persistent",
#elif defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_NATIVE_CONTEXT_ONLY)
        .compatibility_id="btj-native-coop-context-v45-fixture-context",
#elif defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_PLATFORM_WALK_ONLY)
        .compatibility_id="btj-native-coop-context-v45-fixture-platform-walk",
#elif defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_PLATFORM_DEPART_ONLY)
        .compatibility_id="btj-native-coop-context-v45-fixture-platform-depart",
#elif defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_PLATFORM_JUMP_ONLY)
        .compatibility_id="btj-native-coop-context-v45-fixture-platform-jump",
#elif defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_PLATFORM_MODE5_ONLY)
        .compatibility_id="btj-native-coop-context-v45-fixture-platform-mode5",
#elif defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_PLATFORM_MODE3_ONLY)
        .compatibility_id="btj-native-coop-context-v45-fixture-platform-mode3",
#elif defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_PLATFORM_FALL_ONLY)
        .compatibility_id="btj-native-coop-context-v45-fixture-platform-fall",
#elif defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_PLATFORM_SUPPORT_ONLY)
        .compatibility_id="btj-native-coop-context-v45-fixture-platform",
#elif defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_ANIMATED_VIEW_ONLY)
        .compatibility_id="btj-native-coop-context-v45-fixture-animated",
#elif defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_VIEW_ONLY)
        .compatibility_id="btj-native-coop-context-v45-fixture-view",
#elif defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_REGION_ONLY)
        .compatibility_id="btj-native-coop-context-v45-fixture-region",
#elif defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_LEDGE_ONLY)
        .compatibility_id="btj-native-coop-context-v45-fixture-ledge",
#elif defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_AIR_TRAVERSAL_ONLY)
        .compatibility_id="btj-native-coop-context-v45-fixture-air",
#elif defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_TRAVERSAL_ONLY)
        .compatibility_id="btj-native-coop-context-v45-fixture-traversal",
#elif defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_DUAL_MOVING_ONLY)
        .compatibility_id="btj-native-coop-context-v45-fixture-dual-moving",
#elif defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_SHARED_MOVING_ONLY)
        .compatibility_id="btj-native-coop-context-v45-fixture-shared-moving",
#elif defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_REMOTE_SWEPT_ONLY)
        .compatibility_id="btj-native-coop-context-v45-fixture-remote-swept",
#elif defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_REMOTE_MOVING_ONLY)
        .compatibility_id="btj-native-coop-context-v45-fixture-remote-moving",
#elif defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_REMOTE_MECHANIC_ONLY)
        .compatibility_id="btj-native-coop-context-v45-fixture-remote-mech",
#elif defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_REMOTE_ONLY)
        .compatibility_id="btj-native-coop-context-v45-fixture-remote",
#elif defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_FATAL_ONLY)
        .compatibility_id="btj-native-coop-context-v45-fixture-fatal",
#elif defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_TRAP_ONLY)
        .compatibility_id="btj-native-coop-context-v45-fixture-trap",
#elif defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_P1_RESPAWN)
        .compatibility_id="btj-native-coop-context-v45-fixture-death",
#elif defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_COMBAT_ONLY)
        .compatibility_id="btj-native-coop-context-v45-fixture-enemy",
#elif defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_CHECKPOINT_ONLY)
        .compatibility_id="btj-native-coop-context-v45-fixture-v5-cp",
#elif defined(BTJ_COOP_TEST_FIXTURE)
        .compatibility_id="btj-native-coop-context-v45-fixture-v5",
#else
        .compatibility_id="btj-native-coop-context-v45",
#endif
#if defined(BTJ_COOP_TEST_ROLLBACK) || defined(BTJ_COOP_CAMPAIGN_UNIFIED)
#if !defined(BTJ_COOP_EXPERIMENTAL_CAMPAIGN) || !defined(BTJ_COOP_EXPERIMENTAL_SNAPSHOT_PROVIDER)
#error "Rollback qualification requires the stock snapshot provider and original campaign"
#endif
        .rollback_supported=1,
#else
        .rollback_supported=0,
#endif
#ifdef BTJ_COOP_EXPERIMENTAL_RECOVERY
#ifndef BTJ_COOP_EXPERIMENTAL_SNAPSHOT_PROVIDER
#error "Recovery qualification requires the stock snapshot provider"
#endif
        .savestates_supported=1, /* isolated development profile only */
#else
        .savestates_supported=0,
#endif
        .skip_bios_intro=1, .fixed_aspect_mask=1u, .state_digest=actor_digest,
        .min_players=2, .max_players=2
    };
#if (defined(BTJ_COOP_TEST_FIXTURE) && defined(BTJ_COOP_TEST_VIEW_ONLY)) || defined(BTJ_COOP_NATIVE_INTEGRATED)
    if(!psx_game_register_netplay_function_entry(VIEW_FLIP,local_view_flip))abort();
#endif
#ifdef BTJ_COOP_TEST_NATIVE_PICKUP_ONLY
    if(!psx_game_register_netplay_instruction(NP_CONTACT,0x8c820018u,native_pickup_contact)||
       !psx_game_register_netplay_instruction(0x80045814u,0x106200fcu,native_pickup_action)||
       !psx_game_register_netplay_instruction(0x80045970u,0x106200a5u,native_pickup_action)||
       !psx_game_register_netplay_instruction(0x80045accu,0x1062004eu,native_pickup_action)||
       !psx_game_register_netplay_instruction(0x80045920u,0x34020002u,native_pickup_witness)||
       !psx_game_register_netplay_instruction(0x80045a7cu,0x34020002u,native_pickup_witness)||
       !psx_game_register_netplay_instruction(0x80045bd8u,0x34020002u,native_pickup_witness))abort();
#endif
#ifdef BTJ_COOP_TEST_NATIVE_WORLD_ONLY
    if(!psx_game_register_netplay_instruction(0x80021fc4u,0x9382021du,native_checkpoint_region_begin)||
       !psx_game_register_netplay_instruction(0x80021ffcu,0x0c011723u,native_checkpoint_region_end)||
       !psx_game_register_netplay_instruction(0x8004518cu,0x1440000fu,native_checkpoint_visibility)||
       !psx_game_register_netplay_instruction(0x8004566cu,0x14400166u,native_checkpoint_eligibility)||
       !psx_game_register_netplay_instruction(0x8004567cu,0x10620162u,native_checkpoint_eligibility)||
       !psx_game_register_netplay_instruction(0x80045780u,0x34020001u,native_checkpoint_witness)||
       !psx_game_register_netplay_instruction(0x800457a0u,0x8c620018u,native_checkpoint_copy))abort();
#endif
#ifdef BTJ_COOP_TEST_SCENE_ROUTE
    if(!psx_game_register_netplay_function_entry(0x80020780u,campaign_source_scene_route))abort();
#endif
#ifdef BTJ_COOP_TEST_BOSS_HANDOFF
    for(unsigned i=0;i<sizeof native_boss_factories/sizeof native_boss_factories[0];++i)
        if(!psx_game_register_netplay_function_entry(native_boss_factories[i].entry,ctor_entry))abort();
    for(unsigned i=0;i<NATIVE_BOSS_CONTROLLER_COUNT;++i)
        if(!psx_game_register_netplay_function_entry(native_boss_controllers[i].entry,boss_controller_entry)||
           !psx_game_register_netplay_instruction(native_boss_controllers[i].ret,native_boss_controllers[i].ret_word,boss_controller_return))abort();
#ifdef BTJ_COOP_TEST_BOSS_MOTION
#ifdef BTJ_COOP_EXPERIMENTAL_BOSS_LIFECYCLE
    for(unsigned i=0;i<sizeof native_boss_lifecycle/sizeof native_boss_lifecycle[0];++i)
        if(!psx_game_register_netplay_instruction(native_boss_lifecycle[i].gate,native_boss_lifecycle[i].gate_word,boss_lifecycle_gate))abort();
#endif
    for(unsigned i=0;i<sizeof native_boss_renders/sizeof native_boss_renders[0];++i){
        const NativeBossRender *r=&native_boss_renders[i];
        if(!psx_game_register_netplay_instruction(r->start,r->start_word,boss_draw_capture)||
           !psx_game_register_netplay_function_entry(r->flip,boss_draw_flip)||
           !psx_game_register_netplay_function_entry(r->body,boss_draw_body)||
           !psx_game_register_netplay_function_filter(r->vsync,boss_draw_vsync)||
           !psx_game_register_netplay_function_filter(r->drawot,boss_draw_dma)||
           !psx_game_register_netplay_function_filter(r->drawsync,boss_draw_dma))abort();
    }
    for(unsigned i=0;i<sizeof native_other_boss_results/sizeof native_other_boss_results[0];++i)
        if(!psx_game_register_netplay_instruction(native_other_boss_results[i].pc,native_other_boss_results[i].word,boss_other_result_site))abort();
    for(unsigned i=0;i<sizeof native_boss_hud_sites/sizeof native_boss_hud_sites[0];++i)
        if(!psx_game_register_netplay_function_filter(native_boss_hud_sites[i].entry,boss_draw_hud))abort();
#ifdef BTJ_COOP_TEST_KRYLL_GUN_FIXTURE
    if(!psx_game_register_netplay_instruction(0x8002d3d4u,0x00004021u,kryll_hit_fixture_gate))abort();
    if(!psx_game_register_netplay_instruction(0x8002d74cu,0x8ee20000u,kryll_djinn_gate))abort();
    if(!psx_game_register_netplay_instruction(0x8002d7d8u,0x3c028008u,kryll_djinn_gate))abort();
#endif
#ifdef BTJ_COOP_TEST_SCOURGE_HIT_FIXTURE
    if(!psx_game_register_netplay_instruction(0x80020a60u,0x3c028006u,scourge_fixture_gate))abort();
#endif
    if(!psx_game_register_netplay_instruction(native_scourge_script_site.pc,native_scourge_script_site.word,boss_shared_gate))abort();
    if(!psx_game_register_netplay_instruction(native_scourge_world_site.pc,native_scourge_world_site.word,boss_shared_gate))abort();
    if(!psx_game_register_netplay_instruction(native_scourge_mechanism_world_site.pc,native_scourge_mechanism_world_site.word,boss_shared_gate))abort();
    for(unsigned i=0;i<sizeof native_scourge_distance_sites/sizeof native_scourge_distance_sites[0];++i)
        if(!psx_game_register_netplay_instruction(native_scourge_distance_sites[i].pc,native_scourge_distance_sites[i].word,boss_shared_gate))abort();
    for(unsigned i=0;i<sizeof native_kryll_script_sites/sizeof native_kryll_script_sites[0];++i)
        if(!psx_game_register_netplay_instruction(native_kryll_script_sites[i].pc,native_kryll_script_sites[i].word,boss_shared_gate))abort();
    for(unsigned i=0;i<sizeof native_boss_aim/sizeof native_boss_aim[0];++i)
        if(!psx_game_register_netplay_instruction(native_boss_aim[i].pc,native_boss_aim[i].word,boss_aim_site))abort();
    for(unsigned i=0;i<sizeof native_boss_target_sites/sizeof native_boss_target_sites[0];++i)
        if(!psx_game_register_netplay_instruction(native_boss_target_sites[i].pc,native_boss_target_sites[i].word,boss_target_site))abort();
#endif
#endif
#ifdef BTJ_COOP_EXPERIMENTAL_CAMPAIGN
    for(unsigned i=0;i<sizeof native_camera_audio/sizeof native_camera_audio[0];++i){
        const NativeCameraAudio *a=&native_camera_audio[i];
        if(!psx_game_register_netplay_instruction(a->xa,a->xa_word,native_camera_audio_gate)||
           !psx_game_register_netplay_instruction(a->volume,a->volume_word,native_camera_audio_gate)||
           (a->sound&&!psx_game_register_netplay_function_filter(a->sound,native_camera_audio_cue)))abort();
    }
    for(unsigned i=0;i<sizeof native_password_continue/sizeof native_password_continue[0];++i){const NativePasswordContinue *r=&native_password_continue[i];if(!psx_game_register_netplay_instruction(r->pc,r->word,campaign_password_continue))abort();}
    for(unsigned i=1;i<NATIVE_ACTOR_FACTORY_COUNT;++i)if(!psx_game_register_netplay_function_entry(native_actor_factories[i].entry,ctor_entry)||!psx_game_register_netplay_function_entry(native_actor_runtimes[i].actor,update_entry)||!psx_game_register_netplay_function_entry(native_render_bindings[i].flip,local_view_flip)||!psx_game_register_netplay_instruction(native_world_bindings[i].gate,native_world_bindings[i].gate_word,campaign_world_region_gate))abort();
    for(unsigned i=1;i<NATIVE_ACTOR_RUNTIME_COUNT;++i)for(unsigned j=0;j<2u;++j){
        const NativeMechanismBinding *b=&native_mechanism_bindings[i][j];
        if(!psx_game_register_netplay_instruction(b->entry,b->entry_word,campaign_mechanism_region_replay)||(j&&!psx_game_register_netplay_instruction(b->gate,b->gate_word,campaign_mechanism_gate_dispatch))||!psx_game_register_netplay_instruction(b->root_site,b->root_word,campaign_mechanism_root_hook)||!psx_game_register_netplay_instruction(b->tail,b->tail_word,campaign_mechanism_after)||!psx_game_register_netplay_instruction(b->ret,b->ret_word,campaign_mechanism_after)||
           (b->visible&&!psx_game_register_netplay_instruction(b->visible,b->visible_word,campaign_mechanism_visibility))||
           (b->visible2&&!psx_game_register_netplay_instruction(b->visible2,b->visible2_word,campaign_mechanism_visibility)))abort();
    }
#ifdef BTJ_COOP_CHECKPOINT_AUTOSAVE
    for(unsigned i=0;i<sizeof native_result_autosaves/sizeof native_result_autosaves[0];++i)
        if(!psx_game_register_netplay_function_entry(native_result_autosaves[i].entry,btj_result_autosave_frame))abort();
#endif
    for(unsigned j=0;j<NATIVE_RESULT_BINDING_COUNT;++j){const NativeResultBinding *r=&native_result_bindings[j];
        if(!psx_game_register_netplay_instruction(r->gate,r->gate_word,campaign_result_confirm)||
           !psx_game_register_netplay_instruction(r->bonus,r->bonus_word,campaign_result_bonus)||
           !psx_game_register_netplay_instruction(r->alternate_gate,r->alternate_word,campaign_result_confirm))abort();
    }
    for(unsigned j=0;j<NATIVE_EXIT_BINDING_COUNT;++j){const NativeExitBinding *e=&native_exit_bindings[j];
        if(!psx_game_register_netplay_instruction(e->gate,e->gate_word,campaign_exit_gate)||
           !psx_game_register_netplay_instruction(e->commit,e->commit_word,campaign_exit_commit))abort();
    }
    for(unsigned j=0;j<NATIVE_ACTION_BINDING_COUNT;++j){const NativeActionBinding *a=&native_action_bindings[j];
        if(!psx_game_register_netplay_instruction(a->entry,a->entry_word,campaign_action_begin)||
           !psx_game_register_netplay_instruction(a->merge,a->merge_word,campaign_action_restore))abort();
    }
    for(unsigned i=1;i<NATIVE_ACTOR_RUNTIME_COUNT;++i){const NativeEnemyBinding *b=&native_enemy_bindings[i];
        if(!psx_game_register_netplay_instruction(b->region_gate,b->region_word,campaign_enemy_region_gate)||!psx_game_register_netplay_instruction(b->root_site,b->root_word,campaign_enemy_root))abort();
        for(unsigned j=0;j<b->call_count;++j){const NativeEnemyCall *q=&b->calls[j];
            if(!psx_game_register_netplay_instruction(q->call,q->call_word,campaign_enemy_call)||!psx_game_register_netplay_instruction(q->ret,q->ret_word,campaign_enemy_after))abort();
        }
    }
    for(unsigned i=1;i<NATIVE_ACTOR_RUNTIME_COUNT;++i){const NativePickupBinding *p=&native_pickup_bindings[i];
        if(!psx_game_register_netplay_instruction(native_heal_bindings[i].gate,native_heal_bindings[i].gate_word,campaign_mechanism_gate_dispatch)||!psx_game_register_netplay_function_entry(p->entry,campaign_pickup_begin)||!psx_game_register_netplay_function_entry(p->end,campaign_pickup_end)||!psx_game_register_netplay_instruction(p->contact,p->contact_word,campaign_pickup_contact))abort();
        for(unsigned j=0;j<p->hook_count;++j)if(!psx_game_register_netplay_instruction(p->hooks[j].pc,p->hooks[j].word,campaign_pickup_site))abort();
    }
#endif
    if (!psx_mod_register_activation_plugin(ID,activate) ||
        !psx_mod_register_session_reset_plugin(ID,reset_session) ||
        !psx_game_register_netplay_function_entry(OBJECT_CTOR,ctor_entry) ||
        !psx_game_register_netplay_function_entry(ACTOR_UPDATE,update_entry) ||
        !psx_game_register_netplay_function_entry(POSE_APPLY,pose_entry) ||
        !psx_game_register_netplay_function_entry(BODY_DRAW,draw_entry) ||
        !psx_game_register_netplay_function_entry(PICKUP_NATIVE_BEGIN,pickup_begin) ||
        !psx_game_register_netplay_function_entry(PICKUP_NATIVE_END,pickup_end) ||
        !psx_game_register_netplay_instruction(ENEMY_ATTACK_GATE,0x14620008u,enemy_attack_gate) ||
        !psx_game_register_netplay_instruction(ENEMY_ATTACK_COMPARE,0x0050102au,enemy_attack_compare) ||
        !psx_game_register_netplay_instruction(ENEMY_KILL_STORE,0xa4620000u,enemy_kill_store) ||
        !psx_game_register_netplay_instruction(ENEMY_DAMAGE_GATE,0x8faa0038u,enemy_damage_gate) ||
        !psx_game_register_netplay_instruction(ENEMY_REGION_COMPARE,0x0062182au,enemy_region_compare) ||
        !psx_game_register_netplay_instruction(ENEMY_TARGET_DISTANCE,0x8c830018u,enemy_target_distance) ||
        !psx_game_register_netplay_instruction(ENEMY_CHARGE_X,0x8ca30018u,enemy_charge_x) ||
        !psx_game_register_netplay_instruction(ENEMY_CHARGE_Y,0x00641823u,enemy_charge_y) ||
        !psx_game_register_netplay_instruction(ENEMY_CHARGE_Z,0xa4430000u,enemy_charge_z) ||
        !psx_game_register_netplay_instruction(TRAP_POLYGON_GATE,0x1fc00009u,trap_polygon_gate) ||
        !psx_game_register_netplay_instruction(FATAL_GATE_0,0x1fc0000bu,fatal_polygon_gate) ||
        !psx_game_register_netplay_instruction(FATAL_GATE_1,0x1fc0000bu,fatal_polygon_gate) ||
        !psx_game_register_netplay_instruction(FATAL_GATE_2,0x1fc0000bu,fatal_polygon_gate) ||
        !psx_game_register_netplay_instruction(FATAL_GATE_3,0x1fc0000bu,fatal_polygon_gate) ||
        !psx_game_register_netplay_instruction(REMOTE_REGION_BEGIN,0x9384021du,remote_region_begin) ||
        !psx_game_register_netplay_instruction(REMOTE_REGION_END,0x8f8205dcu,remote_region_end) ||
        !psx_game_register_netplay_instruction(REMOTE_MECH_BEGIN,0x9382021du,remote_mech_begin) ||
        !psx_game_register_netplay_instruction(REMOTE_MECH_END,0x8f8301d0u,remote_mech_end) ||
        !psx_game_register_netplay_instruction(REMOTE_MECH_AUX1,0x27bdfd10u,remote_mech_aux) ||
        !psx_game_register_netplay_instruction(REMOTE_MECH_AUX2,0x27bdfd38u,remote_mech_aux) ||
        !psx_game_register_netplay_instruction(REMOTE_MECH_RANGE,0x00a8282au,remote_mech_range) ||
        !psx_game_register_netplay_instruction(REMOTE_MECH_FATAL_TAIL,0x14400022u,remote_mech_fatal_tail) ||
        !psx_game_register_netplay_instruction(REMOTE_MOVE_SWEPT_GATE,0x10400138u,remote_moving_guard) ||
        !psx_game_register_netplay_instruction(REMOTE_MOVE_POSE_GATE,0x10620514u,remote_moving_guard) ||
        !psx_game_register_netplay_instruction(REMOTE_MOVE_TAIL,0x10430043u,remote_moving_guard) ||
        !psx_game_register_netplay_instruction(REMOTE_MOVE_SWEPT_TAIL,0x104b0044u,remote_moving_guard) ||
        !psx_game_register_netplay_instruction(SWEEP_POSE_GATE,0x104b0134u,remote_moving_guard) ||
        !psx_game_register_netplay_instruction(SWEEP_OLD_GATE,0x0c0182cbu,remote_swept_gate) ||
        !psx_game_register_netplay_instruction(SWEEP_NEW_GATE,0x0c0182cbu,remote_swept_gate) ||
        !psx_game_register_netplay_instruction(SWEEP_CONTACT_GATE,0x04410048u,remote_swept_gate) ||
        !psx_game_register_netplay_instruction(SWEEP_DUAL_DECISION,0x03d21026u,dual_swept_gate) ||
        !psx_game_register_netplay_instruction(P1_DEATH_GATE,0x10400065u,p1_death_gate) ||
        !psx_mod_register_netplay_profile(&profile)) {
        fprintf(stderr,"BTJ ingress registration failed\n");
        abort();
    }
}
