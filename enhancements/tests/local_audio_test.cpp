#include "../local_audio.hpp"
#include <iostream>
using namespace enh;using namespace enh::audio;
#define CHECK(x) do{++checks;if(!(x)){std::cerr<<"failed "<<__LINE__<<": "<<#x<<'\n';return 1;}}while(0)
using Bytes=std::vector<std::uint8_t>;
static void put(Bytes& b,unsigned v,unsigned n){for(unsigned i=0;i<n;++i)b.push_back(static_cast<std::uint8_t>(v>>(8*i)));}
static void four(Bytes& b,const char* s){for(int i=0;i<4;++i)b.push_back(static_cast<std::uint8_t>(s[i]));}
static Bytes wave(unsigned channels,unsigned rate,const Pcm& samples,bool junk=false){
    Bytes b;four(b,"RIFF");put(b,0,4);four(b,"WAVE");
    if(junk){four(b,"JUNK");put(b,1,4);put(b,7,1);put(b,0,1);}
    four(b,"fmt ");put(b,16,4);put(b,1,2);put(b,channels,2);put(b,rate,4);put(b,rate*channels*2,4);put(b,channels*2,2);put(b,16,2);
    four(b,"data");put(b,static_cast<unsigned>(samples.size()*2),4);for(auto s:samples)put(b,static_cast<std::uint16_t>(s),2);
    auto n=static_cast<unsigned>(b.size()-8);for(unsigned i=0;i<4;++i)b[4+i]=static_cast<std::uint8_t>(n>>(i*8));return b;
}
int main(){
    unsigned checks=0;Pcm stereo{-32768,32767,100,-100,0,22};auto wav=wave(2,44100,stereo,true);
    CHECK(decode_wav(wav)==stereo);CHECK(decode_wav(wave(1,44100,{-1,2}))==Pcm({-1,-1,2,2}));
    CHECK(!decode_wav(wave(2,48000,stereo)));CHECK(!decode_wav(wave(3,44100,stereo)));CHECK(!decode_wav(wave(2,44100,{1})));
    CHECK(!decode_wav(wave(2,44100,{})));
    for(std::size_t n=0;n<wav.size();++n){Bytes cut(wav.begin(),wav.begin()+n);CHECK(!decode_wav(cut));}
    auto bad=wave(2,44100,stereo);bad[20]=3;CHECK(!decode_wav(bad));bad=wave(2,44100,stereo);bad[32]=2;CHECK(!decode_wav(bad));
    bad=wave(2,44100,stereo);bad[40]=255;CHECK(!decode_wav(bad));
    CHECK(!Player::create({{"bad",{1}}}));CHECK(!Player::create({{"",{1,2}}}));
    auto empty=Player::create({});CHECK(empty&&!empty->play()&&empty->pull(2)==Pcm({0,0,0,0}));
    auto p=Player::create({{"One",{10,11,20,21,30,31,40,41}},{"Two",{50,51,60,61}}});
    CHECK(p&&p->duration()==4&&p->position()==0&&!p->playing());CHECK(p->pull(1)==Pcm({0,0}));
    CHECK(p->play());CHECK(p->pull(2)==Pcm({10,11,20,21}));CHECK(p->position()==2);
    p->pause();CHECK(p->pull(2)==Pcm({0,0,0,0}));CHECK(p->position()==2);CHECK(p->play());
    CHECK(p->pull(3)==Pcm({30,31,40,41,50,51}));CHECK(p->current()==1&&p->position()==1);
    CHECK(p->pull(2)==Pcm({60,61,0,0}));CHECK(!p->playing());CHECK(p->play());CHECK(p->current()==0&&p->position()==0);
    CHECK(p->pull(1)==Pcm({10,11}));CHECK(p->seek(3));CHECK(p->pull(1)==Pcm({40,41}));CHECK(p->current()==1);
    CHECK(!p->seek(3));CHECK(p->repeat(Repeat::one));CHECK(p->pull(5)==Pcm({50,51,60,61,50,51,60,61,50,51}));
    CHECK(p->position()==1);CHECK(p->repeat(Repeat::all));CHECK(p->pull(2)==Pcm({60,61,10,11}));
    CHECK(p->current()==0);CHECK(p->previous());CHECK(p->current()==1&&p->position()==0);
    p->stop();CHECK(!p->playing()&&p->position()==0);CHECK(p->select(0));CHECK(p->play());CHECK(p->next());CHECK(p->current()==1);
    CHECK(!p->select(2));CHECK(!p->repeat(static_cast<Repeat>(99)));CHECK(!p->pull(max_frames_per_pull+1));
    p->shuffle(true,42);CHECK(p->current()==1);p->shuffle(false,42);CHECK(p->current()==1);
    auto q=Player::create({{"short",{77,78}},{"long",{1,2,3,4,5,6}}});CHECK(q&&q->play());CHECK(q->pull(4)==Pcm({77,78,1,2,3,4,5,6}));CHECK(q->play());CHECK(q->pull(1)==Pcm({77,78}));
    Levels l;auto caps=mask(Bus::game_mix)|mask(Bus::local_player);
    CHECK(valid_capabilities(caps));CHECK(!valid_capabilities(caps|mask(Bus::voice)));CHECK(!valid_capabilities(1u<<20));
    CHECK(level(l,caps,Bus::game_mix)==100);CHECK(!level(l,caps,Bus::music));CHECK(!level(l,caps,static_cast<Bus>(99)));
    auto bytes=encode(l);CHECK(bytes&&decode_levels(*bytes)&&encode(*decode_levels(*bytes))==bytes);
    for(std::size_t n=0;n<bytes->size();++n){LevelBytes cut(bytes->begin(),bytes->begin()+n);CHECK(!decode_levels(cut));}
    auto invalid=*bytes;invalid[4]=101;CHECK(!decode_levels(invalid));
    Pcm a{30000,-30000,2000,-2000},b{10000,-10000,5000,-5000};
    std::vector<Input> inputs{{Bus::game_mix,a.data(),2},{Bus::local_player,b.data(),2}};
    CHECK(mix(l,caps,2,inputs)==Pcm({32767,-32768,7000,-7000}));
    l.gain[static_cast<unsigned>(Bus::local_player)]=0;CHECK(mix(l,caps,2,inputs)==a);
    l.master=50;CHECK(mix(l,caps,2,inputs)==Pcm({15000,-15000,1000,-1000}));l.master=100;
    CHECK(!mix(l,caps,2,{{Bus::music,a.data(),2}}));CHECK(!mix(l,caps,2,{{Bus::game_mix,a.data(),2},{Bus::game_mix,b.data(),2}}));
    CHECK(!mix(l,caps,2,{{Bus::game_mix,nullptr,2}}));CHECK(!mix(l,caps,2,{{Bus::game_mix,a.data(),1}}));CHECK(!mix(l,caps,max_frames_per_pull+1,{}));
    CHECK(mix(l,caps,2,{})==Pcm({0,0,0,0}));
    auto split=mask(Bus::music)|mask(Bus::voice)|mask(Bus::effects)|mask(Bus::ui);CHECK(valid_capabilities(split));l.gain[static_cast<unsigned>(Bus::voice)]=50;l.gain[static_cast<unsigned>(Bus::music)]=0;
    CHECK(mix(l,split,2,{{Bus::music,a.data(),2},{Bus::voice,b.data(),2}})==Pcm({5000,-5000,2500,-2500}));
    std::cout<<"LOCAL_AUDIO_PASS checks="<<checks<<'\n';
}
