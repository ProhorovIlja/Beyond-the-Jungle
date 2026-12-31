#pragma once
#include "net_diagnostics.hpp"
#include <psx_netplay.h>
namespace enh::net {
// Read-only, native SDK-typed getters. The owner supplies actual function
// addresses from its linked runtime on the runtime/control thread.
struct RuntimeApi {
    decltype(&psx_netplay_active) active=nullptr;
    decltype(&psx_netplay_is_running) running=nullptr;
    decltype(&psx_netplay_rollback_mode) rollback=nullptr;
    decltype(&psx_netplay_is_resimulating) resimulating=nullptr;
    decltype(&psx_netplay_in_load_barrier) load_barrier=nullptr;
    decltype(&psx_netplay_input_delay) input_delay=nullptr;
    decltype(&psx_netplay_remote_lead) remote_lead=nullptr;
    decltype(&psx_netplay_sim_tick) sim_tick=nullptr;
    decltype(&psx_netplay_resolved_through) resolved_through=nullptr;
    decltype(&psx_netplay_ice_failed) ice_failed=nullptr;
};
struct RuntimeStatus {
    bool active=false,running=false,rollback=false,resimulating=false,load_barrier=false,ice_failed=false;
    std::optional<unsigned> input_delay_frames;
    std::optional<int> remote_lead_frames;
    std::optional<std::uint32_t> sim_tick,confirmed_through;
};
inline std::optional<RuntimeStatus> read(RuntimeApi api){
    if(!api.active||!api.running||!api.rollback||!api.resimulating||!api.load_barrier||
       !api.input_delay||!api.remote_lead||!api.sim_tick||!api.resolved_through||!api.ice_failed)return {};
    RuntimeStatus s;s.active=api.active()!=0;
    if(!s.active)return s; // inactive input delay getter has nonzero default
    s.running=api.running()!=0;s.rollback=api.rollback()!=0;s.resimulating=api.resimulating()!=0;
    s.load_barrier=api.load_barrier()!=0;s.ice_failed=api.ice_failed()!=0;
    if(s.running){
        const auto d=api.input_delay();if(d>=0&&d<=120)s.input_delay_frames=static_cast<unsigned>(d);
        s.remote_lead_frames=api.remote_lead();s.sim_tick=api.sim_tick();
        if(s.rollback){const auto resolved=api.resolved_through();if(resolved)s.confirmed_through=resolved;}
    }
    return s;
}
inline std::vector<std::string> runtime_lines(const RuntimeStatus& s){
    if(!s.active)return {"Offline"};
    std::vector<std::string> lines;
    if(s.ice_failed)lines.push_back("ICE failed");
    else if(s.load_barrier)lines.push_back("Synchronizing save");
    else if(!s.running)lines.push_back("Connecting");
    else if(s.resimulating)lines.push_back("Rollback resimulation");
    else lines.push_back(s.rollback?"Rollback mode":"Delay-sync mode");
    if(s.input_delay_frames)lines.push_back("Input delay "+std::to_string(*s.input_delay_frames)+" frames");
    if(s.remote_lead_frames)lines.push_back("Remote lead "+std::to_string(*s.remote_lead_frames)+" frames");
    // No peer RTT in this facade; never derive ping from remote lead or delay.
    return lines;
}
}
