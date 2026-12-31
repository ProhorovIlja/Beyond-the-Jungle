#include "../flow_view.hpp"
#include <iostream>
using namespace enh;using namespace enh::flow;
#define CHECK(x) do{++checks;if(!(x)){std::cerr<<"failed "<<__LINE__<<": "<<#x<<'\n';return 1;}}while(0)
int main(){
    unsigned checks=0;Coordinator c(55);Publisher pub(55);ViewReplica a(55),b(55),other(56);
    CHECK(c.join(0,1));CHECK(c.join(1,1));auto first=pub.publish(c);CHECK(first&&first->size()==44);
    CHECK(a.receive(*first)==Receive::accepted);CHECK(b.receive(*first)==Receive::accepted);CHECK(other.receive(*first)==Receive::wrong_epoch);
    CHECK(pub.publish(c)==first);CHECK(a.receive(*first)==Receive::duplicate);
    CHECK(c.navigate(1,{55,1,1},Page::settings));auto second=pub.publish(c);CHECK(second&&second!=first);
    CHECK(a.receive(*second)==Receive::accepted);CHECK(a.current()->seats[1].page==Page::settings);CHECK(a.current()->seats[0].page==Page::home);
    CHECK(c.propose(0,{55,1,1},Target::load_run,99));auto third=pub.publish(c);CHECK(third&&third->size()==61);
    CHECK(b.receive(*third)==Receive::accepted);CHECK(b.current()->seats[1].page==Page::settings);CHECK(b.current()->proposal->content==99);
    CHECK(b.receive(*second)==Receive::stale);CHECK(b.receive(*third)==Receive::duplicate);
    for(std::size_t n=0;n<third->size();++n){Bytes trunc(third->begin(),third->begin()+n);CHECK(b.receive(trunc)==Receive::invalid);}
    for(std::size_t n=0;n<third->size();++n){auto bad=*third;bad[n]^=1;CHECK(b.receive(bad)==Receive::invalid);}
    CHECK(c.navigate(1,{55,1,2},Page::home));auto fourth=pub.publish(c);CHECK(fourth);CHECK(b.receive(*fourth)==Receive::accepted);
    CHECK(b.current()->seats[1].page==Page::home);
    CHECK(c.ready(0,{55,1,2},c.proposal()->id,true));CHECK(c.ready(1,{55,1,3},c.proposal()->id,true));
    auto pending=pub.publish(c);CHECK(pending&&b.receive(*pending)==Receive::accepted);CHECK(b.current()->state==State::barrier&&b.current()->operation==Operation::start);
    auto id=c.barrier()->id;CHECK(c.arm(id,10));CHECK(c.arrive(id,0,1,10));CHECK(c.arrive(id,1,1,10));CHECK(c.commit(id));
    auto playing=pub.publish(c);CHECK(playing&&b.receive(*playing)==Receive::accepted);CHECK(b.current()->state==State::playing);
    CHECK(!b.current()->proposal&&!b.current()->operation);
    CHECK(c.pause(1,{55,1,4},c.phase_token(),true));id=c.barrier()->id;CHECK(c.arm(id,20));CHECK(c.arrive(id,0,1,20));CHECK(c.arrive(id,1,1,20));CHECK(c.commit(id));
    auto paused=pub.publish(c);CHECK(paused&&a.receive(*paused)==Receive::accepted&&b.receive(*paused)==Receive::accepted);
    CHECK(a.current()->state==State::paused&&b.current()->state==State::paused);
    auto conflict=*paused;conflict[22]^=1;auto crc=wire::crc32(Bytes(conflict.begin(),conflict.end()-4));
    for(unsigned i=0;i<4;++i)conflict[conflict.size()-4+i]=std::uint8_t(crc>>(8*i));
    CHECK(b.receive(conflict)==Receive::conflict);
    CHECK(c.leave(0,1));auto closed=pub.publish(c);CHECK(closed&&b.receive(*closed)==Receive::accepted);CHECK(b.current()->state==State::closed);
    std::cout<<"FLOW_VIEW_PASS checks="<<checks<<'\n';
}
