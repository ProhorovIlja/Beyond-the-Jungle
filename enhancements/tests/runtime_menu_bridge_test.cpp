#include "../runtime_menu_bridge.hpp"
#include <cstring>
#include <iostream>
using Bridge=enh::RuntimeMenuBridge;
static PsxHostVideoSettings settings{};
static unsigned flags=0;static int net=0,have=1,exists=1,received=-1,requests=0,modified=0,mod_calls=0,reloads=0;
static void reload(){++reloads;}
static int volume=50,volume_enabled=1,volume_supported=1,volume_calls=0;
static int session_get(int id,int* value){if(id!=PSX_MENU_SESSION_VOLUME||!volume_supported)return 0;*value=volume;return 1;}
static int session_set(int id,int value){if(id!=PSX_MENU_SESSION_VOLUME||!volume_enabled)return 0;volume=value;++volume_calls;return 1;}
static int session_enabled(int id){return id==PSX_MENU_SESSION_VOLUME&&volume_enabled;}
static int active(){return net;}
static void get(PsxHostVideoSettings* out){*out=settings;}
static unsigned apply(const PsxHostVideoSettings* in){settings=*in;++modified;return flags;}
static int count(){return 12;}
static int available(){return have;}
static int info(int,long long* t){*t=123;return exists;}
static int save(int slot){received=slot;++requests;return 1;}
static int load(int slot){received=slot;++requests;return 1;}
static int mod(const char* p,const char* f,const char* o,const char* v){++mod_calls;return std::strcmp(p,"psx.enhancement.internal-resolution")==0&&std::strcmp(f,"internal-resolution")==0&&std::strcmp(o,"resolution")==0&&std::strcmp(v,"32x")==0;}
#define CHECK(x) do{++checks;if(!(x)){std::cerr<<#x<<" at "<<__LINE__<<'\n';return 1;}}while(0)
int main(){unsigned checks=0;Bridge bridge;PsxMenuHost host{};host.abi_version=PSX_MENU_ABI_VERSION;host.netplay_active=active;host.video_get=get;host.video_apply=apply;host.state_slot_count=count;host.state_available=available;host.state_info=info;host.state_save=save;host.state_load=load;host.mod_set=mod;
CHECK(!bridge.attach(nullptr));CHECK(!bridge.video());CHECK(bridge.request_state(0,false)==Bridge::Status::unavailable);host.abi_version=-1;CHECK(!bridge.attach(&host));host.abi_version=PSX_MENU_ABI_VERSION;CHECK(bridge.attach(&host));
settings.fullscreen=2;settings.render_thread=1;settings.present_thread=1;settings.internal_resolution=-12;settings.supersample_milli=2000;settings.frame_generation=1;settings.renderer=1;settings.vsync=1;
CHECK(bridge.presentation(Bridge::Backend::vulkan,Bridge::Vsync::off).status==Bridge::Status::refused);CHECK(modified==0);flags=PSX_VIDEO_RESTART_RENDERER;auto result=bridge.presentation(Bridge::Backend::vulkan,Bridge::Vsync::off,true);CHECK(result.status==Bridge::Status::restart_required&&result.restart_bits==flags);CHECK(settings.renderer==2&&settings.frame_generation==0&&settings.vsync==0);CHECK(settings.fullscreen==2&&settings.render_thread==1&&settings.present_thread==1&&settings.internal_resolution==-12&&settings.supersample_milli==2000);flags=0;CHECK(bridge.presentation(std::nullopt,Bridge::Vsync::vrr).status==Bridge::Status::applied_or_queued);CHECK(settings.vsync==2&&settings.renderer==2);CHECK(bridge.presentation(std::nullopt,static_cast<Bridge::Vsync>(100)).status==Bridge::Status::invalid);
CHECK(bridge.resolution(0)==Bridge::Status::invalid);CHECK(bridge.resolution(33)==Bridge::Status::invalid);CHECK(bridge.resolution(32)==Bridge::Status::applied_or_queued);CHECK(mod_calls==1);CHECK(bridge.resolution(4)==Bridge::Status::deferred_or_refused);
CHECK(bridge.reload_native_bindings(true)==Bridge::Status::unavailable);host.reload_bindings=reload;CHECK(bridge.reload_native_bindings(false)==Bridge::Status::refused);CHECK(reloads==0);CHECK(bridge.reload_native_bindings(true)==Bridge::Status::invoked_unconfirmed);CHECK(reloads==1);CHECK(!bridge.native_volume());CHECK(bridge.request_native_volume(30)==Bridge::Status::unavailable);host.session_get=session_get;host.session_set=session_set;host.session_enabled=session_enabled;CHECK(bridge.native_volume()==50);CHECK(bridge.request_native_volume(101)==Bridge::Status::invalid);volume_enabled=0;CHECK(bridge.request_native_volume(30)==Bridge::Status::refused);volume_enabled=1;volume_supported=0;CHECK(bridge.request_native_volume(30)==Bridge::Status::refused);volume_supported=1;CHECK(bridge.request_native_volume(30)==Bridge::Status::queued);CHECK(bridge.native_volume()==30&&volume_calls==1);CHECK(bridge.slots()==12);CHECK(bridge.request_state(-1,false)==Bridge::Status::invalid);CHECK(bridge.request_state(12,false)==Bridge::Status::invalid);CHECK(bridge.request_state(11,false)==Bridge::Status::queued&&received==11);exists=0;CHECK(bridge.request_state(1,true)==Bridge::Status::refused);exists=1;CHECK(bridge.request_state(1,true)==Bridge::Status::queued&&received==1);have=0;CHECK(bridge.request_state(1,false)==Bridge::Status::refused);have=1;net=1;CHECK(bridge.request_native_volume(20)==Bridge::Status::refused);CHECK(volume_calls==1);CHECK(bridge.reload_native_bindings(true)==Bridge::Status::refused);CHECK(reloads==1);CHECK(bridge.request_state(2,false)==Bridge::Status::refused);CHECK(bridge.resolution(32)==Bridge::Status::refused);CHECK(bridge.presentation(std::nullopt,Bridge::Vsync::on).status==Bridge::Status::refused);CHECK(requests==2&&modified==2&&mod_calls==2);bridge.detach();CHECK(bridge.reload_native_bindings(true)==Bridge::Status::unavailable);CHECK(!bridge.slots());CHECK(bridge.presentation(std::nullopt,Bridge::Vsync::on).status==Bridge::Status::unavailable);std::cout<<"RUNTIME_BRIDGE_PASS checks="<<checks<<'\n';}
