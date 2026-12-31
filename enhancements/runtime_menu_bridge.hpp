#pragma once
// Compile against the existing runtime's public SDK, not a copied ABI.
#include <psx_menu_host.h>
#include <optional>
#include <cstdint>

namespace enh {
// This object borrows the provider's host for its attach/detach lifetime.
// Calls are main-thread only. It does not replace the existing menu provider.
class RuntimeMenuBridge {
public:
    enum class Status { unavailable, invalid, refused, deferred_or_refused, queued, applied_or_queued, restart_required, invoked_unconfirmed };
    struct VideoResult { Status status; unsigned restart_bits=0; };
    enum class Vsync : int { off=0, on=1, adaptive=-1, vrr=2 };
    enum class Backend : int { software=0, opengl=1, vulkan=2 };
private:
    const PsxMenuHost* host_=nullptr;
    bool offline()const { return host_ && host_->netplay_active && !host_->netplay_active(); }
public:
    bool attach(const PsxMenuHost* host){
        host_=nullptr;
        if(!host||host->abi_version!=PSX_MENU_ABI_VERSION||!host->netplay_active)return false;
        host_=host;return true;
    }
    void detach(){host_=nullptr;}
    std::optional<PsxHostVideoSettings> video()const {
        if(!host_||!host_->video_get)return std::nullopt;
        PsxHostVideoSettings out{};host_->video_get(&out);return out;
    }
    // Deliberately only changes PC presentation fields; preserve all other fields.
    // The host owns persistence and restart policy, including backend restrictions.
    VideoResult presentation(std::optional<Backend> backend,Vsync sync,bool vulkan_validated=false){
        if(!host_||!host_->video_get||!host_->video_apply)return {Status::unavailable};
        if(!offline())return {Status::refused};
        const int v=static_cast<int>(sync);
        if(v!=0&&v!=1&&v!=-1&&v!=2)return {Status::invalid};
        if(backend){const auto b=static_cast<int>(*backend);if(b<0||b>2)return {Status::invalid};if(*backend==Backend::vulkan&&!vulkan_validated)return {Status::refused};}
        auto next=*video();next.vsync=v;next.frame_generation=0;
        if(backend)next.renderer=static_cast<int>(*backend);
        unsigned bits=host_->video_apply(&next);
        return {bits?Status::restart_required:Status::applied_or_queued,bits};
    }
    // Live (1) versus deferred/refused (0) is ambiguous in the host API.
    // Never use this result as proof of persisted state or actual scale.
    Status resolution(unsigned scale){
        if(!host_||!host_->mod_set)return Status::unavailable;
        if(scale<1||scale>32)return Status::invalid;
        if(!offline())return Status::refused;
        char value[4]{};unsigned i=0;if(scale>=10)value[i++]=char('0'+scale/10);value[i++]=char('0'+scale%10);value[i]='x';
        return host_->mod_set("psx.enhancement.internal-resolution","internal-resolution","resolution",value)?Status::applied_or_queued:Status::deferred_or_refused;
    }
    // Existing native controls UI owns persistence; invoke only after its
    // successful write. The void ABI does not acknowledge applied bindings.
    Status reload_native_bindings(bool provider_write_confirmed){
        if(!host_||!host_->reload_bindings)return Status::unavailable;
        if(!offline()||!provider_write_confirmed)return Status::refused;
        host_->reload_bindings();return Status::invoked_unconfirmed;
    }
    // Native game volume is the existing mixed output, not separate stems.
    std::optional<unsigned> native_volume()const{
        if(!host_||!host_->session_get)return std::nullopt;
        int value=0;
        if(!host_->session_get(PSX_MENU_SESSION_VOLUME,&value)||value<0||value>100)return std::nullopt;
        return static_cast<unsigned>(value);
    }
    Status request_native_volume(unsigned value){
        if(!host_||!host_->session_get||!host_->session_set||!host_->session_enabled)return Status::unavailable;
        if(value>100)return Status::invalid;
        if(!offline()||!native_volume()||!host_->session_enabled(PSX_MENU_SESSION_VOLUME))return Status::refused;
        return host_->session_set(PSX_MENU_SESSION_VOLUME,static_cast<int>(value))?Status::queued:Status::refused;
    }
    std::optional<int> slots()const{
        if(!host_||!host_->state_slot_count)return std::nullopt;
        const int n=host_->state_slot_count();return n>0?std::optional<int>(n):std::nullopt;
    }
    Status request_state(int slot,bool load){
        auto count=slots();if(!count||!host_->state_available||!host_->state_save||!host_->state_load)return Status::unavailable;
        if(slot<0||slot>=*count)return Status::invalid;
        if(!offline()||!host_->state_available())return Status::refused;
        if(load){if(!host_->state_info)return Status::unavailable;long long modified=0;if(!host_->state_info(slot,&modified))return Status::refused;}
        const int accepted=load?host_->state_load(slot):host_->state_save(slot);
        return accepted?Status::queued:Status::refused; // not completed!
    }
};
}
