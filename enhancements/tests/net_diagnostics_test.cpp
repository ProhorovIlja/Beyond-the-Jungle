#include "../net_diagnostics.hpp"
#include <iostream>
using namespace enh::net;
#define CHECK(x) do{++checks;if(!(x)){std::cerr<<#x<<" at "<<__LINE__<<'\n';return 1;}}while(0)
static bool near(double a,double b){return std::abs(a-b)<1e-8;}
int main(){
 unsigned checks=0;Monitor m;CHECK(m.activity(0)==Activity::offline);CHECK(!m.begin({0,Path::peer_direct},100));
 CHECK(m.begin({1,Path::peer_direct},100));CHECK(m.activity(100)==Activity::linking);CHECK(!m.rtt(2,10,110));CHECK(!m.rtt(1,10,99));
 CHECK(m.rtt(1,40,120));auto r=m.latency(120);CHECK(r&&near(r->estimate.ms,40)&&near(r->variation_ms,20));
 CHECK(m.rtt(1,56,200));r=m.latency(200);CHECK(r&&near(r->estimate.ms,42)&&near(r->variation_ms,19)&&near(r->min_ms,40));
 CHECK(lines(m,200)[1]=="Ping 42 ms");CHECK(lines(m,200)[2]=="RTT variation 19.0 ms");CHECK(!m.rtt(1,20,200));CHECK(!m.rtt(1,NAN,201));CHECK(!m.rtt(1,-1,201));CHECK(!m.latency(199));CHECK(!m.latency(3'000'201));
 CHECK(m.rtt(1,100,3'000'201));r=m.latency(3'000'201);CHECK(r&&r->samples==1&&near(r->estimate.ms,100));
 CHECK(m.phase(1,Phase::running,3'000'202));CHECK(m.activity(3'000'202)==Activity::waiting);
 CHECK(m.authenticated_rx(1,3'000'203));CHECK(m.activity(3'000'203)==Activity::running);CHECK(m.activity(6'000'204)==Activity::silent);
 CHECK(m.phase(1,Phase::hold,6'000'204));CHECK(m.activity(100'000'000)==Activity::hold);CHECK(m.phase(1,Phase::recovering,6'000'205));
 CHECK(m.activity(6'000'205)==Activity::recovering);CHECK(!m.phase(1,Phase::running,6'000'204));
 CHECK(m.counts(1,{100,5},6'000'205));CHECK(!m.loss(6'000'205));
 CHECK(m.counts(1,{108,7},7'000'205));CHECK(!m.loss(7'000'205));
 CHECK(m.counts(1,{118,7},8'000'205));auto l=m.loss(8'000'205);CHECK(l&&near(l->percent,10)&&l->lost==2&&l->delivered==18);
 CHECK(loss_text(l)=="Loss 10.0%");CHECK(!m.loss(11'000'206));
 CHECK(m.counts(1,{1,0},9'000'205));CHECK(!m.loss(9'000'205));CHECK(m.counts(1,{20,1},10'000'205));CHECK(near(m.loss(10'000'205)->percent,5));
 CHECK(!m.counts(1,{21,1},10'000'205));CHECK(m.counts(1,{40,1},14'000'206));CHECK(!m.loss(14'000'206));
 CHECK(m.begin({2,Path::peer_via_relay},14'000'207));CHECK(!m.latency(14'000'207));CHECK(!m.rtt(1,20,14'000'208));CHECK(!m.begin({1,Path::peer_direct},14'000'209));
 CHECK(m.rtt(2,50,14'000'208));CHECK(m.latency(14'000'208)->estimate.path==Path::peer_via_relay);
 CHECK(m.phase(2,Phase::disconnected,14'000'209));CHECK(m.activity(14'000'209)==Activity::disconnected);CHECK(!m.latency(14'000'209));CHECK(!m.authenticated_rx(2,14'000'210));CHECK(!m.phase(2,Phase::running,14'000'210));
 CHECK(m.begin({3,Path::relay_link},15'000'000));CHECK(m.rtt(3,5,15'000'001));CHECK(!enh::hud::peer_rtt(m.latency(15'000'001)->estimate));
 CHECK(m.counts(3,{0,0},15'000'000));CHECK(m.counts(3,{UINT64_MAX,UINT64_MAX},15'000'001));CHECK(near(m.loss(15'000'001)->percent,50));
 CHECK(m.counts(3,{UINT64_MAX,UINT64_MAX},17'000'000));CHECK(m.counts(3,{UINT64_MAX,UINT64_MAX},19'000'000));CHECK(m.counts(3,{UINT64_MAX,UINT64_MAX},21'000'000));CHECK(m.counts(3,{UINT64_MAX,UINT64_MAX},23'000'000));CHECK(m.counts(3,{UINT64_MAX,UINT64_MAX},25'000'002));CHECK(!m.loss(25'000'002));
 CHECK(m.begin({4,Path::lobby_estimate},26'000'000));CHECK(m.rtt(4,12,26'000'001));CHECK(m.rtt(4,14,26'000'002));CHECK(!m.counts(4,{100,1},26'000'002));CHECK(lines(m,26'000'002).size()==2);CHECK(lines(m,26'000'002)[1].find("Lobby est.")==0);
 m.end();CHECK(m.activity(999'000'000)==Activity::offline);CHECK(!m.begin({4,Path::peer_direct},999'000'000));CHECK(!m.rtt(3,5,999'000'000));
 std::cout<<"NET_DIAGNOSTICS_PASS checks="<<checks<<'\n';
}
