#pragma once
#include "checkpoint_policy.hpp"
#include <array>
#include <cstdint>
#include <limits>
#include <optional>

namespace enh::flow {
// Original transport-independent coordinator. No guest menu/animation code.
// Main/control-thread only. The caller must authenticate seat assignments,
// validate campaign targets and confirm actual runtime barriers.
enum class Page { home, settings, appearance, auxiliary, selection };
enum class State { lobby, playing, paused, results, barrier, recovery, closed };
enum class Target { new_run, load_run, next_stage, main_menu };
enum class Operation { start, advance, return_menu, pause, resume };
struct Proposal {std::uint64_t id;Target target;std::uint64_t content;};
struct Seat {bool connected=false,ready=false;Page page=Page::home;std::uint64_t generation=0,sequence=0;};
struct Intent {std::uint64_t epoch,generation,sequence;};
struct Barrier {
    std::uint64_t id;
    Operation operation;
    State origin;
    unsigned required,arrived=0;
    std::optional<std::uint64_t> tick;
};
class Coordinator {
    std::uint64_t epoch_,serial_=0,phase_token_=0;
    State state_=State::lobby;
    std::array<Seat,2> seats_{};
    std::optional<Proposal> proposal_;
    std::optional<Barrier> barrier_;
    CheckpointPolicy saves_;
    bool result_saved_=false,solo_continue_=false;

    bool valid_seat(unsigned s)const{return s<2&&seats_[s].connected;}
    unsigned connected_mask()const{return (seats_[0].connected?1u:0u)|(seats_[1].connected?2u:0u);}
    bool check(unsigned s,Intent i)const{
        return epoch_&&valid_seat(s)&&i.epoch==epoch_&&i.generation==seats_[s].generation&&
            seats_[s].sequence<std::numeric_limits<std::uint64_t>::max()&&i.sequence==seats_[s].sequence+1;
    }
    void consume(unsigned s,Intent i){seats_[s].sequence=i.sequence;}
    void clear_ready(){for(auto& seat:seats_)seat.ready=false;}
    bool next_serial(){if(serial_==std::numeric_limits<std::uint64_t>::max())return false;++serial_;return true;}
    bool begin(Operation op,unsigned required){
        if(!required||!next_serial())return false;
        barrier_=Barrier{serial_,op,state_,required,0,std::nullopt};state_=State::barrier;
        clear_ready();return true;
    }
    void maybe_launch(){
        const unsigned mask=connected_mask();
        const bool both=mask==3&&seats_[0].ready&&seats_[1].ready;
        const bool solo=mask==1&&state_==State::results&&solo_continue_&&seats_[0].ready;
        if(!proposal_||(!both&&!solo))return;
        if(state_==State::lobby){begin(Operation::start,3);}
        else if(state_==State::results&&result_saved_&&!saves_.pending()&&!saves_.in_flight()){
            begin(proposal_->target==Target::next_stage?Operation::advance:Operation::return_menu,mask);
        }
    }
public:
    explicit Coordinator(std::uint64_t epoch):epoch_(epoch){}
    std::uint64_t epoch()const{return epoch_;}
    std::uint64_t phase_token()const{return phase_token_;}
    State state()const{return state_;}
    const auto& seats()const{return seats_;}
    const auto& proposal()const{return proposal_;}
    const auto& barrier()const{return barrier_;}
    bool results_saved()const{return result_saved_&&!saves_.pending()&&!saves_.in_flight();}
    bool solo_continue()const{return solo_continue_;}
    // Trusted session membership update. Fresh increasing generation prevents
    // delayed commands from the previous connection. Seat 0 is session host.
    bool join(unsigned s,std::uint64_t generation){
        if(!epoch_||s>=2||state_==State::closed||state_==State::barrier||state_==State::recovery||
            seats_[s].connected||!generation||generation<=seats_[s].generation||(s==1&&!seats_[0].connected))return false;
        seats_[s]=Seat{true,false,Page::home,generation,0};solo_continue_=false;clear_ready();proposal_.reset();return true;
    }
    bool leave(unsigned s,std::uint64_t generation){
        if(!valid_seat(s)||seats_[s].generation!=generation)return false;
        seats_[s].connected=false;solo_continue_=false;clear_ready();
        if(s==0){
            // No host migration. Runtime must close and recover last durable save.
            seats_[1].connected=false;state_=State::closed;proposal_.reset();barrier_.reset();return true;
        }
        if(state_==State::barrier)state_=State::recovery;
        else proposal_.reset();
        return true;
    }
    // Logical presence only (no animation commands, positions or menu layout).
    bool navigate(unsigned s,Intent i,Page page){
        if(!check(s,i)||state_!=State::lobby||page<Page::home||page>Page::selection)return false;
        seats_[s].page=page;if(page!=Page::home)seats_[s].ready=false;consume(s,i);return true;
    }
    // Only host chooses the already validated opaque target. main_menu needs
    // no target; new/load/next require nonzero application-issued ID.
    bool propose(unsigned s,Intent i,Target target,std::uint64_t content){
        if(s!=0||!check(s,i)||target<Target::new_run||target>Target::main_menu)return false;
        if(state_==State::lobby){
            if(seats_[0].page!=Page::home||(target!=Target::new_run&&target!=Target::load_run)||!content)return false;
        }else if(state_==State::results){
            if((target!=Target::next_stage&&target!=Target::main_menu)||(target==Target::main_menu?content!=0:content==0))return false;
        }else return false;
        if(!next_serial())return false;
        proposal_=Proposal{serial_,target,content};clear_ready();consume(s,i);return true;
    }
    bool ready(unsigned s,Intent i,std::uint64_t proposal_id,bool value){
        if(!check(s,i)||(state_!=State::lobby&&state_!=State::results)||!proposal_||proposal_->id!=proposal_id||
            (value&&state_==State::lobby&&seats_[s].page!=Page::home))return false;
        seats_[s].ready=value;consume(s,i);maybe_launch();return true;
    }
    // Explicit desired value, not toggle. Simultaneous duplicate requests cannot
    // undo each other. Either connected player may initiate pause or resume.
    bool pause(unsigned s,Intent i,std::uint64_t observed_phase,bool desired){
        if(!check(s,i)||observed_phase!=phase_token_)return false;
        if(state_==State::barrier&&barrier_&&
           ((desired&&barrier_->operation==Operation::pause)||(!desired&&barrier_->operation==Operation::resume))){
            consume(s,i);return true;
        }
        if((state_==State::paused&&desired)||(state_==State::playing&&!desired)){consume(s,i);return true;}
        if((desired&&state_!=State::playing)||(!desired&&state_!=State::paused))return false;
        if(!begin(desired?Operation::pause:Operation::resume,connected_mask()))return false;
        consume(s,i);return true;
    }
    // Runtime-owned barrier API, not remote commands. Use a transport-confirmed
    // common simulation boundary; no local-only pause or early simulation.
    bool arm(std::uint64_t id,std::uint64_t tick){
        if(state_!=State::barrier||!barrier_||barrier_->id!=id||barrier_->tick)return false;
        barrier_->tick=tick;return true;
    }
    bool arrive(std::uint64_t id,unsigned s,std::uint64_t generation,std::uint64_t tick){
        if(state_!=State::barrier||!barrier_||barrier_->id!=id||!barrier_->tick||*barrier_->tick!=tick||
            !valid_seat(s)||seats_[s].generation!=generation||!(barrier_->required&(1u<<s)))return false;
        barrier_->arrived|=1u<<s;return true;
    }
    bool commit(std::uint64_t id){
        if(state_!=State::barrier||!barrier_||barrier_->id!=id||!barrier_->tick||barrier_->arrived!=barrier_->required)return false;
        const auto op=barrier_->operation;phase_token_=barrier_->id;barrier_.reset();solo_continue_=false;
        if(op==Operation::pause)state_=State::paused;
        else if(op==Operation::return_menu){state_=State::lobby;proposal_.reset();for(auto& seat:seats_)seat.page=Page::home;}
        else {state_=State::playing;if(op!=Operation::resume)proposal_.reset();}
        if(op==Operation::advance||op==Operation::return_menu||op==Operation::start)result_saved_=false;
        return true;
    }
    // On timeout/disconnect, do NOT assume either simulation resumed. Runtime
    // must cancel the barrier and prove both surviving sides restored origin.
    bool fail(std::uint64_t id){
        if(state_!=State::barrier||!barrier_||barrier_->id!=id)return false;
        state_=State::recovery;clear_ready();return true;
    }
    bool recover(std::uint64_t id,bool runtime_origin_restored){
        if(state_!=State::recovery||!barrier_||barrier_->id!=id||!runtime_origin_restored)return false;
        state_=barrier_->origin;phase_token_=barrier_->id;barrier_.reset();clear_ready();proposal_.reset();return true;
    }
    // Trusted confirmed end of level. Shared results only; the E01 rule model
    // owns score/bonus values and this coordinator never awards them twice.
    bool completed(){
        if(state_!=State::playing)return false;
        state_=State::results;proposal_.reset();clear_ready();result_saved_=false;solo_continue_=false;
        return saves_.request(SaveReason::level_transition);
    }
    // Explicit choice after a genuine disconnect, never while guest is present.
    // The host can keep waiting instead; this does not implement host migration.
    bool continue_without_guest(unsigned s,Intent i,bool value){
        if(s!=0||!check(s,i)||state_!=State::results||connected_mask()!=1)return false;
        solo_continue_=value;clear_ready();consume(s,i);return true;
    }
    bool manual_save(unsigned s,Intent i){
        if(state_!=State::results||!check(s,i))return false;
        if(!saves_.request(SaveReason::manual))return false;
        consume(s,i);return true;
    }
    std::optional<SaveTicket> begin_save(bool coherent_runtime_checkpoint){
        if(state_!=State::results)return std::nullopt;
        return saves_.begin(coherent_runtime_checkpoint);
    }
    bool finish_save(std::uint64_t token,bool durable){
        if(state_!=State::results||!saves_.finish(token,durable))return false;
        result_saved_=durable&&!saves_.pending();maybe_launch();return true;
    }
};
}
