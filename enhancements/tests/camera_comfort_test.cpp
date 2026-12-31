#include "../camera_comfort.hpp"
#include <iostream>
using namespace enh::comfort;
#define CHECK(x) do{++checks;if(!(x)){std::cerr<<#x<<" at "<<__LINE__<<'\n';return 1;}}while(0)
static bool allow(const Pose&,void*){return true;}
static bool deny(const Pose&,void*){return false;}
static bool close(double a,double b){return std::abs(a-b)<1e-8;}
int main(){
 unsigned checks=0;Filter f; Sample s;s.gameplay=true;s.dt=1.0/60;s.native.position={10,20,30};s.base.position={7,20,30};s.shake_position={2,0,0};s.bob_position={1,0,0};s.shake_angles={3,0,0};s.native.angles={3,0,0};
 Profile p; Capabilities c{true,true,true,true,true};
 CHECK(!f.step(s,p,c,allow).modified);p.mode=Mode::reduced;CHECK(!f.step(s,p,c,allow).modified);
 auto o=f.step(s,p,c,allow);CHECK(o.modified&&o.disable_blur&&close(o.pose.position.x,7)&&close(o.pose.angles.x,0));
 o=f.step(s,p,{},allow);CHECK(!o.modified&&!o.disable_blur&&close(o.pose.position.x,10));
 o=f.step(s,p,c,nullptr);CHECK(!o.modified&&close(o.pose.position.x,10));CHECK(!f.step(s,p,c,deny).modified);
 s.cut=true;CHECK(!f.step(s,p,c,allow).modified);s.cut=false;CHECK(f.step(s,p,c,allow).modified);
 ++s.scene;CHECK(!f.step(s,p,c,allow).modified);s.gameplay=false;CHECK(!f.step(s,p,c,allow).modified);s.gameplay=true;CHECK(!f.step(s,p,c,allow).modified);
 p.mode=Mode::custom;p.shake=50;p.bob=100;p.fov=90;p.disable_blur=true;o=f.step(s,p,c,allow);CHECK(o.modified&&close(o.pose.position.x,9)&&o.pose.fov==90);
 o=f.step(s,p,{true,false,false,false,false},allow);CHECK(o.pose.fov==60&&!o.disable_blur);
 p.follow=0;CHECK(!f.step(s,p,c,allow).modified);p.follow=50;p.shake=100;p.bob=100;p.fov=0;
 s.base.angles.x=179;s.native.angles.x=179;CHECK(!f.step(s,p,c,allow).modified);s.base.angles.x=-179;s.native.angles.x=-179;s.base.position.x=17;s.native.position.x=20;
 o=f.step(s,p,c,allow);CHECK(o.modified&&o.pose.position.x>10&&o.pose.position.x<20);CHECK(std::abs(std::remainder(o.pose.angles.x-179,360))<2);
 Filter other;CHECK(!other.step(s,p,c,allow).modified);CHECK(f.step(s,p,c,allow).modified);
 s.dt=.5;CHECK(!f.step(s,p,c,allow).modified);s.dt=.01;CHECK(!f.step(s,p,c,allow).modified);
 s.shake_position.x=INFINITY;CHECK(!f.step(s,p,c,allow).modified);s.shake_position.x=2;
 CHECK(!f.step(s,p,c,allow).modified);p.fov=180;CHECK(!f.step(s,p,c,allow).modified);
 std::cout<<"CAMERA_COMFORT_PASS checks="<<checks<<'\n';
}
