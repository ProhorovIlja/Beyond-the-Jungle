// Test-only profile/preview producer; not a game or shipping renderer.
#include "../appearance_codec.hpp"
#include "../palette_surface.hpp"
#include <iostream>
#include <cstring>
#include <iterator>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
using namespace enh;
using namespace enh::appearance;
int main(int argc,char** argv){
#ifdef _WIN32
    _setmode(_fileno(stdin),_O_BINARY);
    _setmode(_fileno(stdout),_O_BINARY);
#endif
    if(argc!=2)return 2;
    Profile p;p.colors[0]=Rgb{24,153,219};p.colors[6]=Rgb{250,120,40};
    p.favorites={{24,153,219},{250,120,40},{185,65,215},{255,215,45}};
    if(std::strcmp(argv[1],"first")==0||std::strcmp(argv[1],"second")==0){
        if(std::strcmp(argv[1],"second")==0)p.colors[0]=Rgb{225,52,94};
        auto b=encode(p);if(!b)return 3;
        std::cout.write(reinterpret_cast<const char*>(b->data()),std::streamsize(b->size()));return std::cout?0:3;
    }
    if(std::strcmp(argv[1],"inspect")==0){
        Bytes b;for(std::istreambuf_iterator<char> i(std::cin),end;i!=end;++i){if(b.size()>=123)return 4;b.push_back(static_cast<std::uint8_t>(*i));}
        auto q=decode(b);if(!q||!q->colors[0]||!q->colors[6])return 4;
        auto a=*q->colors[0],t=*q->colors[6];
        std::cout<<a.r<<' '<<a.g<<' '<<a.b<<' '<<t.r<<' '<<t.g<<' '<<t.b<<' '<<q->favorites.size()<<'\n';return 0;
    }
    if(std::strcmp(argv[1],"preview")==0){
        Editor e(all_parts,p);auto l=Layout::make(640,420);auto img=render(*l,e);if(!img)return 3;
        std::cout<<"P6\n"<<img->width<<' '<<img->height<<"\n255\n";
        for(auto c:img->pixels){char bytes[3]={static_cast<char>(c.r),static_cast<char>(c.g),static_cast<char>(c.b)};std::cout.write(bytes,3);}
        return std::cout?0:3;
    }
    return 2;
}
