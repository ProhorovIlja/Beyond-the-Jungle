#pragma once
#include <cstdint>
#include <limits>
#include <optional>

namespace enh {
// Emulation-thread-only, event-driven. Not a scheduler or filesystem worker.
// A host invokes begin only at a coherent, validated safe point, and finish
// only after durable storage succeeds or fails. Requests during a write survive.
enum class SaveReason : unsigned { checkpoint=1, level_transition=2, session_end=4, manual=8 };
struct SaveTicket {
    std::uint64_t token;
    unsigned reasons;
    SaveReason primary() const {
        if(reasons&8)return SaveReason::manual;
        if(reasons&4)return SaveReason::session_end;
        if(reasons&2)return SaveReason::level_transition;
        return SaveReason::checkpoint;
    }
};
class CheckpointPolicy {
    unsigned pending_=0;
    std::uint64_t token_=0;
    std::optional<SaveTicket> active_;
public:
    bool request(SaveReason reason) {
        const auto v=static_cast<unsigned>(reason);
        if(v!=1&&v!=2&&v!=4&&v!=8)return false;
        pending_|=v;return true;
    }
    bool pending() const {return pending_!=0;}
    bool in_flight() const {return active_.has_value();}
    std::optional<SaveTicket> begin(bool coherent_safe_point) {
        if(!coherent_safe_point||!pending_||active_||token_==std::numeric_limits<std::uint64_t>::max())return std::nullopt;
        active_=SaveTicket{++token_,pending_};pending_=0;return active_;
    }
    bool finish(std::uint64_t token,bool committed) {
        if(!active_||active_->token!=token)return false;
        if(!committed)pending_|=active_->reasons;
        active_.reset();return true;
    }
};
}
