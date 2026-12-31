#include "../graphics_plan.hpp"
#include <iostream>
using namespace enh::graphics;
#define CHECK(x) do{++checks;if(!(x)){std::cerr<<#x<<" at "<<__LINE__<<'\n';return 1;}}while(0)
static PsxHostVideoSettings current{};static int net=0,applies=0,scales=0;
static int active(){return net;}
static void get(PsxHostVideoSettings* o){*o=current;}
static unsigned apply(const PsxHostVideoSettings* i){current=*i;++applies;return PSX_VIDEO_RESTART_RENDERER;}
static int mod(const char*,const char*,const char*,const char*){++scales;return 1;}
int main(){
 unsigned checks=0; Identity id{"build","gpu","driver","route",1920,1080,60,true,true};
 Observation a{id,Bridge::Backend::opengl,4,2,12,16,true,true,true,true,true,true,true};
 auto b=a;b.backend=Bridge::Backend::vulkan;b.scale=8;b.hud=false;CHECK(eligible(id,a));CHECK(!eligible(id,b));CHECK(recommend(id,{b,a})->backend==a.backend);
 b.hud=true;CHECK(recommend(id,{a,b})->backend==b.backend);
 auto stale=id;stale.driver="other";CHECK(!recommend(stale,{a,b}));stale=id;stale.width=1280;CHECK(!recommend(stale,{a,b}));
 b.p99=21;CHECK(!eligible(id,b));b.p99=14;b.runs=1;CHECK(!eligible(id,b));b.runs=2;b.clean_presentation=false;CHECK(!eligible(id,b));b.clean_presentation=true;b.coop_camera=false;CHECK(!eligible(id,b));b.coop_camera=true;
 b.p95=NAN;CHECK(!eligible(id,b));b.p95=12;b.backend=Bridge::Backend::software;CHECK(!eligible(id,b));b.backend=Bridge::Backend::vulkan;
 Bridge bridge;PsxMenuHost host{};host.abi_version=PSX_MENU_ABI_VERSION;host.netplay_active=active;host.video_get=get;host.video_apply=apply;host.mod_set=mod;CHECK(bridge.attach(&host));
 current.renderer=1;current.vsync=1;current.frame_generation=1;current.fullscreen=2;
 CHECK(request_scale(bridge,id,b,true)==Bridge::Status::refused);CHECK(request_presentation(bridge,stale,b).status==Bridge::Status::refused);CHECK(applies==0&&scales==0);
 auto result=request_presentation(bridge,id,b);CHECK(result.status==Bridge::Status::restart_required&&applies==1);CHECK(current.renderer==2&&current.vsync==0&&current.frame_generation==0&&current.fullscreen==2);
 CHECK(request_scale(bridge,id,b,false)==Bridge::Status::refused);CHECK(scales==0);CHECK(request_scale(bridge,id,b,true)==Bridge::Status::applied_or_queued);CHECK(scales==1);
 net=1;CHECK(request_presentation(bridge,id,b).status==Bridge::Status::refused);CHECK(request_scale(bridge,id,b,true)==Bridge::Status::refused);CHECK(applies==1&&scales==1);
 std::cout<<"GRAPHICS_PLAN_PASS checks="<<checks<<'\n';
}
