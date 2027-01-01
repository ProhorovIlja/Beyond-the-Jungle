#pragma once
#include "hud.hpp"

namespace enh::modern_hud {
// Original presentation layout; no copied game graphics or guest offsets.
// Input fields must be obtained from a verified, current gameplay snapshot.
using hud::Rect;using hud::Point;using hud::Color;using hud::Measure;
enum class Role { score, health, lives, power_up, telemetry, nameplate };
struct PowerUp {
    std::string label; // authorized display name; not a hardcoded inventory
    std::optional<unsigned> count; // absent if no numeric count is supported
};
struct Inventory {
    bool verified=false;
    std::optional<PowerUp> selected;
};
struct Element {
    Role role;
    std::optional<unsigned> seat;
    Rect box,text_box;
    std::string text;
    unsigned text_px;
    Color background,foreground;
    std::optional<Rect> track,fill;
    Color track_color{72,72,76,255},fill_color{224,91,82,255};
    std::vector<Rect> icon; // original geometric boot mark; draw in foreground
};
struct Layout {
    // False means retain the existing native HUD, not partially replace it.
    bool ready=false;
    std::vector<Element> elements;
};
struct Input {
    hud::Snapshot state;
    bool verified=false;
    bool coop=false;
    Inventory inventory;
};
inline Layout compose(const hud::Settings& cfg,const Input& input,Rect viewport,const Measure& measure){
    const auto& s=input.state;
    if(!input.verified||!input.inventory.verified||!cfg.valid()||s.local_seat>=2||
       !hud::finite(viewport)||viewport.w<160||viewport.h<120||viewport.w>16384||viewport.h>16384||!measure)return {};
    const unsigned px=std::max(12u,static_cast<unsigned>(std::lround(26*viewport.h/1080*cfg.scale/100)));
    const double gap=std::max(4.,px*.35),pad=std::max(5.,px*.45);
    const Rect safe{viewport.x+gap,viewport.y+gap,viewport.w-2*gap,viewport.h-2*gap};
    const Color bg=cfg.high_contrast?Color{12,14,18,255}:Color{25,29,34,255},fg{255,255,255,255},gold{255,220,150,255};
    Layout out;
    auto measured=[&](const std::string& t)->std::optional<Point>{
        auto d=measure(t,px);
        if(!d||!std::isfinite(d->x)||!std::isfinite(d->y)||d->x<=0||d->y<=0||
           d->x+2*pad>safe.w||d->y+2*pad>safe.h)return {};
        return d;
    };
    auto make=[&](Role role,std::optional<unsigned> seat,std::string t,bool bar=false)->std::optional<Element>{
        auto d=measured(t);if(!d)return {};
        const bool boot=role==Role::lives;
        const double icon_width=boot?px+gap:0.;
        const double bw=std::max(d->x+2*pad+icon_width,bar?double(px)*8:0.);
        const double extra=bar?gap+std::max(4.,px*.34):0.;
        Element e{role,seat,{0,0,bw,d->y+2*pad+extra},{pad+icon_width,pad,d->x,d->y},std::move(t),px,bg,role==Role::score?gold:fg,{},{},{72,72,76,255},{224,91,82,255},{}};
        if(boot){
            const double u=std::min(double(px),d->y),x=pad,y=pad+(d->y-u)/2;
            e.icon={{x+u*.14,y+u*.08,u*.40,u*.65},{x+u*.14,y+u*.55,u*.72,u*.25},{x+u*.08,y+u*.80,u*.84,u*.12}};
        }
        if(bar){
            const auto v=s.players[*seat].health;
            if(v>100)return {};
            e.track=Rect{pad,pad+d->y+gap,bw-2*pad,std::max(4.,px*.34)};
            if(v)e.fill=Rect{e.track->x,e.track->y,e.track->w*v/100,e.track->h};
        }
        return e;
    };
    auto add=[&](Element e,double x,double y){
        e.box.x=x;e.box.y=y;e.text_box.x+=x;e.text_box.y+=y;
        if(e.track){e.track->x+=x;e.track->y+=y;}
        if(e.fill){e.fill->x+=x;e.fill->y+=y;}
        for(auto& r:e.icon){r.x+=x;r.y+=y;if(!hud::contains(e.box,r)||hud::overlaps(e.text_box,r))return false;}
        if(!hud::contains(safe,e.box)||!hud::contains(e.box,e.text_box)||
           (e.track&&!hud::contains(e.box,*e.track))||(e.fill&&(!e.track||!hud::contains(*e.track,*e.fill))))return false;
        for(const auto& old:out.elements)if(hud::overlaps(old.box,e.box))return false;
        out.elements.push_back(std::move(e));return true;
    };
    const auto local=s.local_seat;
    const unsigned seats=input.coop?2:1;
    std::vector<Element> health,lives;
    for(unsigned n=0;n<seats;++n){
        const unsigned i=(local+n)%2;
        const auto& p=s.players[i];
        if(p.health>100||p.lives>999)return {};
        const std::string prefix=input.coop?(n==0?"You: ":"Partner: "):"";
        bool bar=p.connected&&p.phase==Phase::playing;
        if(p.phase<Phase::playing||p.phase>Phase::respawn_pending)return {};
        std::string hp=bar?("Health "+std::to_string(p.health)+"%"):(!p.connected?"Disconnected":p.phase==Phase::spectator?"Spectating":"Respawning");
        if(cfg.player_status){
            auto a=make(Role::health,i,prefix+hp,bar);
            auto b=make(Role::lives,i,prefix+"Lives "+std::to_string(p.lives));
            if(!a||!b)return {};
            health.push_back(std::move(*a));lives.push_back(std::move(*b));
        }
    }
    std::optional<Element> score;
    if(cfg.team_score){
        score=make(Role::score,{},std::string(input.coop?"Team score ":"Score ")+std::to_string(s.team_score));
        if(!score)return {};
    }
    double lw=0,rw=0;
    for(const auto& e:health)lw=std::max(lw,e.box.w);
    for(const auto& e:lives)rw=std::max(rw,e.box.w);
    double top=safe.y, left_y=top,right_y=top;
    if(score){
        const double center=safe.x+(safe.w-score->box.w)/2;
        if(!add(*score,center,top))return {};
        // Standard: all three zones in one row. Narrow/large text: reserve
        // a separate centered score row, never shrink unreadably or overlap.
        if(lw+gap>center-safe.x||rw+gap>safe.x+safe.w-center-score->box.w)
            left_y=right_y=top+score->box.h+gap;
    }
    for(const auto& e:health){if(!add(e,safe.x,left_y))return {};left_y+=e.box.h+gap;}
    for(const auto& e:lives){if(!add(e,safe.x+safe.w-e.box.w,right_y))return {};right_y+=e.box.h+gap;}
    // Selected power-up at bottom-left. Use actual selected type and quantity;
    // a verified empty selection is not the same as unknown inventory.
    if(input.inventory.selected){
        const auto& p=*input.inventory.selected;
        if(!hud::valid_name(p.label)||(p.count&&*p.count>999999))return {};
        std::string t=p.label;if(p.count)t+=" x"+std::to_string(*p.count);
        auto e=make(Role::power_up,local,std::move(t));
        if(!e||!add(*e,safe.x,safe.y+safe.h-e->box.h))return {};
    }
    // Optional diagnostics in bottom-right; may be omitted on small screens.
    double bottom=safe.y+safe.h;
    auto diagnostic=[&](std::string t){
        auto e=make(Role::telemetry,{},std::move(t));
        if(e&&add(*e,safe.x+safe.w-e->box.w,bottom-e->box.h))bottom-=e->box.h+gap;
    };
    if(cfg.ping&&input.coop)diagnostic(hud::link_text(hud::fresh(s.link,s.captured_us)));
    if(cfg.fps){
        std::string t="FPS --";
        if(s.frames&&s.frames->samples&&std::isfinite(s.frames->presented_fps)&&s.frames->presented_fps>0){
            t="FPS "+hud::rounded(s.frames->presented_fps);
            if(std::isfinite(s.frames->real_fps)&&s.frames->real_fps>=0&&s.frames->real_fps+.5<s.frames->presented_fps)
                t+=" (real "+hud::rounded(s.frames->real_fps)+")";
        }
        diagnostic(t);
    }
    if(cfg.frame_time)diagnostic("Frame "+(s.frames&&s.frames->samples?hud::decimal_ms(s.frames->mean_present_ms):"--")+" ms");
    // Integrate existing E08 nameplate policy. Use only its nameplates, not
    // old corner/status panels. Exclude inactive second seat in single-player.
    if(cfg.names!=hud::NameMode::off){
        auto c=cfg;c.team_score=c.player_status=c.fps=c.ping=c.frame_time=false;
        auto frame=s;if(!input.coop){frame.players[1-local].connected=false;frame.info[1-local].anchor.reset();}
        const auto labels=hud::compose(c,frame,viewport,measure);
        for(const auto& p:labels.panels){
            Element e{Role::nameplate,{},p.box,{pad,pad,p.box.w-2*pad,p.box.h-2*pad},p.text,p.text_px,p.background,p.foreground,{},{},{72,72,76,255},{224,91,82,255},{}};
            // Existing E08 padding differs; remeasure using this layout.
            auto d=measured(p.text);if(!d)continue;
            e.text_box={std::max(0.,(p.box.w-d->x)/2),std::max(0.,(p.box.h-d->y)/2),d->x,d->y};
            add(std::move(e),p.box.x,p.box.y);
        }
    }
    out.ready=true;return out;
}
}
