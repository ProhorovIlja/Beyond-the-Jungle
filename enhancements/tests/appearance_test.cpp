#include "../appearance_codec.hpp"
#include "../palette_surface.hpp"
#include <iostream>
using namespace enh;
using namespace enh::appearance;
#define CHECK(x) do{++checks;if(!(x)){std::cerr<<"failed "<<__LINE__<<": "<<#x<<'\n';return 1;}}while(0)
int main(){
    unsigned checks=0;
    for(unsigned r=0;r<256;r+=17)for(unsigned g=0;g<256;g+=17)for(unsigned b=0;b<256;b+=17){
        Rgb c{r,g,b};auto back=rgb(hsv(c));CHECK(back&&same(*back,c));
    }
    Editor disabled(0);CHECK(!disabled.active_part());CHECK(!disabled.set_color({1,2,3}));CHECK(!disabled.select_part(Part::tool));
    Profile initial;initial.colors[static_cast<unsigned>(Part::hair)]=Rgb{40,50,60};
    Editor e((1u<<static_cast<unsigned>(Part::clothing))|(1u<<static_cast<unsigned>(Part::tool)),initial);
    CHECK(e.active_part()==Part::clothing);CHECK(!e.select_part(Part::hair));CHECK(!e.select_part(static_cast<Part>(99)));
    CHECK(!preview(e).colors[static_cast<unsigned>(Part::hair)]);CHECK(e.draft().colors[static_cast<unsigned>(Part::hair)].has_value());
    CHECK(e.set_color({12,34,56}));CHECK(!e.set_color({256,0,0}));CHECK(e.add_favorite());CHECK(!e.add_favorite());
    CHECK(e.select_part(Part::tool));CHECK(!e.draft().colors[static_cast<unsigned>(Part::tool)]);
    CHECK(e.set_color({255,0,0}));CHECK(e.add_favorite());e.apply();
    CHECK(e.reset_part());CHECK(!e.draft().colors[static_cast<unsigned>(Part::tool)]);e.cancel();
    CHECK(same(*e.draft().colors[static_cast<unsigned>(Part::tool)],Rgb{255,0,0}));
    CHECK(e.focus(Zone::favorites));CHECK(e.choose_swatch(0));CHECK(same(*e.draft().colors[static_cast<unsigned>(Part::tool)],Rgb{12,34,56}));
    CHECK(e.direction(input::Action::left));CHECK(e.swatch()==1);CHECK(e.choose_swatch(e.swatch()));
    CHECK(e.remove_favorite(0));CHECK(e.draft().favorites.size()==1);e.cancel();CHECK(e.draft().favorites.size()==2);
    CHECK(e.focus(Zone::presets));CHECK(e.choose_swatch(0));CHECK(same(*e.draft().colors[static_cast<unsigned>(Part::tool)],Rgb{255,255,255}));
    CHECK(!e.choose_swatch(12));CHECK(!e.focus(static_cast<Zone>(99)));
    Rect ring{0,0,200,200},plane{50,50,100,100};
    CHECK(ring_hue(ring,190,100)==0);CHECK(ring_hue(ring,100,190)==90);
    CHECK(ring_hue(ring,10,100)==180);CHECK(ring_hue(ring,100,10)==270);
    CHECK(!ring_hue(ring,100,100));CHECK(!ring_hue(ring,200,200));
    CHECK(!ring_hue({0,0,0,10},0,0));CHECK(!ring_hue({0,0,std::numeric_limits<double>::denorm_min(),1},0,.5));
    CHECK(!plane_color(plane,40,50,0));CHECK(!plane_color(plane,50,50,NAN));
    CHECK(e.pointer_down(Zone::hue_ring,ring,100,190));CHECK(e.selector().h==90);
    CHECK(e.pointer_move(ring,10,100));CHECK(e.selector().h==180);CHECK(!e.pointer_move(ring,100,100));e.pointer_up();
    CHECK(!e.pointer_move(ring,10,100));CHECK(e.pointer_down(Zone::color_plane,plane,150,50));
    CHECK(same(*e.draft().colors[static_cast<unsigned>(Part::tool)],Rgb{0,255,255}));
    CHECK(e.pointer_move(plane,-50,999));CHECK(e.selector().s==0&&e.selector().v==0);e.pointer_up();
    CHECK(e.focus(Zone::color_plane));CHECK(e.adjust(1,-1,.25));CHECK(e.selector().s==.25&&e.selector().v==.25);
    CHECK(!e.adjust(NAN,0,.1));CHECK(!e.adjust(1,0,1));CHECK(!e.adjust(2,0,.1));
    CHECK(e.direction(input::Action::right));CHECK(e.selector().s>.25);
    CHECK(e.focus(Zone::hue_ring));const auto hue=e.selector().h;CHECK(e.adjust(1,0,.1,true));CHECK(e.selector().h==hue+4.5);
    CHECK(e.adjust(-1,0,.1,true));CHECK(e.selector().h==hue);
    e.apply();auto b=encode(e.committed());CHECK(b.has_value());auto p=decode(*b);CHECK(p.has_value()&&encode(*p)==b);
    for(std::size_t n=0;n<b->size();++n){Bytes truncated(b->begin(),b->begin()+n);CHECK(!decode(truncated));}
    auto bad=*b;bad[4]|=0x80;CHECK(!decode(bad));bad=*b;bad[3]=2;CHECK(!decode(bad));bad=*b;bad[5]=33;CHECK(!decode(bad));
    Profile dup;dup.favorites={{1,2,3},{1,2,3}};CHECK(!encode(dup));
    Profile full;for(unsigned i=0;i<32;++i)full.favorites.push_back({i,0,0});Editor f(all_parts,full);
    CHECK(f.set_color({99,0,0}));CHECK(!f.add_favorite());CHECK(f.remove_favorite(31));CHECK(f.add_favorite());
    CHECK(!Layout::make(319,240));CHECK(!Layout::make(1025,240));auto l=Layout::make(512,384);CHECK(l.has_value());
    auto img=render(*l,e);CHECK(img&&img->pixels.size()==512*384);
    auto cell=l->preset_cells[2];CHECK(click(e,*l,cell.x+cell.w/2,cell.y+cell.h/2));CHECK(same(*e.draft().colors[static_cast<unsigned>(Part::tool)],presets[2]));
    img=render(*l,e);CHECK(img.has_value());
    const unsigned cx=static_cast<unsigned>(cell.x+cell.w/2),cy=static_cast<unsigned>(cell.y+cell.h/2);
    CHECK(same(img->pixels[cy*img->width+cx],presets[2]));
    CHECK(!click(e,*l,0,0));CHECK(click(e,*l,l->plane.x+l->plane.w/2,l->plane.y+l->plane.h/2));
    CHECK(e.selector().s==.5&&e.selector().v==.5);
    std::cout<<"APPEARANCE_PASS checks="<<checks<<'\n';
}
