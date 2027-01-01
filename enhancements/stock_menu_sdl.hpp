#pragma once
#include "stock_menu_input.hpp"
#if defined(ENH_SDL3)
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_video.h>
#else
#include <SDL_events.h>
#include <SDL_gamecontroller.h>
#include <SDL_video.h>
#endif

namespace enh::stock_menu::sdl {
inline unsigned window_id(void* window){return window?SDL_GetWindowID(static_cast<SDL_Window*>(window)):0;}
inline Key key(int code,bool ctrl){
#if defined(ENH_SDL3)
    if(code==SDLK_F10||(ctrl&&code==SDLK_L))return Key::toggle;
#else
    if(code==SDLK_F10||(ctrl&&code==SDLK_l))return Key::toggle;
#endif
    switch(code){
        case SDLK_UP:return Key::up;case SDLK_DOWN:return Key::down;
        case SDLK_LEFT:return Key::left;case SDLK_RIGHT:return Key::right;
        case SDLK_RETURN:case SDLK_KP_ENTER:case SDLK_SPACE:return Key::accept;
        case SDLK_ESCAPE:case SDLK_BACKSPACE:return Key::back;default:return Key::other;
    }
}
inline Button button(unsigned b){
#if defined(ENH_SDL3)
    switch(b){case SDL_GAMEPAD_BUTTON_BACK:return Button::chord_back;case SDL_GAMEPAD_BUTTON_LEFT_STICK:return Button::chord_stick;
    case SDL_GAMEPAD_BUTTON_DPAD_UP:return Button::up;case SDL_GAMEPAD_BUTTON_DPAD_DOWN:return Button::down;
    case SDL_GAMEPAD_BUTTON_DPAD_LEFT:return Button::left;case SDL_GAMEPAD_BUTTON_DPAD_RIGHT:return Button::right;
    case SDL_GAMEPAD_BUTTON_SOUTH:return Button::accept;case SDL_GAMEPAD_BUTTON_EAST:return Button::back;default:return Button::other;}
#else
    switch(b){case SDL_CONTROLLER_BUTTON_BACK:return Button::chord_back;case SDL_CONTROLLER_BUTTON_LEFTSTICK:return Button::chord_stick;
    case SDL_CONTROLLER_BUTTON_DPAD_UP:return Button::up;case SDL_CONTROLLER_BUTTON_DPAD_DOWN:return Button::down;
    case SDL_CONTROLLER_BUTTON_DPAD_LEFT:return Button::left;case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:return Button::right;
    case SDL_CONTROLLER_BUTTON_A:return Button::accept;case SDL_CONTROLLER_BUTTON_B:return Button::back;default:return Button::other;}
#endif
}
inline Event translate(const void* ptr,unsigned window){
    if(!ptr)return {};
    const auto& s=*static_cast<const SDL_Event*>(ptr);Event e;
    auto foreign=[&](unsigned id){return window&&id!=window;};
#if defined(ENH_SDL3)
    switch(s.type){
        case SDL_EVENT_KEY_DOWN:case SDL_EVENT_KEY_UP:
            if(foreign(s.key.windowID))return {Kind::foreign};
            e.kind=Kind::key;e.code=s.key.scancode;e.down=s.type==SDL_EVENT_KEY_DOWN;e.repeat=s.key.repeat;
            e.key=key(s.key.key,(s.key.mod&SDL_KMOD_CTRL)!=0);return e;
        case SDL_EVENT_GAMEPAD_BUTTON_DOWN:case SDL_EVENT_GAMEPAD_BUTTON_UP:
            e.kind=Kind::button;e.device=s.gbutton.which;e.code=s.gbutton.button;e.down=s.type==SDL_EVENT_GAMEPAD_BUTTON_DOWN;e.button=button(s.gbutton.button);return e;
        case SDL_EVENT_GAMEPAD_AXIS_MOTION:
            e.kind=Kind::axis;e.device=s.gaxis.which;e.axis=s.gaxis.axis;e.value=s.gaxis.value;return e;
        case SDL_EVENT_GAMEPAD_REMOVED:e.kind=Kind::removed;e.device=s.gdevice.which;return e;
        case SDL_EVENT_WINDOW_FOCUS_GAINED:case SDL_EVENT_WINDOW_FOCUS_LOST:
            if(foreign(s.window.windowID))return {Kind::foreign};
            e.kind=Kind::focus;e.down=s.type==SDL_EVENT_WINDOW_FOCUS_GAINED;return e;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:case SDL_EVENT_MOUSE_BUTTON_UP:if(foreign(s.button.windowID))return {Kind::foreign};return {Kind::mouse};
        case SDL_EVENT_MOUSE_MOTION:if(foreign(s.motion.windowID))return {Kind::foreign};return {Kind::mouse};
        case SDL_EVENT_MOUSE_WHEEL:if(foreign(s.wheel.windowID))return {Kind::foreign};return {Kind::mouse};
        case SDL_EVENT_TEXT_INPUT:if(foreign(s.text.windowID))return {Kind::foreign};return {Kind::mouse};
        case SDL_EVENT_JOYSTICK_AXIS_MOTION:case SDL_EVENT_JOYSTICK_HAT_MOTION:
        case SDL_EVENT_JOYSTICK_BUTTON_DOWN:case SDL_EVENT_JOYSTICK_BUTTON_UP:return {Kind::mouse};
        default:return {};
    }
#else
    switch(s.type){
        case SDL_KEYDOWN:case SDL_KEYUP:
            if(foreign(s.key.windowID))return {Kind::foreign};
            e.kind=Kind::key;e.code=s.key.keysym.scancode;e.down=s.type==SDL_KEYDOWN;e.repeat=s.key.repeat;
            e.key=key(s.key.keysym.sym,(s.key.keysym.mod&KMOD_CTRL)!=0);return e;
        case SDL_CONTROLLERBUTTONDOWN:case SDL_CONTROLLERBUTTONUP:
            if(s.cbutton.which<0)return {Kind::foreign};
            e.kind=Kind::button;e.device=static_cast<unsigned>(s.cbutton.which);e.code=s.cbutton.button;
            e.down=s.type==SDL_CONTROLLERBUTTONDOWN;e.button=button(s.cbutton.button);return e;
        case SDL_CONTROLLERAXISMOTION:
            if(s.caxis.which<0)return {Kind::foreign};
            e.kind=Kind::axis;e.device=static_cast<unsigned>(s.caxis.which);e.axis=s.caxis.axis;e.value=s.caxis.value;return e;
        case SDL_CONTROLLERDEVICEREMOVED:
            if(s.cdevice.which<0)return {Kind::foreign};
            e.kind=Kind::removed;e.device=static_cast<unsigned>(s.cdevice.which);return e;
        case SDL_WINDOWEVENT:
            if(foreign(s.window.windowID))return {Kind::foreign};
            if(s.window.event==SDL_WINDOWEVENT_FOCUS_GAINED||s.window.event==SDL_WINDOWEVENT_FOCUS_LOST){
                e.kind=Kind::focus;e.down=s.window.event==SDL_WINDOWEVENT_FOCUS_GAINED;return e;}
            return {};
        case SDL_MOUSEBUTTONDOWN:case SDL_MOUSEBUTTONUP:if(foreign(s.button.windowID))return {Kind::foreign};return {Kind::mouse};
        case SDL_MOUSEMOTION:if(foreign(s.motion.windowID))return {Kind::foreign};return {Kind::mouse};
        case SDL_MOUSEWHEEL:if(foreign(s.wheel.windowID))return {Kind::foreign};return {Kind::mouse};
        case SDL_TEXTINPUT:if(foreign(s.text.windowID))return {Kind::foreign};return {Kind::mouse};
        case SDL_JOYAXISMOTION:case SDL_JOYHATMOTION:case SDL_JOYBALLMOTION:
        case SDL_JOYBUTTONDOWN:case SDL_JOYBUTTONUP:return {Kind::mouse};
        default:return {};
    }
#endif
}
}
