#pragma once
#include "runtime_menu_bridge.hpp"
#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <vector>
namespace enh::graphics {
using Bridge=RuntimeMenuBridge;
struct Identity {
    std::string build,adapter,driver,workload;
    unsigned width=0,height=0,target_fps=0;
    bool coop=false,hud=false;
    bool valid()const{return !build.empty()&&!adapter.empty()&&!driver.empty()&&!workload.empty()&&width>0&&height>0&&target_fps>0&&target_fps<=1000;}
    bool operator==(const Identity& o)const{return build==o.build&&adapter==o.adapter&&driver==o.driver&&workload==o.workload&&width==o.width&&height==o.height&&target_fps==o.target_fps&&coop==o.coop&&hud==o.hud;}
};
struct Observation {
    Identity identity;
    Bridge::Backend backend=Bridge::Backend::opengl;
    unsigned scale=1,runs=0;
    double p95=0,p99=0;
    bool visual=false,guest_speed=false,backend_available=false,scale_available=false,hud=false,coop_camera=false;
    // Explicit qualification with VSync and frame generation off.
    bool clean_presentation=false;
};
inline bool eligible(const Identity& id,const Observation& o){
    const auto b=o.backend;
    if(!id.valid()||!(id==o.identity)||!o.visual||!o.guest_speed||!o.backend_available||!o.scale_available||!o.clean_presentation||
       (id.hud&&!o.hud)||(id.coop&&!o.coop_camera)||o.runs<2||o.scale<1||o.scale>32||
       (b!=Bridge::Backend::software&&b!=Bridge::Backend::opengl&&b!=Bridge::Backend::vulkan)||
       (b==Bridge::Backend::software&&o.scale!=1))return false;
    const auto budget=1000.0/id.target_fps;
    return std::isfinite(o.p95)&&std::isfinite(o.p99)&&o.p95>0&&o.p99>=o.p95&&o.p95<=budget&&o.p99<=1.25*budget;
}
inline std::optional<Observation> recommend(const Identity& id,const std::vector<Observation>& observations){
    std::optional<Observation> best;
    for(const auto& o:observations){
        if(!eligible(id,o))continue;
        if(!best||o.scale>best->scale||(o.scale==best->scale&&(o.p99<best->p99||(o.p99==best->p99&&(o.p95<best->p95||(o.p95==best->p95&&static_cast<int>(o.backend)<static_cast<int>(best->backend)))))))best=o;
    }
    return best;
}
// Explicit two-phase request. The first call may require a renderer restart.
// Second phase requires a fresh observation of the running presentation backend;
// neither request confirms that the scale actually persisted.
inline Bridge::VideoResult request_presentation(Bridge& bridge,const Identity& id,const Observation& q){
    if(!eligible(id,q))return {Bridge::Status::refused};
    return bridge.presentation(q.backend,Bridge::Vsync::off,q.backend==Bridge::Backend::vulkan);
}
inline Bridge::Status request_scale(Bridge& bridge,const Identity& id,const Observation& q,bool backend_running_confirmed){
    if(!eligible(id,q)||!backend_running_confirmed)return Bridge::Status::refused;
    auto video=bridge.video();
    if(!video||video->renderer!=static_cast<int>(q.backend)||video->vsync!=0||video->frame_generation!=0)return Bridge::Status::refused;
    return bridge.resolution(q.scale);
}
}
