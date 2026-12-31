#include "../checkpoint_policy.hpp"
#include <iostream>
#include <cstdlib>
using namespace enh;
static unsigned checks=0;
#define CHECK(x) do {++checks;if(!(x)){std::cerr<<"failure line "<<__LINE__<<'\n';return 1;}}while(0)
int main(){
    CheckpointPolicy p;
    CHECK(!p.pending());CHECK(!p.in_flight());CHECK(!p.begin(true));
    CHECK(!p.request(static_cast<SaveReason>(3)));
    CHECK(p.request(SaveReason::checkpoint));CHECK(p.request(SaveReason::checkpoint));
    CHECK(p.pending());CHECK(!p.begin(false));CHECK(p.pending());
    CHECK(p.request(SaveReason::manual));
    auto t=p.begin(true);CHECK(t.has_value());CHECK(t->token==1);CHECK(t->reasons==9);
    CHECK(t->primary()==SaveReason::manual);CHECK(p.in_flight());CHECK(!p.pending());
    CHECK(!p.begin(true));CHECK(!p.finish(2,true));CHECK(p.in_flight());
    CHECK(p.request(SaveReason::level_transition));CHECK(p.pending());
    CHECK(p.finish(t->token,false));CHECK(!p.in_flight());CHECK(p.pending());
    t=p.begin(true);CHECK(t&&t->token==2&&t->reasons==11);
    CHECK(p.request(SaveReason::session_end));CHECK(p.finish(t->token,true));CHECK(p.pending());
    t=p.begin(true);CHECK(t&&t->token==3&&t->reasons==4);CHECK(t->primary()==SaveReason::session_end);
    CHECK(!p.finish(2,true));CHECK(p.finish(3,true));CHECK(!p.pending());CHECK(!p.in_flight());
    CHECK(p.request(SaveReason::level_transition));t=p.begin(true);CHECK(t&&t->primary()==SaveReason::level_transition);CHECK(p.finish(t->token,true));
    CHECK(p.request(SaveReason::checkpoint));t=p.begin(true);CHECK(t&&t->primary()==SaveReason::checkpoint);CHECK(p.finish(t->token,true));
    std::cout<<"CHECKPOINT_POLICY_PASS checks="<<checks<<'\n';
}
