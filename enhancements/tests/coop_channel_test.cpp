#include "../coop_channel.hpp"
#include <iostream>
using namespace enh::channel;
using namespace enh;
#define CHECK(x) do{++checks;if(!(x)){std::cerr<<#x<<" at "<<__LINE__<<'\n';return 1;}}while(0)
int main(){
 unsigned checks=0;flow::Coordinator f(42);CHECK(f.join(0,1));
 Compatibility compat{1,std::string(64,'a'),std::string(64,'b'),std::string(64,'c')};
 Host h(f,compat,"friend");Link l{"friend",1},wrong{"other",1},old{"friend",0};
 auto different=compat;different.rules=std::string(64,'d');CHECK(!h.connect(l,different,1));CHECK(!h.connect(wrong,compat,1));CHECK(!h.connect(old,compat,1));CHECK(h.connect(l,compat,1));
 CHECK(!h.connect(l,compat,2));Guest guest(42,1);CHECK(guest.enqueue(Kind::navigate,1));CHECK(!guest.enqueue(Kind::navigate,0));
 auto packet=*guest.pending();CHECK(h.receive(wrong,packet).status==Receipt::wrong_link);CHECK(h.receive(l,packet).status==Receipt::needs_baseline);
 CHECK(!h.confirm_baseline(l,2,true));CHECK(!h.confirm_baseline(l,1,false));CHECK(h.confirm_baseline(l,1,true));
 auto r=h.receive(l,packet);CHECK(r.status==Receipt::delivered&&r.reply->result==Decision::accepted);CHECK(f.seats()[1].page==flow::Page::settings);
 auto dup=h.receive(l,packet);CHECK(dup.status==Receipt::duplicate&&dup.reply->result==Decision::accepted);CHECK(f.seats()[1].sequence==1);
 CHECK(h.receive(l,*encode(Command{42,1,1,Kind::navigate,0,false})).status==Receipt::conflict);
 CHECK(h.receive(l,*encode(Command{42,1,3,Kind::navigate,0,false})).status==Receipt::gap);
 CHECK(guest.receive(*encode(*dup.reply))==Decision::accepted);CHECK(!guest.pending());CHECK(!guest.receive(*encode(*dup.reply)));
 CHECK(guest.enqueue(Kind::ready,77,true));r=h.receive(l,*guest.pending());CHECK(r.reply->result==Decision::rejected);CHECK(f.seats()[1].sequence==1);
 CHECK(h.receive(l,*guest.pending()).reply->result==Decision::rejected);CHECK(guest.receive(*encode(*r.reply))==Decision::rejected);
 CHECK(guest.enqueue(Kind::navigate,0));r=h.receive(l,*guest.pending());CHECK(r.reply->result==Decision::accepted);CHECK(f.seats()[1].sequence==2);
 CHECK(h.receive(l,packet).status==Receipt::stale);CHECK(guest.receive(*encode(*r.reply))==Decision::accepted);
 CHECK(f.propose(0,{42,1,1},flow::Target::new_run,9));auto proposal=f.proposal()->id;CHECK(f.ready(0,{42,1,2},proposal,true));
 CHECK(guest.enqueue(Kind::ready,proposal,true));r=h.receive(l,*guest.pending());CHECK(r.reply->result==Decision::accepted);CHECK(f.state()==flow::State::barrier);
 auto id=f.barrier()->id;CHECK(f.arm(id,100));CHECK(f.arrive(id,0,1,100));CHECK(f.arrive(id,1,1,100));CHECK(f.commit(id));CHECK(guest.receive(*encode(*r.reply))==Decision::accepted);
 CHECK(guest.enqueue(Kind::pause,f.phase_token(),true));r=h.receive(l,*guest.pending());CHECK(r.reply->result==Decision::accepted);CHECK(f.state()==flow::State::barrier);
 auto pause_id=f.barrier()->id;CHECK(h.disconnect(l));CHECK(f.state()==flow::State::recovery);CHECK(!h.connect({"friend",2},compat,2));CHECK(f.recover(pause_id,true));
 Link next{"friend",2};CHECK(!h.connect(l,compat,2));CHECK(h.connect(next,compat,2));CHECK(guest.reconnect(2));CHECK(!guest.pending());
 CHECK(h.receive(next,packet).status==Receipt::wrong_generation);CHECK(h.receive(l,packet).status==Receipt::wrong_link);CHECK(!h.confirm_baseline(l,2,true));CHECK(h.confirm_baseline(next,2,true));
 CHECK(guest.enqueue(Kind::pause,f.phase_token(),true));r=h.receive(next,*guest.pending());CHECK(r.reply->result==Decision::accepted);CHECK(!guest.receive(*encode(Reply{42,1,1,Decision::accepted})));CHECK(guest.receive(*encode(*r.reply))==Decision::accepted);
 CHECK(!encode(Command{42,2,2,Kind::navigate,99,false}));CHECK(!encode(Command{42,2,2,Kind::manual_save,0,true}));
 CHECK(!encode(Reply{42,2,0,Decision::accepted}));CHECK(!decode_reply(Bytes(29,0)));
 auto valid_packet=*encode(Command{42,2,2,Kind::pause,0,false});
 for(std::size_t n=0;n<valid_packet.size();++n)CHECK(!decode(Bytes(valid_packet.begin(),valid_packet.begin()+n)));
 auto invalid=valid_packet;invalid.back()=2;CHECK(!decode(invalid));invalid=valid_packet;invalid[28]=255;CHECK(!decode(invalid));invalid=valid_packet;invalid.push_back(0);CHECK(!decode(invalid));
 CHECK(f.leave(0,1));CHECK(h.receive(next,valid_packet).status==Receipt::wrong_link);CHECK(h.disconnect(next));CHECK(!h.connect({"friend",3},compat,3));
 std::cout<<"COOP_CHANNEL_PASS checks="<<checks<<'\n';
}
