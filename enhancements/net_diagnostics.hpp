#pragma once
#include "hud.hpp"
#include <deque>
namespace enh::net {
// Passive, caller-driven diagnostics. No packets, clocks, threads, polling
// schedules, timeout actions, or input delay changes are generated here.
using Path=hud::RttPath;
struct Binding {
    std::uint64_t id=0; // monotonically increasing local path/connection identity
    Path path=Path::peer_direct;
    bool valid()const{return id&&path>=Path::peer_direct&&path<=Path::lobby_estimate;}
};
struct RttStats {hud::Rtt estimate;double latest_ms,variation_ms,min_ms;unsigned samples;};
struct Loss {double percent;std::uint64_t delivered,lost;std::uint64_t window_us;};
struct Counts {std::uint64_t delivered,lost;}; // finalized unique outcomes, same layer
enum class Phase { offline, linking, running, hold, recovering, disconnected };
enum class Activity { offline, linking, waiting, running, silent, hold, recovering, disconnected };
class Monitor {
    Binding binding_{};
    bool active_=false;
    std::uint64_t last_binding_=0,began_=0,phase_time_=0;
    Phase phase_=Phase::offline;
    std::optional<std::uint64_t> rx_;
    std::optional<RttStats> rtt_;
    struct CounterSample{std::uint64_t time;Counts counts;};
    std::deque<CounterSample> counters_;
    bool valid(std::uint64_t id,std::uint64_t time)const{return active_&&id==binding_.id&&time>=began_&&phase_!=Phase::disconnected;}
    static constexpr std::uint64_t freshness=3'000'000,window=10'000'000;
public:
    bool begin(Binding b,std::uint64_t now){
        if(!b.valid()||b.id<=last_binding_)return false;
        binding_=b;last_binding_=b.id;began_=phase_time_=now;active_=true;phase_=Phase::linking;
        rx_.reset();rtt_.reset();counters_.clear();return true;
    }
    void end(){active_=false;phase_=Phase::offline;rx_.reset();rtt_.reset();counters_.clear();}
    bool phase(std::uint64_t id,Phase p,std::uint64_t now){
        if(!valid(id,now)||now<phase_time_||p<Phase::linking||p>Phase::disconnected)return false;
        // Transport disconnect is terminal for this binding. Reconnect uses a
        // new binding; never treat an old packet as proof of rejoining.
        phase_=p;phase_time_=now;
        if(p==Phase::disconnected){rx_.reset();rtt_.reset();counters_.clear();}
        return true;
    }
    bool authenticated_rx(std::uint64_t id,std::uint64_t now){
        if(!valid(id,now)||(rx_&&now<=*rx_))return false;
        rx_=now;return true;
    }
    bool rtt(std::uint64_t id,double ms,std::uint64_t now){
        if(!valid(id,now)||!std::isfinite(ms)||ms<0||ms>60000||(rtt_&&now<=rtt_->estimate.observed_us))return false;
        if(!rtt_||now-rtt_->estimate.observed_us>freshness){
            rtt_=RttStats{{ms,binding_.path,now},ms,ms/2,ms,1};return true;
        }
        // RFC 6298-style EWMA of raw locally observed RTT. This is RTT
        // variation, not one-way jitter or a retransmission timer.
        auto& r=*rtt_;r.variation_ms=.75*r.variation_ms+.25*std::abs(r.estimate.ms-ms);
        r.estimate.ms=.875*r.estimate.ms+.125*ms;r.estimate.observed_us=now;
        r.latest_ms=ms;r.min_ms=std::min(ms,r.min_ms);
        if(r.samples<std::numeric_limits<unsigned>::max())++r.samples;
        return true;
    }
    bool counts(std::uint64_t id,Counts c,std::uint64_t now){
        if(!valid(id,now)||binding_.path==Path::lobby_estimate)return false;
        if(!counters_.empty()){
            const auto prior=counters_.back();
            if(now<=prior.time)return false;
            // Do not interpret rollover/reset as huge loss. Require new
            // observation interval; no heuristic reconstruction.
            if(c.delivered<prior.counts.delivered||c.lost<prior.counts.lost||now-prior.time>freshness)counters_.clear();
        }
        counters_.push_back({now,c});
        while(counters_.size()>128||now-counters_.front().time>window)counters_.pop_front();
        return true;
    }
    std::optional<RttStats> latency(std::uint64_t now)const{
        if(!active_||!rtt_||now<rtt_->estimate.observed_us||now-rtt_->estimate.observed_us>freshness)return {};
        return rtt_;
    }
    std::optional<Loss> loss(std::uint64_t now)const{
        if(!active_||counters_.size()<2||now<counters_.back().time||now-counters_.back().time>freshness)return {};
        const auto& end=counters_.back();
        // Window relative to read time, not stale edge; skip too-old points.
        auto first=std::find_if(counters_.begin(),counters_.end(),[&](const CounterSample& s){return now-s.time<=window;});
        if(first==counters_.end()||first->time==end.time)return {};
        const auto d=end.counts.delivered-first->counts.delivered,l=end.counts.lost-first->counts.lost;
        // Avoid integer overflow if the transport exposes huge counters.
        const long double total=static_cast<long double>(d)+static_cast<long double>(l);
        if(total<20)return {};
        return Loss{static_cast<double>(100*static_cast<long double>(l)/total),d,l,end.time-first->time};
    }
    Activity activity(std::uint64_t now,std::uint64_t silence_us=3'000'000)const{
        if(!active_)return Activity::offline;
        if(now<phase_time_)return Activity::waiting;
        switch(phase_){
            case Phase::offline:return Activity::offline;
            case Phase::linking:return Activity::linking;
            case Phase::hold:return Activity::hold;
            case Phase::recovering:return Activity::recovering;
            case Phase::disconnected:return Activity::disconnected;
            case Phase::running:break;
        }
        if(!rx_||now<*rx_)return Activity::waiting;
        return now-*rx_>silence_us?Activity::silent:Activity::running;
    }
};
inline std::string activity_text(Activity a){
    switch(a){
        case Activity::offline:return "Offline";
        case Activity::linking:return "Connecting";
        case Activity::waiting:return "Waiting for peer data";
        case Activity::running:return "Connected";
        case Activity::silent:return "No recent peer data";
        case Activity::hold:return "Synchronizing";
        case Activity::recovering:return "Recovering";
        case Activity::disconnected:return "Disconnected";
    }
    return "Unknown";
}
inline std::string loss_text(const std::optional<Loss>& l){
    return l&&std::isfinite(l->percent)&&l->percent>=0&&l->percent<=100?"Loss "+hud::decimal_ms(l->percent)+"%":"Loss --";
}
// Presentation-only text for existing HUD adapters. A lobby estimate is not
// a peer measurement; never display its variation or packet loss as gameplay.
inline std::vector<std::string> lines(const Monitor& m,std::uint64_t now){
    const auto a=m.activity(now);std::vector<std::string> out{activity_text(a)};
    if(a==Activity::offline||a==Activity::disconnected)return out;
    auto r=m.latency(now);out.push_back(hud::link_text(r?std::optional<hud::Rtt>(r->estimate):std::nullopt));
    if(r&&r->estimate.path!=Path::lobby_estimate&&r->samples>=2)out.push_back("RTT variation "+hud::decimal_ms(r->variation_ms)+" ms");
    const auto l=m.loss(now);
    if(l||!r||r->estimate.path!=Path::lobby_estimate)out.push_back(loss_text(l));
    return out;
}
}
