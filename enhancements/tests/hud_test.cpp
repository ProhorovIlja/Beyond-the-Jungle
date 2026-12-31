#include "../hud.hpp"
#include <iostream>
#include <thread>
#include <atomic>
using namespace enh;
using namespace enh::hud;
#define CHECK(x) do{++checks;if(!(x)){std::cerr<<"failed "<<__LINE__<<": "<<#x<<'\n';return 1;}}while(0)
static std::optional<Point> measure(const std::string& s,unsigned px){return Point{s.size()*px*.53,px*1.25};}
static bool has(const DrawList& d,const std::string& s){for(const auto& p:d.panels)if(p.text.find(s)!=std::string::npos)return true;return false;}
int main(){
    unsigned checks=0;FrameMeter fm;CHECK(!fm.read(0));CHECK(fm.present(0));CHECK(!fm.present(0));
    for(unsigned n=1;n<=60;++n)CHECK(fm.present(n*16667));
    auto f=fm.read(60*16667);CHECK(f&&std::abs(f->presented_fps-60)<.01&&std::abs(f->real_fps-60)<.01);
    CHECK(!fm.read(60*16667+1'000'001));CHECK(!fm.present(10));CHECK(fm.present(4'000'000));CHECK(!fm.read(4'000'000));
    fm.reset();CHECK(fm.present(0));for(unsigned n=1;n<=120;++n)CHECK(fm.present(n*8333,n%2==1));
    f=fm.read(120*8333);CHECK(f&&std::abs(f->presented_fps-120)<.02&&std::abs(f->real_fps-60)<.02);
    CHECK(!fm.read(0));fm.reset();for(unsigned n=0;n<2000;++n)CHECK(fm.present(n*500));
    f=fm.read(1999*500);CHECK(f&&f->samples==511);
    RttMeter r;CHECK(!r.read(0));CHECK(!r.sample(-1,RttPath::peer_direct,0));CHECK(!r.sample(NAN,RttPath::peer_direct,0));
    CHECK(r.sample(40,RttPath::peer_direct,1));CHECK(r.sample(80,RttPath::peer_direct,2));CHECK(r.read(2)->ms==50);
    CHECK(!r.sample(100,RttPath::peer_direct,2));CHECK(!r.read(3'000'003));
    CHECK(r.sample(70,RttPath::peer_via_relay,5));CHECK(r.read(5)->ms==70);CHECK(peer_rtt(*r.read(5)));
    CHECK(r.sample(20,RttPath::relay_link,6));CHECK(!peer_rtt(*r.read(6)));CHECK(link_text(r.read(6))=="Relay 20 ms");
    CHECK(r.sample(30,RttPath::lobby_estimate,7));CHECK(link_text(r.read(7))=="Lobby est. 30 ms");CHECK(peer_text(r.read(7))=="-- ms");r.reset();CHECK(!r.read(7));
    CHECK(valid_name("Ilja"));CHECK(valid_name("Илья"));CHECK(valid_name("日本語"));CHECK(valid_name("A B"));
    CHECK(!valid_name(""));CHECK(!valid_name(" "));CHECK(!valid_name("bad\nname"));CHECK(!valid_name("A\xE2\x80\xAE" "B"));
    CHECK(!valid_name(std::string("\xC0\x80",2)));CHECK(!valid_name(std::string("\xED\xA0\x80",3)));
    CHECK(!valid_name(std::string("\xF4\x90\x80\x80",4)));CHECK(!valid_name(std::string(25,'a')));CHECK(!valid_name("\xC2\xA0"));
    CHECK(name("bad\n",1)=="Player 2");CHECK(decimal_ms(16.666)=="16.7");
    Settings cfg;cfg.fps=true;cfg.ping=true;cfg.frame_time=true;auto bytes=encode(cfg);
    CHECK(bytes&&decode(*bytes)&&encode(*decode(*bytes))==bytes);
    for(std::size_t n=0;n<bytes->size();++n){SettingsBytes cut(bytes->begin(),bytes->begin()+n);CHECK(!decode(cut));}
    auto bad=*bytes;bad[3]=2;CHECK(!decode(bad));bad=*bytes;bad[5]=74;CHECK(!decode(bad));bad=*bytes;bad[6]|=128;CHECK(!decode(bad));
    Session game;CHECK(game.collect(0,100,1234,2));CHECK(game.damage(1,25));
    std::array<PlayerInfo,2> info{{{"Host",{},Anchor{{500,500},true}},{"Guest",Rtt{42,RttPath::peer_direct,0},Anchor{{1100,700},true}}}};
    auto snap=capture(game,info,0,0,FrameStats{60,60,16.666,60},Rtt{42,RttPath::peer_direct,0});
    Rect screen{0,0,1920,1080};auto d=compose(cfg,snap,screen,measure);
    CHECK(has(d,"Team score 1234"));CHECK(has(d,"Host | HP 100  Lives 5"));CHECK(has(d,"Guest | HP 75  Lives 5"));
    CHECK(has(d,"FPS 60"));CHECK(has(d,"Frame 16.7 ms"));CHECK(has(d,"Ping 42 ms"));
    CHECK(has(d,"Guest | 42 ms | Lives 5"));CHECK(!has(d,"Host | 42 ms"));CHECK(d.omitted_labels==0);
    for(std::size_t n=0;n<d.panels.size();++n){CHECK(contains(screen,d.panels[n].box));for(std::size_t j=0;j<n;++j)CHECK(!overlaps(d.panels[n].box,d.panels[j].box));}
    snap.captured_us=3'000'001;d=compose(cfg,snap,screen,measure);CHECK(has(d,"Ping --"));CHECK(has(d,"Guest | -- ms | Lives 5"));snap.captured_us=0;
    cfg.names=NameMode::name;d=compose(cfg,snap,screen,measure);CHECK(!has(d,"Guest | 42 ms"));CHECK(has(d,"Guest"));
    cfg.names=NameMode::name_ping_lives_health;d=compose(cfg,snap,screen,measure);CHECK(has(d,"Guest | 42 ms | Lives 5 | HP 75"));
    cfg.names=NameMode::off;d=compose(cfg,snap,screen,measure);CHECK(!has(d,"Guest | 42 ms"));
    cfg.names=NameMode::name_ping;snap.info[1].latency=Rtt{20,RttPath::relay_link,0};d=compose(cfg,snap,screen,measure);CHECK(has(d,"Guest | -- ms"));
    snap.info[1].anchor=Anchor{{500,500},true};d=compose(cfg,snap,screen,measure);CHECK(d.omitted_labels==1);
    snap.info[1].anchor=Anchor{{4000,500},true};d=compose(cfg,snap,screen,measure);CHECK(d.omitted_labels==1);
    snap.info[1].anchor=Anchor{{1100,700},false};d=compose(cfg,snap,screen,measure);CHECK(!has(d,"Guest | -- ms"));
    snap.info[1].anchor=Anchor{{1100,700},true};snap.players[1].phase=Phase::spectator;
    d=compose(cfg,snap,screen,measure);CHECK(has(d,"Guest | Spectating"));CHECK(!has(d,"Guest | -- ms"));
    snap.players[1].connected=false;d=compose(cfg,snap,screen,measure);CHECK(has(d,"Guest | Disconnected"));
    snap.frames.reset();snap.link.reset();d=compose(cfg,snap,screen,measure);CHECK(has(d,"FPS --"));CHECK(has(d,"Ping --"));
    CHECK(compose(cfg,snap,{0,0,0,1080},measure).panels.empty());CHECK(compose(cfg,snap,screen,{}).panels.empty());
    cfg.scale=200;d=compose(cfg,snap,{100,100,640,480},measure);
    for(const auto& panel:d.panels)CHECK(contains({100,100,640,480},panel.box));
    Mailbox mailbox;CHECK(!mailbox.publish({1,1,cfg,snap}));CHECK(mailbox.begin(1));CHECK(mailbox.publish({1,1,cfg,snap}));
    auto held=mailbox.read(1,1);CHECK(held);CHECK(!mailbox.read(1,2));CHECK(!mailbox.publish({1,1,cfg,snap}));
    CHECK(mailbox.begin(2));CHECK(!mailbox.read(1,1));CHECK(held->epoch==1);CHECK(!mailbox.publish({1,2,cfg,snap}));CHECK(mailbox.publish({2,1,cfg,snap}));
    std::atomic<bool> bad_read=false;
    std::thread render_thread([&]{for(unsigned n=2;n<1000;++n){auto p=mailbox.read(2,n);if(p&&(p->epoch!=2||p->frame!=n))bad_read=true;}});
    for(unsigned n=2;n<1000;++n)CHECK(mailbox.publish({2,n,cfg,snap}));
    render_thread.join();CHECK(!bad_read);mailbox.clear();CHECK(!mailbox.read(2,999));CHECK(!mailbox.begin(2));CHECK(!mailbox.publish({2,1000,cfg,snap}));CHECK(mailbox.begin(3));CHECK(mailbox.publish({3,1,cfg,snap}));
    std::cout<<"HUD_PASS checks="<<checks<<'\n';
}
