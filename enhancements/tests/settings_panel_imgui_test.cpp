#include "settings_panel_imgui.hpp"
#include <iostream>
#include <map>
#include <cmath>
using namespace enh::settings;
using namespace enh::settings::panel;
using enh::input::Action;
static std::map<int,int> settings;
static int online=0,writes=0;
static PsxHostVideoSettings video{};
static int active(){return online;}
static int get(int id,int* v){auto i=settings.find(id);if(i==settings.end())return 0;*v=i->second;return 1;}
static int set(int id,int v){++writes;settings[id]=v;return 1;}
static int enabled(int id){return settings.count(id)!=0;}
static void get_video(PsxHostVideoSettings* v){*v=video;}
static unsigned apply_video(const PsxHostVideoSettings* v){++writes;video=*v;return 0;}
#define C(x) do{++checks;if(!(x)){std::cerr<<"line "<<__LINE__<<": " #x "\n";return 1;}}while(0)
static enh::input::Delta press(Action a,enh::input::Family family=enh::input::Family::xbox){
    enh::input::Delta d;d.pressed.insert(a);d.held.insert(a);d.prompts=family;return d;
}
int main(){
    unsigned checks=0;Mailbox box;Owner owner(box);
    PsxMenuHost host{};host.abi_version=PSX_MENU_ABI_VERSION;host.netplay_active=active;host.session_get=get;host.session_set=set;host.session_enabled=enabled;host.video_get=get_video;host.video_apply=apply_video;
    settings={{PSX_MENU_SESSION_WINDOW_SCALE,2},{PSX_MENU_SESSION_VOLUME,50},{PSX_MENU_SESSION_INTERNAL_RESOLUTION,3},{PSX_MENU_SESSION_PGXP,0},
      {PSX_MENU_SESSION_CRT_FILTER,0},{PSX_MENU_SESSION_ANTIALIASING,0},{PSX_MENU_SESSION_SCANLINES,0},{PSX_MENU_SESSION_SMOOTHING,1},{PSX_MENU_SESSION_TEXTURE_FILTERING,1},{PSX_MENU_SESSION_DITHERING,2}};
    video.vsync=1;C(owner.attach(&host));C(box.snapshot().attached);C(box.snapshot().nav.page==1);C(writes==0);
    auto stale=box.snapshot().revision;box.request_layout({90,2,70,80,60});C(owner.update({},0));C(box.snapshot().revision!=stale);C(!box.submit({stale,CommandKind::row,1}));
    auto rev=box.snapshot().revision;C(owner.update({},1));C(box.snapshot().revision==rev);
    C(box.snapshot().nav.hidden_right);C(box.submit({rev,CommandKind::next}));C(!box.submit({rev,CommandKind::next}));C(owner.update({},2));C(box.snapshot().nav.page==2);C(box.snapshot().nav.hidden_left);
    auto prompts=[](Action a,enh::input::Family f){return f==enh::input::Family::playstation?(a==Action::accept?"Cross":a==Action::back?"Circle":a==Action::page_prev?"L1":"R1"):(a==Action::accept?"Enter":"Back");};
    C(owner.update(press(Action::page_next,enh::input::Family::playstation),3,prompts));C(box.snapshot().nav.page==3);C(box.snapshot().accept=="Cross");C(box.snapshot().back=="Circle");
    C(owner.update({},4,prompts));C(!box.submit({rev,CommandKind::row,static_cast<Id>(Setting::volume)}));
    // Real Dear ImGui core/atlas and input processing: no SDL/GL device needed
    // for the CPU draw-list and pointer interaction tests.
    IMGUI_CHECKVERSION();ImGui::CreateContext();
    auto& io=ImGui::GetIO();io.IniFilename=nullptr;io.DisplaySize={1280,720};io.DeltaTime=1.0f/60;
    unsigned char* pixels=nullptr;int tw=0,th=0;io.Fonts->GetTexDataAsRGBA32(&pixels,&tw,&th);C(pixels&&tw>0&&th>0);io.Fonts->SetTexID(1);
    RenderTrace trace;
    std::uint64_t t=10;
    auto frame=[&](float w,float h){
        io.DisplaySize={w,h};ImGui::NewFrame();ImGui::SetNextWindowPos({0,0});ImGui::SetNextWindowSize({w,h});
        ImGui::Begin("Host test window",nullptr,ImGuiWindowFlags_NoTitleBar|ImGuiWindowFlags_NoResize|ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoNavInputs|ImGuiWindowFlags_NoScrollbar|ImGuiWindowFlags_NoScrollWithMouse);
        draw(box,&trace);ImGui::End();ImGui::Render();owner.update({},t++,prompts);
        auto* data=ImGui::GetDrawData();return data&&data->Valid&&data->TotalVtxCount>0;
    };
    C(frame(1280,720));C(frame(1280,720));C(box.snapshot().nav.tabs.size()==3);
    auto click=[&](CommandKind kind,Id id=0){
        auto it=std::find_if(trace.hits.begin(),trace.hits.end(),[&](const HitRect& x){return x.kind==kind&&x.id==id&&x.enabled;});
        if(it==trace.hits.end())return false;
        const auto x=(it->min.x+it->max.x)*.5f,y=(it->min.y+it->max.y)*.5f;
        io.AddMousePosEvent(x,y);io.AddMouseButtonEvent(0,true);
        if(!frame(1280,720))return false;
        io.AddMouseButtonEvent(0,false);
        if(!frame(1280,720))return false;
        return frame(1280,720);
    };
    C(click(CommandKind::row,static_cast<Id>(Setting::volume)));C(box.snapshot().draft.has_value());C(writes==0);
    C(click(CommandKind::plus));C(box.snapshot().draft&&box.snapshot().draft->desired==55);C(writes==0);
    C(click(CommandKind::cancel));C(!box.snapshot().draft);C(writes==0);
    C(click(CommandKind::row,static_cast<Id>(Setting::volume)));C(click(CommandKind::plus));C(click(CommandKind::apply));C(writes==1);C(settings[PSX_MENU_SESSION_VOLUME]==55);C(box.snapshot().pending);
    C(click(CommandKind::refresh));C(!box.snapshot().pending);C(box.snapshot().result.state==ApplyState::readback_matches);
    C(click(CommandKind::row,static_cast<Id>(Setting::volume)));C(click(CommandKind::plus));C(click(CommandKind::apply));C(writes==2);C(box.snapshot().pending);
    C(owner.update(press(Action::accept),t++,prompts));C(!box.snapshot().pending);C(box.snapshot().result.state==ApplyState::readback_matches);
    C(owner.update({},t++,prompts));
    C(click(CommandKind::tab,static_cast<Id>(Section::graphics)));C(box.snapshot().nav.page==2);
    const auto before_online=box.snapshot();C(before_online.nav.row.has_value());
    C(box.submit({before_online.revision,CommandKind::row,*before_online.nav.row}));
    online=1;C(frame(1280,720));C(!box.snapshot().draft);for(auto& r:box.snapshot().rows)C(!r.enabled);C(writes==2);
    online=0;C(frame(1280,720));C(box.snapshot().rows.size()==8);
    C(frame(320,240));C(frame(320,240));C(box.snapshot().nav.last_row<box.snapshot().rows.size());
    auto first_row=box.snapshot().nav.row;
    auto first_hit=std::find_if(trace.hits.begin(),trace.hits.end(),[](const HitRect& x){return x.kind==CommandKind::row;});
    C(first_hit!=trace.hits.end());
    io.AddMousePosEvent((first_hit->min.x+first_hit->max.x)*.5f,(first_hit->min.y+first_hit->max.y)*.5f);
    C(frame(320,240));io.AddMouseWheelEvent(0,-1);C(frame(320,240));C(box.snapshot().nav.row!=first_row);
    for(auto dim:{std::pair<float,float>{320,240},{640,360},{1920,1080},{3840,2160}}){
        io.AddMousePosEvent(-FLT_MAX,-FLT_MAX);C(frame(dim.first,dim.second));C(frame(dim.first,dim.second));
        for(auto r:trace.hits){C(std::isfinite(r.min.x)&&std::isfinite(r.max.y));C(r.max.x>=r.min.x&&r.max.y>=r.min.y);C(r.min.x>=0&&r.min.y>=0);C(r.max.x<=dim.first+1);C(r.max.y<=dim.second+1);}
    }
    C(frame(1280,720));C(frame(1280,720));C(click(CommandKind::close));C(owner.take_close_request());C(!owner.take_close_request());
    // Render-side access can run concurrently without touching the runtime.
    bool worker_ok=false;
    std::thread worker([&]{auto s=box.snapshot();worker_ok=s.attached&&!owner.update({},0)&&!box.submit({s.revision-1,CommandKind::close});});
    worker.join();C(worker_ok);
    ImGui::DestroyContext();owner.detach();C(!box.snapshot().attached);C(!box.submit({box.snapshot().revision,CommandKind::close}));C(!owner.update({},t));
    std::cout<<"SETTINGS_PANEL_IMGUI_PASS checks="<<checks<<"\n";
}
