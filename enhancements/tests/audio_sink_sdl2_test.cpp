// One-shot test with SDL_AUDIODRIVER=dummy; never plays music or opens hardware.
#include "../audio_sink_sdl2.hpp"
#include <iostream>
using namespace enh::audio;
#define CHECK(x) do{++checks;if(!(x)){std::cerr<<"failed "<<__LINE__<<": "<<#x<<" SDL: "<<SDL_GetError()<<'\n';return 1;}}while(0)
int main(){
    unsigned checks=0;
    CHECK(SDL_setenv("SDL_AUDIODRIVER","dummy",1)==0);
    CHECK(SDL_InitSubSystem(SDL_INIT_AUDIO)==0);
    {
        Sdl2Queue sink;CHECK(!sink.opened());CHECK(!sink.queued_frames());CHECK(sink.open());
        CHECK(sink.opened());CHECK(!sink.open());CHECK(sink.queued_frames()==0);
        auto p=Player::create({{"numeric fixture",Pcm(2048,0)}});
        CHECK(p&&p->play());auto block=p->pull(1024);CHECK(block);(*block)[0]=100;(*block)[1]=-100;
        CHECK(sink.enqueue(*block));CHECK(sink.queued_frames()==1024);
        CHECK(!sink.enqueue(Pcm(3)));CHECK(!sink.enqueue(Pcm(Sdl2Queue::queue_limit_frames*2)));
        CHECK(sink.pause(true));CHECK(sink.queued_frames()==1024);CHECK(sink.pause(false));
        // Real SDL dummy playback consumes queued PCM; no audio hardware.
        for(int i=0;i<100&&sink.queued_frames().value_or(1);++i)SDL_Delay(10);
        CHECK(sink.queued_frames()==0);CHECK(sink.pause(true));
        CHECK(sink.enqueue(*block));CHECK(sink.queued_frames()==1024);CHECK(sink.clear());CHECK(sink.queued_frames()==0);
        sink.close();CHECK(!sink.opened());CHECK(!sink.enqueue(*block));CHECK(!sink.pause(false));CHECK(!sink.clear());
    }
    {
        auto p=Player::create({{"first",Pcm(16384,0)},{"second",Pcm(16384,0)}});CHECK(p);
        MenuPlayback menu(std::move(*p));CHECK(menu.open());CHECK(menu.play());
        CHECK(menu.pause());CHECK(menu.paused());CHECK(menu.source().position()>0);
        const auto queued=menu.queued_frames();CHECK(queued&&*queued>0);CHECK(menu.pump());CHECK(menu.queued_frames()==queued);
        CHECK(menu.seek(20));CHECK(menu.queued_frames()==0);CHECK(menu.source().position()==20);
        CHECK(menu.play());CHECK(menu.next());CHECK(menu.source().current()==1);
        CHECK(menu.stop());CHECK(menu.source().position()==0);CHECK(menu.queued_frames()==0);
        CHECK(!menu.faulted());menu.close();
    }
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
    std::cout<<"SDL2_QUEUE_PASS checks="<<checks<<'\n';
}
