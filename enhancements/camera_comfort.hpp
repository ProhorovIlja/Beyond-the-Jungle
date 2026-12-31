#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace enh::comfort {
struct Vec { double x=0,y=0,z=0; };
inline Vec add(Vec a,Vec b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
inline Vec mix(Vec a,Vec b,double t){return {a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,a.z+(b.z-a.z)*t};}
inline Vec scale(Vec a,double t){return {a.x*t,a.y*t,a.z*t};}
inline bool finite(Vec v){return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z);}
struct Pose { Vec position, angles; double fov=60; }; // degrees; angles yaw,pitch,roll
inline bool finite(Pose p){return finite(p.position)&&finite(p.angles)&&std::isfinite(p.fov)&&p.fov>0&&p.fov<180;}
inline double angle_mix(double a,double b,double t){return std::remainder(a+std::remainder(b-a,360.0)*t,360.0);}
enum class Mode { classic, reduced, custom };
struct Profile {
    Mode mode=Mode::classic;
    unsigned shake=100,bob=100,follow=100; // percentages; 100 is native
    bool disable_blur=false;
    unsigned fov=0; // 0 = native
    bool valid()const{return (mode==Mode::classic||mode==Mode::reduced||mode==Mode::custom)&&shake<=100&&bob<=100&&follow>=25&&follow<=200&&(fov==0||(fov>=40&&fov<=110));}
};
struct Capabilities { bool shake=false,bob=false,follow=false,blur=false,fov=false; };
struct Sample {
    Pose native{},base{}; // actual native render pose, and separately qualified base
    Vec shake_position{},shake_angles{},bob_position{},bob_angles{};
    std::uint64_t scene=0;
    bool gameplay=false,cut=false;
    double dt=0;
};
struct Output { Pose pose; bool modified=false,disable_blur=false; };
// Validator must check the proposed render pose for scene/collision/visibility.
// No guest state changes. A filter instance belongs to one local presentation view.
using Validate = bool(*)(const Pose&,void*);
class Filter {
    bool history_=false;
    std::uint64_t scene_=0;
    Pose previous_{};
public:
    void reset(){history_=false;}
    Output step(const Sample& s,Profile p,Capabilities c,Validate validate=nullptr,void* context=nullptr){
        Output native{s.native,false,false};
        if(!p.valid()||p.mode==Mode::classic||!s.gameplay||!finite(s.native)||!finite(s.base)||
           !finite(s.shake_position)||!finite(s.shake_angles)||!finite(s.bob_position)||!finite(s.bob_angles)||
           !std::isfinite(s.dt)||s.dt<=0||s.dt>.25){reset();return native;}
        const bool same=history_&&scene_==s.scene&&!s.cut;
        if(!same){previous_=s.base;scene_=s.scene;history_=true;return native;}
        if(p.mode==Mode::reduced){p.shake=0;p.bob=0;p.follow=100;p.disable_blur=true;p.fov=0;}
        Pose base=s.base;
        // Never reconstruct native pose from possibly incomplete components:
        // subtract only explicitly verified effects from the actual native pose.
        Pose out=s.native;
        if(c.shake&&p.shake!=100){
            const auto t=static_cast<double>(p.shake)/100-1;
            out.position=add(out.position,scale(s.shake_position,t));out.angles=add(out.angles,scale(s.shake_angles,t));
        }
        if(c.bob&&p.bob!=100){
            const auto t=static_cast<double>(p.bob)/100-1;
            out.position=add(out.position,scale(s.bob_position,t));out.angles=add(out.angles,scale(s.bob_angles,t));
        }
        if(c.follow&&p.follow!=100){
            // Bounded time-based smoothing; faster values reduce lag. At native
            // 100 there is no additional lag. Cannot extrapolate game camera.
            const double a=-std::expm1(-12.0*p.follow/100*s.dt);
            base.position=mix(previous_.position,s.base.position,a);
            base.angles={angle_mix(previous_.angles.x,s.base.angles.x,a),angle_mix(previous_.angles.y,s.base.angles.y,a),angle_mix(previous_.angles.z,s.base.angles.z,a)};
            out.position=add(out.position,add(base.position,scale(s.base.position,-1)));
            auto delta=[](double a0,double b0){return std::remainder(a0-b0,360.0);};
            out.angles=add(out.angles,{delta(base.angles.x,s.base.angles.x),delta(base.angles.y,s.base.angles.y),delta(base.angles.z,s.base.angles.z)});
        }
        if(c.fov&&p.fov)out.fov=static_cast<double>(p.fov);
        const bool changed=(c.shake&&p.shake!=100)||(c.bob&&p.bob!=100)||(c.follow&&p.follow!=100)||(c.fov&&p.fov!=0);
        if(changed&&(!finite(out)||!validate||!validate(out,context))){previous_=s.base;return {s.native,false,c.blur&&p.disable_blur};}
        previous_=base;
        return {out,changed,c.blur&&p.disable_blur};
    }
};
}
