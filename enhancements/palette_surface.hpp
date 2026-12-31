#pragma once
#include "appearance.hpp"

namespace enh::appearance {
// Original renderer-neutral color widget. No game textures or model data.
// Coordinates are drawable pixels, not SDL logical window units.
struct Layout {
    unsigned width,height;
    Rect ring,plane,selected;
    std::array<Rect,12> preset_cells;
    std::array<Rect,max_favorites> favorite_cells;
    static std::optional<Layout> make(unsigned w,unsigned h){
        if(w<320||h<240||w>1024||h>1024)return std::nullopt;
        const double diameter=std::min(w*.53,h*.89),side=diameter*.50;
        const double left=(w*.57-diameter)/2,top=(h-diameter)/2;
        Layout l{w,h,{left,top,diameter,diameter},{left+(diameter-side)/2,top+(diameter-side)/2,side,side},
            {w*.60,h*.045,w*.35,h*.15},{},{}};
        const double start=w*.60, cw=w*.35/4,ch=h*.055;
        for(unsigned n=0;n<l.preset_cells.size();++n)l.preset_cells[n]={start+(n%4)*cw,h*.23+(n/4)*ch,cw*.89,ch*.85};
        for(unsigned n=0;n<l.favorite_cells.size();++n)l.favorite_cells[n]={start+(n%4)*cw,h*.44+(n/4)*ch,cw*.89,ch*.85};
        return l;
    }
};
struct Image {unsigned width,height;std::vector<Rgb> pixels;};
inline std::optional<Image> render(const Layout& l,const Editor& e){
    auto expected=Layout::make(l.width,l.height);
    if(!expected)return std::nullopt;
    // Regenerate layout rather than trust external rectangle geometry.
    const auto& g=*expected;
    Image image{g.width,g.height,std::vector<Rgb>(std::size_t(g.width)*g.height,{21,24,32})};
    const auto h=e.selector();
    const double theta=h.h*3.14159265358979323846/180.;
    const double rx=g.ring.x+g.ring.w*(.5+.44*std::cos(theta)),ry=g.ring.y+g.ring.h*(.5+.44*std::sin(theta));
    const double px=g.plane.x+h.s*g.plane.w,py=g.plane.y+(1-h.v)*g.plane.h;
    const auto chosen=e.active_part()?e.draft().colors[static_cast<unsigned>(*e.active_part())]:std::optional<Rgb>{};
    auto checker=[](unsigned x,unsigned y){return (x/8+y/8)%2?Rgb{91,96,109}:Rgb{57,62,73};};
    for(unsigned y=0;y<g.height;++y)for(unsigned x=0;x<g.width;++x){
        const double cx=x+.5,cy=y+.5;
        auto& dst=image.pixels[std::size_t(y)*g.width+x];
        if(auto hue=ring_hue(g.ring,cx,cy))dst=*rgb({*hue,1,1});
        if(auto c=plane_color(g.plane,cx,cy,h.h))dst=*rgb(*c);
        if(g.selected.contains(cx,cy))dst=chosen?*chosen:checker(x,y);
        for(unsigned n=0;n<g.preset_cells.size();++n)if(g.preset_cells[n].contains(cx,cy)){dst=presets[n];break;}
        for(unsigned n=0;n<g.favorite_cells.size();++n)if(g.favorite_cells[n].contains(cx,cy)){
            dst=n<e.draft().favorites.size()?e.draft().favorites[n]:Rgb{35,39,49};break;
        }
        // Focus ring for swatch navigation; parent draws textual labels.
        const Rect* focus=nullptr;
        if(e.zone()==Zone::presets&&e.swatch()<g.preset_cells.size())focus=&g.preset_cells[e.swatch()];
        if(e.zone()==Zone::favorites&&e.swatch()<e.draft().favorites.size())focus=&g.favorite_cells[e.swatch()];
        if(focus&&cx>=focus->x-2&&cx<=focus->x+focus->w+2&&cy>=focus->y-2&&cy<=focus->y+focus->h+2&&!focus->contains(cx,cy))dst={232,235,242};
        // Double contrasting markers stay visible over dark/light colors.
        const auto marker=[&](double mx,double my,bool focused){
            const auto d=std::hypot(cx-mx,cy-my);
            if(d>=4&&d<6)dst={255,255,255};else if(d>=6&&d<(focused?9:8))dst={0,0,0};
        };
        if(e.active_part()){marker(rx,ry,e.zone()==Zone::hue_ring);marker(px,py,e.zone()==Zone::color_plane);}
    }
    return image;
}
inline bool click(Editor& e,const Layout& l,double x,double y){
    auto safe=Layout::make(l.width,l.height);if(!safe)return false;
    const auto& g=*safe;
    if(g.plane.contains(x,y))return e.pointer_down(Zone::color_plane,g.plane,x,y);
    if(ring_hue(g.ring,x,y))return e.pointer_down(Zone::hue_ring,g.ring,x,y);
    for(unsigned n=0;n<g.preset_cells.size();++n)if(g.preset_cells[n].contains(x,y)){
        e.focus(Zone::presets);return e.choose_swatch(n);
    }
    for(unsigned n=0;n<g.favorite_cells.size();++n)if(g.favorite_cells[n].contains(x,y)){
        e.focus(Zone::favorites);return e.choose_swatch(n);
    }
    return false;
}
}
