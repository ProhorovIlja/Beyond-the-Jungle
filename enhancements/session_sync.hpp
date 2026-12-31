#pragma once
#include "core.hpp"
#include <cstddef>
#include <utility>

namespace enh {
using Bytes = std::vector<std::uint8_t>;
namespace wire {
inline void put(Bytes& out, std::uint64_t n, unsigned count){for(unsigned i=0;i<count;++i)out.push_back(std::uint8_t(n>>(8*i)));}
class Reader {
    const Bytes& data_;std::size_t pos_=0;
public:
    explicit Reader(const Bytes& data):data_(data){}
    bool get(std::uint64_t& n,unsigned count){if(count>8||count>data_.size()-pos_)return false;n=0;for(unsigned i=0;i<count;++i)n|=std::uint64_t(data_[pos_++])<<(8*i);return true;}
    std::size_t remaining()const{return data_.size()-pos_;}
};
// IEEE CRC32 detects accidental corruption only, NOT authentication.
inline std::uint32_t crc32(const Bytes& data){std::uint32_t crc=0xffffffffu;for(auto b:data){crc^=b;for(unsigned k=0;k<8;++k)crc=(crc>>1)^((crc&1)?0xedb88320u:0u);}return ~crc;}
}
// Canonical little-endian standalone rule state, excluding addresses, pointers,
// padding and presentation. Connection state here is authority-committed, never
// populated by a peer's private socket state. Does not serialize guest memory.
class SessionCodec {
public:
    static constexpr std::size_t max_objects=4096;
    static constexpr std::size_t max_bytes=100000;
    static std::optional<Bytes> encode(const Session& s){
        if(s.pickups_.size()>max_objects||s.stations_.size()>max_objects)return std::nullopt;
        Bytes b;wire::put(b,1,1);
        for(const auto& p:s.players_){wire::put(b,p.health,1);wire::put(b,p.lives,2);wire::put(b,p.connected?1:0,1);wire::put(b,static_cast<unsigned>(p.phase),1);}
        wire::put(b,s.score_,8);wire::put(b,static_cast<unsigned>(s.outcome_),1);wire::put(b,s.boss_?1:0,1);
        wire::put(b,s.checkpoint_.has_value()?1:0,1);if(s.checkpoint_)wire::put(b,*s.checkpoint_,8);
        wire::put(b,s.pickups_.size(),4);for(auto id:s.pickups_)wire::put(b,id,8);
        wire::put(b,s.stations_.size(),4);for(const auto& x:s.stations_){wire::put(b,x.first,8);for(auto c:x.second)wire::put(b,c,4);}
        if(b.size()>max_bytes)return std::nullopt;
        return b;
    }
    static std::optional<Session> decode(const Bytes& b){
        if(b.empty()||b.size()>max_bytes)return std::nullopt;
        wire::Reader r(b);std::uint64_t n=0;Session s;
        if(!r.get(n,1)||n!=1)return std::nullopt;
        for(auto& p:s.players_){
            if(!r.get(n,1)||n>100)return std::nullopt;
            p.health=static_cast<unsigned>(n);
            if(!r.get(n,2)||n>Session::max_lives)return std::nullopt;
            p.lives=static_cast<unsigned>(n);
            if(!r.get(n,1)||n>1)return std::nullopt;
            p.connected=n!=0;
            if(!r.get(n,1)||n>static_cast<unsigned>(Phase::respawn_pending))return std::nullopt;
            p.phase=static_cast<Phase>(n);
            if(p.phase==Phase::playing?(p.health==0||p.lives==0):(p.health!=0))return std::nullopt;
            if(p.phase==Phase::respawn_pending&&p.lives==0)return std::nullopt;
        }
        if(!r.get(s.score_,8)||!r.get(n,1)||n>static_cast<unsigned>(Outcome::level_complete))return std::nullopt;
        s.outcome_=static_cast<Outcome>(n);
        if(!r.get(n,1)||n>1)return std::nullopt;
        s.boss_=n!=0;
        if(!r.get(n,1)||n>1)return std::nullopt;
        if(n){if(!r.get(n,8))return std::nullopt;s.checkpoint_=n;}
        std::uint64_t count=0;
        if(!r.get(count,4)||count>max_objects||count>r.remaining()/8)return std::nullopt;
        Id prev=0;
        for(std::uint64_t i=0;i<count;++i){if(!r.get(n,8)||(i&&n<=prev))return std::nullopt;s.pickups_.insert(n);prev=n;}
        if(!r.get(count,4)||count>max_objects||count>r.remaining()/16)return std::nullopt;
        prev=0;
        for(std::uint64_t i=0;i<count;++i){Id id=0;std::array<unsigned,2> charges{};if(!r.get(id,8)||(i&&id<=prev))return std::nullopt;prev=id;for(auto& x:charges){if(!r.get(n,4)||n>std::numeric_limits<unsigned>::max())return std::nullopt;x=static_cast<unsigned>(n);}s.stations_.emplace(id,charges);}
        const bool wipe=std::all_of(s.players_.begin(),s.players_.end(),[](const Player& p){return p.phase==Phase::spectator;});
        if(r.remaining()||wipe!=(s.outcome_==Outcome::reload_required))return std::nullopt;
        return s;
    }
    static std::optional<std::uint32_t> digest(const Session& s){auto b=encode(s);return b?std::optional<std::uint32_t>(wire::crc32(*b)):std::nullopt;}
};

// Snapshot protocol for an authenticated host channel ONLY. An epoch is an
// integration-supplied unique session generation, not a credential. Never
// accept client snapshots as authoritative. Full snapshots allow catching up
// across missing/reordered messages, but are not per-frame position packets.
struct Snapshot {std::uint64_t epoch,revision;Session state;};
class SnapshotCodec {
public:
    static constexpr std::size_t max_packet=SessionCodec::max_bytes+28;
    static std::optional<Bytes> encode(const Snapshot& s){
        if(!s.epoch)return std::nullopt;
        auto payload=SessionCodec::encode(s.state);if(!payload)return std::nullopt;
        Bytes b;wire::put(b,0x31534e45u,4);wire::put(b,s.epoch,8);wire::put(b,s.revision,8);wire::put(b,payload->size(),4);
        b.insert(b.end(),payload->begin(),payload->end());wire::put(b,wire::crc32(b),4);return b;
    }
    static std::optional<Snapshot> decode(const Bytes& b){
        if(b.size()<28||b.size()>max_packet)return std::nullopt;
        wire::Reader r(b);std::uint64_t n=0,epoch=0,rev=0,size=0;
        if(!r.get(n,4)||n!=0x31534e45u||!r.get(epoch,8)||!epoch||!r.get(rev,8)||!r.get(size,4)||size!=b.size()-28)return std::nullopt;
        Bytes covered(b.begin(),b.end()-4);std::uint32_t crc=0;for(unsigned i=0;i<4;++i)crc|=std::uint32_t(b[b.size()-4+i])<<(i*8);
        if(wire::crc32(covered)!=crc)return std::nullopt;
        Bytes payload(b.begin()+24,b.end()-4);auto state=SessionCodec::decode(payload);if(!state)return std::nullopt;
        return Snapshot{epoch,rev,std::move(*state)};
    }
};
// Emulation-thread-only authority. The caller must validate world events first;
// do not expose this command surface to remote clients. A failed transaction
// leaves state and revision unchanged; retry only with independently verified input.
class Authority {
    std::uint64_t epoch_,revision_=0;Session state_;
public:
    explicit Authority(std::uint64_t epoch):epoch_(epoch){}
    // Use only locally verified, durable state from the trusted authority.
    // New campaign execution has a fresh epoch; old traffic cannot be replayed.
    static std::optional<Authority> resume(const Bytes& trusted_packet,std::uint64_t fresh_epoch){
        auto snapshot=SnapshotCodec::decode(trusted_packet);
        if(!snapshot||!fresh_epoch||fresh_epoch==snapshot->epoch)return std::nullopt;
        Authority restored(fresh_epoch);restored.state_=std::move(snapshot->state);return restored;
    }
    const Session& state()const{return state_;}
    std::uint64_t revision()const{return revision_;}
    template<typename Mutation> bool commit(std::uint64_t next,Mutation mutate){
        if(!epoch_||revision_==std::numeric_limits<std::uint64_t>::max()||next!=revision_+1)return false;
        Session staged=state_;if(!mutate(staged))return false;
        auto enc=SessionCodec::encode(staged);if(!enc||!SessionCodec::decode(*enc))return false;
        state_=std::move(staged);revision_=next;return true;
    }
    std::optional<Bytes> packet()const{return SnapshotCodec::encode({epoch_,revision_,state_});}
};
enum class Receive { accepted, duplicate, stale, wrong_epoch, invalid, conflict };
class Replica {
    std::uint64_t epoch_;std::optional<std::uint64_t> revision_;Session state_;Bytes last_;
public:
    explicit Replica(std::uint64_t epoch):epoch_(epoch){}
    const Session& state()const{return state_;}
    std::optional<std::uint64_t> revision()const{return revision_;}
    // Invocation presumes the channel has authenticated the expected host.
    Receive receive(const Bytes& packet){
        auto snap=SnapshotCodec::decode(packet);if(!snap)return Receive::invalid;
        if(!epoch_||snap->epoch!=epoch_)return Receive::wrong_epoch;
        if(revision_&&snap->revision<*revision_)return Receive::stale;
        if(revision_&&snap->revision==*revision_)return packet==last_?Receive::duplicate:Receive::conflict;
        state_=std::move(snap->state);revision_=snap->revision;last_=packet;return Receive::accepted;
    }
};
} // namespace enh
