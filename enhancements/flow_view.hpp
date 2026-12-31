#pragma once
#include "coop_flow.hpp"
#include "session_sync.hpp"

namespace enh::flow {
// Public logical presence, not animation paths or coordinates. Renderer can
// choose independently authorized presentation for each logical destination.
struct PublicSeat {bool connected,ready;Page page;};
struct View {
    State state;
    std::uint64_t phase_token;
    std::array<PublicSeat,2> seats;
    std::optional<Proposal> proposal;
    std::optional<Operation> operation;
    bool results_saved,solo_continue;
};
inline View view(const Coordinator& c){
    View v{c.state(),c.phase_token(),{},c.proposal(),std::nullopt,c.results_saved(),c.solo_continue()};
    for(unsigned n=0;n<2;++n){
        const auto& seat=c.seats()[n];v.seats[n]={seat.connected,seat.ready,seat.page};
    }
    if(c.barrier())v.operation=c.barrier()->operation;
    return v;
}
inline bool valid(const View& v){
    if(v.state<State::lobby||v.state>State::closed)return false;
    if(v.seats[1].connected&&!v.seats[0].connected)return false;
    for(auto s:v.seats)if(s.page<Page::home||s.page>Page::selection||(!s.connected&&s.ready))return false;
    const bool waiting=v.state==State::lobby||v.state==State::results;
    if(!waiting&&(v.seats[0].ready||v.seats[1].ready))return false;
    if((v.seats[0].ready||v.seats[1].ready)&&!v.proposal)return false;
    if((v.state==State::barrier||v.state==State::recovery)!=v.operation.has_value())return false;
    if(v.operation&&(*v.operation<Operation::start||*v.operation>Operation::resume))return false;
    if(v.proposal){
        if(!v.proposal->id||v.proposal->target<Target::new_run||v.proposal->target>Target::main_menu||
           (v.proposal->target==Target::main_menu?v.proposal->content!=0:v.proposal->content==0))return false;
        if(v.state==State::playing||v.state==State::paused||v.state==State::closed)return false;
        if(v.state==State::lobby&&v.proposal->target!=Target::new_run&&v.proposal->target!=Target::load_run)return false;
        if(v.state==State::results&&v.proposal->target!=Target::next_stage&&v.proposal->target!=Target::main_menu)return false;
    }
    if(v.state==State::closed&&(v.seats[0].connected||v.seats[1].connected))return false;
    return true;
}
inline std::optional<Bytes> payload(const View& v){
    if(!valid(v))return std::nullopt;
    Bytes b;wire::put(b,1,1);wire::put(b,static_cast<unsigned>(v.state),1);wire::put(b,v.phase_token,8);
    for(auto s:v.seats){wire::put(b,s.connected?1:0,1);wire::put(b,s.ready?1:0,1);wire::put(b,static_cast<unsigned>(s.page),1);}
    wire::put(b,v.proposal?1:0,1);
    if(v.proposal){wire::put(b,v.proposal->id,8);wire::put(b,static_cast<unsigned>(v.proposal->target),1);wire::put(b,v.proposal->content,8);}
    wire::put(b,v.operation?static_cast<unsigned>(*v.operation)+1:0,1);
    wire::put(b,v.results_saved?1:0,1);wire::put(b,v.solo_continue?1:0,1);return b;
}
inline std::optional<View> decode_payload(const Bytes& b){
    wire::Reader r(b);std::uint64_t n=0;View v{};
    if(!r.get(n,1)||n!=1||!r.get(n,1)||n>static_cast<unsigned>(State::closed))return std::nullopt;
    v.state=static_cast<State>(n);if(!r.get(v.phase_token,8))return std::nullopt;
    for(auto& s:v.seats){
        if(!r.get(n,1)||n>1)return std::nullopt;
        s.connected=n!=0;if(!r.get(n,1)||n>1)return std::nullopt;
        s.ready=n!=0;if(!r.get(n,1)||n>static_cast<unsigned>(Page::selection))return std::nullopt;
        s.page=static_cast<Page>(n);
    }
    if(!r.get(n,1)||n>1)return std::nullopt;
    if(n){Proposal p{};if(!r.get(p.id,8)||!r.get(n,1)||n>static_cast<unsigned>(Target::main_menu)||!r.get(p.content,8))return std::nullopt;p.target=static_cast<Target>(n);v.proposal=p;}
    if(!r.get(n,1)||n>static_cast<unsigned>(Operation::resume)+1)return std::nullopt;
    if(n)v.operation=static_cast<Operation>(n-1);
    if(!r.get(n,1)||n>1)return std::nullopt;
    v.results_saved=n!=0;if(!r.get(n,1)||n>1)return std::nullopt;
    v.solo_continue=n!=0;if(r.remaining()||!valid(v))return std::nullopt;
    return v;
}
// Latest-state presentation replication over authenticated authority channel.
// No transport or crypto is implemented; CRC only detects accidental changes.
class Publisher {
    std::uint64_t epoch_,revision_=0;Bytes last_payload_,last_packet_;
public:
    explicit Publisher(std::uint64_t epoch):epoch_(epoch){}
    std::optional<Bytes> publish(const Coordinator& c){
        if(!epoch_||c.epoch()!=epoch_)return std::nullopt;
        auto b=payload(view(c));if(!b)return std::nullopt;
        if(*b==last_payload_&&!last_packet_.empty())return last_packet_;
        if(revision_==std::numeric_limits<std::uint64_t>::max())return std::nullopt;
        Bytes p;wire::put(p,0x31564c46u,4);wire::put(p,epoch_,8);wire::put(p,++revision_,8);
        p.insert(p.end(),b->begin(),b->end());wire::put(p,wire::crc32(p),4);
        last_payload_=std::move(*b);last_packet_=p;return p;
    }
};
class ViewReplica {
    std::uint64_t epoch_;std::optional<std::uint64_t> revision_;std::optional<View> view_;Bytes last_;
public:
    explicit ViewReplica(std::uint64_t epoch):epoch_(epoch){}
    const auto& current()const{return view_;}
    Receive receive(const Bytes& p){
        if(p.size()<44||p.size()>61)return Receive::invalid;
        wire::Reader r(p);std::uint64_t magic=0,epoch=0,rev=0;
        if(!r.get(magic,4)||magic!=0x31564c46u||!r.get(epoch,8)||!epoch||!r.get(rev,8)||!rev)return Receive::invalid;
        Bytes covered(p.begin(),p.end()-4);std::uint32_t crc=0;for(unsigned i=0;i<4;++i)crc|=std::uint32_t(p[p.size()-4+i])<<(8*i);
        if(wire::crc32(covered)!=crc)return Receive::invalid;
        Bytes b(p.begin()+20,p.end()-4);auto v=decode_payload(b);if(!v)return Receive::invalid;
        if(epoch!=epoch_)return Receive::wrong_epoch;
        if(revision_&&rev<*revision_)return Receive::stale;
        if(revision_&&rev==*revision_)return p==last_?Receive::duplicate:Receive::conflict;
        view_=std::move(*v);revision_=rev;last_=p;return Receive::accepted;
    }
};
}
