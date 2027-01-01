#include "stock_menu_sdl.hpp"
#include <SDL.h>
#include <iostream>
#include <vector>
using namespace enh::stock_menu;
static bool open=false;
static int attach_calls=0, detach_calls=0, draw_calls=0, delegate_calls=0;
static std::vector<int> actions;
static int attach(void*,void*,void*,const PsxMenuHost*){++attach_calls;return 1;}
static int event(void*,const void*){++delegate_calls;return 0;}
static int is_open(void*){return open;}
static void set_open(void*,int v){open=v!=0;}
static void draw(void*,int,int){++draw_calls;}
static void detach(void*){++detach_calls;open=false;}
static PsxMenuProvider provider={PSX_MENU_ABI_VERSION,"stock",nullptr,attach,event,is_open,set_open,draw,detach};
extern "C" const PsxMenuProvider* recomp_ui_psx_menu_provider(){return &provider;}
extern "C" void recomp_ui_psx_menu_input(int a){actions.push_back(a);if(a==RECOMP_RUNTIME_UI_INPUT_TOGGLE||a==RECOMP_RUNTIME_UI_INPUT_BACK)open=!open;}
static unsigned win(void*){return 7;}
static SDL_Event key(SDL_Keycode k,SDL_Scancode sc,bool down=true,bool repeat=false,unsigned window=7){
    SDL_Event e{};e.type=down?SDL_KEYDOWN:SDL_KEYUP;e.key.windowID=window;e.key.keysym.sym=k;e.key.keysym.scancode=sc;e.key.repeat=repeat;return e;
}
static SDL_Event button(unsigned b,int id,bool down=true){
    SDL_Event e{};e.type=down?SDL_CONTROLLERBUTTONDOWN:SDL_CONTROLLERBUTTONUP;e.cbutton.button=b;e.cbutton.which=id;return e;
}
static SDL_Event axis(unsigned a,int id,int v){SDL_Event e{};e.type=SDL_CONTROLLERAXISMOTION;e.caxis.axis=a;e.caxis.which=id;e.caxis.value=v;return e;}
static SDL_Event focus(bool v){SDL_Event e{};e.type=SDL_WINDOWEVENT;e.window.windowID=7;e.window.event=v?SDL_WINDOWEVENT_FOCUS_GAINED:SDL_WINDOWEVENT_FOCUS_LOST;return e;}
#define C(x) do{++checks;if(!(x)){std::cerr<<"line "<<__LINE__<<": " #x "\n";return 1;}}while(0)
int main(){
    unsigned checks=0;Provider wrapper(sdl::translate,win);
    PsxMenuProvider custom=provider;custom.name="custom";C(psx_menu_set_provider(&custom));C(!wrapper.install());C(psx_menu_provider()==&custom);
    C(psx_menu_set_provider(nullptr));C(wrapper.install());C(wrapper.install());const auto* p=psx_menu_provider();C(p==wrapper.callbacks());
    PsxMenuHost host{};host.abi_version=PSX_MENU_ABI_VERSION;
    C(!p->attach(p->ctx,nullptr,nullptr,nullptr));C(p->attach(p->ctx,nullptr,nullptr,&host));C(attach_calls==1);C(!wrapper.restore());
    auto send=[&](SDL_Event e){return p->event(p->ctx,&e);};
    C(!send(key(SDLK_F10,SDL_SCANCODE_F10,true,false,8)));C(!open&&actions.empty());C(delegate_calls==0);
    C(send(key(SDLK_F10,SDL_SCANCODE_F10)));C(open&&actions.back()==RECOMP_RUNTIME_UI_INPUT_TOGGLE);
    auto n=actions.size();C(send(key(SDLK_F10,SDL_SCANCODE_F10,true,true)));C(actions.size()==n&&open);
    C(send(key(SDLK_F10,SDL_SCANCODE_F10,false)));
    C(send(key(SDLK_RETURN,SDL_SCANCODE_RETURN)));C(actions.back()==RECOMP_RUNTIME_UI_INPUT_ACCEPT);
    n=actions.size();C(send(key(SDLK_RETURN,SDL_SCANCODE_RETURN,true,true)));C(actions.size()==n);
    C(send(key(SDLK_RETURN,SDL_SCANCODE_RETURN,false)));
    C(send(key(SDLK_DOWN,SDL_SCANCODE_DOWN)));n=actions.size();C(send(key(SDLK_DOWN,SDL_SCANCODE_DOWN,true,true)));C(actions.size()==n+1);
    C(send(key(SDLK_DOWN,SDL_SCANCODE_DOWN,false)));
    C(send(axis(SDL_CONTROLLER_AXIS_LEFTX,1,1000)));n=actions.size();C(send(axis(SDL_CONTROLLER_AXIS_LEFTX,1,28000)));C(actions.size()==n+1&&actions.back()==RECOMP_RUNTIME_UI_INPUT_RIGHT);
    n=actions.size();C(send(axis(SDL_CONTROLLER_AXIS_LEFTX,1,26000)));C(actions.size()==n);
    C(send(axis(SDL_CONTROLLER_AXIS_LEFTY,2,-30000)));C(actions.size()==n); // wrong device
    C(send(axis(SDL_CONTROLLER_AXIS_LEFTX,1,0)));C(send(axis(SDL_CONTROLLER_AXIS_LEFTY,1,-30000)));C(actions.back()==RECOMP_RUNTIME_UI_INPUT_UP);
    n=actions.size();C(send(button(SDL_CONTROLLER_BUTTON_A,2)));C(actions.size()==n);
    C(send(button(SDL_CONTROLLER_BUTTON_A,1)));C(actions.back()==RECOMP_RUNTIME_UI_INPUT_ACCEPT);
    n=actions.size();C(send(button(SDL_CONTROLLER_BUTTON_A,1)));C(actions.size()==n);C(send(button(SDL_CONTROLLER_BUTTON_A,1,false)));
    C(send(key(SDLK_ESCAPE,SDL_SCANCODE_ESCAPE)));C(!open);C(send(key(SDLK_ESCAPE,SDL_SCANCODE_ESCAPE,false)));
    C(!send(button(SDL_CONTROLLER_BUTTON_BACK,2)));C(!send(button(SDL_CONTROLLER_BUTTON_LEFTSTICK,3)));C(!open);
    C(send(button(SDL_CONTROLLER_BUTTON_LEFTSTICK,2)));C(open);C(send(button(SDL_CONTROLLER_BUTTON_LEFTSTICK,2,false)));C(send(button(SDL_CONTROLLER_BUTTON_BACK,2,false)));
    n=actions.size();C(send(button(SDL_CONTROLLER_BUTTON_DPAD_DOWN,1)));C(actions.size()==n);
    C(send(button(SDL_CONTROLLER_BUTTON_DPAD_DOWN,2)));C(actions.back()==RECOMP_RUNTIME_UI_INPUT_DOWN);
    SDL_Event r{};r.type=SDL_CONTROLLERDEVICEREMOVED;r.cdevice.which=2;C(!send(r));C(delegate_calls==1);
    C(send(button(SDL_CONTROLLER_BUTTON_DPAD_UP,4)));C(actions.back()==RECOMP_RUNTIME_UI_INPUT_UP);
    C(!send(focus(false)));n=actions.size();C(send(button(SDL_CONTROLLER_BUTTON_A,4)));C(actions.size()==n);
    C(!send(focus(true)));C(send(button(SDL_CONTROLLER_BUTTON_A,4,false)));C(send(button(SDL_CONTROLLER_BUTTON_A,4)));C(actions.back()==RECOMP_RUNTIME_UI_INPUT_ACCEPT);
    p->draw(p->ctx,1280,720);C(draw_calls==1);p->set_open(p->ctx,0);C(!open);
    // Closed-menu held axis must return to neutral after reopen.
    C(!send(axis(SDL_CONTROLLER_AXIS_LEFTX,5,32000)));C(send(key(SDLK_F10,SDL_SCANCODE_F10)));C(open);
    n=actions.size();C(send(axis(SDL_CONTROLLER_AXIS_LEFTX,5,31000)));C(actions.size()==n);
    C(send(axis(SDL_CONTROLLER_AXIS_LEFTX,5,0)));C(send(axis(SDL_CONTROLLER_AXIS_LEFTX,5,32000)));C(actions.size()==n+1);
    SDL_Event mouse{};mouse.type=SDL_MOUSEBUTTONDOWN;mouse.button.windowID=7;C(send(mouse));C(actions.size()==n+1);
    p->detach(p->ctx);C(detach_calls==1);C(wrapper.restore());C(psx_menu_provider()==nullptr);
    C(psx_menu_set_provider(&provider));C(wrapper.install());C(wrapper.restore());C(psx_menu_provider()==&provider);
    // Real SDL2 virtual controller event queue, using the same installed
    // callbacks and real SDK registry. No physical device or game is needed.
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS,"1");
    C(SDL_Init(SDL_INIT_GAMECONTROLLER)==0);
    int idx=SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER,6,SDL_CONTROLLER_BUTTON_MAX,0);
    C(idx>=0);auto* pad=SDL_GameControllerOpen(idx);C(pad);auto* joy=SDL_GameControllerGetJoystick(pad);C(joy);
    C(wrapper.install());p=psx_menu_provider();C(p->attach(p->ctx,nullptr,nullptr,&host));
    SDL_Event queued{};while(SDL_PollEvent(&queued)){}
    p->set_open(p->ctx,1);n=actions.size();
    C(SDL_JoystickSetVirtualAxis(joy,SDL_CONTROLLER_AXIS_LEFTX,30000)==0);
    SDL_GameControllerUpdate();while(SDL_PollEvent(&queued))p->event(p->ctx,&queued);
    C(actions.size()==n+1&&actions.back()==RECOMP_RUNTIME_UI_INPUT_RIGHT);
    C(SDL_JoystickSetVirtualAxis(joy,SDL_CONTROLLER_AXIS_LEFTX,0)==0);
    SDL_GameControllerUpdate();while(SDL_PollEvent(&queued))p->event(p->ctx,&queued);
    C(SDL_JoystickSetVirtualButton(joy,SDL_CONTROLLER_BUTTON_DPAD_UP,1)==0);
    SDL_GameControllerUpdate();while(SDL_PollEvent(&queued))p->event(p->ctx,&queued);
    C(actions.back()==RECOMP_RUNTIME_UI_INPUT_UP);
    p->detach(p->ctx);C(wrapper.restore());SDL_GameControllerClose(pad);C(SDL_JoystickDetachVirtual(idx)==0);SDL_Quit();
    std::cout<<"STOCK_MENU_INPUT_PASS checks="<<checks<<"\n";
}
