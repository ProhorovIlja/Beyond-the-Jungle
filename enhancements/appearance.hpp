#pragma once
#include "core.hpp"
#include "input_router.hpp"
#include <cstddef>
#include <cstdint>
#include <limits>
#include <utility>

namespace enh::appearance {
// Stable logical slots, not game material IDs. The authorized renderer adapter
// advertises only independently recolorable parts it has actually validated.
enum class Part : unsigned { clothing, trousers, skin, hair, eyes, footwear, tool, count };
constexpr unsigned part_count=static_cast<unsigned>(Part::count);
constexpr unsigned all_parts=(1u<<part_count)-1;
constexpr unsigned max_favorites=32;
inline bool valid(Part p){return static_cast<unsigned>(p)<part_count;}
inline bool valid(Rgb c){return c.r<=255&&c.g<=255&&c.b<=255;}
inline bool same(Rgb a,Rgb b){return a.r==b.r&&a.g==b.g&&a.b==b.b;}
inline bool same(std::optional<Rgb> a,std::optional<Rgb> b){return a.has_value()==b.has_value()&&(!a||same(*a,*b));}
inline Hsv hsv(Rgb c,double remembered_hue=0){
    if(!valid(c))return {};
    const double r=c.r/255.,g=c.g/255.,b=c.b/255.;
    const double high=std::max({r,g,b}),low=std::min({r,g,b}),d=high-low;
    double h=std::isfinite(remembered_hue)?std::fmod(remembered_hue,360.):0;
    if(d>0){
        if(high==r)h=60*std::fmod((g-b)/d,6.);
        else if(high==g)h=60*((b-r)/d+2.);
        else h=60*((r-g)/d+4.);
    }
    if(h<0)h+=360;
    return {h,high==0?0:d/high,high};
}
struct Profile {
    // nullopt means leave native appearance unchanged, not black.
    std::array<std::optional<Rgb>,part_count> colors{};
    std::vector<Rgb> favorites;
    bool valid_contents()const{
        if(favorites.size()>max_favorites)return false;
        for(auto c:colors)if(c&&!valid(*c))return false;
        for(std::size_t i=0;i<favorites.size();++i){
            if(!valid(favorites[i]))return false;
            for(std::size_t j=0;j<i;++j)if(same(favorites[i],favorites[j]))return false;
        }
        return true;
    }
};
enum class Zone { hue_ring, color_plane, presets, favorites };
struct Rect {
    double x,y,w,h;
    bool valid_rect()const{return std::isfinite(x)&&std::isfinite(y)&&std::isfinite(w)&&std::isfinite(h)&&w>0&&h>0&&std::isfinite(x+w)&&std::isfinite(y+h);}
    bool contains(double px,double py)const{return valid_rect()&&std::isfinite(px)&&std::isfinite(py)&&px>=x&&px<=x+w&&py>=y&&py<=y+h;}
};
inline std::optional<double> ring_hue(Rect area,double x,double y){
    if(!area.contains(x,y))return std::nullopt;
    const double outer=std::min(area.w,area.h)/2;
    if(outer<=0||!std::isfinite(outer))return std::nullopt;
    const double dx=(x-(area.x+area.w/2))/outer,dy=(y-(area.y+area.h/2))/outer;
    const double radius=std::hypot(dx,dy);
    if(!std::isfinite(radius)||radius<.76||radius>1)return std::nullopt;
    const double degrees=std::atan2(dy,dx)*(180./3.14159265358979323846);
    const double hue=degrees<0?degrees+360:degrees;
    return hue>=360?0:hue;
}
inline std::optional<Hsv> plane_color(Rect area,double x,double y,double hue,bool drag=false){
    if(!area.valid_rect()||!std::isfinite(x)||!std::isfinite(y)||!std::isfinite(hue)||hue<0||hue>=360)return std::nullopt;
    if(!drag&&!area.contains(x,y))return std::nullopt;
    return Hsv{hue,std::clamp((x-area.x)/area.w,0.,1.),1.-std::clamp((y-area.y)/area.h,0.,1.)};
}
inline const std::array<Rgb,12> presets={{{255,255,255},{0,0,0},{235,52,64},{255,132,34},{247,211,61},{51,177,89},{30,182,193},{52,112,231},{115,76,211},{226,79,165},{143,91,54},{128,128,128}}};

class Editor {
    Profile committed_,draft_;
    unsigned supported_=0;
    std::optional<Part> active_;
    Hsv selector_{0,1,1};
    Zone zone_=Zone::color_plane;
    std::optional<Zone> drag_;
    std::size_t swatch_=0;
    bool supported(Part p)const{return valid(p)&&(supported_&(1u<<static_cast<unsigned>(p)));}
    bool set_selector(Hsv c){
        if(!active_||!supported(*active_)||!std::isfinite(c.h)||!std::isfinite(c.s)||!std::isfinite(c.v)||c.h<0||c.h>=360||c.s<0||c.s>1||c.v<0||c.v>1)return false;
        auto color=rgb(c);if(!color)return false;
        selector_=c;draft_.colors[static_cast<unsigned>(*active_)]=*color;return true;
    }
    std::size_t count()const{return zone_==Zone::presets?presets.size():zone_==Zone::favorites?draft_.favorites.size():0;}
public:
    // Only capability mask supplied by renderer can enable part edits. Load
    // unsupported saved colors unchanged for future compatible adapters.
    explicit Editor(unsigned supported_mask,Profile initial={}):
        committed_(initial.valid_contents()?std::move(initial):Profile{}),
        draft_(committed_),supported_(supported_mask&all_parts){
        for(unsigned n=0;n<part_count;++n)if(select_part(static_cast<Part>(n)))break;
    }
    unsigned capabilities()const{return supported_;}
    std::optional<Part> active_part()const{return active_;}
    const Profile& draft()const{return draft_;}
    const Profile& committed()const{return committed_;}
    Hsv selector()const{return selector_;}
    Zone zone()const{return zone_;}
    std::size_t swatch()const{return swatch_;}
    bool select_part(Part p){
        if(!supported(p))return false;
        active_=p;drag_.reset();
        auto c=draft_.colors[static_cast<unsigned>(p)];
        selector_=c?hsv(*c,selector_.h):Hsv{0,1,1};return true;
    }
    bool set_color(Rgb color){
        if(!active_||!supported(*active_)||!valid(color))return false;
        // Exact RGB stays intact; HSV is only editor cursor representation.
        selector_=hsv(color,selector_.h);draft_.colors[static_cast<unsigned>(*active_)]=color;return true;
    }
    bool reset_part(){
        if(!active_)return false;
        draft_.colors[static_cast<unsigned>(*active_)].reset();selector_={0,1,1};return true;
    }
    bool focus(Zone z){
        if(z<Zone::hue_ring||z>Zone::favorites)return false;
        zone_=z;swatch_=0;drag_.reset();return true;
    }
    bool pointer_down(Zone z,Rect area,double x,double y){
        if(!active_)return false;
        if(z==Zone::hue_ring){
            auto h=ring_hue(area,x,y);if(!h)return false;auto c=selector_;c.h=*h;
            if(!set_selector(c))return false;
        }else if(z==Zone::color_plane){
            auto c=plane_color(area,x,y,selector_.h);if(!c||!set_selector(*c))return false;
        }else return false;
        zone_=z;drag_=z;return true;
    }
    bool pointer_move(Rect area,double x,double y){
        if(!drag_)return false;
        if(*drag_==Zone::color_plane){auto c=plane_color(area,x,y,selector_.h,true);return c&&set_selector(*c);}
        // Continue rotating while dragging outside the ring, ignoring center.
        if(!area.valid_rect()||!std::isfinite(x)||!std::isfinite(y))return false;
        const double dx=x-(area.x+area.w/2),dy=y-(area.y+area.h/2);
        if(!std::isfinite(dx)||!std::isfinite(dy)||std::hypot(dx,dy)<std::min(area.w,area.h)*.04)return false;
        auto c=selector_;c.h=std::atan2(dy,dx)*(180./3.14159265358979323846);if(c.h<0)c.h+=360;if(c.h>=360)c.h=0;
        return set_selector(c);
    }
    void pointer_up(){drag_.reset();}
    bool adjust(double x,double y,double seconds,bool fine=false){
        if(!active_||!std::isfinite(x)||!std::isfinite(y)||!std::isfinite(seconds)||seconds<=0||seconds>.25||std::abs(x)>1||std::abs(y)>1||(x==0&&y==0))return false;
        auto c=selector_;const double speed=fine?.25:1.;
        if(zone_==Zone::hue_ring){
            if(x==0)return false;
            c.h=std::fmod(c.h+x*180*seconds*speed,360.);if(c.h<0)c.h+=360;
        }else if(zone_==Zone::color_plane){
            c.s=std::clamp(c.s+x*seconds*speed,0.,1.);c.v=std::clamp(c.v-y*seconds*speed,0.,1.);
        }else return false;
        return set_selector(c);
    }
    // D-pad/keyboard directions are supplied by E05's edge/repeat layer.
    bool direction(input::Action direction,bool fine=false){
        using A=input::Action;
        if(direction!=A::left&&direction!=A::right&&direction!=A::up&&direction!=A::down)return false;
        const int sign=(direction==A::left||direction==A::up)?-1:1;
        if(zone_==Zone::presets||zone_==Zone::favorites){
            auto n=count();if(!n)return false;
            swatch_=sign<0?(swatch_+n-1)%n:(swatch_+1)%n;return true;
        }
        if(zone_==Zone::hue_ring)return adjust(sign,0,1./60.,fine);
        return adjust(direction==A::left||direction==A::right?sign:0,
                      direction==A::up||direction==A::down?sign:0,1./60.,fine);
    }
    bool choose_swatch(std::size_t index){
        if(index>=count())return false;
        if(!set_color(zone_==Zone::presets?presets[index]:draft_.favorites[index]))return false;
        swatch_=index;return true;
    }
    bool add_favorite(){
        if(!active_)return false;
        auto color=draft_.colors[static_cast<unsigned>(*active_)];if(!color||draft_.favorites.size()>=max_favorites)return false;
        for(auto x:draft_.favorites)if(same(x,*color))return false;
        draft_.favorites.push_back(*color);return true;
    }
    bool remove_favorite(std::size_t i){
        if(i>=draft_.favorites.size())return false;
        draft_.favorites.erase(draft_.favorites.begin()+static_cast<std::ptrdiff_t>(i));swatch_=0;return true;
    }
    void apply(){committed_=draft_;drag_.reset();}
    void cancel(){draft_=committed_;drag_.reset();swatch_=0;if(active_)select_part(*active_);}
};
// Draw-only immutable copy: adapter publishes this across the render-thread
// boundary, and must independently map slot -> authorized material identity.
struct Preview {unsigned capabilities;std::array<std::optional<Rgb>,part_count> colors;};
inline Preview preview(const Editor& e){
    Preview p{e.capabilities(),e.draft().colors};
    for(unsigned n=0;n<part_count;++n)if(!(p.capabilities&(1u<<n)))p.colors[n].reset();
    return p;
}
} // namespace enh::appearance
