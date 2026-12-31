#include "../input_profile_codec.hpp"
#include <iostream>
using namespace enh::input;
#define CHECK(x) do {++checks;if(!(x)){std::cerr<<"failed "<<__LINE__<<": "<<#x<<'\n';return 1;}}while(0)
int main(){
    unsigned checks=0;Profile p;
    CHECK(p.controls(Action::up,Family::xbox).size()==2);
    CHECK(p.controls(Action::up,Family::keyboard_mouse).size()==2);
    CHECK(!p.rebind(Action::accept,{key(41),pad(Button::south)}));
    CHECK(!p.rebind(Action::back,{key(41)}));
    CHECK(!p.rebind(Action::up,{}));
    CHECK(!p.rebind(Action::up,{key(512),pad(Button::up)}));
    CHECK(!p.rebind(static_cast<Action>(99),{}));
    CHECK(p.rebind(Action::accept,{key(44),mouse(1),pad(Button::south)}));
    CHECK(label(p.controls(Action::accept,Family::keyboard_mouse)[0],Family::keyboard_mouse,[](unsigned c){return c==44?"Space":"";})=="Space");
    CHECK(label(mouse(1),Family::keyboard_mouse)=="Mouse 1");
    CHECK(label(pad(Button::south),Family::xbox)=="A");
    CHECK(label(pad(Button::south),Family::playstation)=="Cross");
    CHECK(label(pad(Button::south),Family::nintendo)=="B");
    CHECK(label(pad(Button::east),Family::nintendo)=="A");
    CHECK(label(pad(Button::west),Family::playstation)=="Square");
    CHECK(label(pad(Button::south),Family::generic)=="South");
    CHECK(label(axis(Axis::right_y_pos),Family::generic)=="RS Down");
    CHECK(label(key(44),Family::keyboard_mouse)=="Key 44");
    CHECK(label(key(0),Family::keyboard_mouse).empty());
    auto bytes=encode(p);auto restored=decode(bytes);CHECK(restored&&encode(*restored)==bytes);
    for(std::size_t n=0;n<bytes.size();++n){ProfileBytes trunc(bytes.begin(),bytes.begin()+n);CHECK(!decode(trunc));}
    auto bad=bytes;bad[3]=2;CHECK(!decode(bad));bad=bytes;bad[5]=99;CHECK(!decode(bad));
    bad=bytes;bad[6]=99;CHECK(!decode(bad));bad=bytes;bad[4]++;CHECK(!decode(bad));
    bad=bytes;bad.insert(bad.end(),bytes.begin()+5,bytes.begin()+9);bad[4]++;CHECK(!decode(bad));
    CHECK(normalized(-32768)==-1);CHECK(normalized(32767)==1);CHECK(normalized(0)==0);
    CHECK(radial(4000,4000).x==0);CHECK(radial(32767,0).x==1);
    auto diag=radial(32767,32767);CHECK(std::abs(std::hypot(diag.x,diag.y)-1)<1e-12);
    CHECK(radial(32767,0,1).x==0);CHECK(radial(32767,0,NAN).x==0);
    AxisLatch latch;CHECK(latch.update(.59)==0);CHECK(latch.update(.60)==1);CHECK(latch.update(.50)==1);
    CHECK(latch.update(.40)==0);CHECK(latch.update(-.60)==-1);CHECK(latch.update(-.50)==-1);
    CHECK(latch.update(.9)==1);CHECK(latch.update(NAN)==0);CHECK(latch.update(2)==0);
    Router router;Frame f;auto d=router.update(f);CHECK(d.held.empty());
    f.down={pad(Button::south)};f.pad_family=Family::xbox;d=router.update(f);
    CHECK(d.pressed.count(Action::accept)==1&&d.prompts==Family::xbox);
    CHECK(router.update(f).pressed.empty());
    f.down={};CHECK(router.update(f).released.count(Action::accept)==1);
    f.down={key(40)};d=router.update(f);CHECK(d.pressed.count(Action::accept)==1&&d.prompts==Family::keyboard_mouse);
    f.down={key(40),pad(Button::south)};f.pad_family=Family::playstation;d=router.update(f);
    CHECK(d.pressed.empty()&&d.held.count(Action::accept)==1&&d.prompts==Family::playstation);
    f.down={pad(Button::south)};CHECK(router.update(f).released.empty());
    f.down={};CHECK(router.update(f).released.count(Action::accept)==1);
    f.mouse_motion=1;CHECK(router.update(f).prompts==Family::playstation);
    f.mouse_motion=4;CHECK(router.update(f).prompts==Family::keyboard_mouse);f.mouse_motion=0;
    f.down={pad(Button::up),axis(Axis::left_y_neg)};d=router.update(f);CHECK(d.pressed.count(Action::up)==1);
    f.down={axis(Axis::left_y_neg)};CHECK(router.update(f).released.empty());
    f.focused=false;CHECK(router.update(f).released.count(Action::up)==1);
    f.focused=true;CHECK(router.update(f).held.empty());CHECK(router.update(f).held.empty());
    f.down={};router.update(f);f.down={axis(Axis::left_y_neg)};CHECK(router.update(f).pressed.count(Action::up)==1);
    router.resync();CHECK(router.update(f).released.count(Action::up)==1);CHECK(router.update(f).held.empty());
    CHECK(router.replace_profile(p.bindings()));f.down={};router.update(f);f.down={mouse(1)};CHECK(router.update(f).pressed.count(Action::accept)==1);
    Capture cap;f.down={key(44)};CHECK(!cap.update(f));f.down={};CHECK(!cap.update(f));f.down={key(44),key(45)};CHECK(!cap.update(f));
    f.down={key(44)};CHECK(!cap.update(f));f.down={};cap.update(f);f.down={key(44)};CHECK(cap.update(f)==key(44));CHECK(!cap.update(f));
    f.focused=false;CHECK(!cap.update(f));f.focused=true;CHECK(!cap.update(f));
    NavRepeat repeat;Delta nav;nav.held={Action::up};CHECK(repeat.update(nav,0)==Action::up);
    CHECK(!repeat.update(nav,349));CHECK(repeat.update(nav,350)==Action::up);CHECK(!repeat.update(nav,399));
    CHECK(repeat.update(nav,1000)==Action::up);CHECK(!repeat.update(nav,1000));
    nav.held.insert(Action::down);CHECK(!repeat.update(nav,1080));nav.held={Action::down};CHECK(repeat.update(nav,1081)==Action::down);
    CHECK(!repeat.update(nav,10));nav.held={Action::accept};CHECK(!repeat.update(nav,20));
    nav.held={Action::left};CHECK(repeat.update(nav,21)==Action::left);
    std::cout<<"INPUT_ROUTER_PASS checks="<<checks<<'\n';
}
