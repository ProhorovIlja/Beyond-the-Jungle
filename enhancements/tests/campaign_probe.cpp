// Test-only C++ / Python disk roundtrip. No game code or production subprocess.
#include "../session_sync.hpp"
#include <cstring>
#include <iostream>
#include <iterator>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
using namespace enh;
static int output(const Bytes& b){
    std::cout.write(reinterpret_cast<const char*>(b.data()),std::streamsize(b.size()));
    return std::cout?0:3;
}
int main(int argc,char** argv){
#ifdef _WIN32
    _setmode(_fileno(stdin),_O_BINARY);
    _setmode(_fileno(stdout),_O_BINARY);
#endif
    if(argc!=2)return 2;
    if(std::strcmp(argv[1],"first")==0||std::strcmp(argv[1],"second")==0){
        Authority a(125);
        if(!a.commit(1,[](Session& s){return s.set_checkpoint(0,42)&&s.register_station(10,80)&&s.damage(0,50)&&s.heal(0,10,20)==20&&s.collect(0,123,100,1);}))return 3;
        if(std::strcmp(argv[1],"second")==0&&!a.commit(2,[](Session& s){return s.damage(1,100)&&s.collect(0,125,200);}))return 3;
        auto b=a.packet();return b?output(*b):3;
    }
    Bytes b;
    for(std::istreambuf_iterator<char> i(std::cin),end;i!=end;++i){
        if(b.size()>=SnapshotCodec::max_packet)return 4;
        b.push_back(static_cast<std::uint8_t>(*i));
    }
    if(std::strcmp(argv[1],"validate")==0)return SnapshotCodec::decode(b)?0:4;
    if(std::strcmp(argv[1],"resume")==0){
        auto a=Authority::resume(b,126);if(!a)return 4;
        auto next=a->packet();return next?output(*next):4;
    }
    if(std::strcmp(argv[1],"inspect")==0){
        auto s=SnapshotCodec::decode(b);if(!s)return 4;
        auto& p=s->state.players();
        std::cout<<s->epoch<<' '<<s->revision<<' '<<s->state.score()<<' '<<p[0].health<<' '<<p[1].health<<' '<<p[0].lives<<' '<<p[1].lives<<' '<<s->state.remaining(10,0)<<' '<<s->state.remaining(10,1)<<' '<<s->state.checkpoint().value_or(0)<<'\n';
        return 0;
    }
    return 2;
}
