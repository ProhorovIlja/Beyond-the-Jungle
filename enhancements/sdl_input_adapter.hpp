#pragma once
#include "input_router.hpp"
#if defined(ENH_SDL3)
#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_mouse.h>
#else
#include <SDL_gamecontroller.h>
#include <SDL_keyboard.h>
#include <SDL_mouse.h>
#include <SDL_version.h>
#if !SDL_VERSION_ATLEAST(2,26,0)
#error "SDL 2.26+ required for this input adapter"
#endif
#endif

namespace enh::input::sdl {
#if defined(ENH_SDL3)
using Pad=SDL_Gamepad;
using NativeButton=SDL_GamepadButton;
using NativeAxis=SDL_GamepadAxis;
inline constexpr std::array<NativeButton,14> buttons={
 SDL_GAMEPAD_BUTTON_SOUTH,SDL_GAMEPAD_BUTTON_EAST,SDL_GAMEPAD_BUTTON_WEST,SDL_GAMEPAD_BUTTON_NORTH,
 SDL_GAMEPAD_BUTTON_DPAD_UP,SDL_GAMEPAD_BUTTON_DPAD_DOWN,SDL_GAMEPAD_BUTTON_DPAD_LEFT,SDL_GAMEPAD_BUTTON_DPAD_RIGHT,
 SDL_GAMEPAD_BUTTON_LEFT_SHOULDER,SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER,SDL_GAMEPAD_BUTTON_LEFT_STICK,SDL_GAMEPAD_BUTTON_RIGHT_STICK,
 SDL_GAMEPAD_BUTTON_BACK,SDL_GAMEPAD_BUTTON_START};
inline constexpr std::array<NativeAxis,6> axes={SDL_GAMEPAD_AXIS_LEFTX,SDL_GAMEPAD_AXIS_LEFTY,SDL_GAMEPAD_AXIS_RIGHTX,SDL_GAMEPAD_AXIS_RIGHTY,SDL_GAMEPAD_AXIS_LEFT_TRIGGER,SDL_GAMEPAD_AXIS_RIGHT_TRIGGER};
inline bool attached(Pad* p){return p&&SDL_GamepadConnected(p);}
inline std::optional<std::uint64_t> identity(Pad* p){if(!attached(p))return {};auto id=SDL_GetGamepadID(p);return id?std::optional<std::uint64_t>(id):std::nullopt;}
inline bool button(Pad* p,NativeButton b){return SDL_GetGamepadButton(p,b);}
inline std::int16_t axis(Pad* p,NativeAxis a){return SDL_GetGamepadAxis(p,a);}
inline Family family(Pad* p){
    if(!attached(p))return Family::generic;
    switch(SDL_GetGamepadType(p)){
        case SDL_GAMEPAD_TYPE_XBOX360:case SDL_GAMEPAD_TYPE_XBOXONE:return Family::xbox;
        case SDL_GAMEPAD_TYPE_PS3:case SDL_GAMEPAD_TYPE_PS4:case SDL_GAMEPAD_TYPE_PS5:return Family::playstation;
        case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO:case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT:
        case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT:case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR:return Family::nintendo;
        default:return Family::generic;
    }
}
inline std::string face_label(Pad* p,NativeButton b){
    switch(SDL_GetGamepadButtonLabel(p,b)){
        case SDL_GAMEPAD_BUTTON_LABEL_A:return "A";case SDL_GAMEPAD_BUTTON_LABEL_B:return "B";
        case SDL_GAMEPAD_BUTTON_LABEL_X:return "X";case SDL_GAMEPAD_BUTTON_LABEL_Y:return "Y";
        case SDL_GAMEPAD_BUTTON_LABEL_CROSS:return "Cross";case SDL_GAMEPAD_BUTTON_LABEL_CIRCLE:return "Circle";
        case SDL_GAMEPAD_BUTTON_LABEL_SQUARE:return "Square";case SDL_GAMEPAD_BUTTON_LABEL_TRIANGLE:return "Triangle";
        default:return {};
    }
}
inline SDL_Keycode keycode(SDL_Scancode s){return SDL_GetKeyFromScancode(s,SDL_KMOD_NONE,false);}
inline auto mouse_mask_for(unsigned n){return SDL_BUTTON_MASK(n);}
#else
using Pad=SDL_GameController;
using NativeButton=SDL_GameControllerButton;
using NativeAxis=SDL_GameControllerAxis;
inline constexpr std::array<NativeButton,14> buttons={
 SDL_CONTROLLER_BUTTON_A,SDL_CONTROLLER_BUTTON_B,SDL_CONTROLLER_BUTTON_X,SDL_CONTROLLER_BUTTON_Y,
 SDL_CONTROLLER_BUTTON_DPAD_UP,SDL_CONTROLLER_BUTTON_DPAD_DOWN,SDL_CONTROLLER_BUTTON_DPAD_LEFT,SDL_CONTROLLER_BUTTON_DPAD_RIGHT,
 SDL_CONTROLLER_BUTTON_LEFTSHOULDER,SDL_CONTROLLER_BUTTON_RIGHTSHOULDER,SDL_CONTROLLER_BUTTON_LEFTSTICK,SDL_CONTROLLER_BUTTON_RIGHTSTICK,
 SDL_CONTROLLER_BUTTON_BACK,SDL_CONTROLLER_BUTTON_START};
inline constexpr std::array<NativeAxis,6> axes={SDL_CONTROLLER_AXIS_LEFTX,SDL_CONTROLLER_AXIS_LEFTY,SDL_CONTROLLER_AXIS_RIGHTX,SDL_CONTROLLER_AXIS_RIGHTY,SDL_CONTROLLER_AXIS_TRIGGERLEFT,SDL_CONTROLLER_AXIS_TRIGGERRIGHT};
inline bool attached(Pad* p){return p&&SDL_GameControllerGetAttached(p)==SDL_TRUE;}
inline std::optional<std::uint64_t> identity(Pad* p){if(!attached(p))return {};auto* j=SDL_GameControllerGetJoystick(p);if(!j)return {};auto id=SDL_JoystickInstanceID(j);return id>=0?std::optional<std::uint64_t>(id):std::nullopt;}
inline bool button(Pad* p,NativeButton b){return SDL_GameControllerGetButton(p,b)!=0;}
inline std::int16_t axis(Pad* p,NativeAxis a){return SDL_GameControllerGetAxis(p,a);}
inline Family family(Pad* p){
    if(!attached(p))return Family::generic;
    switch(SDL_GameControllerGetType(p)){
        case SDL_CONTROLLER_TYPE_XBOX360:case SDL_CONTROLLER_TYPE_XBOXONE:return Family::xbox;
        case SDL_CONTROLLER_TYPE_PS3:case SDL_CONTROLLER_TYPE_PS4:case SDL_CONTROLLER_TYPE_PS5:return Family::playstation;
        case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_PRO:case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_LEFT:
        case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT:case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_PAIR:return Family::nintendo;
        default:return Family::generic;
    }
}
inline std::string face_label(Pad*,NativeButton){return {};} // no per-button label API in SDL2
inline SDL_Keycode keycode(SDL_Scancode s){return SDL_GetKeyFromScancode(s);}
inline auto mouse_mask_for(unsigned n){return SDL_BUTTON(n);}
#endif
inline constexpr std::array<Button,14> controls={Button::south,Button::east,Button::west,Button::north,Button::up,Button::down,Button::left,Button::right,Button::lb,Button::rb,Button::ls,Button::rs,Button::back,Button::start};
inline std::string keyboard_label(unsigned code){
    if(!valid(key(code)))return {};
    const auto sc=static_cast<SDL_Scancode>(code);const char* n=SDL_GetKeyName(keycode(sc));
    if(n&&*n)return n;
    n=SDL_GetScancodeName(sc);return n?n:"";
}
inline std::string prompt(Control c,Family f,Pad* selected){
    if(c.kind==Kind::key)return input::label(c,f,keyboard_label);
    if(is_pad(c)&&attached(selected)){
        if(c.kind==Kind::pad_button&&c.code<4){
            auto n=face_label(selected,buttons[c.code]);if(!n.empty())return n;
        }
        f=family(selected);
    }else if(is_pad(c))f=Family::generic;
    return input::label(c,f,keyboard_label);
}
struct Calibration {
    double left_deadzone=.20,right_deadzone=.20,enter=.60,exit=.40,trigger_enter=.60,trigger_exit=.40;
    bool valid()const{
        auto dz=[](double x){return std::isfinite(x)&&x>=0&&x<=.8;};
        auto latch=[](double a,double b){return std::isfinite(a)&&std::isfinite(b)&&b>=0&&a>b&&a<=1;};
        return dz(left_deadzone)&&dz(right_deadzone)&&latch(enter,exit)&&latch(trigger_enter,trigger_exit);
    }
};
struct Context {
    bool menu_active=false,focused=false,desktop_allowed=false;
    unsigned mouse_motion=0; // owner supplies delta only for this window
};
class Adapter {
    Router router_;
    Calibration calibration_;
    std::array<AxisLatch,6> latches_{};
    std::optional<std::uint64_t> selected_;
    bool desktop_=false;
    void reset_axes(){for(auto& x:latches_)x.reset();}
public:
    const Profile& profile()const{return router_.profile();}
    bool replace_profile(Bindings b){return router_.replace_profile(std::move(b));}
    bool calibrate(Calibration c){if(!c.valid())return false;calibration_=c;reset_axes();router_.resync();return true;}
    void resync(){reset_axes();router_.resync();}
    // Owner-thread only, after runtime event pump. Borrowed current handle;
    // never open/close devices, pump events, modify guest pads or consume SDL
    // events. Caller guarantees handle lifetime and UI capture ownership.
    Delta sample(Pad* p,Context c){
        Frame frame;frame.focused=c.menu_active&&c.focused;
        if(!frame.focused){reset_axes();selected_.reset();desktop_=false;return router_.update(frame);}
        auto id=identity(p);
        if(id!=selected_||desktop_!=c.desktop_allowed){resync();selected_=id;desktop_=c.desktop_allowed;}
        if(c.desktop_allowed){
            int count=0;const auto* keys=SDL_GetKeyboardState(&count);
            if(keys)for(int n=1;n<std::min(count,512);++n)if(keys[n])frame.down.insert(key(static_cast<unsigned>(n)));
            const auto mouse_mask=SDL_GetMouseState(nullptr,nullptr);
            for(unsigned n=1;n<=5;++n)if(mouse_mask&mouse_mask_for(n))frame.down.insert(mouse(n));
            frame.mouse_motion=c.mouse_motion;
        }
        if(id){
            frame.pad_family=family(p);
            for(std::size_t n=0;n<buttons.size();++n)if(button(p,buttons[n]))frame.down.insert(pad(controls[n]));
            const auto l=radial(axis(p,axes[0]),axis(p,axes[1]),calibration_.left_deadzone);
            const auto r=radial(axis(p,axes[2]),axis(p,axes[3]),calibration_.right_deadzone);
            const std::array<double,4> values={l.x,l.y,r.x,r.y};
            for(unsigned n=0;n<4;++n){
                const int d=latches_[n].update(values[n],calibration_.enter,calibration_.exit);
                if(d)frame.down.insert(input::axis(static_cast<Axis>(2*n+(d>0?1:0))));
            }
            for(unsigned n=0;n<2;++n){
                const double t=std::max(0.,normalized(axis(p,axes[4+n])));
                if(latches_[4+n].update(t,calibration_.trigger_enter,calibration_.trigger_exit)>0)
                    frame.down.insert(pad(n?Button::rt:Button::lt));
            }
        }
        auto delta=router_.update(frame);
        if(!id&&c.desktop_allowed)delta.prompts=Family::keyboard_mouse;
        return delta;
    }
};
}
