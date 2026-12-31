#include "../net_runtime_bridge.hpp"
#include <iostream>
using namespace enh::net;
#define CHECK(x) do{++checks;if(!(x)){std::cerr<<#x<<" at "<<__LINE__<<'\n';return 1;}}while(0)
static int on=0,run=0,rb=0,resim=0,hold=0,d=3,lead=-3,ice=0,calls=0;
static uint32_t tick=50,resolved=44;
static int active(){return on;}static int running(){++calls;return run;}static int rollback(){return rb;}
static int resimulating(){return resim;}static int load(){return hold;}static int delay(){return d;}
static int remote(){return lead;}static int failed(){return ice;}static uint32_t sim(){return tick;}static uint32_t confirmed(){return resolved;}
int main(){
 unsigned checks=0;RuntimeApi api{active,running,rollback,resimulating,load,delay,remote,sim,confirmed,failed};
 CHECK(!read({}));auto s=read(api);CHECK(s&&!s->active&&!s->input_delay_frames&&calls==0);CHECK(runtime_lines(*s)==std::vector<std::string>{"Offline"});
 on=1;s=read(api);CHECK(s->active&&!s->running&&!s->input_delay_frames&&calls==1);
 run=1;s=read(api);CHECK(s->input_delay_frames==3&&s->remote_lead_frames==-3&&s->sim_tick==50&&!s->confirmed_through);
 rb=1;d=0;s=read(api);CHECK(s->rollback&&s->input_delay_frames==0&&s->confirmed_through==44);CHECK(runtime_lines(*s)[1]=="Input delay 0 frames");
 resim=1;s=read(api);CHECK(runtime_lines(*s)[0]=="Rollback resimulation");hold=1;s=read(api);CHECK(runtime_lines(*s)[0]=="Synchronizing save");ice=1;s=read(api);CHECK(runtime_lines(*s)[0]=="ICE failed");
 d=-1;resolved=0;s=read(api);CHECK(!s->input_delay_frames&&!s->confirmed_through);
 std::cout<<"NET_RUNTIME_BRIDGE_PASS checks="<<checks<<'\n';
}
