#include "../coop_flow.hpp"
#include <iostream>
using namespace enh::flow;
#define CHECK(x) do{++checks;if(!(x)){std::cerr<<"failed "<<__LINE__<<": "<<#x<<'\n';return 1;}}while(0)
int main(){
    unsigned checks=0;Coordinator c(55);
    auto i=[&](unsigned s){return Intent{55,c.seats()[s].generation,c.seats()[s].sequence+1};};
    CHECK(!c.join(1,1));CHECK(c.join(0,1));CHECK(c.join(1,1));CHECK(!c.join(1,2));
    CHECK(c.navigate(1,i(1),Page::settings));CHECK(c.seats()[0].page==Page::home);CHECK(c.seats()[1].page==Page::settings);
    CHECK(!c.propose(1,i(1),Target::new_run,42));CHECK(c.propose(0,i(0),Target::new_run,42));
    auto p=c.proposal()->id;CHECK(c.ready(0,i(0),p,true));CHECK(!c.ready(1,i(1),p,true));CHECK(c.state()==State::lobby);
    CHECK(c.navigate(1,i(1),Page::home));CHECK(c.ready(1,i(1),p,true));CHECK(c.state()==State::barrier);
    auto b=c.barrier()->id;CHECK(c.barrier()->operation==Operation::start);CHECK(!c.commit(b));
    CHECK(c.arm(b,100));CHECK(!c.arm(b,101));CHECK(!c.arrive(b,0,1,99));CHECK(c.arrive(b,0,1,100));CHECK(!c.commit(b));
    CHECK(c.arrive(b,1,1,100));CHECK(c.arrive(b,1,1,100));CHECK(c.commit(b));CHECK(c.state()==State::playing);
    auto phase=c.phase_token();CHECK(c.pause(1,i(1),phase,true));b=c.barrier()->id;CHECK(c.pause(0,i(0),phase,true));CHECK(!c.pause(0,i(0),phase,false));
    CHECK(c.arm(b,200));CHECK(c.arrive(b,0,1,200));CHECK(c.arrive(b,1,1,200));CHECK(c.commit(b));CHECK(c.state()==State::paused);
    CHECK(!c.pause(0,i(0),phase,false));phase=c.phase_token();CHECK(c.pause(0,i(0),phase,false));b=c.barrier()->id;
    CHECK(c.arm(b,201));CHECK(c.arrive(b,1,1,201));CHECK(!c.commit(b));CHECK(c.arrive(b,0,1,201));CHECK(c.commit(b));CHECK(c.state()==State::playing);
    CHECK(!c.pause(1,i(1),phase,true));
    CHECK(c.completed());CHECK(!c.completed());CHECK(!c.results_saved());CHECK(!c.begin_save(false));
    CHECK(c.propose(0,i(0),Target::next_stage,9));p=c.proposal()->id;
    CHECK(c.ready(0,i(0),p,true));CHECK(c.ready(1,i(1),p,true));CHECK(c.state()==State::results);
    auto s=c.begin_save(true);CHECK(s&&s->primary()==enh::SaveReason::level_transition);
    CHECK(c.manual_save(1,i(1)));CHECK(c.finish_save(s->token,true));CHECK(!c.results_saved());CHECK(c.state()==State::results);
    s=c.begin_save(true);CHECK(s&&s->primary()==enh::SaveReason::manual);CHECK(c.finish_save(s->token,false));CHECK(c.state()==State::results);
    s=c.begin_save(true);CHECK(s);CHECK(c.finish_save(s->token,true));CHECK(c.state()==State::barrier);
    b=c.barrier()->id;CHECK(c.barrier()->operation==Operation::advance);CHECK(c.arm(b,300));CHECK(c.arrive(b,0,1,300));CHECK(c.arrive(b,1,1,300));CHECK(c.commit(b));
    CHECK(c.completed());s=c.begin_save(true);CHECK(s);CHECK(c.finish_save(s->token,true));
    CHECK(!c.propose(1,i(1),Target::main_menu,0));CHECK(c.propose(0,i(0),Target::main_menu,0));p=c.proposal()->id;
    CHECK(c.ready(0,i(0),p,true));CHECK(c.ready(1,i(1),p,true));b=c.barrier()->id;CHECK(c.barrier()->operation==Operation::return_menu);
    CHECK(c.arm(b,400));CHECK(c.arrive(b,0,1,400));CHECK(c.arrive(b,1,1,400));CHECK(c.commit(b));CHECK(c.state()==State::lobby);
    CHECK(c.propose(0,i(0),Target::load_run,88));p=c.proposal()->id;CHECK(c.ready(0,i(0),p,true));
    CHECK(c.propose(0,i(0),Target::load_run,89));CHECK(!c.seats()[0].ready);CHECK(!c.ready(1,i(1),p,true));p=c.proposal()->id;
    CHECK(c.ready(0,i(0),p,true));CHECK(c.ready(1,i(1),p,true));b=c.barrier()->id;CHECK(c.arm(b,500));
    auto old=i(1);CHECK(c.leave(1,1));CHECK(c.state()==State::recovery);CHECK(!c.commit(b));CHECK(!c.recover(b,false));CHECK(!c.join(1,2));
    CHECK(c.recover(b,true));CHECK(c.state()==State::lobby);CHECK(!c.join(1,1));CHECK(c.join(1,2));CHECK(!c.ready(1,old,p,true));
    CHECK(!c.seats()[0].ready&&!c.seats()[1].ready);CHECK(!c.proposal());CHECK(!c.ready(0,i(0),p,true));CHECK(c.propose(0,i(0),Target::load_run,89));p=c.proposal()->id;CHECK(c.ready(0,i(0),p,true));CHECK(c.ready(1,i(1),p,true));b=c.barrier()->id;
    CHECK(c.arm(b,501));CHECK(!c.arrive(b,1,1,501));CHECK(c.arrive(b,0,1,501));CHECK(c.arrive(b,1,2,501));CHECK(c.commit(b));
    CHECK(c.leave(1,2));CHECK(c.completed());s=c.begin_save(true);CHECK(s);CHECK(c.finish_save(s->token,true));CHECK(c.propose(0,i(0),Target::next_stage,10));
    p=c.proposal()->id;CHECK(c.ready(0,i(0),p,true));CHECK(c.state()==State::results);CHECK(c.continue_without_guest(0,i(0),true));CHECK(!c.seats()[0].ready);
    CHECK(c.ready(0,i(0),p,true));CHECK(c.state()==State::barrier);b=c.barrier()->id;CHECK(c.barrier()->required==1);
    CHECK(c.arm(b,600));CHECK(c.arrive(b,0,1,600));CHECK(c.commit(b));CHECK(c.state()==State::playing);CHECK(c.join(1,3));
    CHECK(c.pause(0,i(0),c.phase_token(),true));b=c.barrier()->id;CHECK(c.fail(b));CHECK(c.recover(b,true));CHECK(c.state()==State::playing);
    CHECK(c.leave(0,1));CHECK(c.state()==State::closed);CHECK(!c.join(0,2));CHECK(!c.seats()[1].connected);
    std::cout<<"COOP_FLOW_PASS checks="<<checks<<'\n';
}
