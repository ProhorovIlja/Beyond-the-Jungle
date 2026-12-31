#include "../coop_channel.hpp"
#include <iostream>
#include <random>
using namespace enh;
using namespace enh::channel;
#define CHECK(x) do{++checks;if(!(x)){std::cerr<<#x<<" at "<<__LINE__<<'\n';return 1;}}while(0)
int main(){
 unsigned checks=0;
 // Reproducible one-shot fault model; no real WAN measurements.
 std::mt19937 rng(0x5eed);
 flow::Coordinator f(99);CHECK(f.join(0,1));
 Compatibility c{1,std::string(64,'a'),std::string(64,'b'),std::string(64,'c')};
 Host h(f,c,"peer");Guest g(99,1);Link link{"peer",1};CHECK(h.connect(link,c,1));CHECK(h.confirm_baseline(link,1,true));
 Bytes previous,old_generation;unsigned accepted=0,expected=0;
 for(unsigned i=0;i<1000;++i){
    if(i&&i%100==0){
        old_generation=previous;const auto prior=link;CHECK(h.disconnect(link));
        ++link.handle;CHECK(h.connect(link,c,link.handle));CHECK(g.reconnect(link.handle));
        CHECK(h.receive(prior,old_generation).status==Receipt::wrong_link);
        CHECK(h.receive(link,old_generation).status==Receipt::wrong_generation);
        CHECK(h.confirm_baseline(link,link.handle,true));expected=0;previous.clear();
    }
    const bool rejected=i%7==0;const auto page=static_cast<flow::Page>(i%5);
    CHECK(g.enqueue(rejected?Kind::manual_save:Kind::navigate,rejected?0:static_cast<unsigned>(page)));
    auto outgoing=*g.pending();bool received=false;std::optional<Reply> ack;
    for(unsigned attempt=0;attempt<30&&!received;++attempt){
        CHECK(*g.pending()==outgoing);
        // Random omission on both directions; old delivery may race new one.
        if(!previous.empty()&&rng()%3==0){
            auto stale=h.receive(link,previous);CHECK(stale.status==Receipt::duplicate||stale.status==Receipt::stale);
        }
        if(attempt<29&&rng()%4==0)continue;
        auto r=h.receive(link,outgoing);CHECK(r.status==Receipt::delivered||r.status==Receipt::duplicate);
        CHECK(r.reply.has_value());if(ack){CHECK(r.reply->result==ack->result);CHECK(r.reply->sequence==ack->sequence);}
        ack=r.reply;
        if(attempt<29&&rng()%3==0)continue;
        auto reply=*encode(*ack);auto decision=g.receive(reply);
        CHECK(decision&&*decision==(rejected?Decision::rejected:Decision::accepted));
        CHECK(!g.receive(reply));received=true;
    }
    CHECK(received);CHECK(!g.pending());
    if(!rejected){++accepted;++expected;CHECK(f.seats()[1].page==page);}
    CHECK(f.seats()[1].sequence==expected);previous=outgoing;
 }
 CHECK(accepted==857);
 std::cout<<"COOP_CHANNEL_FAULT_PASS checks="<<checks<<" commands=1000 accepted="<<accepted<<'\n';
}
