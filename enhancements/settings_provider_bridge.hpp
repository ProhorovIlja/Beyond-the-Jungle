#pragma once
// Only compiled into the opt-in existing provider. Provider lock serializes
// public methods; no new renderer/context or game-specific content.
#if defined(LNG_SDL3) && !defined(ENH_SDL3)
#define ENH_SDL3
#endif
#include "stock_menu_sdl.hpp"
#include "sdl_input_adapter.hpp"
#include "settings_panel_imgui.hpp"
#include <deque>
#include <chrono>
#include <memory>

namespace enh::settings::integration {
using input::Action;
using input::Family;
class Bridge {
    stock_menu::Routing routing_;
    std::unique_ptr<panel::Mailbox> mailbox_;
    std::unique_ptr<panel::Owner> owner_;
    SDL_Window* window_=nullptr;
    std::thread::id thread_;
    Family family_=Family::keyboard_mouse;
    std::optional<std::uint64_t> preferred_;
    std::set<std::pair<std::uint64_t,int>> page_buttons_;
    struct Pointer {enum Kind{pos,button,wheel,focus} kind;float x=0,y=0;};
    std::deque<Pointer> pointer_;
    bool reset_pointer_=true,overflow_=false;
    bool focused_=true;
    static std::uint64_t ms(){
        return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count());
    }
    bool on_thread()const{return thread_==std::this_thread::get_id();}
    static input::sdl::Pad* pad(std::uint64_t id){
#if defined(ENH_SDL3)
        if(id>std::numeric_limits<SDL_JoystickID>::max())return nullptr;
        return SDL_GetGamepadFromID(static_cast<SDL_JoystickID>(id));
#else
        if(id>static_cast<std::uint64_t>(std::numeric_limits<SDL_JoystickID>::max()))return nullptr;
        return SDL_GameControllerFromInstanceID(static_cast<SDL_JoystickID>(id));
#endif
    }
    static std::optional<Action> action(int a){
        switch(a){case RECOMP_RUNTIME_UI_INPUT_UP:return Action::up;
            case RECOMP_RUNTIME_UI_INPUT_DOWN:return Action::down;
            case RECOMP_RUNTIME_UI_INPUT_LEFT:return Action::left;
            case RECOMP_RUNTIME_UI_INPUT_RIGHT:return Action::right;
            case RECOMP_RUNTIME_UI_INPUT_ACCEPT:return Action::accept;
            case RECOMP_RUNTIME_UI_INPUT_BACK:return Action::back;default:return {};}
    }
    panel::Prompt prompt(){
        return [this](Action a,Family f){
            const auto v=input::Profile{}.controls(a,f);
            if(v.empty())return std::string{};
            auto id=routing_.owner();return input::sdl::prompt(v.front(),f,id?pad(*id):nullptr);
        };
    }
    void queue(Pointer p){
        if(overflow_)return;
        if(pointer_.size()>=128){pointer_.clear();reset_pointer_=true;overflow_=true;return;}
        if(p.kind==Pointer::pos&&!pointer_.empty()&&pointer_.back().kind==Pointer::pos)pointer_.back()=p;
        else pointer_.push_back(p);
    }
    void position(float x,float y){
        int w=0,h=0;if(window_)SDL_GetWindowSize(window_,&w,&h);
        if(w>0&&h>0&&std::isfinite(x)&&std::isfinite(y))queue({Pointer::pos,x/w,y/h});
    }
    void mouse(const SDL_Event& e){
#if defined(ENH_SDL3)
        switch(e.type){
        case SDL_EVENT_MOUSE_MOTION:position(e.motion.x,e.motion.y);if(e.motion.xrel||e.motion.yrel)family_=Family::keyboard_mouse;break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:case SDL_EVENT_MOUSE_BUTTON_UP:
            position(e.button.x,e.button.y);
            if(e.button.button==SDL_BUTTON_LEFT)queue({Pointer::button,e.type==SDL_EVENT_MOUSE_BUTTON_DOWN?1.f:0.f});
            family_=Family::keyboard_mouse;break;
        case SDL_EVENT_MOUSE_WHEEL:queue({Pointer::wheel,0,e.wheel.y*(e.wheel.direction==SDL_MOUSEWHEEL_FLIPPED?-1.f:1.f)});family_=Family::keyboard_mouse;break;
        default:break;}
#else
        switch(e.type){
        case SDL_MOUSEMOTION:position(e.motion.x,e.motion.y);if(e.motion.xrel||e.motion.yrel)family_=Family::keyboard_mouse;break;
        case SDL_MOUSEBUTTONDOWN:case SDL_MOUSEBUTTONUP:
            position(e.button.x,e.button.y);
            if(e.button.button==SDL_BUTTON_LEFT)queue({Pointer::button,e.type==SDL_MOUSEBUTTONDOWN?1.f:0.f});
            family_=Family::keyboard_mouse;break;
        case SDL_MOUSEWHEEL:queue({Pointer::wheel,0,e.wheel.preciseY*(e.wheel.direction==SDL_MOUSEWHEEL_FLIPPED?-1.f:1.f)});family_=Family::keyboard_mouse;break;
        default:break;}
#endif
    }
public:
    void attach(void* window){close();thread_=std::this_thread::get_id();window_=static_cast<SDL_Window*>(window);routing_.reset();routing_.preferred(preferred_);focused_=true;}
    void preferred(std::optional<std::uint64_t> id){if(on_thread()){preferred_=id;routing_.preferred(id);}}
    bool active()const{return owner_!=nullptr;}
    bool open(const PsxMenuHost* host){
        if(!on_thread()||active())return false;
        mailbox_=std::make_unique<panel::Mailbox>();owner_=std::make_unique<panel::Owner>(*mailbox_);
        if(!owner_->attach(host)||mailbox_->snapshot().rows.empty()){close();return false;}
        pointer_.clear();reset_pointer_=true;overflow_=false;return true;
    }
    // May run at GL teardown with provider lock; destructor never calls host.
    void close(){owner_.reset();mailbox_.reset();pointer_.clear();page_buttons_.clear();reset_pointer_=true;overflow_=false;}
    void detach(){close();window_=nullptr;routing_.reset();}
    void tick(std::optional<Action> a={}){
        if(!active()||!on_thread())return;
        input::Delta d;d.prompts=family_;
        if(a&&focused_){d.pressed.insert(*a);d.held.insert(*a);}
        owner_->update(d,ms(),prompt());
        if(owner_->take_close_request())close();
    }
    template<class StockInput> int event(const SDL_Event& raw,bool stock_open,StockInput stock){
        if(!on_thread())return 0;
        auto e=stock_menu::sdl::translate(&raw,stock_menu::sdl::window_id(window_));
        if(e.kind==stock_menu::Kind::foreign)return 0;
        if(!stock_open&&active())close();
        if(e.kind==stock_menu::Kind::focus){focused_=e.down;pointer_.clear();reset_pointer_=true;page_buttons_.clear();}
        if(e.kind==stock_menu::Kind::removed){
            for(auto i=page_buttons_.begin();i!=page_buttons_.end();)if(i->first==e.device)i=page_buttons_.erase(i);else ++i;
        }
        const bool panel_at_entry=active();
        std::optional<Action> a;
        const bool consumed=routing_.handle(e,stock_open,[&](int v){
            if(e.kind==stock_menu::Kind::key)family_=Family::keyboard_mouse;
            else if(e.kind==stock_menu::Kind::axis||e.kind==stock_menu::Kind::button)family_=input::sdl::family(pad(e.device));
            if(v==RECOMP_RUNTIME_UI_INPUT_TOGGLE||!panel_at_entry)stock(v);
            else if(!e.repeat||v==RECOMP_RUNTIME_UI_INPUT_UP||v==RECOMP_RUNTIME_UI_INPUT_DOWN)a=action(v);
        });
        if(panel_at_entry&&active()&&focused_){
            if(e.kind==stock_menu::Kind::mouse)mouse(raw);
            if(e.kind==stock_menu::Kind::key&&e.down&&!e.repeat){
                if(e.code==SDL_SCANCODE_PAGEUP){a=Action::page_prev;family_=Family::keyboard_mouse;}
                if(e.code==SDL_SCANCODE_PAGEDOWN){a=Action::page_next;family_=Family::keyboard_mouse;}
            }
            if(e.kind==stock_menu::Kind::button){
#if defined(ENH_SDL3)
                constexpr int lb=SDL_GAMEPAD_BUTTON_LEFT_SHOULDER,rb=SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER;
#else
                constexpr int lb=SDL_CONTROLLER_BUTTON_LEFTSHOULDER,rb=SDL_CONTROLLER_BUTTON_RIGHTSHOULDER;
#endif
                auto code=std::make_pair(e.device,e.code);
                if(!e.down)page_buttons_.erase(code);
                else if((e.code==lb||e.code==rb)&&(!preferred_||*preferred_==e.device)&&
                        routing_.claim(e.device)&&page_buttons_.insert(code).second){
                    a=e.code==lb?Action::page_prev:Action::page_next;family_=input::sdl::family(pad(e.device));
                }
            }
            tick(a);
        }
        return consumed?1:0;
    }
    bool legacy(int in){if(!active()||!on_thread())return false;tick(action(in));return true;}
    void before_frame(ImGuiIO& io){
        if(reset_pointer_){
            io.AddMousePosEvent(-FLT_MAX,-FLT_MAX);io.AddMouseButtonEvent(0,false);reset_pointer_=false;
        }
        io.MouseDrawCursor=active()&&focused_;
        if(!active()){io.AddMousePosEvent(-FLT_MAX,-FLT_MAX);pointer_.clear();return;}
        if(!focused_){pointer_.clear();return;}
        for(auto p:pointer_){
            switch(p.kind){
            case Pointer::pos:io.AddMousePosEvent(p.x*io.DisplaySize.x,p.y*io.DisplaySize.y);break;
            case Pointer::button:io.AddMouseButtonEvent(0,p.x!=0);break;
            case Pointer::wheel:io.AddMouseWheelEvent(p.x,p.y);break;
            case Pointer::focus:break;}
        }
        pointer_.clear();overflow_=false;
    }
    // Only during existing stock context's NewFrame/Render interval.
    bool draw(){
        if(!active())return false;
        const auto size=ImGui::GetIO().DisplaySize;
        const ImVec2 margin{std::min(24.f,size.x*.04f),std::min(24.f,size.y*.04f)};
        ImGui::SetNextWindowPos(margin);
        ImGui::SetNextWindowSize(ImVec2(size.x-2*margin.x,size.y-2*margin.y));
        if(ImGui::Begin("Settings",nullptr,ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoResize|
                ImGuiWindowFlags_NoCollapse|ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoNavInputs|
                ImGuiWindowFlags_NoScrollbar|ImGuiWindowFlags_NoScrollWithMouse))panel::draw(*mailbox_);
        ImGui::End();return true;
    }
    const panel::Mailbox* mailbox()const{return mailbox_.get();}
};
inline Bridge& bridge(){static Bridge b;return b;}
}
