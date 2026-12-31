#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace enh {
// Generic host-owned co-op rules. No guest addresses or game-specific content.
using Id = std::uint64_t;
enum class Phase { playing, spectator, respawn_pending };
struct Player {
    unsigned health = 100, lives = 3;
    bool connected = true;
    Phase phase = Phase::playing;
};
enum class Outcome { running, reload_required, level_complete };
class SessionCodec;
class Session {
    friend class SessionCodec;
    static constexpr unsigned max_lives = 999;
    std::array<Player, 2> players_{};
    std::set<Id> pickups_;
    std::map<Id, std::array<unsigned, 2>> stations_;
    std::optional<Id> checkpoint_;
    std::uint64_t score_=0;
    Outcome outcome_=Outcome::running;
    bool boss_=false;
    static unsigned add_lives(unsigned a,unsigned b) { return a+std::min(b,max_lives-a); }
    bool active(unsigned i) const { return i<2 && outcome_==Outcome::running && players_[i].connected && players_[i].phase==Phase::playing; }
    void check_wipe() { if (std::all_of(players_.begin(),players_.end(),[](const Player& p){return p.phase==Phase::spectator;})) outcome_=Outcome::reload_required; }
public:
    const auto& players() const { return players_; }
    std::uint64_t score() const { return score_; }
    Outcome outcome() const { return outcome_; }
    const auto& checkpoint() const { return checkpoint_; }
    bool set_checkpoint(unsigned i,Id checkpoint) { if(!active(i)) return false; checkpoint_=checkpoint; return true; }
    void set_boss(bool boss) { if(outcome_==Outcome::running) boss_=boss; }
    bool collect(unsigned i,Id id,unsigned points,unsigned bonus_lives=0) {
        if(!active(i) || points>std::numeric_limits<std::uint64_t>::max()-score_ || !pickups_.insert(id).second) return false;
        score_+=points; for(auto& p:players_) p.lives=add_lives(p.lives,bonus_lives); return true;
    }
    bool register_station(Id id,unsigned charge) { return outcome_==Outcome::running && stations_.emplace(id,std::array<unsigned,2>{charge,charge}).second; }
    unsigned remaining(Id id,unsigned i) const { auto it=stations_.find(id); return i<2&&it!=stations_.end()?it->second[i]:0; }
    unsigned heal(unsigned i,Id id,unsigned requested) {
        auto it=stations_.find(id); if(!active(i)||it==stations_.end()) return 0;
        auto& p=players_[i]; auto& charge=it->second[i];
        const auto n=std::min({requested,charge,100-p.health}); charge-=n;p.health+=n;return n;
    }
    bool damage(unsigned i,unsigned n) {
        if(!active(i)||n==0) return false;
        auto& p=players_[i]; p.health-=std::min(p.health,n);
        if(p.health==0) {
            if(p.lives>0) --p.lives;
            p.phase=(!boss_ && p.lives>0)?Phase::respawn_pending:Phase::spectator;
            check_wipe();
        }
        return true;
    }
    bool respawn(unsigned i) {
        if(i>=2||outcome_!=Outcome::running||boss_||!checkpoint_) return false;
        auto& p=players_[i]; if(!p.connected||p.phase!=Phase::respawn_pending) return false;
        p.health=100;p.phase=Phase::playing;return true;
    }
    bool connected(unsigned i,bool value) { if(i>=2) return false; players_[i].connected=value;return true; }
    bool complete(unsigned i,unsigned bonus) { if(!active(i)) return false;for(auto& p:players_)p.lives=add_lives(p.lives,bonus);outcome_=Outcome::level_complete;return true; }
    // Explicit policy choice: minimum lives on next stage is supplied by caller.
    bool next_stage(unsigned minimum_lives) {
        if(outcome_!=Outcome::level_complete||minimum_lives==0||minimum_lives>max_lives) return false;
        for(auto& p:players_){p.lives=std::max(p.lives,minimum_lives);p.health=100;p.phase=Phase::playing;}
        pickups_.clear();stations_.clear();checkpoint_.reset();boss_=false;outcome_=Outcome::running;return true;
    }
};

// Hardware-independent selection. Measurements must be from the same workload.
enum class Renderer { software, opengl, vulkan };
struct GraphicsSample {
    Renderer renderer; unsigned scale; double p95_ms; double p99_ms;
    bool visual_pass; bool coop_camera_pass; bool capability_pass;
};
inline std::optional<GraphicsSample> recommend(const std::vector<GraphicsSample>& samples,double target_fps,bool coop) {
    if(!std::isfinite(target_fps)||target_fps<=0||target_fps>1000)return std::nullopt;
    const double budget=1000/target_fps;
    std::optional<GraphicsSample> best;
    for(auto s:samples) {
        if(!s.visual_pass||!s.capability_pass||(coop&&!s.coop_camera_pass)||s.scale==0||s.scale>32||!std::isfinite(s.p95_ms)||!std::isfinite(s.p99_ms)||s.p95_ms<=0||s.p99_ms<s.p95_ms||s.p95_ms>budget||s.p99_ms>budget*1.25)continue;
        if(!best||s.scale>best->scale||(s.scale==best->scale&&s.p99_ms<best->p99_ms))best=s;
    }
    return best; // No passing sample: report no recommendation, never fabricate a benchmark.
}

// Input prompt state. The SDL host supplies actual action labels and device family.
enum class Device { keyboard_mouse, xbox, playstation, generic_pad };
class PromptState {
    Device current_=Device::keyboard_mouse;
public:
    Device current()const{return current_;}
    bool digital(Device family,bool pressed){if(!pressed||family==current_)return false; current_=family;return true;}
    bool analog(Device family,double magnitude,double threshold=.25){if(!std::isfinite(magnitude)||!std::isfinite(threshold)||threshold<=0||threshold>1||std::abs(magnitude)<threshold||std::abs(magnitude)>1)return false;return digital(family,true);}
};
struct Hsv { double h=0,s=0,v=0; };
struct Rgb { unsigned r,g,b; };
inline std::optional<Rgb> rgb(Hsv c) {
    if(!std::isfinite(c.h)||!std::isfinite(c.s)||!std::isfinite(c.v)||c.s<0||c.s>1||c.v<0||c.v>1)return std::nullopt;
    c.h=std::fmod(c.h,360);if(c.h<0)c.h+=360;
    auto f=[&](double n){double k=std::fmod(n+c.h/60,6);return unsigned(std::lround(255*(c.v-c.v*c.s*std::max(0.0,std::min({k,4-k,1.0})))));};
    return Rgb{f(5),f(3),f(1)};
}
class Palette {
    Hsv committed_,draft_;
    std::vector<Hsv> favorites_;
    static bool valid(Hsv c){return rgb(c).has_value()&&c.h>=0&&c.h<360;}
public:
    explicit Palette(Hsv initial={}):committed_(valid(initial)?initial:Hsv{}),draft_(committed_){}
    Hsv value()const{return draft_;}
    bool select(Hsv next){if(!valid(next))return false;draft_=next;return true;}
    // Signed digital/analog deltas; adapter controls speed and repeat.
    bool adjust(double hue_delta,double sat_delta,double value_delta){
        if(!std::isfinite(hue_delta)||!std::isfinite(sat_delta)||!std::isfinite(value_delta))return false;
        auto h=std::fmod(draft_.h+std::fmod(hue_delta,360),360);if(h<0)h+=360;
        return select({h,std::clamp(draft_.s+sat_delta,0.0,1.0),std::clamp(draft_.v+value_delta,0.0,1.0)});
    }
    void apply(){committed_=draft_;}void cancel(){draft_=committed_;}
    bool favorite(){if(favorites_.size()>=64)return false;for(auto c:favorites_)if(c.h==draft_.h&&c.s==draft_.s&&c.v==draft_.v)return false;favorites_.push_back(draft_);return true;}
    const auto& favorites()const{return favorites_;}
};
} // namespace enh
