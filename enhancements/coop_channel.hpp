#pragma once
#include "coop_flow.hpp"
#include "session_sync.hpp"
#include <string>
namespace enh::channel {
// Application intent delivery on an already authenticated, integrity-protected
// message channel. Never use as a raw UDP protocol or authentication mechanism.
enum class Kind : std::uint8_t { navigate=1, ready, pause, manual_save };
struct Command {std::uint64_t epoch,generation,sequence;Kind kind;std::uint64_t value;bool flag;};
enum class Decision : std::uint8_t { accepted=1, rejected };
struct Reply {std::uint64_t epoch,generation,sequence;Decision result;};
inline bool valid(const Command& c){
    if(!c.epoch||!c.generation||!c.sequence)return false;
    switch(c.kind){
        case Kind::navigate:return c.value<=static_cast<unsigned>(flow::Page::selection)&&!c.flag;
        case Kind::ready:return c.value!=0;
        case Kind::pause:return true;
        case Kind::manual_save:return c.value==0&&!c.flag;
    }
    return false;
}
inline std::optional<Bytes> encode(const Command& c){
    if(!valid(c))return std::nullopt;
    Bytes b;wire::put(b,0x31434e45,4);wire::put(b,c.epoch,8);wire::put(b,c.generation,8);wire::put(b,c.sequence,8);
    wire::put(b,static_cast<unsigned>(c.kind),1);wire::put(b,c.value,8);wire::put(b,c.flag,1);return b;
}
inline std::optional<Command> decode(const Bytes& b){
    if(b.size()!=38)return std::nullopt;
    wire::Reader r(b);std::uint64_t magic=0,k=0,f=0;Command c{};
    if(!r.get(magic,4)||magic!=0x31434e45||!r.get(c.epoch,8)||!r.get(c.generation,8)||!r.get(c.sequence,8)||
       !r.get(k,1)||!r.get(c.value,8)||!r.get(f,1)||f>1||r.remaining())return std::nullopt;
    c.kind=static_cast<Kind>(k);c.flag=f!=0;return valid(c)?std::optional<Command>(c):std::nullopt;
}
inline std::optional<Bytes> encode(const Reply& a){
    if(!a.epoch||!a.generation||!a.sequence||(a.result!=Decision::accepted&&a.result!=Decision::rejected))return std::nullopt;
    Bytes b;wire::put(b,0x31414e45,4);wire::put(b,a.epoch,8);wire::put(b,a.generation,8);wire::put(b,a.sequence,8);wire::put(b,static_cast<unsigned>(a.result),1);return b;
}
inline std::optional<Reply> decode_reply(const Bytes& b){
    if(b.size()!=29)return std::nullopt;
    wire::Reader r(b);std::uint64_t m=0,d=0;Reply a{};
    if(!r.get(m,4)||m!=0x31414e45||!r.get(a.epoch,8)||!r.get(a.generation,8)||!r.get(a.sequence,8)||!r.get(d,1)||r.remaining())return std::nullopt;
    a.result=static_cast<Decision>(d);return encode(a)?std::optional<Reply>(a):std::nullopt;
}
inline bool digest_valid(const std::string& s){
    return s.size()==64&&std::all_of(s.begin(),s.end(),[](char c){return (c>='0'&&c<='9')||(c>='a'&&c<='f');})&&s.find_first_not_of('0')!=std::string::npos;
}
struct Compatibility {
    unsigned protocol=1;std::string execution,content,rules;
    bool valid()const{return protocol==1&&digest_valid(execution)&&digest_valid(content)&&digest_valid(rules);}
    bool operator==(const Compatibility& o)const{return protocol==o.protocol&&execution==o.execution&&content==o.content&&rules==o.rules;}
};
// Metadata from trusted transport callbacks, NEVER decoded from intent bytes.
// principal is the canonical authenticated user identity; handle is a unique
// monotonically increasing local connection instance ID, not an address or
// reusable socket descriptor.
struct Link {
    std::string principal;std::uint64_t handle=0;
    bool valid()const{return !principal.empty()&&principal.size()<=128&&handle!=0;}
    bool operator==(const Link& o)const{return principal==o.principal&&handle==o.handle;}
};
enum class Receipt { delivered, duplicate, stale, gap, conflict, invalid, wrong_link, wrong_generation, needs_baseline, unavailable };
struct Result {Receipt status;std::optional<Reply> reply;};
class Host {
    flow::Coordinator& flow_;
    Compatibility compatibility_;
    std::string invited_;
    std::optional<Link> link_;
    std::uint64_t generation_=0,last_=0,last_handle_=0;
    bool baseline_=false;
    Bytes last_packet_;
    std::optional<Reply> last_reply_;
    bool matches(const Link& link)const{return link_&&*link_==link&&flow_.seats()[1].connected&&flow_.seats()[1].generation==generation_;}
public:
    // Only the invited authenticated principal can occupy seat 1. No guest
    // command can choose another seat, create a proposal, arm a barrier or
    // mutate gameplay state. Main/control thread only.
    Host(flow::Coordinator& f,Compatibility c,std::string invited):flow_(f),compatibility_(std::move(c)),invited_(std::move(invited)){}
    Host(const Host&)=delete;Host& operator=(const Host&)=delete;
    bool connect(const Link& authenticated,const Compatibility& remote,std::uint64_t generation){
        if(link_||!authenticated.valid()||authenticated.principal!=invited_||authenticated.handle<=last_handle_||
           !compatibility_.valid()||!(compatibility_==remote)||generation<=generation_||!flow_.join(1,generation))return false;
        link_=authenticated;generation_=generation;last_handle_=authenticated.handle;last_=0;baseline_=false;last_packet_.clear();last_reply_.reset();return true;
    }
    bool disconnect(const Link& authenticated){
        if(!link_||!(*link_==authenticated))return false;
        // If the host already closed the session, clear the binding as well.
        if(flow_.seats()[1].connected&&!flow_.leave(1,generation_))return false;
        link_.reset();baseline_=false;last_packet_.clear();last_reply_.reset();return true;
    }
    // Called ONLY after the adapter confirms a coherent, fresh authoritative
    // baseline for this exact connection/generation. Not an untrusted client
    // boolean or a substitute for actually applying a game snapshot.
    bool confirm_baseline(const Link& authenticated,std::uint64_t generation,bool verified){
        if(!verified||!matches(authenticated)||generation!=generation_)return false;
        baseline_=true;return true;
    }
    Result receive(const Link& authenticated,const Bytes& bytes){
        if(!matches(authenticated))return {Receipt::wrong_link,{}};
        const auto c=decode(bytes);if(!c)return {Receipt::invalid,{}};
        if(c->epoch!=flow_.epoch()||c->generation!=generation_)return {Receipt::wrong_generation,{}};
        if(!baseline_)return {Receipt::needs_baseline,{}};
        if(c->sequence==last_)return bytes==last_packet_?Result{Receipt::duplicate,last_reply_}:Result{Receipt::conflict,{}};
        if(c->sequence<last_)return {Receipt::stale,{}};
        if(last_==UINT64_MAX||c->sequence!=last_+1)return {Receipt::gap,{}};
        // Transport sequence counts every well-formed intent. Coordinator
        // sequence counts accepted actions only. Rejections don't block later
        // intents; retrying the same rejected request returns its cached result.
        const auto n=flow_.seats()[1].sequence;
        if(n==UINT64_MAX)return {Receipt::unavailable,{}};
        const flow::Intent i{c->epoch,c->generation,n+1};
        bool ok=false;
        switch(c->kind){
            case Kind::navigate:ok=flow_.navigate(1,i,static_cast<flow::Page>(c->value));break;
            case Kind::ready:ok=flow_.ready(1,i,c->value,c->flag);break;
            case Kind::pause:ok=flow_.pause(1,i,c->value,c->flag);break;
            case Kind::manual_save:ok=flow_.manual_save(1,i);break;
        }
        last_=c->sequence;last_packet_=bytes;last_reply_=Reply{c->epoch,c->generation,c->sequence,ok?Decision::accepted:Decision::rejected};
        return {Receipt::delivered,last_reply_};
    }
};
// One outstanding control action, not the per-frame input stream. Explicit
// resend after missing reply; no timer, retry storm, or unbounded queue.
// Reconnect discards pending intent; UI must refresh authoritative state.
class Guest {
    std::uint64_t epoch_,generation_,sequence_=0;
    std::optional<Bytes> pending_;
public:
    Guest(std::uint64_t epoch,std::uint64_t generation):epoch_(epoch),generation_(generation){}
    bool enqueue(Kind k,std::uint64_t value=0,bool flag=false){
        if(pending_||sequence_==UINT64_MAX)return false;
        auto b=encode(Command{epoch_,generation_,sequence_+1,k,value,flag});if(!b)return false;
        ++sequence_;pending_=std::move(b);return true;
    }
    const std::optional<Bytes>& pending()const{return pending_;}
    // Called only for a reply from the authenticated current host channel.
    std::optional<Decision> receive(const Bytes& bytes){
        auto r=decode_reply(bytes);if(!pending_||!r||r->epoch!=epoch_||r->generation!=generation_||r->sequence!=sequence_)return {};
        pending_.reset();return r->result;
    }
    bool reconnect(std::uint64_t generation){
        if(generation<=generation_)return false;
        generation_=generation;sequence_=0;pending_.reset();return true;
    }
};
}
