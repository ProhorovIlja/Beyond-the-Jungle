#pragma once
#include "settings_navigation.hpp"
#include <psx_menu_host.h>
#include <array>
#include <optional>

namespace enh::settings {
// Owner-thread adapter for the pinned public host ABI. Never registers a
// provider on its own or replaces the title's menu.
enum class Section : Id { display=1, graphics=2, audio=3 };
enum class Setting : Id {
    window_scale=1, vsync, internal_resolution, pgxp, crt, antialiasing,
    scanlines, smoothing, texture_filtering, dithering, volume
};
struct Descriptor {
    Section section; Setting id; const char* label;
    int session, minimum, maximum, step;
};
inline constexpr std::array<Descriptor,11> descriptors={{
    {Section::display,Setting::window_scale,"Window scale",PSX_MENU_SESSION_WINDOW_SCALE,1,4,1},
    {Section::display,Setting::vsync,"VSync",0,0,3,1}, // choice index, not native enum
    {Section::graphics,Setting::internal_resolution,"Internal resolution",PSX_MENU_SESSION_INTERNAL_RESOLUTION,0,6,1},
    {Section::graphics,Setting::pgxp,"Geometry correction (PGXP)",PSX_MENU_SESSION_PGXP,0,1,1},
    {Section::graphics,Setting::crt,"CRT filter",PSX_MENU_SESSION_CRT_FILTER,0,1,1},
    {Section::graphics,Setting::antialiasing,"Antialiasing",PSX_MENU_SESSION_ANTIALIASING,0,2,1},
    {Section::graphics,Setting::scanlines,"Scanlines",PSX_MENU_SESSION_SCANLINES,0,1,1},
    {Section::graphics,Setting::smoothing,"Smoothing",PSX_MENU_SESSION_SMOOTHING,0,2,1},
    {Section::graphics,Setting::texture_filtering,"Texture filtering",PSX_MENU_SESSION_TEXTURE_FILTERING,0,3,1},
    {Section::graphics,Setting::dithering,"Dithering",PSX_MENU_SESSION_DITHERING,0,2,1},
    {Section::audio,Setting::volume,"Master volume",PSX_MENU_SESSION_VOLUME,0,100,5}
}};
inline const Descriptor* descriptor(Setting id){
    for(const auto& d:descriptors)if(d.id==id)return &d;
    return nullptr;
}
inline constexpr std::array<int,4> vsync_values={0,1,-1,2};
inline constexpr std::array<unsigned,7> resolution_values={1,2,3,4,5,6,8};
inline std::string value_label(Setting id,int value){
    auto d=descriptor(id);if(!d||value<d->minimum||value>d->maximum)return {};
    switch(id){
        case Setting::vsync:{const char* names[]={"Off","On","Adaptive","VRR"};return names[value];}
        case Setting::internal_resolution:return std::to_string(resolution_values[static_cast<std::size_t>(value)])+"x";
        case Setting::window_scale:return std::to_string(value)+"x";
        case Setting::volume:return std::to_string(value)+"%";
        case Setting::pgxp:case Setting::crt:case Setting::scanlines:return value?"On":"Off";
        case Setting::antialiasing:{const char* names[]={"Off","FXAA","FXAA HQ"};return names[value];}
        case Setting::smoothing:{const char* names[]={"Game","Smooth","Sharp"};return names[value];}
        case Setting::texture_filtering:{const char* names[]={"Game","Nearest","Bilinear","xBR"};return names[value];}
        case Setting::dithering:{const char* names[]={"Off","Console","Fine"};return names[value];}
    }
    return {};
}
struct Value { Setting id; int current; bool enabled; };
enum class ApplyState { idle, editing, no_change, unavailable, refused, conflict,
    queued, restart_required, readback_matches, awaiting_readback };
struct Edit { Setting id; int original, desired; };
struct Result { ApplyState state=ApplyState::idle; unsigned restart_bits=0; };
class RuntimeSettings {
    const PsxMenuHost* host_=nullptr;
    std::optional<Edit> draft_,pending_;
    Result result_{};
    bool offline()const{return host_&&host_->netplay_active&&!host_->netplay_active();}
    std::optional<int> read(const Descriptor& d)const{
        if(!host_)return {};
        int v=0;
        if(!d.session){
            if(!host_->video_get)return {};
            PsxHostVideoSettings video{};host_->video_get(&video);
            auto it=std::find(vsync_values.begin(),vsync_values.end(),video.vsync);
            if(it==vsync_values.end())return {};
            return static_cast<int>(it-vsync_values.begin());
        }
        if(!host_->session_get||!host_->session_get(d.session,&v)||v<d.minimum||v>d.maximum)return {};
        return v;
    }
    bool writable(const Descriptor& d)const{
        if(!offline())return false;
        if(!d.session)return host_->video_get&&host_->video_apply;
        return host_->session_get&&host_->session_set&&host_->session_enabled&&host_->session_enabled(d.session);
    }
    Result set(ApplyState state,unsigned bits=0){return result_={state,bits};}
public:
    bool attach(const PsxMenuHost* host){
        detach();
        if(!host||host->abi_version!=PSX_MENU_ABI_VERSION||!host->netplay_active)return false;
        host_=host;return true;
    }
    void detach(){host_=nullptr;draft_.reset();pending_.reset();result_={};}
    const auto& draft()const{return draft_;}
    const auto& pending()const{return pending_;}
    Result result()const{return result_;}
    std::vector<Value> values()const{
        std::vector<Value> result;
        for(const auto& d:descriptors)if(auto v=read(d))result.push_back({d.id,*v,writable(d)&&!pending_});
        return result;
    }
    std::vector<Page> pages(unsigned display_width,unsigned graphics_width,unsigned audio_width)const{
        std::vector<Page> out;
        const auto all=values();
        for(auto section:{Section::display,Section::graphics,Section::audio}){
            Page p{static_cast<Id>(section),section==Section::display?display_width:section==Section::graphics?graphics_width:audio_width,{}};
            for(auto v:all)if(descriptor(v.id)->section==section)p.rows.push_back({static_cast<Id>(v.id),v.enabled});
            if(!p.rows.empty())out.push_back(std::move(p));
        }
        return out;
    }
    Result begin(Setting id){
        if(pending_||draft_)return result_;
        const auto* d=descriptor(id);if(!d)return set(ApplyState::unavailable);
        auto v=read(*d);if(!v)return set(ApplyState::unavailable);
        if(!writable(*d))return set(ApplyState::refused);
        draft_=Edit{id,*v,*v};return set(ApplyState::editing);
    }
    Result change(int direction){
        if(!draft_||direction==0)return result_;
        const auto& d=*descriptor(draft_->id);
        draft_->desired=std::clamp(draft_->desired+(direction>0?d.step:-d.step),d.minimum,d.maximum);
        return set(ApplyState::editing);
    }
    Result cancel(){
        if(!draft_)return result_; // cannot cancel a queued host operation
        draft_.reset();return set(ApplyState::idle);
    }
    // Confirm only a single setting. Compare against fresh readback and host
    // policy before mutating; do not silently overwrite external changes.
    Result confirm(){
        if(!draft_)return result_;
        auto edit=*draft_;draft_.reset();const auto& d=*descriptor(edit.id);
        auto before=read(d);if(!before)return set(ApplyState::unavailable);
        if(!writable(d))return set(ApplyState::refused);
        if(*before!=edit.original)return set(ApplyState::conflict);
        if(edit.original==edit.desired)return set(ApplyState::no_change);
        if(!d.session){
            // Preserve all unrelated fields, unlike a preset application.
            PsxHostVideoSettings next{};host_->video_get(&next);
            if(next.vsync!=vsync_values[static_cast<std::size_t>(edit.original)])return set(ApplyState::conflict);
            next.vsync=vsync_values[static_cast<std::size_t>(edit.desired)];
            const auto bits=host_->video_apply(&next);
            pending_=edit;
            return set(bits?ApplyState::restart_required:ApplyState::queued,bits);
        }
        const int status=host_->session_set(d.session,edit.desired);
        if(status!=1&&status!=PSX_MENU_SESSION_AT_RESTART)return set(ApplyState::refused);
        pending_=edit;
        return set(status==PSX_MENU_SESSION_AT_RESTART?ApplyState::restart_required:ApplyState::queued);
    }
    // Explicit caller refresh, never a timer. Readback is a reported host
    // value, NOT proof of a persisted file or effective renderer. A restart
    // request stays pending for the context lifetime, as the ABI has no ack.
    Result refresh(){
        if(!pending_||result_.state==ApplyState::restart_required)return result_;
        auto v=read(*descriptor(pending_->id));
        if(v&&*v==pending_->desired){pending_.reset();return set(ApplyState::readback_matches);}
        return set(ApplyState::awaiting_readback);
    }
    // Provider must have independently confirmed completion or refusal.
    // No retry or write occurs here. A fresh edit reads current host state.
    Result acknowledge_external_completion(bool provider_verified){
        if(!provider_verified||!pending_)return result_;
        pending_.reset();return set(ApplyState::idle);
    }
};
// Connect existing E16 navigation to actionable runtime settings. Caller draws
// model and modal UI; no SDL/GL context use in this controller.
class RuntimeSettingsMenu {
    RuntimeSettings settings_;
    Navigator navigation_;
    bool close_requested_=false,wait_release_=false;
public:
    RuntimeSettings& settings(){return settings_;}
    const RuntimeSettings& settings()const{return settings_;}
    Navigator& navigation(){return navigation_;}
    const Navigator& navigation()const{return navigation_;}
    bool rebuild(unsigned display_width,unsigned graphics_width,unsigned audio_width){
        return navigation_.configure(settings_.pages(display_width,graphics_width,audio_width));
    }
    bool take_close_request(){bool out=close_requested_;close_requested_=false;return out;}
    Result update(const input::Delta& delta,std::uint64_t time){
        using A=input::Action;
        navigation_.prompt_family(delta.prompts);
        if(wait_release_){
            if(delta.held.empty()&&delta.pressed.empty())wait_release_=false;
            return settings_.result();
        }
        if(settings_.draft()){
            // Modal consumes navigation; no moving to a different page while
            // confirming a staged value. Only deliberate edges modify it.
            if(delta.pressed.count(A::back)){navigation_.resync();wait_release_=true;return settings_.cancel();}
            if(delta.pressed.count(A::accept)){navigation_.resync();wait_release_=true;return settings_.confirm();}
            const bool left=delta.pressed.count(A::left),right=delta.pressed.count(A::right);
            if(left!=right)return settings_.change(right?1:-1);
            return settings_.result();
        }
        return dispatch(navigation_.update(delta,time));
    }
    bool click_tab(unsigned x){return !settings_.draft()&&navigation_.click_tab(x);}
    Result click_row(Id id){if(settings_.draft())return settings_.result();return dispatch(navigation_.click_row(id,true));}
    Result dispatch(Request r){
        if(r.intent==Intent::back){
            if(settings_.draft())return settings_.cancel();
            close_requested_=true;return settings_.result();
        }
        if(r.intent!=Intent::activate&&r.intent!=Intent::decrement&&r.intent!=Intent::increment)return settings_.result();
        const auto id=static_cast<Setting>(r.row);
        const auto* d=descriptor(id);
        const auto v=navigation_.view();
        // Reject stale or forged page/row actions, including clicks on hidden rows.
        if(!d||r.page!=static_cast<Id>(d->section)||v.page!=r.page||v.row!=r.row)return settings_.result();
        if(settings_.pending())return settings_.result();
        if(settings_.draft()&&settings_.draft()->id!=id)return settings_.result();
        if(!settings_.draft()){
            auto result=settings_.begin(id);
            if(result.state!=ApplyState::editing)return result;
        }else if(r.intent==Intent::activate)return settings_.confirm();
        if(r.intent==Intent::decrement||r.intent==Intent::increment)return settings_.change(r.intent==Intent::increment?1:-1);
        return settings_.result();
    }
};
}
