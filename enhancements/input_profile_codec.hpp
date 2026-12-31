#pragma once
#include "input_router.hpp"
#include <cstdint>
#include <vector>

namespace enh::input {
// Schema 1: four magic bytes, one count, fixed 4-byte records
// (action, kind, little-endian code). IDs are frozen for this schema.
// No OS key labels, device serials, or native game settings are stored.
// Caller supplies private storage, atomic replacement and corruption handling.
using ProfileBytes=std::vector<std::uint8_t>;
inline ProfileBytes encode(const Profile& p){
    ProfileBytes b{'E','I','P',1,0};
    for(const auto& item:p.bindings()){
        for(auto c:item.second){
            b.push_back(static_cast<std::uint8_t>(item.first));
            b.push_back(static_cast<std::uint8_t>(c.kind));
            b.push_back(static_cast<std::uint8_t>(c.code));
            b.push_back(static_cast<std::uint8_t>(c.code>>8));++b[4];
        }
    }
    return b;
}
inline std::optional<Profile> decode(const ProfileBytes& b){
    if(b.size()<5||b[0]!='E'||b[1]!='I'||b[2]!='P'||b[3]!=1||b[4]>72||
        b.size()!=5+std::size_t(b[4])*4)return std::nullopt;
    Bindings draft;
    for(std::size_t i=5;i<b.size();i+=4){
        if(b[i]>static_cast<unsigned>(Action::favorites)||b[i+1]>static_cast<unsigned>(Kind::pad_axis))return std::nullopt;
        Control c{static_cast<Kind>(b[i+1]),unsigned(b[i+2])|(unsigned(b[i+3])<<8)};
        if(!valid(c))return std::nullopt;
        draft[static_cast<Action>(b[i])].push_back(c);
    }
    Profile p;if(!p.replace(std::move(draft))||encode(p)!=b)return std::nullopt;
    return p;
}
}
