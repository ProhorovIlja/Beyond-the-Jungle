#pragma once
#include <algorithm>
#include <cstddef>
#include <numeric>
#include <optional>
#include <random>
#include <utility>
#include <vector>
namespace enh {
// Playback ordering only; caller supplies authorized local audio and a decoder.
enum class Repeat { off, all, one };
class Playlist {
    std::vector<std::size_t> order_;
    std::size_t position_=0;
    bool paused_=true, ended_=false, shuffle_=false;
    Repeat repeat_=Repeat::off;
public:
    explicit Playlist(std::size_t count):order_(count){std::iota(order_.begin(),order_.end(),0);}
    std::optional<std::size_t> current()const {if(order_.empty())return std::nullopt;return order_[position_];}
    bool playing()const{return current().has_value()&&!paused_&&!ended_;}
    bool ended()const{return ended_;}
    bool play(){if(!current())return false; if(ended_)position_=0;ended_=false;paused_=false;return true;}
    void pause(){paused_=true;}
    void set_repeat(Repeat mode){repeat_=mode;}
    bool seek_track(std::size_t track){auto it=std::find(order_.begin(),order_.end(),track);if(it==order_.end())return false;position_=std::size_t(it-order_.begin());ended_=false;return true;}
    void set_shuffle(bool value,unsigned seed){if(value==shuffle_||!current())return;auto track=*current();shuffle_=value;std::iota(order_.begin(),order_.end(),0);if(value){std::mt19937 rng(seed);std::shuffle(order_.begin(),order_.end(),rng);auto it=std::find(order_.begin(),order_.end(),track);std::iter_swap(order_.begin(),it);}seek_track(track);}
    bool next(bool natural_end=false){if(!current())return false;if(natural_end&&repeat_==Repeat::one)return true;if(position_+1<order_.size()){++position_;ended_=false;return true;}if(repeat_==Repeat::all){position_=0;ended_=false;return true;}if(natural_end){ended_=true;paused_=true;}return false;}
    bool previous(){if(!current())return false;if(position_>0)--position_;else if(repeat_==Repeat::all)position_=order_.size()-1;else return false;ended_=false;return true;}
};
}
