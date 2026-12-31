#pragma once
#include "local_audio.hpp"
#include <SDL.h>

namespace enh::audio {
// Optional native host-only SDL2 output. The embedding owner initializes SDL
// audio subsystem and keeps it alive; this object never SDL_Quit()s the host.
// All calls from a single control thread; SDL owns device playback thread.
// Source PCM is S16SYS, 44.1 kHz stereo. No guest/SPU callback used.
class Sdl2Queue {
    SDL_AudioDeviceID device_=0;
public:
    static constexpr std::size_t queue_limit_frames=8192;
    Sdl2Queue()=default;
    Sdl2Queue(const Sdl2Queue&)=delete;
    Sdl2Queue& operator=(const Sdl2Queue&)=delete;
    ~Sdl2Queue(){close();}
    bool open(){
        if(device_||!(SDL_WasInit(SDL_INIT_AUDIO)&SDL_INIT_AUDIO))return false;
        SDL_AudioSpec want{},got{};
        want.freq=sample_rate;want.format=AUDIO_S16SYS;want.channels=2;want.samples=512;want.callback=nullptr;
        auto id=SDL_OpenAudioDevice(nullptr,0,&want,&got,0);
        if(!id)return false;
        if(got.freq!=want.freq||got.format!=want.format||got.channels!=want.channels){SDL_CloseAudioDevice(id);return false;}
        device_=id;return true; // SDL devices start paused.
    }
    bool opened()const{return device_!=0;}
    std::optional<std::size_t> queued_frames()const{
        if(!device_)return std::nullopt;
        auto bytes=SDL_GetQueuedAudioSize(device_);
        if(bytes%4)return std::nullopt;
        return bytes/4;
    }
    bool enqueue(const Pcm& stereo){
        auto queued=queued_frames();if(!queued||stereo.size()%2||stereo.size()/2>queue_limit_frames||
            *queued>queue_limit_frames-stereo.size()/2)return false;
        if(stereo.empty())return true;
        return SDL_QueueAudio(device_,stereo.data(),static_cast<Uint32>(stereo.size()*sizeof(std::int16_t)))==0;
    }
    bool pause(bool value){
        if(!device_)return false;
        SDL_PauseAudioDevice(device_,value?1:0);
        return SDL_GetAudioDeviceStatus(device_)==(value?SDL_AUDIO_PAUSED:SDL_AUDIO_PLAYING);
    }
    bool clear(){
        if(!device_)return false;
        SDL_ClearQueuedAudio(device_);return true;
    }
    void close(){
        if(device_){SDL_CloseAudioDevice(device_);device_=0;}
    }
};
// Native standalone host-menu controller; embedding app invokes pump from its
// normal UI/event loop, never a worker or guest tick. Queue latency is bounded.
// Position is the submitted source cursor, not the exact audible playhead.
class MenuPlayback {
    Player player_;
    Sdl2Queue sink_;
    Levels levels_;
    bool paused_=true,fault_=false;
    bool fail(){fault_=true;paused_=true;player_.pause();sink_.pause(true);sink_.clear();return false;}
    bool discontinuity(){
        if(!sink_.clear())return fail();
        if(!paused_&&!player_.playing()&&!player_.play())return fail();
        return paused_||pump();
    }
public:
    explicit MenuPlayback(Player player):player_(std::move(player)){}
    bool open(){return !fault_&&sink_.open();}
    bool faulted()const{return fault_;}
    bool paused()const{return paused_;}
    const Player& source()const{return player_;}
    std::optional<std::size_t> queued_frames()const{return sink_.queued_frames();}
    bool levels(Levels l){if(!l.valid())return false;levels_=l;return true;}
    bool play(){
        if(fault_||!sink_.opened())return false;
        auto queued=sink_.queued_frames();if(!queued)return fail();
        if(!(player_.ended()&&*queued)&&!player_.play())return false;
        paused_=false;
        if(!pump()||!sink_.pause(false))return fail();
        return true;
    }
    bool pause(){
        if(fault_||!sink_.opened())return false;
        if(!sink_.pause(true))return fail();
        paused_=true;player_.pause();return true; // preserve queued samples
    }
    bool stop(){
        if(!pause())return false;
        player_.stop();return sink_.clear()||fail();
    }
    bool seek(std::size_t frame){return !fault_&&sink_.opened()&&player_.seek(frame)&&discontinuity();}
    bool select(std::size_t track){return !fault_&&sink_.opened()&&player_.select(track)&&discontinuity();}
    bool next(){return !fault_&&sink_.opened()&&player_.next()&&discontinuity();}
    bool previous(){return !fault_&&sink_.opened()&&player_.previous()&&discontinuity();}
    bool repeat(Repeat r){return player_.repeat(r);}
    void shuffle(bool enabled,unsigned seed){player_.shuffle(enabled,seed);}
    bool pump(){
        if(fault_||!sink_.opened())return false;
        if(paused_)return true;
        constexpr std::size_t target=2048;
        auto queued=sink_.queued_frames();if(!queued)return fail();
        if(*queued>=target||!player_.playing())return true;
        auto pcm=player_.pull(target-*queued);if(!pcm)return fail();
        auto mixed=mix(levels_,mask(Bus::local_player),pcm->size()/2,{{Bus::local_player,pcm->data(),pcm->size()/2}});
        if(!mixed||!sink_.enqueue(*mixed))return fail();
        return true;
    }
    void close(){sink_.close();player_.stop();paused_=true;}
};

}
