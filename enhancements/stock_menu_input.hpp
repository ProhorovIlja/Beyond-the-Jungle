#pragma once
#include "input_router.hpp"
#include <psx_menu_host.h>
#include <recomp_ui_psx_menu.h>
#include <recomp_runtime_ui.h>
#include <map>
#include <mutex>
#include <optional>
#include <set>
#include <thread>

namespace enh::stock_menu {
// Generic stock-provider extension. No renderer, pause, save or guest input
// code is replaced. Only the owner thread can install or dispatch events.
enum class Kind { key, button, axis, mouse, focus, removed, foreign, other };
enum class Key { other, toggle, up, down, left, right, accept, back };
enum class Button { other, chord_back, chord_stick, up, down, left, right, accept, back };
struct Event {
    Kind kind=Kind::other;
    int code=0; // physical key / button code, for matching releases
    std::uint64_t device=0;
    bool down=false,repeat=false;
    Key key=Key::other;
    Button button=Button::other;
    unsigned axis=0; // 0=left horizontal, 1=left vertical
    std::int16_t value=0;
};
class Routing {
    struct Pad {
        bool back=false,stick=false,blocked=false;
        std::int16_t x=0,y=0;
        int direction=0;
    };
    std::map<std::uint64_t,Pad> pads_;
    std::optional<std::uint64_t> owner_;
    std::set<int> keys_,swallowed_keys_,menu_keys_;
    std::set<std::pair<std::uint64_t,int>> buttons_,swallowed_buttons_;
    bool focused_=true,was_open_=false;
    std::optional<std::uint64_t> preferred_;
    static int direction(Pad& p){
        auto v=input::radial(p.x,p.y,.20);
        if(p.blocked){
            if(std::hypot(v.x,v.y)<=.40)p.blocked=false;
            return 0;
        }
        // Hysteresis and dominant axis; diagonals cannot emit two actions.
        if(p.direction){
            double current=p.direction==1?v.x:p.direction==2?-v.x:p.direction==3?v.y:-v.y;
            if(current>.40)return p.direction;
        }
        if(std::max(std::abs(v.x),std::abs(v.y))<.60)return 0;
        if(std::abs(v.x)>std::abs(v.y))return v.x>0?1:2;
        return v.y>0?3:4;
    }
    static int key_input(Key k){
        switch(k){case Key::up:return RECOMP_RUNTIME_UI_INPUT_UP;case Key::down:return RECOMP_RUNTIME_UI_INPUT_DOWN;
        case Key::left:return RECOMP_RUNTIME_UI_INPUT_LEFT;case Key::right:return RECOMP_RUNTIME_UI_INPUT_RIGHT;
        case Key::accept:return RECOMP_RUNTIME_UI_INPUT_ACCEPT;case Key::back:return RECOMP_RUNTIME_UI_INPUT_BACK;default:return -1;}
    }
    static int button_input(Button b){
        switch(b){case Button::up:return RECOMP_RUNTIME_UI_INPUT_UP;case Button::down:return RECOMP_RUNTIME_UI_INPUT_DOWN;
        case Button::left:return RECOMP_RUNTIME_UI_INPUT_LEFT;case Button::right:return RECOMP_RUNTIME_UI_INPUT_RIGHT;
        case Button::accept:return RECOMP_RUNTIME_UI_INPUT_ACCEPT;case Button::back:return RECOMP_RUNTIME_UI_INPUT_BACK;default:return -1;}
    }
    Pad* pad(std::uint64_t id){
        auto i=pads_.find(id);if(i!=pads_.end())return &i->second;
        if(pads_.size()>=32)return nullptr;
        return &pads_[id];
    }
    void opened(std::optional<std::uint64_t> owner){
        owner_=preferred_?preferred_:owner;menu_keys_.clear();
        for(auto& p:pads_){p.second.direction=0;auto v=input::radial(p.second.x,p.second.y,.20);p.second.blocked=std::hypot(v.x,v.y)>.40;}
    }
    bool use(std::uint64_t id)const{return (!preferred_||*preferred_==id)&&(!owner_||*owner_==id);}
public:
    void reset(){pads_.clear();keys_.clear();menu_keys_.clear();buttons_.clear();swallowed_keys_.clear();swallowed_buttons_.clear();owner_.reset();focused_=true;was_open_=false;}
    // Optional explicit runtime-owned local device assignment; no cross-device
    // chord or menu input, and no SDL device ownership.
    void preferred(std::optional<std::uint64_t> id){preferred_=id;owner_=id;for(auto& p:pads_){p.second.direction=0;p.second.blocked=true;}}
    std::optional<std::uint64_t> owner()const{return owner_;}
    bool claim(std::uint64_t id){if(!focused_||!was_open_||!use(id))return false;owner_=id;return true;}
    template<class Emit> bool handle(Event e,bool open,Emit emit){
        if(open!=was_open_){if(open)opened({});else owner_.reset();was_open_=open;}
        if(e.kind==Kind::focus){focused_=e.down;keys_.clear();menu_keys_.clear();buttons_.clear();owner_.reset();for(auto& p:pads_){p.second.back=false;p.second.stick=false;p.second.direction=0;p.second.blocked=true;}if(!focused_){swallowed_keys_.clear();swallowed_buttons_.clear();}return false;}
        if(e.kind==Kind::removed){
            pads_.erase(e.device);if(owner_==e.device)owner_.reset();
            for(auto* s:{&buttons_,&swallowed_buttons_})for(auto i=s->begin();i!=s->end();)if(i->first==e.device)i=s->erase(i);else ++i;
            return false;
        }
        if(e.kind==Kind::other||e.kind==Kind::foreign)return false;
        if(!focused_)return open;
        if(e.kind==Kind::mouse)return open; // stock GL renderer has no pointer API
        if(e.kind==Kind::key){
            if(!e.down){keys_.erase(e.code);menu_keys_.erase(e.code);return swallowed_keys_.erase(e.code)!=0||open;}
            const bool fresh=keys_.insert(e.code).second;
            if(e.key==Key::toggle&&fresh&&!e.repeat){
                swallowed_keys_.insert(e.code);if(!open)opened({});else owner_.reset();
                emit(RECOMP_RUNTIME_UI_INPUT_TOGGLE);was_open_=!open;return true;
            }
            if(!open)return swallowed_keys_.count(e.code)!=0;
            swallowed_keys_.insert(e.code);
            const int a=key_input(e.key);
            if(fresh&&!e.repeat&&a>=0){menu_keys_.insert(e.code);emit(a);}
            else if(e.repeat&&menu_keys_.count(e.code)&&a>=RECOMP_RUNTIME_UI_INPUT_UP&&a<=RECOMP_RUNTIME_UI_INPUT_RIGHT)emit(a);
            return true;
        }
        auto* p=pad(e.device);if(!p)return open;
        if(e.kind==Kind::button){
            auto code=std::make_pair(e.device,e.code);
            const bool fresh=e.down?buttons_.insert(code).second:false;
            if(!e.down)buttons_.erase(code);
            const bool before=p->back&&p->stick;
            if(e.button==Button::chord_back)p->back=e.down;
            if(e.button==Button::chord_stick)p->stick=e.down;
            if(e.down&&fresh&&!before&&p->back&&p->stick&&use(e.device)){
                swallowed_buttons_.insert(code);if(!open)opened(e.device);else owner_.reset();
                emit(RECOMP_RUNTIME_UI_INPUT_TOGGLE);was_open_=!open;return true;
            }
            if(!e.down)return swallowed_buttons_.erase(code)!=0||open;
            if(!open)return swallowed_buttons_.count(code)!=0;
            swallowed_buttons_.insert(code);
            const int a=button_input(e.button);
            if(fresh&&a>=0&&use(e.device)){owner_=e.device;emit(a);}
            return true;
        }
        if(e.kind==Kind::axis){
            if(e.axis==0)p->x=e.value;else if(e.axis==1)p->y=e.value;else return open;
            if(!open)return false;
            if(!use(e.device))return true;
            const int previous=p->direction;
            p->direction=direction(*p);
            if(p->direction&&p->direction!=previous){
                owner_=e.device;
                const int actions[]={-1,RECOMP_RUNTIME_UI_INPUT_RIGHT,RECOMP_RUNTIME_UI_INPUT_LEFT,RECOMP_RUNTIME_UI_INPUT_DOWN,RECOMP_RUNTIME_UI_INPUT_UP};
                emit(actions[p->direction]);
            }
            return true;
        }
        return open;
    }
};

// Wrapper is installed only with an explicit caller opt-in. The original
// provider's context and callbacks remain authoritative; draw is untouched.
using Translate=Event(*)(const void*,unsigned window_id);
using WindowId=unsigned(*)(void*);
class Provider {
    const PsxMenuProvider* stock_=nullptr;
    const PsxMenuProvider* previous_=nullptr;
    PsxMenuProvider wrapper_{};
    Routing routing_;
    Translate translate_;
    WindowId window_id_;
    unsigned window_=0;
    bool attached_=false,installed_=false;
    std::thread::id thread_;
    std::mutex lifecycle_;
    static Provider& self(void* p){return *static_cast<Provider*>(p);}
    bool owner_thread()const{return thread_==std::this_thread::get_id();}
    static int attach(void* ctx,void* w,void* gl,const PsxMenuHost* host){
        auto& m=self(ctx);std::lock_guard<std::mutex> l(m.lifecycle_);if(!m.owner_thread()||m.attached_||!host||host->abi_version!=PSX_MENU_ABI_VERSION)return 0;
        m.routing_.reset();m.window_=m.window_id_(w);
        m.attached_=m.stock_->attach(m.stock_->ctx,w,gl,host)!=0;return m.attached_;
    }
    static int event(void* ctx,const void* raw){
        auto& m=self(ctx);std::lock_guard<std::mutex> l(m.lifecycle_);if(!m.owner_thread()||!m.attached_||!raw)return 0;
        auto e=m.translate_(raw,m.window_);
        const bool open=m.stock_->is_open(m.stock_->ctx)!=0;
        if(m.routing_.handle(e,open,[](int a){recomp_ui_psx_menu_input(a);}))return 1;
        // Never feed input events into the old SDL handler a second time.
        if(e.kind==Kind::other||e.kind==Kind::focus||e.kind==Kind::removed)
            return m.stock_->event(m.stock_->ctx,raw);
        return 0;
    }
    static int is_open(void* ctx){auto& m=self(ctx);return m.stock_->is_open(m.stock_->ctx);}
    static void set_open(void* ctx,int open){auto& m=self(ctx);std::lock_guard<std::mutex> l(m.lifecycle_);if(m.owner_thread()&&m.attached_)m.stock_->set_open(m.stock_->ctx,open);}
    static void draw(void* ctx,int w,int h){auto& m=self(ctx);m.stock_->draw(m.stock_->ctx,w,h);}
    static void detach(void* ctx){auto& m=self(ctx);std::lock_guard<std::mutex> l(m.lifecycle_);if(m.attached_){m.stock_->detach(m.stock_->ctx);m.attached_=false;m.routing_.reset();}}
public:
    Provider(Translate t,WindowId w):translate_(t),window_id_(w),thread_(std::this_thread::get_id()){
        wrapper_={PSX_MENU_ABI_VERSION,"stock-menu-input",this,attach,event,is_open,set_open,draw,detach};
    }
    Provider(const Provider&)=delete;Provider& operator=(const Provider&)=delete;
    // Keep object alive for runtime lifetime. Never overwrite another provider.
    bool install(){
        if(!owner_thread()||!translate_||!window_id_)return false;
        if(installed_)return psx_menu_provider()==&wrapper_;
        stock_=recomp_ui_psx_menu_provider();const auto* current=psx_menu_provider();
        if(!stock_||stock_->abi_version!=PSX_MENU_ABI_VERSION||
            !stock_->attach||!stock_->event||!stock_->is_open||!stock_->set_open||!stock_->draw||!stock_->detach||
            (current&&current!=stock_))return false;
        previous_=current;installed_=psx_menu_set_provider(&wrapper_)!=0;return installed_;
    }
    bool restore(){
        std::lock_guard<std::mutex> l(lifecycle_);
        if(!owner_thread()||attached_||!installed_||psx_menu_provider()!=&wrapper_)return false;
        if(!psx_menu_set_provider(previous_))return false;
        installed_=false;return true;
    }
    void preferred(std::optional<std::uint64_t> id){std::lock_guard<std::mutex> l(lifecycle_);if(owner_thread())routing_.preferred(id);}
    const PsxMenuProvider* callbacks()const{return &wrapper_;}
};
}
