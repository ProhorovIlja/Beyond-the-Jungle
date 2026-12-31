#pragma once
#include "core.hpp"
#include <deque>
#include <functional>
#include <limits>
#include <memory>
#include <atomic>
#include <string>
#include <utility>

namespace enh::hud {
// Renderer-independent telemetry. Host feeds observed timestamps (monotonic
// microseconds); this layer never starts a timer, capture, or network probe.
struct FrameStats {double presented_fps,real_fps,mean_present_ms;unsigned samples;};
class FrameMeter {
    struct Frame{std::uint64_t time;bool generated;};
    std::deque<Frame> frames_;
public:
    void reset(){frames_.clear();}
    bool present(std::uint64_t now,bool generated=false){
        if(!frames_.empty()){
            if(now<=frames_.back().time)return false;
            if(now-frames_.back().time>2'000'000)reset();
        }
        frames_.push_back({now,generated});
        while(frames_.size()>512||(!frames_.empty()&&now-frames_.front().time>1'500'000))frames_.pop_front();
        return true;
    }
    std::optional<FrameStats> read(std::uint64_t now)const{
        if(frames_.size()<2||now<frames_.back().time||now-frames_.back().time>1'000'000)return std::nullopt;
        const double span=double(frames_.back().time-frames_.front().time);
        if(span<=0)return std::nullopt;
        unsigned real=0;for(std::size_t n=1;n<frames_.size();++n)if(!frames_[n].generated)++real;
        // Real presents per elapsed presentation window; not simulation FPS.
        const auto count=static_cast<unsigned>(frames_.size()-1);
        return FrameStats{count*1e6/span,real*1e6/span,span/(1000*count),count};
    }
};
enum class RttPath { peer_direct, peer_via_relay, relay_link, lobby_estimate };
struct Rtt {double ms;RttPath path;std::uint64_t observed_us;};
class RttMeter {
    std::optional<Rtt> data_;
public:
    void reset(){data_.reset();}
    bool sample(double ms,RttPath path,std::uint64_t now){
        if(!std::isfinite(ms)||ms<0||ms>60000||path<RttPath::peer_direct||path>RttPath::lobby_estimate)return false;
        if(data_&&now<=data_->observed_us)return false;
        // Smoothed latest value only across comparable path/source samples.
        double next=ms;
        if(data_&&path==data_->path&&now-data_->observed_us<=3'000'000)next=.25*ms+.75*data_->ms;
        data_=Rtt{next,path,now};return true;
    }
    std::optional<Rtt> read(std::uint64_t now)const{
        if(!data_||now<data_->observed_us||now-data_->observed_us>3'000'000)return std::nullopt;
        return data_;
    }
};
inline bool peer_rtt(const Rtt& r){return (r.path==RttPath::peer_direct||r.path==RttPath::peer_via_relay)&&std::isfinite(r.ms)&&r.ms>=0&&r.ms<=60000;}

// Plain UTF-8 player names, not markup. Reject malformed, control/bidi format,
// private-use and noncharacter scalars; bounded 64 bytes / 24 code points.
// This is display safety, not moderation or identity validation.
inline bool valid_name(const std::string& s){
    if(s.empty()||s.size()>64||s.front()==' '||s.back()==' ')return false;
    unsigned chars=0;bool visible=false;
    for(std::size_t i=0;i<s.size();){
        unsigned c=static_cast<unsigned char>(s[i++]),tail=0,min=0;
        if(c<0x80){}
        else if(c>=0xc2&&c<=0xdf){c&=31;tail=1;min=0x80;}
        else if(c>=0xe0&&c<=0xef){c&=15;tail=2;min=0x800;}
        else if(c>=0xf0&&c<=0xf4){c&=7;tail=3;min=0x10000;}
        else return false;
        if(tail>s.size()-i)return false;
        for(unsigned n=0;n<tail;++n){const unsigned t=static_cast<unsigned char>(s[i++]);if((t&0xc0)!=0x80)return false;c=(c<<6)|(t&63);}
        if(c<min||c>0x10ffff||(c>=0xd800&&c<=0xdfff)||c<32||(c>=0x7f&&c<=0x9f)||
           c==0xad||c==0x061c||c==0x180e||(c>=0x200b&&c<=0x200f)||(c>=0x2028&&c<=0x202e)||
           (c>=0x2060&&c<=0x206f)||c==0xfeff||(c>=0xe000&&c<=0xf8ff)||(c>=0xf0000&&c<=0x10fffd)||
           (c>=0xfdd0&&c<=0xfdef)||(c&0xffff)>=0xfffe||(c>=0xe0000&&c<=0xe007f))return false;
        if(c!=32&&c!=0xa0&&!(c>=0x2000&&c<=0x200a)&&c!=0x3000&&c!=0x1680&&c!=0x202f&&c!=0x205f)visible=true;
        if(++chars>24)return false;
    }
    return visible;
}
inline std::string name(const std::string& s,unsigned seat){return valid_name(s)?s:"Player "+std::to_string(seat+1);}
enum class NameMode { off, name, name_ping, name_ping_lives, name_ping_lives_health };
struct Settings {
    NameMode names=NameMode::name_ping_lives;
    unsigned scale=100; // percentage of resolution-relative base text height
    bool team_score=true,player_status=true,fps=false,ping=false,frame_time=false,high_contrast=true;
    bool valid()const{return names>=NameMode::off&&names<=NameMode::name_ping_lives_health&&scale>=75&&scale<=200;}
};
using SettingsBytes=std::vector<std::uint8_t>;
inline std::optional<SettingsBytes> encode(const Settings& s){
    if(!s.valid())return std::nullopt;
    unsigned flags=(s.team_score?1u:0)|(s.player_status?2u:0)|(s.fps?4u:0)|(s.ping?8u:0)|(s.frame_time?16u:0)|(s.high_contrast?32u:0);
    return SettingsBytes{'E','H','D',1,static_cast<std::uint8_t>(s.names),static_cast<std::uint8_t>(s.scale),static_cast<std::uint8_t>(flags)};
}
inline std::optional<Settings> decode(const SettingsBytes& b){
    if(b.size()!=7||b[0]!='E'||b[1]!='H'||b[2]!='D'||b[3]!=1||b[4]>static_cast<unsigned>(NameMode::name_ping_lives_health)||(b[6]&~63u))return std::nullopt;
    Settings s{static_cast<NameMode>(b[4]),b[5],bool(b[6]&1),bool(b[6]&2),bool(b[6]&4),bool(b[6]&8),bool(b[6]&16),bool(b[6]&32)};
    return s.valid()?std::optional<Settings>(s):std::nullopt;
}
struct Point {double x,y;};
struct Rect {double x,y,w,h;};
inline bool finite(Rect r){return std::isfinite(r.x)&&std::isfinite(r.y)&&std::isfinite(r.w)&&std::isfinite(r.h)&&r.w>0&&r.h>0&&std::isfinite(r.x+r.w)&&std::isfinite(r.y+r.h);}
inline bool contains(Rect outer,Rect inner){return finite(outer)&&finite(inner)&&inner.x>=outer.x&&inner.y>=outer.y&&inner.x+inner.w<=outer.x+outer.w&&inner.y+inner.h<=outer.y+outer.h;}
inline bool overlaps(Rect a,Rect b){return a.x<b.x+b.w&&a.x+a.w>b.x&&a.y<b.y+b.h&&a.y+a.h>b.y;}
struct Anchor {
    // Provided by verified current-view projection, in drawable pixels, not
    // guest addresses. Visibility includes occlusion if title can verify it.
    Point head;
    bool visible=false;
};
struct PlayerInfo {
    std::string display_name;
    std::optional<Rtt> latency; // relative to this client; never local self ping
    std::optional<Anchor> anchor;
};
struct Snapshot {
    std::array<Player,2> players;
    std::array<PlayerInfo,2> info;
    std::uint64_t team_score;
    unsigned local_seat;
    std::uint64_t captured_us;
    std::optional<FrameStats> frames;
    std::optional<Rtt> link;
};
// Must be constructed on the authority/current-view owner and copied across
// renderer threads. Local telemetry never mutates E01/E03 simulation.
inline Snapshot capture(const Session& s,std::array<PlayerInfo,2> info,unsigned local,std::uint64_t now,
                        std::optional<FrameStats> fps={},std::optional<Rtt> link={}){
    return {s.players(),std::move(info),s.score(),local,now,fps,link};
}
struct Color {unsigned r,g,b,a;};
struct Panel {
    Rect box;
    std::string text;
    unsigned text_px;
    Color background,foreground;
};
struct DrawList {std::vector<Panel> panels;unsigned omitted_labels=0;};
// Adapter must measure actual font at requested glyph size; no guessed Unicode
// widths. Text drawn literally, not interpreted as format strings or markup.
using Measure=std::function<std::optional<Point>(const std::string&,unsigned)>;
inline std::string rounded(double v){
    if(!std::isfinite(v)||v<0||v>60000)return "--";
    return std::to_string(static_cast<unsigned>(std::lround(v)));
}
inline std::string decimal_ms(double v){
    if(!std::isfinite(v)||v<0||v>60000)return "--";
    const auto tenths=static_cast<unsigned>(std::lround(v*10));
    return std::to_string(tenths/10)+"."+std::to_string(tenths%10);
}
inline std::optional<Rtt> fresh(std::optional<Rtt> r,std::uint64_t now){
    return r&&now>=r->observed_us&&now-r->observed_us<=3'000'000?r:std::nullopt;
}
inline std::string peer_text(const std::optional<Rtt>& r){
    if(!r||!peer_rtt(*r))return "-- ms";
    return rounded(r->ms)+" ms"+(r->path==RttPath::peer_via_relay?" relay":"");
}
inline std::string link_text(const std::optional<Rtt>& r){
    if(!r||!std::isfinite(r->ms)||r->ms<0||r->ms>60000)return "Ping --";
    switch(r->path){
        case RttPath::peer_direct:return "Ping "+rounded(r->ms)+" ms";
        case RttPath::peer_via_relay:return "Ping "+rounded(r->ms)+" ms (relay)";
        case RttPath::relay_link:return "Relay "+rounded(r->ms)+" ms";
        case RttPath::lobby_estimate:return "Lobby est. "+rounded(r->ms)+" ms";
    }
    return "Ping --";
}
inline std::string status(const Player& p){
    if(!p.connected)return "Disconnected";
    if(p.phase==Phase::spectator)return "Spectating";
    if(p.phase==Phase::respawn_pending)return "Respawning";
    return "HP "+std::to_string(std::min(p.health,100u))+"  Lives "+std::to_string(std::min(p.lives,999u));
}
inline DrawList compose(const Settings& cfg,const Snapshot& snap,Rect viewport,const Measure& measure){
    DrawList out;
    if(!cfg.valid()||snap.local_seat>=2||!finite(viewport)||viewport.w<160||viewport.h<120||viewport.w>16384||viewport.h>16384||!measure)return out;
    const unsigned text_px=std::max(12u,static_cast<unsigned>(std::lround(26*viewport.h/1080*cfg.scale/100)));
    const double gap=std::max(4.,text_px*.28),pad=std::max(5.,text_px*.38);
    Rect safe{viewport.x+gap,viewport.y+gap,viewport.w-2*gap,viewport.h-2*gap};
    const Color bg=cfg.high_contrast?Color{12,14,18,255}:Color{22,26,34,255},fg{255,255,255,255};
    auto dimensions=[&](const std::string& t)->std::optional<Point>{
        auto m=measure(t,text_px);
        if(!m||!std::isfinite(m->x)||!std::isfinite(m->y)||m->x<=0||m->y<=0||m->x+2*pad>safe.w||m->y+2*pad>safe.h)return std::nullopt;
        return Point{m->x+2*pad,m->y+2*pad};
    };
    auto add=[&](const std::string& t,Rect r)->bool{
        if(!contains(safe,r))return false;
        for(const auto& p:out.panels)if(overlaps(p.box,r))return false;
        out.panels.push_back({r,t,text_px,bg,fg});return true;
    };
    double left_y=safe.y,right_y=safe.y;
    auto edge=[&](const std::string& t,bool right){
        auto d=dimensions(t);if(!d)return;
        auto& y=right?right_y:left_y;
        if(add(t,{right?safe.x+safe.w-d->x:safe.x,y,d->x,d->y}))y+=d->y+gap;
    };
    if(cfg.team_score)edge("Team score "+std::to_string(snap.team_score),false);
    if(cfg.player_status)for(unsigned i=0;i<2;++i)edge(name(snap.info[i].display_name,i)+" | "+status(snap.players[i]),false);
    if(cfg.fps){
        std::string t="FPS --";
        if(snap.frames&&snap.frames->samples&&std::isfinite(snap.frames->presented_fps)&&snap.frames->presented_fps>0){
            t="FPS "+rounded(snap.frames->presented_fps);
            if(std::isfinite(snap.frames->real_fps)&&snap.frames->real_fps>=0&&snap.frames->real_fps+0.5<snap.frames->presented_fps)t+=" (real "+rounded(snap.frames->real_fps)+")";
        }
        edge(t,true);
    }
    if(cfg.frame_time)edge("Frame "+(snap.frames&&snap.frames->samples?decimal_ms(snap.frames->mean_present_ms):"--")+" ms",true);
    if(cfg.ping)edge(link_text(fresh(snap.link,snap.captured_us)),true);
    if(cfg.names==NameMode::off)return out;
    // Local first for deterministic overlap priority; if no room, disappear
    // instead of inventing an anchor or overlapping score/status/other labels.
    for(unsigned n=0;n<2;++n){
        const unsigned i=(snap.local_seat+n)%2;
        const auto& player=snap.players[i];const auto& inf=snap.info[i];
        if(!player.connected||player.phase!=Phase::playing||!inf.anchor||!inf.anchor->visible)continue;
        auto a=inf.anchor->head;
        if(!std::isfinite(a.x)||!std::isfinite(a.y)||a.x<safe.x||a.x>safe.x+safe.w||a.y<safe.y||a.y>safe.y+safe.h){++out.omitted_labels;continue;}
        std::string t=name(inf.display_name,i);
        if(cfg.names>=NameMode::name_ping&&i!=snap.local_seat)t+=" | "+peer_text(fresh(inf.latency,snap.captured_us));
        if(cfg.names>=NameMode::name_ping_lives)t+=" | Lives "+std::to_string(std::min(player.lives,999u));
        if(cfg.names>=NameMode::name_ping_lives_health)t+=" | HP "+std::to_string(std::min(player.health,100u));
        auto d=dimensions(t);if(!d){++out.omitted_labels;continue;}
        const double x=std::clamp(a.x-d->x/2,safe.x,safe.x+safe.w-d->x);
        const double y=a.y-gap-d->y;
        if(!add(t,{x,y,d->x,d->y}))++out.omitted_labels;
    }
    return out;
}
// Single producer on owner thread, immutable publication for render thread.
// Epoch/frame ID are local integration-owned identifiers. Exact match avoids
// rendering world labels over a different camera/frame or after detaching.
// Renderer must drain any acquired reference before its own teardown.
struct Published {
    std::uint64_t epoch,frame;
    Settings settings;
    Snapshot snapshot;
};
class Mailbox {
    std::shared_ptr<const Published> latest_;
    std::uint64_t epoch_=0,last_=0;
    bool active_=false;
public:
    bool begin(std::uint64_t epoch){
        if(!epoch||epoch<=epoch_)return false;
        epoch_=epoch;last_=0;active_=true;std::atomic_store(&latest_,std::shared_ptr<const Published>{});return true;
    }
    bool publish(Published value){
        if(!active_||!epoch_||value.epoch!=epoch_||!value.frame||value.frame<=last_||!value.settings.valid()||value.snapshot.local_seat>=2)return false;
        auto next=std::make_shared<const Published>(std::move(value));last_=next->frame;
        std::atomic_store(&latest_,std::move(next));return true;
    }
    std::shared_ptr<const Published> read(std::uint64_t epoch,std::uint64_t frame)const{
        auto p=std::atomic_load(&latest_);
        return p&&p->epoch==epoch&&p->frame==frame?p:std::shared_ptr<const Published>{};
    }
    void clear(){active_=false;std::atomic_store(&latest_,std::shared_ptr<const Published>{});}
};
} // namespace enh::hud
