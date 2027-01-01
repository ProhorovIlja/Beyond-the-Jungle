#include "../modern_hud.hpp"
#include "../local_audio.hpp"
#include <iostream>
using namespace enh;
using namespace enh::modern_hud;
#define CHECK(x) do{++checks;if(!(x)){std::cerr<<#x<<" line "<<__LINE__<<'\n';return 1;}}while(0)
static std::optional<Point> measure(const std::string& s,unsigned px){return Point{double(s.size())*px*.52,double(px)};}
static const Element* find(const Layout& l,Role role,unsigned seat=2){
    for(const auto& e:l.elements){if(e.role==role&&(seat==2||e.seat==seat))return &e;}return nullptr;
}
int main(){
 unsigned checks=0;Session game;game.collect(0,1,12345);game.damage(0,25);game.damage(1,80);
 Input in{hud::capture(game,{},0,100),true,true,{true,PowerUp{"Bomb",3}}};
 hud::Settings cfg;cfg.names=hud::NameMode::off;cfg.ping=true;cfg.fps=true;cfg.frame_time=true;
 Rect v{0,0,1920,1080};auto l=compose(cfg,in,v,measure);CHECK(l.ready);
 auto s=find(l,Role::score);auto h=find(l,Role::health,0);auto partner=find(l,Role::health,1);auto lives=find(l,Role::lives,0);auto power=find(l,Role::power_up);
 CHECK(s&&h&&partner&&lives&&power);CHECK(s->text=="Team score 12345");CHECK(std::abs(s->box.x+s->box.w/2-960)<1e-8);
 CHECK(h->box.x<v.w/4&&h->track&&h->fill);CHECK(std::abs(h->fill->w/h->track->w-.75)<1e-8);CHECK(std::abs(partner->fill->w/partner->track->w-.2)<1e-8);
 CHECK(lives->box.x>v.w/2&&lives->icon.size()==3);CHECK(power->box.x<v.w/2&&power->box.y>v.h/2&&power->text=="Bomb x3");
 CHECK(find(l,Role::telemetry));CHECK(std::string(enh::audio::menu_label)=="Music Player");
 for(auto sz:{Point{1920,1080},Point{3440,1440},Point{1280,720},Point{1024,768},Point{3840,2160},Point{640,480}}){
   for(unsigned scale:{75u,100u,150u,200u}){
     cfg.scale=scale;Rect vp{17,35,sz.x,sz.y};auto a=compose(cfg,in,vp,measure);
     CHECK(a.ready||a.elements.empty());
     if(!a.ready)continue;
     CHECK(find(a,Role::score)&&find(a,Role::health,0)&&find(a,Role::lives,0)&&find(a,Role::power_up));
     for(std::size_t i=0;i<a.elements.size();++i){
       auto& e=a.elements[i];CHECK(hud::contains(vp,e.box));CHECK(hud::contains(e.box,e.text_box));
       for(const auto& icon:e.icon){CHECK(hud::contains(e.box,icon));CHECK(!hud::overlaps(icon,e.text_box));}
       if(e.track)CHECK(hud::contains(e.box,*e.track));
       if(e.fill)CHECK(e.track&&hud::contains(*e.track,*e.fill));
       for(std::size_t j=0;j<i;++j)CHECK(!hud::overlaps(e.box,a.elements[j].box));
     }
   }
 }
 cfg.scale=100;cfg.names=hud::NameMode::name_ping_lives;
 in.state.info[0]={"Ilja",{},hud::Anchor{{900,600},true}};
 in.state.info[1]={"Friend",hud::Rtt{42,hud::RttPath::peer_direct,90},hud::Anchor{{1400,600},true}};
 l=compose(cfg,in,v,measure);CHECK(l.ready);
 unsigned labels=0;for(const auto& e:l.elements)if(e.role==Role::nameplate){++labels;if(e.text.find("Friend")!=std::string::npos)CHECK(e.text.find("42 ms")!=std::string::npos);}
 CHECK(labels==2);
 in.state.info[0].anchor=hud::Anchor{{100,35},true};l=compose(cfg,in,v,measure);CHECK(l.ready);
 for(const auto& e:l.elements)if(e.role==Role::nameplate)CHECK(e.text.find("Ilja")==std::string::npos);
 cfg.names=hud::NameMode::off;
 cfg.scale=100;in.coop=false;in.state.local_seat=1;l=compose(cfg,in,v,measure);CHECK(l.ready&&find(l,Role::health,1)&&!find(l,Role::health,0)&&!find(l,Role::lives,0));
 CHECK(find(l,Role::score)->text=="Score 12345");in.inventory.selected=PowerUp{"Boomerang",{}};l=compose(cfg,in,v,measure);CHECK(find(l,Role::power_up)->text=="Boomerang");
 in.inventory.selected=PowerUp{"Bomb",0};l=compose(cfg,in,v,measure);CHECK(find(l,Role::power_up)->text=="Bomb x0");
 in.inventory.selected.reset();l=compose(cfg,in,v,measure);CHECK(l.ready&&!find(l,Role::power_up));in.inventory.verified=false;CHECK(!compose(cfg,in,v,measure).ready);in.inventory.verified=true;
 in.state.players[1].connected=false;l=compose(cfg,in,v,measure);CHECK(l.ready&&!find(l,Role::health,1)->track&&find(l,Role::health,1)->text=="Disconnected");
 in.verified=false;CHECK(!compose(cfg,in,v,measure).ready);in.verified=true;
 in.inventory.selected=PowerUp{"Bad\nname",1};CHECK(!compose(cfg,in,v,measure).ready);
 in.inventory.selected.reset();in.state.players[1].health=101;CHECK(!compose(cfg,in,v,measure).ready);
 in.state.players[1].health=20;cfg.scale=200;auto tiny=compose(cfg,in,{0,0,160,120},[](const std::string&,unsigned){return std::optional<Point>{{1000,1000}};});CHECK(!tiny.ready&&tiny.elements.empty());
 std::cout<<"MODERN_HUD_PASS checks="<<checks<<'\n';
}
