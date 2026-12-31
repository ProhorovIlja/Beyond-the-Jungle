#pragma once
#include "appearance.hpp"

namespace enh::appearance {
// EAP schema 1: magic, per-part present mask, favorite count, RGB triples in
// ascending part order then favorite order. Canonical and bounded.
using Bytes=std::vector<std::uint8_t>;
inline std::optional<Bytes> encode(const Profile& p){
    if(!p.valid_contents())return std::nullopt;
    Bytes b{'E','A','P',1,0,static_cast<std::uint8_t>(p.favorites.size())};
    auto add=[&](Rgb c){b.push_back(static_cast<std::uint8_t>(c.r));b.push_back(static_cast<std::uint8_t>(c.g));b.push_back(static_cast<std::uint8_t>(c.b));};
    for(unsigned n=0;n<part_count;++n)if(p.colors[n]){b[4]|=static_cast<std::uint8_t>(1u<<n);add(*p.colors[n]);}
    for(auto c:p.favorites)add(c);
    return b;
}
inline std::optional<Profile> decode(const Bytes& b){
    if(b.size()<6||b[0]!='E'||b[1]!='A'||b[2]!='P'||b[3]!=1||(b[4]&~all_parts)||b[5]>max_favorites)return std::nullopt;
    unsigned count=b[5];for(unsigned n=0;n<part_count;++n)if(b[4]&(1u<<n))++count;
    if(b.size()!=6+3*std::size_t(count))return std::nullopt;
    Profile p;std::size_t at=6;
    auto read=[&](){Rgb c{b[at],b[at+1],b[at+2]};at+=3;return c;};
    for(unsigned n=0;n<part_count;++n)if(b[4]&(1u<<n))p.colors[n]=read();
    for(unsigned n=0;n<b[5];++n)p.favorites.push_back(read());
    if(!p.valid_contents())return std::nullopt;
    return p;
}
}
