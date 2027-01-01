#pragma once
#include "runtime_settings.hpp"
#include <mutex>
#include <functional>
#include <thread>
#include <sstream>

namespace enh::settings::panel {
struct Layout {
    unsigned width=480,rows=6,display=90,graphics=100,audio=80;
    bool valid()const{return width>=32&&width<=16384&&rows>=1&&rows<=64&&display&&display<=8192&&graphics&&graphics<=8192&&audio&&audio<=8192;}
    bool operator==(const Layout& b)const{return width==b.width&&rows==b.rows&&display==b.display&&graphics==b.graphics&&audio==b.audio;}
};
struct RowView {Id id;std::string label,value;bool enabled,selected;};
struct Snapshot {
    std::uint64_t revision=0;
    bool attached=false;
    Layout layout;
    View nav;
    std::vector<RowView> rows;
    std::optional<Edit> draft,pending;
    Result result;
    std::string accept,back,previous,next;
};
enum class CommandKind { tab,previous,next,row,scroll_up,scroll_down,minus,plus,apply,cancel,refresh,close };
struct Command {std::uint64_t revision;CommandKind kind;Id id=0;};
// Render thread only sees copied snapshots and submits semantic clicks. It never
// calls PsxMenuHost, mutates settings, or takes ownership of the game renderer.
class Mailbox {
    mutable std::mutex mutex_;
    Snapshot snapshot_;
    std::optional<Layout> layout_;
    std::optional<Command> command_;
public:
    Snapshot snapshot()const{std::lock_guard<std::mutex> l(mutex_);return snapshot_;}
    void publish(Snapshot s){std::lock_guard<std::mutex> l(mutex_);snapshot_=std::move(s);}
    bool submit(Command c){
        std::lock_guard<std::mutex> l(mutex_);
        if(!snapshot_.attached||!c.revision||c.revision!=snapshot_.revision||command_)return false;
        command_=c;return true;
    }
    void request_layout(Layout l){if(!l.valid())return;std::lock_guard<std::mutex> lock(mutex_);layout_=l;}
    std::optional<Layout> take_layout(){std::lock_guard<std::mutex> l(mutex_);auto out=layout_;layout_.reset();return out;}
    std::optional<Command> take_command(){std::lock_guard<std::mutex> l(mutex_);auto out=command_;command_.reset();return out;}
};
using Prompt=std::function<std::string(input::Action,input::Family)>;
inline const char* section_label(Id id){
    switch(static_cast<Section>(id)){case Section::display:return "Display";case Section::graphics:return "Graphics";case Section::audio:return "Audio";}
    return "";
}
inline std::string status_label(ApplyState s){
    switch(s){
        case ApplyState::idle:return {};
        case ApplyState::editing:return "Changes are not applied";
        case ApplyState::no_change:return "No change";
        case ApplyState::unavailable:return "Unavailable";
        case ApplyState::refused:return "Change refused by runtime";
        case ApplyState::conflict:return "Changed elsewhere; review again";
        case ApplyState::queued:return "Requested; waiting for runtime";
        case ApplyState::restart_required:return "Runtime reports restart required";
        case ApplyState::readback_matches:return "Runtime reports requested value";
        case ApplyState::awaiting_readback:return "Waiting for runtime readback";
    }
    return {};
}
class Owner {
    RuntimeSettingsMenu menu_;
    Mailbox& mailbox_;
    Layout layout_;
    std::thread::id thread_=std::this_thread::get_id();
    bool attached_=false,close_=false,release_gate_=false;
    std::uint64_t revision_=0;
    std::string last_signature_;
    bool on_thread()const{return thread_==std::this_thread::get_id();}
    // Signature contains only action-relevant state; unchanged frames keep
    // the same revision, so render and owner do not need to be lockstep.
    static std::string signature(const Snapshot& s){
        std::ostringstream o;
        o<<s.attached<<':'<<s.layout.width<<':'<<s.layout.rows<<':'<<s.layout.display<<':'<<s.layout.graphics<<':'<<s.layout.audio<<':'
         <<s.nav.page.value_or(0)<<':'<<s.nav.row.value_or(0)<<':'<<s.nav.first_row<<':'<<s.nav.last_row<<':'
         <<s.nav.hidden_left<<':'<<s.nav.hidden_right<<':'<<static_cast<int>(s.result.state)<<':'<<s.result.restart_bits;
        for(auto t:s.nav.tabs)o<<'|'<<t.id<<':'<<t.x<<':'<<t.width<<':'<<t.selected;
        for(const auto& r:s.rows)o<<'|'<<r.id<<':'<<r.value<<':'<<r.enabled<<':'<<r.selected;
        for(auto e:{s.draft,s.pending})if(e)o<<'|'<<static_cast<Id>(e->id)<<':'<<e->original<<':'<<e->desired;else o<<"|-";
        return o.str();
    }
    void rebuild(){
        menu_.navigation().viewport(layout_.width,layout_.rows);
        menu_.rebuild(layout_.display,layout_.graphics,layout_.audio);
    }
    void publish(const Prompt& prompt){
        Snapshot s;s.attached=attached_;s.layout=layout_;
        if(attached_){
            s.nav=menu_.navigation().view();s.draft=menu_.settings().draft();s.pending=menu_.settings().pending();s.result=menu_.settings().result();
            for(auto v:menu_.settings().values()){
                auto d=descriptor(v.id);
                if(s.nav.page!=static_cast<Id>(d->section))continue;
                s.rows.push_back({static_cast<Id>(v.id),d->label,value_label(v.id,v.current),v.enabled,s.nav.row==static_cast<Id>(v.id)});
            }
            auto label=[&](input::Action a){
                if(prompt)return prompt(a,s.nav.prompts);
                const auto controls=input::Profile{}.controls(a,s.nav.prompts);
                return controls.empty()?std::string{}:input::label(controls[0],s.nav.prompts);
            };
            s.accept=label(input::Action::accept);s.back=label(input::Action::back);
            s.previous=label(input::Action::page_prev);s.next=label(input::Action::page_next);
        }
        auto sig=signature(s);
        if(sig!=last_signature_){
            if(revision_==std::numeric_limits<std::uint64_t>::max()){attached_=false;s.attached=false;s.revision=0;mailbox_.publish(std::move(s));return;}
            ++revision_;last_signature_=std::move(sig);
        }
        s.revision=revision_;mailbox_.publish(std::move(s));
    }
    bool command(Command c,std::uint64_t now){
        if(!attached_||c.revision!=revision_)return false;
        auto& m=menu_;auto& s=m.settings();
        auto v=m.navigation().view();
        m.navigation().prompt_family(input::Family::keyboard_mouse);
        if(s.draft()){
            switch(c.kind){
                case CommandKind::minus:s.change(-1);return true;
                case CommandKind::plus:s.change(1);return true;
                case CommandKind::apply:s.confirm();release_gate_=true;m.navigation().resync();return true;
                case CommandKind::cancel:s.cancel();release_gate_=true;m.navigation().resync();return true;
                default:return false;
            }
        }
        switch(c.kind){
            case CommandKind::tab:
                for(auto t:v.tabs)if(t.id==c.id)return m.click_tab(t.x+t.width/2);
                return false;
            case CommandKind::previous:case CommandKind::next:{
                // Explicit pointer arrow scrolls one page in the same model.
                const bool right=c.kind==CommandKind::next;
                if((right&&!v.hidden_right)||(!right&&!v.hidden_left))return false;
                const auto p=s.pages(layout_.display,layout_.graphics,layout_.audio);
                for(std::size_t i=0;i<p.size();++i)if(v.page==p[i].id){
                    if(right&&i+1<p.size())return m.navigation().select_page(p[i+1].id);
                    if(!right&&i>0)return m.navigation().select_page(p[i-1].id);
                }
                return false;
            }
            case CommandKind::scroll_up:case CommandKind::scroll_down:{
                input::Delta movement;
                const auto a=c.kind==CommandKind::scroll_up?input::Action::up:input::Action::down;
                movement.pressed.insert(a);movement.held.insert(a);
                m.navigation().resync();(void)m.navigation().update(movement,now);
                m.navigation().resync();return true;
            }
            case CommandKind::row:{
                const auto result=m.click_row(c.id);
                return result.state==ApplyState::editing;
            }
            case CommandKind::refresh:
                if(!s.pending())return false;
                s.refresh();return true;
            case CommandKind::close:close_=true;return true;
            default:return false;
        }
    }
public:
    explicit Owner(Mailbox& m):mailbox_(m){}
    bool attach(const PsxMenuHost* host){
        if(!on_thread())return false;
        if(attached_)return false;
        menu_=RuntimeSettingsMenu{};close_=false;release_gate_=false;
        (void)mailbox_.take_command();(void)mailbox_.take_layout();
        attached_=menu_.settings().attach(host);rebuild();publish({});return attached_;
    }
    void detach(){
        if(!on_thread())return;
        menu_.settings().detach();attached_=false;close_=false;release_gate_=false;
        (void)mailbox_.take_command();publish({});
    }
    bool update(const input::Delta& delta,std::uint64_t now,const Prompt& prompt={}){
        if(!on_thread()||!attached_)return false;
        // Apply commands against the previously published geometry before accepting
        // a new layout. Re-read host capability state before issuing mutations.
        rebuild();
        // Invalidate queued pointer actions if host state changed since drawing.
        publish(prompt);
        auto c=mailbox_.take_command();
        bool handled=c&&command(*c,now);
        if(auto l=mailbox_.take_layout()){layout_=*l;rebuild();}
        if(release_gate_){if(delta.held.empty()&&delta.pressed.empty())release_gate_=false;handled=true;}
        if(!handled){
            auto& settings=menu_.settings();
            if(settings.pending()&&settings.result().state!=ApplyState::restart_required&&
               delta.pressed.count(input::Action::accept)&&!delta.pressed.count(input::Action::back)){
                menu_.navigation().prompt_family(delta.prompts);
                settings.refresh();release_gate_=true;
            }else menu_.update(delta,now);
        }
        if(menu_.take_close_request())close_=true;
        rebuild();publish(prompt);return true;
    }
    bool take_close_request(){if(!on_thread())return false;bool out=close_;close_=false;return out;}
    // Called only when provider independently verifies completion/refusal.
    void complete(bool verified){if(on_thread()&&attached_){menu_.settings().acknowledge_external_completion(verified);rebuild();publish({});}}
};
}
