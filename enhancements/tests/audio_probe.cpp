// Test-only codec and local WAV probe. Fixtures are numeric impulses, no music.
#include "../local_audio.hpp"
#include <iostream>
#include <cstring>
#include <iterator>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
using namespace enh::audio;
int main(int argc,char** argv){
#ifdef _WIN32
    _setmode(_fileno(stdin),_O_BINARY);
    _setmode(_fileno(stdout),_O_BINARY);
#endif
    if(argc==3&&std::strcmp(argv[1],"wav")==0){
        auto pcm=read_wav(std::filesystem::u8path(argv[2]));if(!pcm)return 4;
        auto player=Player::create({{"fixture",std::move(*pcm)}});if(!player||!player->play())return 4;
        auto out=player->pull(4);if(!out)return 4;
        for(auto s:*out){auto u=static_cast<std::uint16_t>(s);char bytes[2]={static_cast<char>(u),static_cast<char>(u>>8)};std::cout.write(bytes,2);}
        return std::cout?0:3;
    }
    if(argc!=2)return 2;
    if(std::strcmp(argv[1],"first")==0||std::strcmp(argv[1],"second")==0){
        Levels l;if(std::strcmp(argv[1],"second")==0){l.master=80;l.gain[static_cast<unsigned>(Bus::local_player)]=35;}
        auto b=encode(l);if(!b)return 3;std::cout.write(reinterpret_cast<const char*>(b->data()),std::streamsize(b->size()));return std::cout?0:3;
    }
    if(std::strcmp(argv[1],"inspect")==0){
        LevelBytes bytes;for(std::istreambuf_iterator<char> i(std::cin),end;i!=end;++i){if(bytes.size()>=11)return 4;bytes.push_back(static_cast<std::uint8_t>(*i));}
        auto l=decode_levels(bytes);if(!l)return 4;std::cout<<l->master<<' '<<l->gain[static_cast<unsigned>(Bus::local_player)]<<'\n';return 0;
    }
    return 2;
}
