// Test-only synthetic scene and preference codec probe. No game assets.
#include "../hud.hpp"
#include <iostream>
#include <cstring>
#include <iterator>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
using namespace enh;using namespace enh::hud;
int main(int argc,char** argv){
#ifdef _WIN32
    _setmode(_fileno(stdin),_O_BINARY);
    _setmode(_fileno(stdout),_O_BINARY);
#endif
    if(argc!=2)return 2;
    Settings s;s.names=NameMode::name_ping_lives_health;s.fps=true;s.ping=true;s.frame_time=true;
    if(std::strcmp(argv[1],"first")==0||std::strcmp(argv[1],"second")==0){
        if(std::strcmp(argv[1],"second")==0){s.scale=150;s.names=NameMode::name;}
        auto b=encode(s);if(!b)return 3;std::cout.write(reinterpret_cast<const char*>(b->data()),std::streamsize(b->size()));return std::cout?0:3;
    }
    if(std::strcmp(argv[1],"inspect")==0){
        SettingsBytes bytes;for(std::istreambuf_iterator<char> i(std::cin),end;i!=end;++i){if(bytes.size()>=7)return 4;bytes.push_back(static_cast<std::uint8_t>(*i));}
        auto q=decode(bytes);if(!q)return 4;std::cout<<static_cast<unsigned>(q->names)<<' '<<q->scale<<' '<<q->fps<<' '<<q->ping<<'\n';return 0;
    }
    if(std::strcmp(argv[1],"preview")==0){
        Session game;game.collect(0,1,1250,1);game.damage(1,28);
        std::array<PlayerInfo,2> info{{{"Host",{},Anchor{{310,340},true}},{"Guest",Rtt{38,RttPath::peer_direct,0},Anchor{{840,390},true}}}};
        auto snap=capture(game,info,0,0,FrameStats{60,60,16.666,60},Rtt{38,RttPath::peer_direct,0});
        // Mock monospace metrics, preview only. Native provider must measure actual font.
        auto list=compose(s,snap,{0,0,1280,720},[](const std::string& str,unsigned px)->std::optional<Point>{return Point{str.size()*px*.61,px*1.35};});
        for(const auto& p:list.panels)std::cout<<p.box.x<<'\t'<<p.box.y<<'\t'<<p.box.w<<'\t'<<p.box.h<<'\t'<<p.text_px<<'\t'<<p.text<<'\n';
        return 0;
    }
    return 2;
}
