// Test-only stream harness, not a shipping network transport.
#include "../session_sync.hpp"
#include <iostream>
#include <cstring>
using namespace enh;
int main(int argc,char** argv){
    if(argc!=2)return 2;
    if(std::strcmp(argv[1],"produce")==0){
        Authority host(125);
        for(unsigned n=1;n<=4;++n){
            if(!host.commit(n,[n](Session& s){return s.collect(n%2,n,100*n,1);}))return 3;
            auto b=host.packet();if(!b)return 3;
            Bytes prefix;wire::put(prefix,b->size(),4);
            std::cout.write(reinterpret_cast<const char*>(prefix.data()),std::streamsize(prefix.size()));
            std::cout.write(reinterpret_cast<const char*>(b->data()),std::streamsize(b->size()));
        }
        return std::cout?0:3;
    }
    if(std::strcmp(argv[1],"receive")!=0)return 2;
    Replica peer(125);unsigned accepted=0,stale=0,duplicate=0;
    for(;;){
        Bytes length(4);std::cin.read(reinterpret_cast<char*>(length.data()),4);
        if(std::cin.gcount()==0&&std::cin.eof())break;
        if(std::cin.gcount()!=4)return 4;
        wire::Reader r(length);std::uint64_t n=0;if(!r.get(n,4)||n<28||n>SnapshotCodec::max_packet)return 4;
        Bytes b(static_cast<std::size_t>(n));
        if(!std::cin.read(reinterpret_cast<char*>(b.data()),std::streamsize(b.size())))return 4;
        switch(peer.receive(b)){
            case Receive::accepted:++accepted;break;
            case Receive::stale:++stale;break;
            case Receive::duplicate:++duplicate;break;
            default:return 5;
        }
    }
    if(!peer.revision())return 6;
    std::cout<<"revision="<<*peer.revision()<<" score="<<peer.state().score()<<" lives="<<peer.state().players()[0].lives<<','<<peer.state().players()[1].lives<<" accepted="<<accepted<<" stale="<<stale<<" duplicate="<<duplicate<<'\n';
    return 0;
}
