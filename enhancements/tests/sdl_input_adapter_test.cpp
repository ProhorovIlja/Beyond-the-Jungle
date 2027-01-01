#include "../sdl_input_adapter.hpp"
#include <SDL.h>
#include <iostream>
using namespace enh::input;
namespace is=enh::input::sdl;
#define CHECK(x) do{++checks;if(!(x)){std::cerr<<#x<<" line "<<__LINE__<<": "<<SDL_GetError()<<'\n';return 1;}}while(0)
int main(){
 unsigned checks=0;SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS,"1");
 CHECK(SDL_Init(SDL_INIT_GAMECONTROLLER)==0);
 struct Guard{~Guard(){SDL_Quit();}} guard;
 int index=SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER,6,SDL_CONTROLLER_BUTTON_MAX,0);
 CHECK(index>=0);CHECK(SDL_IsGameController(index));
 auto* controller=SDL_GameControllerOpen(index);CHECK(controller);
 auto* joystick=SDL_GameControllerGetJoystick(controller);CHECK(joystick);
 auto set_button=[&](SDL_GameControllerButton b,bool value){return SDL_JoystickSetVirtualButton(joystick,b,value?1:0)==0;};
 auto set_axis=[&](SDL_GameControllerAxis a,Sint16 value){return SDL_JoystickSetVirtualAxis(joystick,a,value)==0;};
 auto update=[](){SDL_GameControllerUpdate();};
 is::Adapter adapter;is::Context context{true,true,false,0};
 CHECK(is::identity(controller));CHECK(is::family(controller)==Family::generic);
 CHECK(adapter.sample(controller,context).pressed.empty());
 CHECK(set_button(SDL_CONTROLLER_BUTTON_A,true));update();
 auto d=adapter.sample(controller,context);CHECK(d.pressed.count(Action::accept)&&d.prompts==Family::generic);
 CHECK(adapter.sample(controller,context).pressed.empty());
 CHECK(set_button(SDL_CONTROLLER_BUTTON_A,false));update();CHECK(adapter.sample(controller,context).released.count(Action::accept));
 CHECK(set_button(SDL_CONTROLLER_BUTTON_DPAD_UP,true));update();CHECK(adapter.sample(controller,context).pressed.count(Action::up));
 CHECK(set_axis(SDL_CONTROLLER_AXIS_LEFTY,-32768));update();CHECK(adapter.sample(controller,context).pressed.empty());
 CHECK(set_button(SDL_CONTROLLER_BUTTON_DPAD_UP,false));update();CHECK(adapter.sample(controller,context).held.count(Action::up));
 CHECK(set_axis(SDL_CONTROLLER_AXIS_LEFTY,0));update();CHECK(adapter.sample(controller,context).released.count(Action::up));
 CHECK(set_axis(SDL_CONTROLLER_AXIS_LEFTX,32767));update();CHECK(adapter.sample(controller,context).pressed.count(Action::right));
 context.focused=false;CHECK(adapter.sample(controller,context).released.count(Action::right));
 context.focused=true;CHECK(adapter.sample(controller,context).pressed.empty());CHECK(adapter.sample(controller,context).held.empty());
 CHECK(set_axis(SDL_CONTROLLER_AXIS_LEFTX,0));update();CHECK(adapter.sample(controller,context).held.empty());
 CHECK(set_axis(SDL_CONTROLLER_AXIS_LEFTX,-32768));update();CHECK(adapter.sample(controller,context).pressed.count(Action::left));
 CHECK(!adapter.calibrate({1,.2,.6,.4,.6,.4}));CHECK(adapter.calibrate({.3,.3,.7,.5,.7,.5}));
 CHECK(adapter.sample(controller,context).released.count(Action::left));CHECK(adapter.sample(controller,context).held.empty());
 CHECK(set_axis(SDL_CONTROLLER_AXIS_LEFTX,0));update();adapter.sample(controller,context);
 auto binds=adapter.profile().bindings();binds[Action::favorites].push_back(pad(Button::rt));CHECK(adapter.replace_profile(binds));adapter.sample(controller,context);
 // Virtual SDL joystick trigger axes range from -32768 (released) to +32767.
 CHECK(set_axis(SDL_CONTROLLER_AXIS_TRIGGERRIGHT,-32768));update();adapter.sample(controller,context);
 CHECK(set_axis(SDL_CONTROLLER_AXIS_TRIGGERRIGHT,32767));update();CHECK(adapter.sample(controller,context).pressed.count(Action::favorites));
 CHECK(is::prompt(pad(Button::south),Family::xbox,controller)=="South");
 CHECK(SDL_JoystickDetachVirtual(index)==0);update();CHECK(!is::identity(controller));CHECK(adapter.sample(controller,context).released.count(Action::favorites));
 CHECK(adapter.sample(nullptr,{true,true,true,0}).prompts==Family::keyboard_mouse);
 CHECK(!is::keyboard_label(SDL_SCANCODE_A).empty());CHECK(is::keyboard_label(0).empty());
 SDL_GameControllerClose(controller);
 std::cout<<"SDL_INPUT_ADAPTER_PASS checks="<<checks<<'\n';
}
