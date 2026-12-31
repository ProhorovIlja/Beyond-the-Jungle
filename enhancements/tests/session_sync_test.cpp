#include "../session_sync.hpp"
#include <iostream>
#include <random>
#define CHECK(x) do{++checks;if(!(x)){std::cerr<<#x<<" at "<<__LINE__<<'\n';return 1;}}while(0)
using namespace enh;
int main(){unsigned checks=0;
    CHECK(wire::crc32(Bytes{'1','2','3','4','5','6','7','8','9'})==0xcbf43926u);
    Authority host(42); Replica guest(42);auto first=host.packet();CHECK(first);CHECK(guest.receive(*first)==Receive::accepted);CHECK(guest.revision()==0);CHECK(guest.receive(*first)==Receive::duplicate);
    CHECK(!host.commit(2,[](Session& s){return s.collect(0,1,100);}));CHECK(host.revision()==0);
    CHECK(host.commit(1,[](Session& s){return s.collect(0,1,100,1);}));auto one=*host.packet();CHECK(!host.commit(1,[](Session& s){return s.damage(1,99);}));CHECK(!host.commit(2,[](Session& s){return s.collect(1,1,100,1);}));CHECK(host.revision()==1);
    CHECK(host.commit(2,[](Session& s){return s.register_station(10,80)&&s.damage(0,50)&&s.damage(1,90);}));auto two=*host.packet();CHECK(host.commit(3,[](Session& s){return s.heal(0,10,50)==50;}));auto three=*host.packet();
    // Lose intermediate packets; the newest complete snapshot converges.
    CHECK(guest.receive(three)==Receive::accepted);CHECK(guest.state().score()==100);CHECK(guest.state().remaining(10,0)==30&&guest.state().remaining(10,1)==80);CHECK(guest.state().players()[0].health==100&&guest.state().players()[1].health==10);CHECK(guest.receive(two)==Receive::stale);CHECK(guest.receive(one)==Receive::stale);CHECK(guest.receive(three)==Receive::duplicate);
    CHECK(SessionCodec::digest(host.state())==SessionCodec::digest(guest.state()));
    auto alternative=SnapshotCodec::encode({42,3,Session{}});CHECK(guest.receive(*alternative)==Receive::conflict);CHECK(guest.state().score()==100);
    auto wrong=SnapshotCodec::encode({43,4,host.state()});CHECK(guest.receive(*wrong)==Receive::wrong_epoch);auto corrupted=three;corrupted[25]^=1;CHECK(guest.receive(corrupted)==Receive::invalid);CHECK(guest.revision()==3);
    for(std::size_t i=0;i<three.size();++i){Bytes truncated(three.begin(),three.begin()+i);CHECK(guest.receive(truncated)==Receive::invalid);}
    auto extra=three;extra.push_back(0);CHECK(guest.receive(extra)==Receive::invalid);
    CHECK(host.commit(4,[](Session& s){return s.connected(1,false);}));CHECK(host.commit(5,[](Session& s){return s.collect(0,2,7,1);}));CHECK(!host.commit(6,[](Session& s){return s.heal(1,10,50)>0;}));CHECK(host.commit(6,[](Session& s){return s.connected(1,true);}));
    Replica rejoin(42);auto six=*host.packet();CHECK(rejoin.receive(six)==Receive::accepted);CHECK(rejoin.state().players()[1].health==10&&rejoin.state().players()[1].lives==5);CHECK(rejoin.state().remaining(10,1)==80);CHECK(rejoin.state().score()==107);CHECK(rejoin.receive(three)==Receive::stale);
    CHECK(host.commit(7,[](Session& s){return s.set_checkpoint(0,99)&&s.damage(1,10);}));CHECK(host.state().players()[1].phase==Phase::respawn_pending);CHECK(host.commit(8,[](Session& s){return s.respawn(1);}));CHECK(host.commit(9,[](Session& s){return s.complete(0,2);}));CHECK(host.commit(10,[](Session& s){return s.next_stage(1);}));CHECK(rejoin.receive(*host.packet())==Receive::accepted);CHECK(rejoin.state().remaining(10,1)==0&&!rejoin.state().checkpoint());CHECK(rejoin.state().score()==107);CHECK(host.commit(11,[](Session& s){return s.collect(1,1,2);}));CHECK(rejoin.receive(*host.packet())==Receive::accepted);
    // Canonical ordering independent of insertion order.
    Session a,b;CHECK(a.collect(0,3,1)&&a.collect(0,1,1));CHECK(b.collect(0,1,1)&&b.collect(0,3,1));CHECK(a.register_station(9,5)&&a.register_station(2,10));CHECK(b.register_station(2,10)&&b.register_station(9,5));CHECK(SessionCodec::encode(a)==SessionCodec::encode(b));auto raw=*SessionCodec::encode(a);auto decoded=SessionCodec::decode(raw);CHECK(decoded&&SessionCodec::encode(*decoded)==raw);raw[1]=101;CHECK(!SessionCodec::decode(raw));
    Authority bounded(99);CHECK(!bounded.commit(1,[](Session& s){for(std::size_t i=0;i<=SessionCodec::max_objects;++i)s.register_station(i,1);return true;}));CHECK(bounded.revision()==0&&bounded.state().remaining(0,0)==0);
    // Burst loss, out-of-order delivery, duplicate packets, then reconnect.
    Authority source(77);Replica remote(77);std::vector<Bytes> packets;for(unsigned i=1;i<=200;++i){CHECK(source.commit(i,[&](Session& s){return s.collect(i%2,i,i,0);}));packets.push_back(*source.packet());}
    std::mt19937 rng(12345);std::shuffle(packets.begin(),packets.end(),rng);for(std::size_t i=0;i<packets.size();++i){if(i%3==0)continue;remote.receive(packets[i]);remote.receive(packets[i]);}
    auto latest=*source.packet();auto result=remote.receive(latest);CHECK(result==Receive::accepted||result==Receive::duplicate);CHECK(remote.revision()==200&&remote.state().score()==20100);CHECK(SessionCodec::encode(remote.state())==SessionCodec::encode(source.state()));
    // Corruption fuzz: CRC must reject every single-bit mutation.
    for(std::size_t i=0;i<latest.size();i+=3){auto fuzz=latest;fuzz[i]^=std::uint8_t(1u<<(i%8));CHECK(remote.receive(fuzz)==Receive::invalid);}
    auto resumed=Authority::resume(latest,78);CHECK(resumed);CHECK(resumed->revision()==0);CHECK(SessionCodec::encode(resumed->state())==SessionCodec::encode(source.state()));Replica fresh(78);CHECK(fresh.receive(latest)==Receive::wrong_epoch);CHECK(fresh.receive(*resumed->packet())==Receive::accepted);CHECK(fresh.revision()==0);CHECK(!Authority::resume(latest,77));CHECK(!Authority::resume(latest,0));CHECK(!Authority::resume(Bytes{1,2,3},78));
    CHECK(resumed->commit(1,[](Session& s){return s.collect(1,1000,25);}));CHECK(fresh.receive(*resumed->packet())==Receive::accepted);CHECK(fresh.state().score()==20125);
    // Valid framing/CRC with malformed canonical data is still refused.
    auto malformed=latest;malformed[25]=255;Bytes covered(malformed.begin(),malformed.end()-4);auto crc=wire::crc32(covered);for(unsigned i=0;i<4;++i)malformed[malformed.size()-4+i]=std::uint8_t(crc>>(8*i));CHECK(remote.receive(malformed)==Receive::invalid);
    CHECK(!SnapshotCodec::encode({0,0,Session{}}));CHECK(!SnapshotCodec::decode(Bytes(SnapshotCodec::max_packet+1,0)));
    std::cout<<"SESSION_SYNC_PASS checks="<<checks<<'\n';
}
