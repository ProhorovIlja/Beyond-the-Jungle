#include "runtime_settings.hpp"
#include <iostream>
#include <map>
#include <set>
using namespace enh::settings;
using enh::input::Action;
static std::map<int,int> values;
static std::set<int> disabled;
static PsxHostVideoSettings video{};
static unsigned restart_bits=0;
static int online=0,sets=0,video_sets=0,session_status=1;
static bool immediate=true;
static int last_id=0,last_value=0;
static int active(){return online;}
static int get(int id,int* v){auto it=values.find(id);if(it==values.end())return 0;*v=it->second;return 1;}
static int enabled(int id){return !disabled.count(id);}
static int set(int id,int v){++sets;last_id=id;last_value=v;if(immediate&&session_status==1)values[id]=v;return session_status;}
static void get_video(PsxHostVideoSettings* v){*v=video;}
static unsigned apply_video(const PsxHostVideoSettings* v){++video_sets;video=*v;return restart_bits;}
static enh::input::Delta press(Action a){enh::input::Delta d;d.pressed.insert(a);d.held.insert(a);return d;}
#define C(x) do{++checks;if(!(x)){std::cerr<<"line "<<__LINE__<<": " #x "\n";return 1;}}while(0)
int main(){
    unsigned checks=0;RuntimeSettingsMenu m;auto& s=m.settings();
    C(!s.attach(nullptr));C(s.values().empty());C(m.rebuild(80,90,70));
    PsxMenuHost host{};host.abi_version=PSX_MENU_ABI_VERSION;host.netplay_active=active;
    host.session_get=get;host.session_enabled=enabled;host.session_set=set;
    host.video_get=get_video;host.video_apply=apply_video;
    values={{PSX_MENU_SESSION_WINDOW_SCALE,2},{PSX_MENU_SESSION_VOLUME,50},
        {PSX_MENU_SESSION_INTERNAL_RESOLUTION,4},{PSX_MENU_SESSION_PGXP,0},
        {PSX_MENU_SESSION_CRT_FILTER,0},{PSX_MENU_SESSION_ANTIALIASING,2},
        {PSX_MENU_SESSION_SCANLINES,0},{PSX_MENU_SESSION_SMOOTHING,1},
        {PSX_MENU_SESSION_TEXTURE_FILTERING,1},{PSX_MENU_SESSION_DITHERING,2}};
    video.vsync=1;video.renderer=2;video.frame_generation=1;video.fullscreen=2;video.supersample_milli=2000;
    C(s.attach(&host));C(s.values().size()==11);C(m.rebuild(80,90,70));m.navigation().viewport(150,4);
    C(m.navigation().view().page==static_cast<Id>(Section::display));
    C(m.dispatch({Intent::increment,2,static_cast<Id>(Setting::volume)}).state==ApplyState::idle);C(sets==0);
    C(m.update(press(Action::right),1).state==ApplyState::editing);C(s.draft()->desired==3);C(sets==0);
    C(m.update(press(Action::page_next),2).state==ApplyState::editing);C(m.navigation().view().page==1);
    C(!m.click_tab(0));auto pad_delta=press(Action::page_next);pad_delta.prompts=enh::input::Family::playstation;m.update(pad_delta,2);C(m.navigation().view().prompts==enh::input::Family::playstation);C(m.update(press(Action::back),3).state==ApplyState::idle);C(sets==0);
    C(m.update(press(Action::right),3).state==ApplyState::idle);C(!s.draft());m.update({},3);
    C(m.update(press(Action::accept),4).state==ApplyState::editing);
    C(m.update(press(Action::accept),5).state==ApplyState::no_change);C(sets==0);m.update({},5);
    C(m.update(press(Action::accept),6).state==ApplyState::editing);
    C(m.update(press(Action::right),7).state==ApplyState::editing);
    values[PSX_MENU_SESSION_WINDOW_SCALE]=1;C(m.update(press(Action::accept),8).state==ApplyState::conflict);C(sets==0);m.update({},8);
    C(s.begin(Setting::vsync).state==ApplyState::editing);C(s.change(-1).state==ApplyState::editing);C(s.confirm().state==ApplyState::queued);
    C(video_sets==1&&video.vsync==0&&video.renderer==2&&video.frame_generation==1&&video.fullscreen==2&&video.supersample_milli==2000);
    C(s.refresh().state==ApplyState::readback_matches);
    C(m.navigation().select_page(3));C(m.rebuild(80,90,70));C(m.click_row(static_cast<Id>(Setting::volume)).state==ApplyState::editing);
    C(s.change(1).state==ApplyState::editing);immediate=false;
    C(s.confirm().state==ApplyState::queued);C(sets==1&&last_id==PSX_MENU_SESSION_VOLUME&&last_value==55);
    C(s.refresh().state==ApplyState::awaiting_readback);C(s.begin(Setting::pgxp).state==ApplyState::awaiting_readback);C(s.cancel().state==ApplyState::awaiting_readback);
    C(s.acknowledge_external_completion(false).state==ApplyState::awaiting_readback);
    values[PSX_MENU_SESSION_VOLUME]=55;C(s.refresh().state==ApplyState::readback_matches);C(!s.pending());
    session_status=PSX_MENU_SESSION_AT_RESTART;C(s.begin(Setting::pgxp).state==ApplyState::editing);s.change(1);
    C(s.confirm().state==ApplyState::restart_required);C(s.refresh().state==ApplyState::restart_required);C(sets==2);
    C(s.acknowledge_external_completion(true).state==ApplyState::idle);
    session_status=0;C(s.begin(Setting::volume).state==ApplyState::editing);s.change(-1);
    C(s.confirm().state==ApplyState::refused);C(!s.pending());C(sets==3);
    C(s.begin(Setting::volume).state==ApplyState::editing);s.change(1);online=1;
    C(s.confirm().state==ApplyState::refused);C(sets==3);for(auto v:s.values())C(!v.enabled);
    online=0;disabled.insert(PSX_MENU_SESSION_VOLUME);C(s.begin(Setting::volume).state==ApplyState::refused);disabled.clear();
    values.erase(PSX_MENU_SESSION_CRT_FILTER);values[PSX_MENU_SESSION_SMOOTHING]=99;C(s.values().size()==9);C(s.begin(Setting::crt).state==ApplyState::unavailable);
    C(value_label(Setting::internal_resolution,6)=="8x");C(value_label(Setting::vsync,2)=="Adaptive");C(value_label(Setting::volume,101).empty());
    C(s.begin(Setting::volume).state==ApplyState::editing);for(int i=0;i<100;++i)s.change(1);C(s.draft()->desired==100);for(int i=0;i<100;++i)s.change(-1);C(s.draft()->desired==0);s.cancel();
    C(s.begin(Setting::vsync).state==ApplyState::editing);s.change(1);restart_bits=PSX_VIDEO_RESTART_RENDERER;
    C(s.confirm().state==ApplyState::restart_required);C(s.result().restart_bits==restart_bits);
    s.detach();C(!s.pending()&&!s.draft()&&s.values().empty());C(m.rebuild(80,90,70));C(m.navigation().view().tabs.empty());
    m.update(press(Action::back),100);C(m.take_close_request());C(!m.take_close_request());
    host.abi_version=999;C(!s.attach(&host));host.abi_version=PSX_MENU_ABI_VERSION;
    host.session_set=nullptr;host.video_apply=nullptr;C(s.attach(&host));for(auto v:s.values())C(!v.enabled);
    C(s.begin(Setting::vsync).state==ApplyState::refused);C(s.begin(Setting::volume).state==ApplyState::refused);
    std::cout<<"RUNTIME_SETTINGS_PASS checks="<<checks<<"\n";
}
