#include "../input_profile_codec.hpp"
#include <iostream>
#include <iterator>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
int main(int argc,char** argv){
    using namespace enh::input;
#ifdef _WIN32
    _setmode(_fileno(stdin),_O_BINARY);
    _setmode(_fileno(stdout),_O_BINARY);
#endif
    if(argc!=2)return 2;
    if(std::string(argv[1])=="default"){
        auto b=encode(Profile{});std::cout.write(reinterpret_cast<const char*>(b.data()),static_cast<std::streamsize>(b.size()));return std::cout?0:3;
    }
    if(std::string(argv[1])=="validate"){
        ProfileBytes b;for(std::istreambuf_iterator<char> i(std::cin),end;i!=end;++i){if(b.size()>=293)return 4;b.push_back(static_cast<std::uint8_t>(*i));}
        return decode(b)?0:4;
    }
    return 2;
}
