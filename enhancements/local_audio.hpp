#pragma once
#include "playlist.hpp"
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <optional>
#include <string>
#include <vector>

namespace enh::audio {
inline constexpr char menu_label[]="Music Player";
// Independent local host PCM only. No runtime guest/SPU modification, network
// download, music generation or copyrighted media shipped with this code.
constexpr unsigned sample_rate=44100;
constexpr std::size_t max_file_bytes=64u*1024u*1024u;
constexpr std::size_t max_total_samples=64u*1024u*1024u; // 128 MiB decoded
constexpr std::size_t max_frames_per_pull=4096;
using Pcm=std::vector<std::int16_t>;
inline bool tag(const std::vector<std::uint8_t>& b,std::size_t at,const char* s){
    return at<=b.size()&&b.size()-at>=4&&b[at]==s[0]&&b[at+1]==s[1]&&b[at+2]==s[2]&&b[at+3]==s[3];
}
inline std::uint32_t le(const std::vector<std::uint8_t>& b,std::size_t at,unsigned n){
    std::uint32_t v=0;for(unsigned i=0;i<n;++i)v|=std::uint32_t(b[at+i])<<(8*i);return v;
}
inline std::optional<Pcm> decode_wav(const std::vector<std::uint8_t>& b){
    // Strict RIFF PCM signed 16-bit, 44.1 kHz mono/stereo. No compressed
    // formats, RF64 or unverified resampler. Unknown bounded chunks skipped.
    if(b.size()<12||b.size()>max_file_bytes||!tag(b,0,"RIFF")||!tag(b,8,"WAVE")||le(b,4,4)!=b.size()-8)return std::nullopt;
    std::size_t fmt=0,data=0,data_size=0;
    for(std::size_t at=12;at<b.size();){
        if(b.size()-at<8)return std::nullopt;
        const auto n=std::size_t(le(b,at+4,4)),start=at+8;
        if(n>b.size()-start||n%2>b.size()-start-n)return std::nullopt;
        if(tag(b,at,"fmt ")){
            if(fmt||n<16||n>64)return std::nullopt;
            fmt=start;
        }else if(tag(b,at,"data")){
            if(data||!n)return std::nullopt;
            data=start;data_size=n;
        }
        at=start+n+n%2;
    }
    if(!fmt||!data||le(b,fmt,2)!=1||le(b,fmt+4,4)!=sample_rate||le(b,fmt+14,2)!=16)return std::nullopt;
    const auto channels=le(b,fmt+2,2);
    if((channels!=1&&channels!=2)||le(b,fmt+12,2)!=channels*2||le(b,fmt+8,4)!=sample_rate*channels*2||data_size%(channels*2))return std::nullopt;
    const auto frames=data_size/(channels*2);
    if(!frames||frames>max_total_samples/2)return std::nullopt;
    Pcm pcm;pcm.reserve(frames*2);
    for(std::size_t n=0;n<frames;++n){
        auto sample=[&](unsigned channel){
            auto u=le(b,data+(n*channels+channel)*2,2);
            return static_cast<std::int16_t>(u<=32767?std::int32_t(u):std::int32_t(u)-65536);
        };
        auto left=sample(0);pcm.push_back(left);pcm.push_back(channels==2?sample(1):left);
    }
    return pcm;
}
inline std::optional<Pcm> read_wav(const std::filesystem::path& path){
    // Caller selects an authorized local regular file; no URLs, directory
    // scanning, asset extraction or network source support.
    std::error_code ec;
    if(!std::filesystem::is_regular_file(path,ec)||ec)return std::nullopt;
    auto size=std::filesystem::file_size(path,ec);
    if(ec||size>max_file_bytes||size<12)return std::nullopt;
    std::ifstream f(path,std::ios::binary);if(!f)return std::nullopt;
    std::vector<std::uint8_t> b(static_cast<std::size_t>(size));
    if(!f.read(reinterpret_cast<char*>(b.data()),static_cast<std::streamsize>(b.size())))return std::nullopt;
    // Reject file growth since the size check.
    if(f.peek()!=std::ifstream::traits_type::eof()||f.bad())return std::nullopt;
    return decode_wav(b);
}
struct Track {std::string title;Pcm stereo;};
enum class Bus : unsigned { game_mix, music, effects, voice, ui, local_player, count };
constexpr unsigned bus_count=static_cast<unsigned>(Bus::count);
constexpr unsigned all_buses=(1u<<bus_count)-1;
constexpr unsigned mask(Bus b){return static_cast<unsigned>(b)<bus_count?1u<<static_cast<unsigned>(b):0;}
struct Levels {
    unsigned master=100;
    std::array<unsigned,bus_count> gain{{100,100,100,100,100,100}};
    bool valid()const{
        if(master>100)return false;
        for(auto g:gain)if(g>100)return false;
        return true;
    }
};
// Never claim separate stems when only the existing mixed game stream exists.
// Mixed game excludes game-origin music/effects/voice/ui to avoid double-mix.
inline bool valid_capabilities(unsigned caps){
    if(caps&~all_buses)return false;
    const auto split=mask(Bus::music)|mask(Bus::effects)|mask(Bus::voice)|mask(Bus::ui);
    return !(caps&mask(Bus::game_mix))||!(caps&split);
}
inline std::optional<unsigned> level(const Levels& l,unsigned caps,Bus b){
    if(!l.valid()||!valid_capabilities(caps)||!(caps&mask(b)))return std::nullopt;
    return l.gain[static_cast<unsigned>(b)];
}
using LevelBytes=std::vector<std::uint8_t>;
inline std::optional<LevelBytes> encode(const Levels& l){
    if(!l.valid())return std::nullopt;
    LevelBytes b{'E','A','V',1,static_cast<std::uint8_t>(l.master)};
    for(auto g:l.gain)b.push_back(static_cast<std::uint8_t>(g));
    return b;
}
inline std::optional<Levels> decode_levels(const LevelBytes& b){
    if(b.size()!=5+bus_count||b[0]!='E'||b[1]!='A'||b[2]!='V'||b[3]!=1)return std::nullopt;
    Levels l;l.master=b[4];for(unsigned n=0;n<bus_count;++n)l.gain[n]=b[5+n];return l.valid()?std::optional<Levels>(l):std::nullopt;
}
struct Input {Bus bus;const std::int16_t* stereo;std::size_t frames;};
inline std::optional<Pcm> mix(const Levels& l,unsigned caps,std::size_t frames,const std::vector<Input>& inputs){
    // Bounded reference mixer; owner supplies separate authorized source blocks
    // at equal rate and frame count, no allocations/IO inside a device callback.
    if(!l.valid()||!valid_capabilities(caps)||frames>max_frames_per_pull||inputs.size()>bus_count)return std::nullopt;
    unsigned seen=0;
    for(auto in:inputs){
        auto bit=mask(in.bus);
        if(!bit||!(caps&bit)||(seen&bit)||in.frames!=frames||(frames&&!in.stereo))return std::nullopt;
        seen|=bit;
    }
    Pcm output(frames*2);
    for(std::size_t n=0;n<output.size();++n){
        std::int64_t sum=0;
        for(auto in:inputs)sum+=std::int64_t(in.stereo[n])*l.gain[static_cast<unsigned>(in.bus)]*l.master;
        // Saturate once after mixing; integer division rounds toward zero.
        sum/=10000;output[n]=static_cast<std::int16_t>(std::clamp<std::int64_t>(sum,-32768,32767));
    }
    return output;
}
class Player {
    std::vector<Track> tracks_;
    Playlist list_;
    std::size_t cursor_=0;
    explicit Player(std::vector<Track> tracks):tracks_(std::move(tracks)),list_(tracks_.size()){}
    // No disk or device calls in pull; memory is prepared on owner thread.
public:
    static std::optional<Player> create(std::vector<Track> tracks){
        if(tracks.size()>256)return std::nullopt;
        std::size_t total=0;
        for(const auto& t:tracks){
            if(t.title.empty()||t.title.size()>256||t.stereo.empty()||t.stereo.size()%2||t.stereo.size()>max_total_samples-total)return std::nullopt;
            total+=t.stereo.size();
        }
        return Player(std::move(tracks));
    }
    std::optional<std::size_t> current()const{return list_.current();}
    std::size_t position()const{return cursor_;}
    std::size_t duration()const{return current()?tracks_[*current()].stereo.size()/2:0;}
    bool playing()const{return list_.playing();}
    bool ended()const{return list_.ended();}
    const std::string* title()const{return current()?&tracks_[*current()].title:nullptr;}
    bool play(){
        const bool at_end=cursor_>=duration();
        if(!list_.play())return false;
        if(at_end||cursor_>=duration())cursor_=0;
        return true;
    }
    void pause(){list_.pause();}
    void stop(){list_.pause();if(current())list_.seek_track(*current());cursor_=0;}
    bool repeat(Repeat r){if(r<Repeat::off||r>Repeat::one)return false;list_.set_repeat(r);return true;}
    void shuffle(bool enabled,unsigned seed){list_.set_shuffle(enabled,seed);}
    bool select(std::size_t track){if(!list_.seek_track(track))return false;cursor_=0;return true;}
    bool next(){if(!list_.next())return false;cursor_=0;return true;}
    bool previous(){if(!list_.previous())return false;cursor_=0;return true;}
    bool seek(std::size_t frame){
        if(!current()||frame>duration())return false;
        list_.seek_track(*current());cursor_=frame;return true;
    }
    // Output exactly requested frames; silence when paused/end. Natural end
    // advances at sample boundary, repeat-one resets cursor, no gap inserted.
    // Called on one owner thread only. Real device queue must be flushed by
    // adapter on pause/seek/stop/track change; queued samples are not cursor.
    std::optional<Pcm> pull(std::size_t frames){
        if(frames>max_frames_per_pull)return std::nullopt;
        Pcm out(frames*2,0);
        std::size_t written=0;
        while(playing()&&written<frames){
            if(cursor_>=duration()){
                if(!list_.next(true))break;
                cursor_=0;
            }
            const auto& pcm=tracks_[*current()].stereo;
            const auto count=std::min(frames-written,duration()-cursor_);
            std::copy_n(pcm.begin()+static_cast<std::ptrdiff_t>(cursor_*2),count*2,out.begin()+static_cast<std::ptrdiff_t>(written*2));
            written+=count;cursor_+=count;
            if(cursor_==duration()){
                if(!list_.next(true))break;
                cursor_=0;
            }
        }
        return out;
    }
};
}

