#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace enh::input {
// Original menu action layer. The existing runtime retains ownership of guest
// controller mapping. No SDL polling, game-specific bindings or input injection.
enum class Family { keyboard_mouse, xbox, playstation, nintendo, generic };
enum class Kind { key, mouse, pad_button, pad_axis };
enum class Button : unsigned { south, east, west, north, up, down, left, right,
    lb, rb, lt, rt, ls, rs, back, start };
enum class Axis : unsigned { left_x_neg,left_x_pos,left_y_neg,left_y_pos,
    right_x_neg,right_x_pos,right_y_neg,right_y_pos };
enum class Action { up, down, left, right, accept, back, page_prev, page_next, favorites };
struct Control {
    Kind kind;
    unsigned code;
    friend bool operator<(Control a,Control b){return std::tie(a.kind,a.code)<std::tie(b.kind,b.code);}
    friend bool operator==(Control a,Control b){return a.kind==b.kind&&a.code==b.code;}
};
inline Control key(unsigned sc){return {Kind::key,sc};}
inline Control mouse(unsigned b){return {Kind::mouse,b};}
inline Control pad(Button b){return {Kind::pad_button,static_cast<unsigned>(b)};}
inline Control axis(Axis a){return {Kind::pad_axis,static_cast<unsigned>(a)};}
inline bool is_pad(Control c){return c.kind==Kind::pad_button||c.kind==Kind::pad_axis;}
inline bool valid(Control c){
    switch(c.kind){
        case Kind::key:return c.code>0&&c.code<512;
        case Kind::mouse:return c.code>=1&&c.code<=5;
        case Kind::pad_button:return c.code<=static_cast<unsigned>(Button::start);
        case Kind::pad_axis:return c.code<=static_cast<unsigned>(Axis::right_y_pos);
    }
    return false;
}
inline bool valid(Action a){return a>=Action::up&&a<=Action::favorites;}
inline bool valid(Family f){return f>=Family::keyboard_mouse&&f<=Family::generic;}
using Bindings=std::map<Action,std::vector<Control>>;
class Profile {
    Bindings binds_;
    static bool acceptable(const Bindings& b){
        std::set<Control> seen;
        for(const auto& entry:b){
            if(!valid(entry.first)||entry.second.size()>8)return false;
            for(auto c:entry.second)if(!valid(c)||!seen.insert(c).second)return false;
        }
        // Keep both device classes usable for essential menu navigation.
        for(auto a:{Action::up,Action::down,Action::left,Action::right,Action::accept,Action::back}){
            auto i=b.find(a);
            if(i==b.end()||!std::any_of(i->second.begin(),i->second.end(),is_pad)||
               !std::any_of(i->second.begin(),i->second.end(),[](Control c){return !is_pad(c);}))return false;
        }
        return true;
    }
public:
    // Host-menu defaults use SDL/USB physical scancode values. They are NOT
    // assumed to be the native title's gameplay keys; those remain unchanged.
    Profile():binds_({
        {Action::up,{key(82),key(26),pad(Button::up),axis(Axis::left_y_neg)}},
        {Action::down,{key(81),key(22),pad(Button::down),axis(Axis::left_y_pos)}},
        {Action::left,{key(80),key(4),pad(Button::left),axis(Axis::left_x_neg)}},
        {Action::right,{key(79),key(7),pad(Button::right),axis(Axis::left_x_pos)}},
        {Action::accept,{key(40),pad(Button::south)}},
        {Action::back,{key(41),pad(Button::east)}},
        {Action::page_prev,{key(75),pad(Button::lb)}},
        {Action::page_next,{key(78),pad(Button::rb)}},
        {Action::favorites,{key(9),pad(Button::north)}}
    }){}
    const Bindings& bindings()const{return binds_;}
    bool replace(Bindings next){if(!acceptable(next))return false;binds_=std::move(next);return true;}
    bool rebind(Action a,std::vector<Control> next){
        if(!valid(a))return false;
        auto draft=binds_;draft[a]=std::move(next);return replace(std::move(draft));
    }
    void reset(){*this=Profile();}
    std::vector<Control> controls(Action a,Family f)const{
        std::vector<Control> result;auto i=binds_.find(a);if(i==binds_.end())return result;
        for(auto c:i->second)if(is_pad(c)==(f!=Family::keyboard_mouse))result.push_back(c);
        return result;
    }
};
// Actual keyboard label must come from the active SDL layout adapter. Gamepad
// type/face labels are supplied by the backend, not inferred from product names.
using KeyLabel=std::function<std::string(unsigned)>;
inline std::string label(Control c,Family f,const KeyLabel& key_label={}){
    if(!valid(c)||!valid(f))return {};
    if(c.kind==Kind::key){auto name=key_label?key_label(c.code):"";return name.empty()?"Key "+std::to_string(c.code):name;}
    if(c.kind==Kind::mouse)return "Mouse "+std::to_string(c.code);
    if(c.kind==Kind::pad_axis){
        static const std::array<const char*,8> names={"LS Left","LS Right","LS Up","LS Down","RS Left","RS Right","RS Up","RS Down"};
        return names[c.code];
    }
    static const std::array<const char*,16> generic={"South","East","West","North","D-pad Up","D-pad Down","D-pad Left","D-pad Right","LB","RB","LT","RT","LS","RS","Back","Start"};
    static const std::array<const char*,16> xbox={"A","B","X","Y","D-pad Up","D-pad Down","D-pad Left","D-pad Right","LB","RB","LT","RT","LS","RS","View","Menu"};
    static const std::array<const char*,16> ps={"Cross","Circle","Square","Triangle","D-pad Up","D-pad Down","D-pad Left","D-pad Right","L1","R1","L2","R2","L3","R3","Create/Share","Options"};
    static const std::array<const char*,16> nintendo={"B","A","Y","X","D-pad Up","D-pad Down","D-pad Left","D-pad Right","L","R","ZL","ZR","LS","RS","Minus","Plus"};
    switch(f){case Family::xbox:return xbox[c.code];case Family::playstation:return ps[c.code];case Family::nintendo:return nintendo[c.code];default:return generic[c.code];}
}
struct Stick {double x=0,y=0;};
inline double normalized(std::int16_t v){return v<0?double(v)/32768.0:double(v)/32767.0;}
inline Stick radial(std::int16_t x,std::int16_t y,double deadzone=.20){
    if(!std::isfinite(deadzone)||deadzone<0||deadzone>=1)return {};
    const double vx=normalized(x),vy=normalized(y),n=std::hypot(vx,vy);
    if(n<=deadzone||n==0)return {};
    const double magnitude=(std::min(n,1.0)-deadzone)/(1.0-deadzone);
    return {vx/n*magnitude,vy/n*magnitude};
}
// Hysteresis eliminates repeat presses caused by noisy stick centers. Use one
// latch per axis; positive/negative cannot be active simultaneously.
class AxisLatch {
    int direction_=0;
public:
    int update(double v,double enter=.60,double exit=.40){
        if(!std::isfinite(v)||!std::isfinite(enter)||!std::isfinite(exit)||exit<0||enter<=exit||enter>1||std::abs(v)>1){direction_=0;return 0;}
        if(v>=enter)direction_=1;
        else if(v<=-enter)direction_=-1;
        else if((direction_==1&&v<=exit)||(direction_==-1&&v>=-exit))direction_=0;
        return direction_;
    }
    void reset(){direction_=0;}
};
struct Frame {
    // One selected local controller only. Backend performs device ownership,
    // input normalization and polling on its owner thread.
    std::set<Control> down;
    Family pad_family=Family::generic;
    unsigned mouse_motion=0; // absolute accumulated pixel movement in this sample
    bool focused=true;
};
struct Delta {
    std::set<Action> pressed,released,held;
    Family prompts=Family::keyboard_mouse;
};
class Router {
    Profile profile_;
    std::set<Control> prior_,blocked_;
    std::set<Action> held_;
    Family family_=Family::keyboard_mouse;
    bool resync_=true;
public:
    const Profile& profile()const{return profile_;}
    bool replace_profile(Bindings b){if(!profile_.replace(std::move(b)))return false;resync_=true;return true;}
    // Use on menu open/close, selected controller changes and capture transitions.
    void resync(){resync_=true;}
    Delta update(const Frame& f){
        Delta out;out.prompts=family_;
        if(!f.focused){out.released=held_;held_.clear();prior_.clear();blocked_.clear();resync_=true;return out;}
        std::set<Control> now;
        for(auto c:f.down)if(valid(c))now.insert(c);
        if(resync_){
            out.released=held_;held_.clear();blocked_=now;prior_=now;resync_=false;return out;
        }
        for(auto i=blocked_.begin();i!=blocked_.end();){
            if(!now.count(*i))i=blocked_.erase(i);else ++i;
        }
        bool keyboard=f.mouse_motion>=4,pad_event=false;
        for(auto c:now)if(!prior_.count(c)&&!blocked_.count(c)){
            if(is_pad(c))pad_event=true;else keyboard=true;
        }
        Family requested=valid(f.pad_family)&&f.pad_family!=Family::keyboard_mouse?f.pad_family:Family::generic;
        if(keyboard&&!pad_event)family_=Family::keyboard_mouse;
        else if(pad_event&&!keyboard)family_=requested;
        else if(pad_event&&keyboard&&family_!=Family::keyboard_mouse)family_=requested;
        // Switching reported family without a new meaningful input is ignored.
        for(const auto& item:profile_.bindings()){
            if(std::any_of(item.second.begin(),item.second.end(),[&](Control c){return now.count(c)&&!blocked_.count(c);}))out.held.insert(item.first);
        }
        for(auto a:out.held)if(!held_.count(a))out.pressed.insert(a);
        for(auto a:held_)if(!out.held.count(a))out.released.insert(a);
        out.prompts=family_;held_=out.held;prior_=std::move(now);return out;
    }
};
// Capture requires release of all controls initially held, then exactly one new
// press; simultaneous inputs do not choose a binding unpredictably.
class Capture {
    bool ready_=false;
public:
    void reset(){ready_=false;}
    std::optional<Control> update(const Frame& f){
        if(!f.focused){ready_=false;return std::nullopt;}
        if(f.down.empty()){ready_=true;return std::nullopt;}
        if(!ready_)return std::nullopt;
        ready_=false;
        if(f.down.size()!=1||!valid(*f.down.begin()))return std::nullopt;
        return *f.down.begin();
    }
};
// Caller-supplied monotonic milliseconds; one repeat at most per UI frame.
// No repeat for accept/back or when opposite directions are simultaneously held.
class NavRepeat {
    std::optional<Action> active_;
    std::uint64_t last_=0,next_=0;
public:
    std::optional<Action> update(const Delta& d,std::uint64_t now){
        std::optional<Action> selected;
        for(auto a:{Action::up,Action::down,Action::left,Action::right}){
            if(d.held.count(a)){if(selected){active_.reset();last_=now;return std::nullopt;}selected=a;}
        }
        if(!selected){active_.reset();last_=now;return std::nullopt;}
        if(now<last_){active_.reset();last_=now;return std::nullopt;}
        last_=now;
        if(!active_||active_!=selected){active_=selected;next_=now>std::numeric_limits<std::uint64_t>::max()-350?std::numeric_limits<std::uint64_t>::max():now+350;return selected;}
        if(now>=next_&&next_!=std::numeric_limits<std::uint64_t>::max()){next_=now>std::numeric_limits<std::uint64_t>::max()-80?std::numeric_limits<std::uint64_t>::max():now+80;return selected;}
        return std::nullopt;
    }
};
}
