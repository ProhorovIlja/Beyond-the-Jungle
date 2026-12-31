#include "../playlist.hpp"
#include <iostream>
#include <set>
#define CHECK(x) do{++checks;if(!(x)){std::cerr<<#x<<" at "<<__LINE__<<'\n';return 1;}}while(0)
int main(){using namespace enh;unsigned checks=0;
Playlist empty(0);CHECK(!empty.play());CHECK(!empty.next());
Playlist p(4);CHECK(p.current()==0);CHECK(p.play());CHECK(p.playing());p.pause();CHECK(!p.playing());CHECK(p.next());CHECK(p.current()==1);CHECK(p.previous());CHECK(p.current()==0);CHECK(!p.previous());p.set_repeat(Repeat::one);CHECK(p.next(true));CHECK(p.current()==0);CHECK(p.next());CHECK(p.current()==1);p.set_repeat(Repeat::all);CHECK(p.seek_track(3));CHECK(p.next(true));CHECK(p.current()==0);CHECK(p.previous());CHECK(p.current()==3);p.set_repeat(Repeat::off);CHECK(p.play());CHECK(!p.next(true));CHECK(!p.playing());CHECK(p.play());CHECK(p.current()==0);CHECK(!p.seek_track(4));
p.set_shuffle(true,42);CHECK(p.current()==0);std::set<std::size_t> seen{*p.current()};while(p.next())seen.insert(*p.current());CHECK(seen.size()==4);auto track=p.current();p.set_shuffle(false,42);CHECK(p.current()==track);
std::cout<<"PLAYLIST_PASS checks="<<checks<<'\n';}
