#include "settings_provider_bridge.hpp"
#include "psx_menu_provider_internal.h"
#include "common/recomp_runtime_ui_internal.h"
#include <SDL.h>
#include <imgui_impl_opengl3.h>
#include <imgui_internal.h>
#include <iostream>
#include <map>
#include <recomp_launcher.h>

using namespace enh::settings;
using enh::settings::integration::bridge;
extern "C" void enh_settings_provider_set_controller(int,std::uint64_t);
static int online=0,pause_count=0,resume_count=0,restarts=0,writes=0;
static std::map<int,int> settings;
static PsxHostVideoSettings video{};
static int state_ops=0,state_slot=-1,state_load_flag=-1,state_allow=1,state_accept=1;
static bool state_exists[12]{};
static long long state_times[12]{};
static int state_count(){return 12;}
static int state_available(){return state_allow&&!online;}
static int state_info(int slot,long long* t){
    if(slot<0||slot>=12||!state_exists[slot])return 0;
    *t=state_times[slot];return 1;
}
static int state_save(int slot){++state_ops;state_slot=slot;state_load_flag=0;return state_accept;}
static int state_load(int slot){++state_ops;state_slot=slot;state_load_flag=1;return state_accept;}
static int netplay(){return online;}
static int pause(int p){if(p&&online)return 0;if(p)++pause_count;else ++resume_count;return 1;}
static void exit_request(int how){if(how==PSX_MENU_EXIT_RELAUNCH)++restarts;}
static int get(int id,int* v){auto i=settings.find(id);if(i==settings.end())return 0;*v=i->second;return 1;}
static int enabled(int id){return settings.count(id)!=0;}
static int set(int id,int v){if(online||!enabled(id))return 0;++writes;settings[id]=v;return id==PSX_MENU_SESSION_PGXP?PSX_MENU_SESSION_AT_RESTART:1;}
static void video_get(PsxHostVideoSettings* v){*v=video;}
static unsigned video_apply(const PsxHostVideoSettings* v){++writes;video=*v;return 0;}
// Host catalog fixture: includes native choices that cannot be represented by
// the legacy 1x..8x index ABI. The real runtime owns the queued mutation.
static const auto modes=[]{
    std::vector<std::string> v{"default"};
    for(int i=1;i<=32;++i)v.push_back(std::to_string(i)+"x");
    for(auto x:{"native","720p","1080p","1440p","4k","5k","8k","display","auto"})v.emplace_back(x);
    return v;
}();
static std::string mode="auto",requested;
static int mod_calls=0,mod_live=1,mod_enabled=1,mod_error=0,mod_disabled=0;
static int feature_count(void*){return 1;}
static int feature_get(void*,int i,RecompLauncherCModFeature* f){
    if(i!=0)return 0;
    *f={};std::snprintf(f->package_id,sizeof f->package_id,"psx.enhancement.internal-resolution");
    std::snprintf(f->id,sizeof f->id,"internal-resolution");
    f->enabled=mod_enabled;f->has_error=mod_error;f->option_count=1;return 1;
}
static int option_get(void*,const char*,const char*,int i,RecompLauncherCModOption* o){
    if(i!=0)return 0;
    *o={};std::snprintf(o->id,sizeof o->id,"resolution");
    std::snprintf(o->value,sizeof o->value,"%s",mode.c_str());
    o->type=RECOMP_MOD_OPTION_CHOICE;o->choice_count=static_cast<int>(modes.size());o->disabled=mod_disabled;return 1;
}
static int choice_get(void*,const char*,const char*,const char*,int i,RecompLauncherCModChoice* c){
    if(i<0||i>=static_cast<int>(modes.size()))return 0;
    *c={};std::snprintf(c->value,sizeof c->value,"%s",modes[i].c_str());
    std::snprintf(c->label,sizeof c->label,"%s",modes[i]=="display"?"Match display":modes[i]=="auto"?"Auto":modes[i].c_str());return 1;
}
static void game_info(RecompLauncherCGameInfo* gi){
    static RecompLauncherCModProvider mods{};
    mods.feature_count=feature_count;mods.feature_get=feature_get;
    mods.feature_option_get=option_get;mods.feature_choice_get=choice_get;
    gi->mods=&mods;
}
static int mod_set(const char* p,const char* f,const char* o,const char* v){
    if(std::string(p)!="psx.enhancement.internal-resolution"||std::string(f)!="internal-resolution"||std::string(o)!="resolution"||online)return 0;
    ++mod_calls;requested=v;return mod_live;
}
static ImGuiContext* rendered=nullptr;
static int frames=0,vertices=0;
// Deliberate GPU boundary fixture: exact provider, stock model, actual ImGui
// core and stock renderer linked. No GL device or GL calls in test.
bool ImGui_ImplOpenGL3_Init(const char*){return true;}
void ImGui_ImplOpenGL3_Shutdown(){}
void ImGui_ImplOpenGL3_DestroyFontsTexture(){}
void ImGui_ImplOpenGL3_NewFrame(){ImGui::GetIO().Fonts->SetTexID(1);}
void ImGui_ImplOpenGL3_RenderDrawData(ImDrawData* d){++frames;vertices=d&&d->Valid?d->TotalVtxCount:0;rendered=ImGui::GetCurrentContext();}
#define C(x) do{++checks;if(!(x)){std::cerr<<"line "<<__LINE__<<": " #x "\n";return 1;}}while(0)
int main(){
    unsigned checks=0;
    SDL_SetMainReady();SDL_SetHint(SDL_HINT_VIDEODRIVER,"dummy");
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS,"1");
    C(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_GAMECONTROLLER)==0);
    auto* w=SDL_CreateWindow("test",0,0,640,480,0);C(w);
    const auto window=SDL_GetWindowID(w);
    const auto* p=recomp_ui_psx_menu_provider();C(p);
    PsxMenuHost host{};host.abi_version=PSX_MENU_ABI_VERSION;host.netplay_active=netplay;
    host.set_paused=pause;host.request_exit=exit_request;host.session_get=get;host.session_set=set;host.session_enabled=enabled;host.video_get=video_get;host.video_apply=video_apply;
    settings={{PSX_MENU_SESSION_WINDOW_SCALE,2},{PSX_MENU_SESSION_VOLUME,50},{PSX_MENU_SESSION_INTERNAL_RESOLUTION,2},{PSX_MENU_SESSION_PGXP,0}};
    video.vsync=1;
    C(p->attach(p->ctx,w,nullptr,&host));C(!p->is_open(p->ctx));C(!bridge().active());
    auto key=[&](SDL_Scancode sc,SDL_Keycode sym,bool down){
        SDL_Event e{};e.type=down?SDL_KEYDOWN:SDL_KEYUP;e.key.windowID=window;e.key.keysym.scancode=sc;e.key.keysym.sym=sym;
        return p->event(p->ctx,&e);
    };
    auto press=[&](SDL_Scancode sc,SDL_Keycode sym){return key(sc,sym,true)&&key(sc,sym,false);};
    C(press(SDL_SCANCODE_F10,SDLK_F10));C(p->is_open(p->ctx));C(pause_count==1);
    auto draw=[&]{p->draw(p->ctx,640,480);p->is_open(p->ctx);return vertices>0;};
    C(draw());C(!bridge().active());C(frames==1);
    auto open_panel=[&]{
        if(!recomp_runtime_ui_open_section(rui_psx::model(),"Graphics"))return false;
        size_t target=999;
        for(size_t i=0;i<recomp_runtime_ui_view_row_count(rui_psx::model());++i){
            RecompRuntimeUiRowView row{};if(recomp_runtime_ui_view_row(rui_psx::model(),i,&row)&&row.item&&std::string(row.item->key)=="enh.settings")target=i;
        }
        if(target==999)return false;
        for(unsigned i=0;i<30&&recomp_runtime_ui_view_selected_row(rui_psx::model())!=target;++i)
            if(!press(SDL_SCANCODE_DOWN,SDLK_DOWN))return false;
        return recomp_runtime_ui_view_selected_row(rui_psx::model())==target&&press(SDL_SCANCODE_RETURN,SDLK_RETURN)&&bridge().active();
    };
    C(open_panel());C(pause_count==1);C(draw());
    C(bridge().mailbox()->snapshot().nav.page==static_cast<Id>(Section::display));
    // Real SDL2 virtual gamepad event queue, including shoulder tabs.
    auto idx=SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER,6,SDL_CONTROLLER_BUTTON_MAX,0);
    C(idx>=0);auto* pad=SDL_GameControllerOpen(idx);C(pad);auto* joy=SDL_GameControllerGetJoystick(pad);C(joy);
    auto id=SDL_JoystickInstanceID(joy);C(id>=0);enh_settings_provider_set_controller(1,static_cast<std::uint64_t>(id));
    SDL_Event queued{};while(SDL_PollEvent(&queued)){}
    auto shoulder=[&](int state){if(SDL_JoystickSetVirtualButton(joy,SDL_CONTROLLER_BUTTON_RIGHTSHOULDER,state)!=0)return false;
        SDL_GameControllerUpdate();while(SDL_PollEvent(&queued))p->event(p->ctx,&queued);return true;};
    C(shoulder(1));C(shoulder(0));C(bridge().mailbox()->snapshot().nav.page==static_cast<Id>(Section::graphics));
    C(bridge().mailbox()->snapshot().nav.prompts!=enh::input::Family::keyboard_mouse);
    SDL_Event foreign{};foreign.type=SDL_CONTROLLERBUTTONDOWN;foreign.cbutton.which=id+1000;foreign.cbutton.button=SDL_CONTROLLER_BUTTON_RIGHTSHOULDER;
    C(p->event(p->ctx,&foreign));C(bridge().mailbox()->snapshot().nav.page==static_cast<Id>(Section::graphics));
    C(press(SDL_SCANCODE_PAGEUP,SDLK_PAGEUP));C(bridge().mailbox()->snapshot().nav.page==static_cast<Id>(Section::display));
    C(bridge().mailbox()->snapshot().nav.prompts==enh::input::Family::keyboard_mouse);
    enh_settings_provider_set_controller(0,0);SDL_GameControllerClose(pad);C(SDL_JoystickDetachVirtual(idx)==0);
    C(press(SDL_SCANCODE_PAGEDOWN,SDLK_PAGEDOWN));C(press(SDL_SCANCODE_PAGEDOWN,SDLK_PAGEDOWN));
    C(bridge().mailbox()->snapshot().nav.page==static_cast<Id>(Section::audio));
    C(draw());C(draw());
    // Actual pointer button input through the patched stock provider. Locate
    // CPU ImGui child geometry from the live rendered frame (test only).
    auto* saved=ImGui::GetCurrentContext();ImGui::SetCurrentContext(rendered);
    ImGuiWindow* child=nullptr;
    for(auto* candidate:rendered->Windows)if(candidate->Active&&std::string(candidate->Name).find("/rows_")!=std::string::npos)child=candidate;
    C(child);const auto dims=ImGui::GetIO().DisplaySize;
    const int click_x=static_cast<int>((child->InnerRect.Min.x+child->InnerRect.Max.x)*.5f/dims.x*640);
    const int click_y=static_cast<int>((child->DC.CursorStartPos.y+ImGui::GetFrameHeight()*.5f)/dims.y*480);
    ImGui::SetCurrentContext(saved);
    SDL_Event motion{};motion.type=SDL_MOUSEMOTION;motion.motion.windowID=window;motion.motion.x=click_x;motion.motion.y=click_y;motion.motion.xrel=1;
    C(p->event(p->ctx,&motion));C(draw());
    SDL_Event click{};click.type=SDL_MOUSEBUTTONDOWN;click.button.windowID=window;click.button.button=SDL_BUTTON_LEFT;click.button.x=click_x;click.button.y=click_y;
    C(p->event(p->ctx,&click));C(draw());click.type=SDL_MOUSEBUTTONUP;C(p->event(p->ctx,&click));C(draw());
    C(bridge().mailbox()->snapshot().draft);C(writes==0);C(press(SDL_SCANCODE_ESCAPE,SDLK_ESCAPE));C(!bridge().mailbox()->snapshot().draft);
    C(press(SDL_SCANCODE_RETURN,SDLK_RETURN));C(bridge().mailbox()->snapshot().draft);
    C(press(SDL_SCANCODE_RIGHT,SDLK_RIGHT));C(press(SDL_SCANCODE_RETURN,SDLK_RETURN));
    C(writes==1);C(settings[PSX_MENU_SESSION_VOLUME]==55);
    C(press(SDL_SCANCODE_RETURN,SDLK_RETURN));C(!bridge().mailbox()->snapshot().pending);
    // Pointer event forwarding is normalized to the stock context's logical scale.
    SDL_Event e{};e.type=SDL_MOUSEMOTION;e.motion.windowID=window;e.motion.x=320;e.motion.y=240;e.motion.xrel=4;
    C(p->event(p->ctx,&e));C(draw());
    auto* prev=ImGui::GetCurrentContext();ImGui::SetCurrentContext(rendered);
    C(std::abs(ImGui::GetIO().MousePos.x-ImGui::GetIO().DisplaySize.x*.5f)<1);
    C(std::abs(ImGui::GetIO().MousePos.y-ImGui::GetIO().DisplaySize.y*.5f)<1);
    C(ImGui::GetIO().MouseDrawCursor);ImGui::SetCurrentContext(prev);
    C(press(SDL_SCANCODE_ESCAPE,SDLK_ESCAPE));C(!bridge().active());C(p->is_open(p->ctx));C(resume_count==0);C(draw());
    C(open_panel());C(press(SDL_SCANCODE_PAGEDOWN,SDLK_PAGEDOWN));
    C(bridge().mailbox()->snapshot().nav.page==static_cast<Id>(Section::graphics));
    auto target=static_cast<Id>(Setting::pgxp);
    for(int i=0;i<10&&bridge().mailbox()->snapshot().nav.row!=target;++i)C(press(SDL_SCANCODE_DOWN,SDLK_DOWN));
    C(bridge().mailbox()->snapshot().nav.row==target);C(press(SDL_SCANCODE_RETURN,SDLK_RETURN));C(press(SDL_SCANCODE_RIGHT,SDLK_RIGHT));
    C(press(SDL_SCANCODE_RETURN,SDLK_RETURN));C(bridge().mailbox()->snapshot().result.state==ApplyState::restart_required);
    C(writes==2);C(restarts==0);C(press(SDL_SCANCODE_ESCAPE,SDLK_ESCAPE));C(!bridge().active());
    C(press(SDL_SCANCODE_F10,SDLK_F10));C(!p->is_open(p->ctx));C(resume_count==1);C(restarts==1);
    // If online starts after a restart-only request, stock close must not relaunch.
    C(press(SDL_SCANCODE_F10,SDLK_F10));C(open_panel());C(press(SDL_SCANCODE_PAGEDOWN,SDLK_PAGEDOWN));
    for(int i=0;i<10&&bridge().mailbox()->snapshot().nav.row!=target;++i)C(press(SDL_SCANCODE_DOWN,SDLK_DOWN));
    C(bridge().mailbox()->snapshot().nav.row==target);C(press(SDL_SCANCODE_RETURN,SDLK_RETURN));C(press(SDL_SCANCODE_LEFT,SDLK_LEFT));C(press(SDL_SCANCODE_RETURN,SDLK_RETURN));
    C(writes==3);C(bridge().mailbox()->snapshot().result.state==ApplyState::restart_required);
    online=1;p->set_open(p->ctx,0);C(!bridge().active());C(restarts==1);C(resume_count==2);
    C(press(SDL_SCANCODE_F10,SDLK_F10));C(open_panel());C(pause_count==2);
    for(auto& row:bridge().mailbox()->snapshot().rows)C(!row.enabled);
    C(press(SDL_SCANCODE_RETURN,SDLK_RETURN));C(writes==3);
    p->set_open(p->ctx,0);C(!bridge().active());C(restarts==1);C(resume_count==2);
    p->detach(p->ctx);C(!bridge().active());C(!p->is_open(p->ctx));
    // E22: existing standard System rows wired to the real host ABI. The
    // fixture records requests; no .pst or alternate save engine is created.
    online=0;host.state_slot_count=state_count;host.state_available=state_available;
    host.state_info=state_info;host.state_save=state_save;host.state_load=state_load;
    state_exists[11]=true;state_times[11]=100;
    C(p->attach(p->ctx,w,nullptr,&host));p->set_open(p->ctx,1);C(p->is_open(p->ctx));
    auto row=[&](const char* name){
        for(size_t i=0;i<recomp_runtime_ui_view_row_count(rui_psx::model());++i){
            RecompRuntimeUiRowView v{};if(recomp_runtime_ui_view_row(rui_psx::model(),i,&v)&&v.item&&std::string(v.item->key)==name)return v;
        }
        return RecompRuntimeUiRowView{};
    };
    auto choose=[&](const char* name){
        for(unsigned n=0;n<40;++n){
            RecompRuntimeUiRowView v{};
            if(recomp_runtime_ui_view_row(rui_psx::model(),recomp_runtime_ui_view_selected_row(rui_psx::model()),&v)&&
                v.item&&std::string(v.item->key)==name)return true;
            if(!press(SDL_SCANCODE_DOWN,SDLK_DOWN))return false;
        }
        return false;
    };
    C(recomp_runtime_ui_open_section(rui_psx::model(),"System"));
    auto slot_row=row(RECOMP_RUNTIME_UI_KEY_STATE_SLOT);
    C(slot_row.item&&slot_row.item->maximum==12&&std::string(slot_row.value)=="1");
    C(row(RECOMP_RUNTIME_UI_KEY_SAVE_STATE).enabled);C(!row(RECOMP_RUNTIME_UI_KEY_LOAD_STATE).enabled);
    C(choose(RECOMP_RUNTIME_UI_KEY_STATE_SLOT));
    for(int i=1;i<12;++i)C(press(SDL_SCANCODE_RIGHT,SDLK_RIGHT));
    C(std::string(row(RECOMP_RUNTIME_UI_KEY_STATE_SLOT).value)=="12");
    C(row(RECOMP_RUNTIME_UI_KEY_LOAD_STATE).enabled);
    C(std::string(rui_psx::model()->status).find("not saved")!=std::string::npos);
    C(state_ops==0);C(choose(RECOMP_RUNTIME_UI_KEY_SAVE_STATE));C(press(SDL_SCANCODE_RETURN,SDLK_RETURN));
    C(state_ops==0);C(p->is_open(p->ctx));
    // Focus loss invalidates the displayed confirmation.
    SDL_Event focus{};focus.type=SDL_WINDOWEVENT;focus.window.windowID=window;focus.window.event=SDL_WINDOWEVENT_FOCUS_LOST;
    p->event(p->ctx,&focus);focus.window.event=SDL_WINDOWEVENT_FOCUS_GAINED;p->event(p->ctx,&focus);
    C(press(SDL_SCANCODE_RETURN,SDLK_RETURN));C(state_ops==0);C(press(SDL_SCANCODE_RETURN,SDLK_RETURN));
    C(state_ops==1&&state_slot==11&&state_load_flag==0);C(!p->is_open(p->ctx));
    p->set_open(p->ctx,1);C(recomp_runtime_ui_open_section(rui_psx::model(),"System"));C(choose(RECOMP_RUNTIME_UI_KEY_LOAD_STATE));
    C(press(SDL_SCANCODE_RETURN,SDLK_RETURN));state_times[11]=101;
    C(press(SDL_SCANCODE_RETURN,SDLK_RETURN));C(state_ops==1);C(press(SDL_SCANCODE_RETURN,SDLK_RETURN));
    C(state_ops==2&&state_slot==11&&state_load_flag==1);C(!p->is_open(p->ctx));
    p->set_open(p->ctx,1);C(recomp_runtime_ui_open_section(rui_psx::model(),"System"));C(choose(RECOMP_RUNTIME_UI_KEY_SAVE_STATE));
    C(press(SDL_SCANCODE_RETURN,SDLK_RETURN));online=1;C(p->is_open(p->ctx));
    C(!row(RECOMP_RUNTIME_UI_KEY_SAVE_STATE).enabled&&!row(RECOMP_RUNTIME_UI_KEY_LOAD_STATE).enabled);
    C(press(SDL_SCANCODE_RETURN,SDLK_RETURN));C(state_ops==2);
    online=0;C(p->is_open(p->ctx));C(row(RECOMP_RUNTIME_UI_KEY_SAVE_STATE).enabled);
    C(press(SDL_SCANCODE_RETURN,SDLK_RETURN));C(state_ops==2);
    state_accept=0;C(press(SDL_SCANCODE_RETURN,SDLK_RETURN));C(state_ops==3);C(p->is_open(p->ctx));
    C(press(SDL_SCANCODE_RETURN,SDLK_RETURN));C(state_ops==3);
    C(press(SDL_SCANCODE_DOWN,SDLK_DOWN));C(choose(RECOMP_RUNTIME_UI_KEY_SAVE_STATE));
    C(press(SDL_SCANCODE_RETURN,SDLK_RETURN));C(state_ops==3);
    // Title policy revocation disables existing menu rows, not just the callback.
    state_allow=0;C(p->is_open(p->ctx));C(!row(RECOMP_RUNTIME_UI_KEY_STATE_SLOT).enabled);
    C(!row(RECOMP_RUNTIME_UI_KEY_LOAD_STATE).enabled);
    p->detach(p->ctx);C(!p->is_open(p->ctx));
    // Actual stock menu model, with the native resolution catalog present.
    host.launcher_game_info=game_info;host.mod_set=mod_set;
    online=0;C(p->attach(p->ctx,w,nullptr,&host));p->set_open(p->ctx,1);C(p->is_open(p->ctx));
    C(recomp_runtime_ui_open_section(rui_psx::model(),"Graphics"));
    C(!row("graphics.internal_resolution").item);
    auto native=row("enh.native_resolution");
    C(native.item&&native.item->choice_count==42&&std::string(native.value)=="Auto"&&native.enabled);
    C(choose("enh.native_resolution"));C(press(SDL_SCANCODE_LEFT,SDLK_LEFT));
    C(mod_calls==1&&requested=="display");C(!row("enh.native_resolution").enabled);
    C(std::string(row("enh.native_resolution").value)=="Auto");
    C(std::string(rui_psx::model()->status).find("waiting for catalog")!=std::string::npos);
    C(press(SDL_SCANCODE_RIGHT,SDLK_RIGHT));C(mod_calls==1);
    mode=requested;C(p->is_open(p->ctx));C(row("enh.native_resolution").enabled);
    C(std::string(row("enh.native_resolution").value)=="Match display");
    online=1;C(!row("enh.native_resolution").enabled);C(press(SDL_SCANCODE_RIGHT,SDLK_RIGHT));C(mod_calls==1);
    online=0;mod_live=0;C(press(SDL_SCANCODE_RIGHT,SDLK_RIGHT));
    C(mod_calls==2&&requested=="auto");
    C(std::string(rui_psx::model()->status).find("not confirmed live")!=std::string::npos);
    auto prev_restarts=restarts;
    p->set_open(p->ctx,0);C(restarts==prev_restarts);
    mode="32x";p->set_open(p->ctx,1);C(p->is_open(p->ctx));
    C(recomp_runtime_ui_open_section(rui_psx::model(),"Graphics"));
    C(std::string(row("enh.native_resolution").value)=="32x");
    C(open_panel());C(draw());
    C(press(SDL_SCANCODE_PAGEDOWN,SDLK_PAGEDOWN));
    const auto snap=bridge().mailbox()->snapshot();
    C(snap.nav.page==static_cast<Id>(Section::graphics));
    C(std::none_of(snap.rows.begin(),snap.rows.end(),[](const auto& r){
        return r.id==static_cast<Id>(Setting::internal_resolution);
    }));
    p->detach(p->ctx);C(!p->is_open(p->ctx));
    // Disabled or invalid option must never appear as an editable 1x.
    mod_enabled=0;C(p->attach(p->ctx,w,nullptr,&host));p->set_open(p->ctx,1);C(p->is_open(p->ctx));
    C(recomp_runtime_ui_open_section(rui_psx::model(),"Graphics"));
    C(!row("enh.native_resolution").enabled);C(!row("graphics.internal_resolution").item);
    p->detach(p->ctx);
    mod_enabled=1;mod_error=1;C(p->attach(p->ctx,w,nullptr,&host));p->set_open(p->ctx,1);C(p->is_open(p->ctx));
    C(recomp_runtime_ui_open_section(rui_psx::model(),"Graphics"));
    C(!row("enh.native_resolution").item&&!row("graphics.internal_resolution").item);
    p->detach(p->ctx);
    rendered=nullptr;SDL_DestroyWindow(w);SDL_Quit();
    std::cout<<"SETTINGS_PROVIDER_INTEGRATION_PASS checks="<<checks<<" frames="<<frames<<"\n";
}
