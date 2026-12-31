#include "../core.hpp"
#include <cstdlib>
#include <iostream>
#define CHECK(x) do { ++checks; if(!(x)){std::cerr<<"Failed: "<<#x<<" at "<<__LINE__<<'\n';return 1;} } while(0)
int main(){using namespace enh;unsigned checks=0;
    Session s; CHECK(!s.collect(2,1,1));CHECK(s.set_checkpoint(0,42));
    CHECK(s.collect(0,1,50,1));CHECK(!s.collect(1,1,50,1));CHECK(s.score()==50);CHECK(s.players()[0].lives==4&&s.players()[1].lives==4);
    CHECK(s.register_station(4,70));CHECK(!s.register_station(4,70));CHECK(s.damage(0,60));CHECK(s.damage(1,80));CHECK(s.heal(0,4,70)==60);CHECK(s.remaining(4,0)==10);CHECK(s.remaining(4,1)==70);CHECK(s.heal(1,4,100)==70);CHECK(s.players()[1].health==90);CHECK(s.heal(1,4,1)==0);
    CHECK(s.damage(0,100));CHECK(s.players()[0].lives==3&&s.players()[1].lives==4);CHECK(s.players()[0].phase==Phase::respawn_pending);CHECK(s.respawn(0));CHECK(!s.respawn(0));
    CHECK(s.connected(1,false));CHECK(!s.collect(1,2,20));CHECK(s.connected(1,true));CHECK(s.players()[1].health==90);
    for(int k=0;k<2;k++){CHECK(s.damage(0,100));CHECK(s.respawn(0));}CHECK(s.damage(0,100));CHECK(s.players()[0].phase==Phase::spectator);CHECK(s.outcome()==Outcome::running);CHECK(!s.collect(0,2,20));CHECK(s.complete(1,2));CHECK(!s.complete(1,2));CHECK(s.players()[0].lives==2);CHECK(s.next_stage(1));CHECK(s.players()[0].phase==Phase::playing);CHECK(!s.checkpoint());CHECK(s.remaining(4,1)==0);CHECK(s.score()==50);CHECK(s.collect(0,1,5));
    s.set_boss(true);CHECK(s.damage(0,100));CHECK(!s.respawn(0));CHECK(s.damage(1,100));CHECK(s.outcome()==Outcome::reload_required);CHECK(!s.collect(0,3,1));CHECK(!s.next_stage(1));
    std::vector<GraphicsSample> samples={{Renderer::opengl,4,10,12,true,true,true},{Renderer::vulkan,4,7,9,true,false,true},{Renderer::vulkan,8,7,9,false,true,true},{Renderer::software,1,30,40,true,true,true}};
    CHECK(recommend(samples,60,false)->renderer==Renderer::vulkan);CHECK(recommend(samples,60,true)->renderer==Renderer::opengl);CHECK(!recommend(samples,240,true));CHECK(!recommend(samples,0,false));CHECK(!recommend({{Renderer::vulkan,2,1,0,true,true,true}},60,false));
    PromptState p;CHECK(!p.analog(Device::xbox,.1));CHECK(p.analog(Device::xbox,.9));CHECK(!p.digital(Device::playstation,false));CHECK(p.digital(Device::playstation,true));CHECK(p.digital(Device::keyboard_mouse,true));CHECK(p.current()==Device::keyboard_mouse);
    CHECK(rgb({0,1,1})->r==255&&rgb({0,1,1})->g==0);CHECK(rgb({120,1,1})->g==255);CHECK(rgb({240,1,1})->b==255);CHECK(rgb({0,0,1})->b==255);CHECK(!rgb({0,-1,1}));Palette pal({30,.5,.5});CHECK(pal.adjust(-60,.9,.9));CHECK(pal.value().h==330&&pal.value().s==1&&pal.value().v==1);CHECK(pal.favorite());CHECK(!pal.favorite());pal.cancel();CHECK(pal.value().h==30);CHECK(pal.select({60,0,0}));pal.apply();CHECK(pal.adjust(40,0,0));pal.cancel();CHECK(pal.value().h==60);CHECK(!pal.select({400,1,1}));
    std::cout<<"CORE_PASS checks="<<checks<<'\n';
}
