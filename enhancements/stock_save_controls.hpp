#pragma once
#include "runtime_menu_bridge.hpp"

namespace enh {
// Adapter for recomp-ui's existing STATE_SLOT/SAVE_STATE/LOAD_STATE rows.
// No save format, files, serialization, or game progress is owned here.
// Provider owner thread calls host; provider lock protects cached UI reads.
class StockSaveControls {
public:
    enum class Result { unavailable, empty, confirm, changed, queued, refused };
private:
    struct Stamp {
        bool occupied=false;
        long long time=0;
        bool operator==(const Stamp& b)const{return occupied==b.occupied&&time==b.time;}
    };
    struct Armed {int slot;bool load;Stamp stamp;};
    RuntimeMenuBridge bridge_;
    const PsxMenuHost* host_=nullptr;
    int count_=0,slot_=1;
    bool available_=false;
    Stamp stamp_;
    std::optional<Armed> armed_;
    Stamp read_stamp()const{
        Stamp s;
        if(host_&&host_->state_info&&slot_>=1&&slot_<=count_){
            s.occupied=host_->state_info(slot_-1,&s.time)==1;
            if(!s.occupied)s.time=0;
        }
        return s;
    }
public:
    void detach(){bridge_.detach();host_=nullptr;count_=0;slot_=1;available_=false;stamp_={};armed_.reset();}
    bool attach(const PsxMenuHost* host){
        detach();
        if(!bridge_.attach(host)||!host->state_available||!host->state_info||!host->state_save||!host->state_load){detach();return false;}
        auto n=bridge_.slots();
        // Runtime menu host encodes slot+1 in an eight-bit field. Real PSXRecomp
        // exposes twelve manual slots; the separate quick slot is not included.
        if(!n||*n>255){detach();return false;}
        count_=*n;host_=host;return true;
    }
    int count()const{return count_;}
    int slot()const{return slot_;}
    bool available()const{return available_;}
    bool can_load()const{return available_&&stamp_.occupied;}
    bool occupied()const{return stamp_.occupied;}
    bool cancel(){const bool had=armed_.has_value();armed_.reset();return had;}
    // No disk polling: only cheap host policy checks during owner menu ticks.
    void refresh_policy(bool restart_pending){
        const auto n=bridge_.slots();
        const bool was=available_;
        available_=host_&&!restart_pending&&n&&*n==count_&&slot_>=1&&slot_<=count_&&
            !host_->netplay_active()&&host_->state_available();
        if(!available_)cancel();
        else if(!was)stamp_=read_stamp();
    }
    void opened(bool restart_pending){
        cancel();available_=false;stamp_={};refresh_policy(restart_pending);
    }
    bool select(int slot,bool restart_pending){
        cancel();refresh_policy(restart_pending);
        if(!available_||slot<1||slot>count_)return false;
        slot_=slot;stamp_=read_stamp();return true;
    }
    Result request(bool load,bool restart_pending,bool ui_confirmed){
        refresh_policy(restart_pending);
        if(!available_)return Result::unavailable;
        auto fresh=read_stamp();
        stamp_=fresh;
        if(load&&!fresh.occupied){cancel();return Result::empty;}
        const bool same=armed_&&armed_->slot==slot_&&armed_->load==load;
        const bool changed=same&&!(armed_->stamp==fresh);
        // Always confirm, including 'empty' slots, because the public API does
        // not distinguish empty from files it failed to inspect.
        if(!ui_confirmed||!same||changed){
            armed_=Armed{slot_,load,fresh};
            return changed?Result::changed:Result::confirm;
        }
        cancel();
        const auto result=bridge_.request_state(slot_-1,load);
        return result==RuntimeMenuBridge::Status::queued?Result::queued:Result::refused;
    }
};
}
