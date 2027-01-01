#include "settings_navigation.hpp"
#include <cstdlib>
#include <iostream>
using namespace enh;
using namespace enh::settings;
using input::Action;
static unsigned checks=0;
#define CHECK(X) do {++checks;if(!(X)){std::cerr<<"line "<<__LINE__<<": " #X "\n";std::exit(1);}}while(0)
static input::Delta press(Action a,input::Family f=input::Family::xbox){input::Delta d;d.held.insert(a);d.pressed.insert(a);d.prompts=f;return d;}
static void tap(Navigator& n,Action a){n.update({},10);n.update(press(a),11);n.update({},12);}
int main(){
    Navigator n;n.viewport(100,2);CHECK(!n.view().page);CHECK(n.update(press(Action::back),0).intent==Intent::back);
    std::vector<Page> p={{1,42,{{11},{12,false},{13},{14}}},{2,50,{{21},{22}}},{3,70,{{31,false}}},{4,200,{{41}}},{5,40,{{51}}}};
    CHECK(n.configure(p));CHECK(n.view().page==1);CHECK(n.view().row==11);CHECK(n.view().tabs.size()==2);CHECK(!n.view().hidden_left&&n.view().hidden_right);
    tap(n,Action::down);CHECK(n.view().row==13);CHECK(n.view().first_row==1);tap(n,Action::down);CHECK(n.view().row==14);CHECK(n.view().first_row==2);
    tap(n,Action::page_next);CHECK(n.view().page==2);CHECK(n.view().row==21);tap(n,Action::down);CHECK(n.view().row==22);
    tap(n,Action::page_next);CHECK(n.view().page==3);CHECK(!n.view().row);CHECK(n.update(press(Action::accept),13).intent==Intent::none);CHECK(n.view().hidden_left);
    tap(n,Action::page_next);CHECK(n.view().tabs.size()==1);CHECK(n.view().tabs[0].width==100);tap(n,Action::page_next);CHECK(!n.view().hidden_right);
    tap(n,Action::page_next);CHECK(n.view().page==5);n.looping(true);tap(n,Action::page_next);CHECK(n.view().page==1);CHECK(n.view().row==14);
    tap(n,Action::page_next);CHECK(n.view().row==22);CHECK(n.select_page(1));CHECK(n.click_row(11,true).intent==Intent::none);CHECK(n.click_row(13,true).row==13);CHECK(n.view().prompts==input::Family::keyboard_mouse);
    CHECK(n.update(press(Action::accept,input::Family::playstation),14).row==13);CHECK(n.view().prompts==input::Family::playstation);
    auto d=press(Action::page_next);d.pressed.insert(Action::page_prev);CHECK(n.update(d,15).intent==Intent::none);CHECK(n.view().page==1);
    d=press(Action::accept);d.pressed.insert(Action::back);CHECK(n.update(d,16).intent==Intent::back);
    auto bad=p;bad[1].id=1;CHECK(!n.configure(bad));CHECK(n.view().page==1);
    bad=p;bad[0].rows[1].id=11;CHECK(!n.configure(bad));CHECK(n.view().row==13);
    p[0].rows[2].enabled=false;CHECK(n.configure(p));CHECK(n.view().row==11);
    n.viewport(1000,20);CHECK(n.view().tabs.size()==5);CHECK(n.view().first_row==0);CHECK(n.click_tab(n.view().tabs[3].x));CHECK(n.view().page==4);
    // Exhaustive variable-width/viewport invariants across each selection.
    for(unsigned w=0;w<450;++w){n.viewport(w,1+w%5);for(Id id=1;id<=5;++id){
        CHECK(n.select_page(id));auto v=n.view();CHECK(v.page==id);unsigned end=0,selected=0;Id first=v.tabs.front().id,last=v.tabs.back().id;
        CHECK(v.hidden_left==(first!=1));CHECK(v.hidden_right==(last!=5));
        for(auto t:v.tabs){CHECK(t.width>0);CHECK(t.x>=end);CHECK(t.x<=std::max(1u,w));CHECK(t.width<=std::max(1u,w)-t.x);end=t.x+t.width;selected+=t.selected;CHECK(t.selected==(t.id==id));}
        CHECK(selected==1);CHECK(v.first_row<=v.last_row);CHECK(v.last_row-v.first_row<=1+w%5);
    }}
    // Real Router events: held controls do not activate at menu entry; keyboard,
    // D-pad and shoulder buttons share one action stream, not separate menus.
    input::Router router;input::Frame frame;frame.pad_family=input::Family::playstation;
    Navigator integrated;integrated.viewport(80,2);CHECK(integrated.configure(p));
    frame.down={input::pad(input::Button::rb)};integrated.update(router.update(frame),100);CHECK(integrated.view().page==1);
    frame.down.clear();integrated.update(router.update(frame),101);
    frame.down={input::pad(input::Button::rb)};integrated.update(router.update(frame),102);CHECK(integrated.view().page==2);CHECK(integrated.view().prompts==input::Family::playstation);
    integrated.update(router.update(frame),600);CHECK(integrated.view().page==2);
    frame.down.clear();integrated.update(router.update(frame),601);
    frame.down={input::pad(input::Button::down)};integrated.update(router.update(frame),602);CHECK(integrated.view().row==22);
    frame.down.clear();integrated.update(router.update(frame),603);
    frame.down={input::key(75)};integrated.update(router.update(frame),604);CHECK(integrated.view().page==1);CHECK(integrated.view().prompts==input::Family::keyboard_mouse);
    frame.down.clear();integrated.update(router.update(frame),605);
    frame.down={input::axis(input::Axis::left_y_pos)};integrated.update(router.update(frame),606);CHECK(integrated.view().row==14);
    frame.down.clear();integrated.update(router.update(frame),607);
    frame.down={input::key(40)};CHECK(integrated.update(router.update(frame),608).row==14);
    CHECK(n.configure({}));CHECK(n.view().tabs.empty());CHECK(!n.select_page(1));CHECK(!n.click_tab(0));
    std::cout<<"settings navigation "<<checks<<" checks passed\n";
}
