#pragma once
#include "input_router.hpp"
#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace enh::settings {
// Generic host menu navigation. Renderer supplies measured tab widths and
// stable row IDs, not copied art, guest addresses, or fabricated capabilities.
using Id = std::uint32_t;
struct Row { Id id; bool enabled=true; };
struct Page { Id id; unsigned width; std::vector<Row> rows; };
struct Tab { Id id; unsigned x,width; bool selected; };
struct View {
    std::vector<Tab> tabs;
    bool hidden_left=false,hidden_right=false;
    std::optional<Id> page,row;
    std::size_t first_row=0,last_row=0; // half-open, in page row indices
    input::Family prompts=input::Family::keyboard_mouse;
};
enum class Intent { none, back, activate, decrement, increment };
struct Request { Intent intent=Intent::none; Id page=0,row=0; };
class Navigator {
    struct Memory { std::optional<Id> row; std::size_t first=0; };
    std::vector<Page> pages_;
    std::map<Id,Memory> memory_;
    std::size_t selected_=0,first_=0;
    unsigned width_=1,row_capacity_=1;
    bool loop_=false;
    input::Family prompts_=input::Family::keyboard_mouse;
    input::NavRepeat repeat_;
    static constexpr unsigned gap_=8;
    unsigned tab_width(std::size_t i)const{return std::min(pages_[i].width,width_);}
    std::size_t end(std::size_t first)const{
        unsigned used=0;auto i=first;
        for(;i<pages_.size();++i){
            const auto w=tab_width(i),g=i==first?0u:gap_;
            if(g>width_-used||w>width_-used-g)break;
            used+=g+w;
        }
        return i;
    }
    void reveal_tab(){
        if(pages_.empty()){first_=0;return;}
        first_=std::min(first_,selected_);
        while(end(first_)<=selected_)++first_;
        // Fill vacant space on the left after viewport growth or page removal.
        while(first_>0&&end(first_-1)>selected_&&end(first_-1)==end(first_))--first_;
    }
    Memory& mem(){return memory_.at(pages_[selected_].id);}
    std::optional<std::size_t> row_index()const{
        if(pages_.empty())return {};
        const auto& p=pages_[selected_]; const auto& m=memory_.at(p.id);
        for(std::size_t i=0;i<p.rows.size();++i)if(p.rows[i].enabled&&m.row==p.rows[i].id)return i;
        return {};
    }
    void reveal_row(){
        if(pages_.empty())return;
        auto& m=mem();const auto n=pages_[selected_].rows.size();
        m.first=std::min(m.first,n>row_capacity_?n-row_capacity_:0);
        auto i=row_index();
        if(!i){m.row.reset();for(const auto& r:pages_[selected_].rows)if(r.enabled){m.row=r.id;break;}i=row_index();}
        if(!i)return;
        if(*i<m.first)m.first=*i;
        if(*i-m.first>=row_capacity_)m.first=*i-row_capacity_+1;
    }
    Request request(Intent type)const{
        if(pages_.empty())return {};
        auto i=row_index();if(!i)return {};
        return {type,pages_[selected_].id,pages_[selected_].rows[*i].id};
    }
    bool step_page(bool right){
        if(pages_.empty())return false;
        auto i=selected_;
        if(right){if(i+1<pages_.size())++i;else if(loop_)i=0;}
        else{if(i>0)--i;else if(loop_)i=pages_.size()-1;}
        if(i==selected_)return false;
        selected_=i;reveal_tab();reveal_row();return true;
    }
    bool step_row(bool down){
        auto pos=row_index();if(!pos)return false;
        const auto& rows=pages_[selected_].rows;auto i=*pos;
        for(std::size_t n=1;n<rows.size();++n){
            if(down){if(i+1<rows.size())++i;else if(loop_)i=0;else return false;}
            else{if(i>0)--i;else if(loop_)i=rows.size()-1;else return false;}
            if(rows[i].enabled){mem().row=rows[i].id;reveal_row();return true;}
        }
        return false;
    }
public:
    // Reconfigure atomically; preserve current selection and per-page focus by
    // stable ID across localization, resize and capability changes.
    bool configure(std::vector<Page> pages){
        std::set<Id> ids;
        for(const auto& p:pages){
            if(!p.id||!p.width||!ids.insert(p.id).second)return false;
            std::set<Id> rows;for(const auto& r:p.rows)if(!r.id||!rows.insert(r.id).second)return false;
        }
        std::optional<Id> prev;if(!pages_.empty())prev=pages_[selected_].id;
        std::map<Id,Memory> next;
        for(const auto& p:pages){auto it=memory_.find(p.id);next.emplace(p.id,it==memory_.end()?Memory{}:it->second);}
        pages_=std::move(pages);memory_=std::move(next);
        selected_=pages_.empty()?0:std::min(selected_,pages_.size()-1);
        for(std::size_t i=0;i<pages_.size();++i)if(prev==pages_[i].id)selected_=i;
        reveal_tab();reveal_row();return true;
    }
    void viewport(unsigned width,unsigned rows){width_=std::max(1u,width);row_capacity_=std::max(1u,rows);reveal_tab();reveal_row();}
    void looping(bool enabled){loop_=enabled;}
    void resync(){repeat_=input::NavRepeat{};}
    void prompt_family(input::Family family){if(input::valid(family))prompts_=family;}
    bool select_page(Id id){
        auto i=std::find_if(pages_.begin(),pages_.end(),[&](const Page& p){return p.id==id;});
        if(i==pages_.end())return false;
        selected_=static_cast<std::size_t>(i-pages_.begin());reveal_tab();reveal_row();return true;
    }
    bool click_tab(unsigned x){
        for(const auto& t:view().tabs)if(x>=t.x&&x-t.x<t.width){prompts_=input::Family::keyboard_mouse;return select_page(t.id);}
        return false;
    }
    Request click_row(Id id,bool activate){
        if(pages_.empty())return {};
        const auto& rows=pages_[selected_].rows;
        const auto& m=mem();
        auto last=m.first+std::min<std::size_t>(row_capacity_,rows.size()-m.first);
        for(auto i=m.first;i<last;++i)if(rows[i].id==id&&rows[i].enabled){
            prompts_=input::Family::keyboard_mouse;mem().row=id;return activate?request(Intent::activate):Request{};
        }
        return {};
    }
    View view()const{
        View out;out.prompts=prompts_;if(pages_.empty())return out;
        const auto& p=pages_[selected_];const auto& m=memory_.at(p.id);
        out.page=p.id;if(row_index())out.row=m.row;
        out.first_row=m.first;out.last_row=m.first+std::min<std::size_t>(row_capacity_,p.rows.size()-m.first);
        unsigned x=0;const auto last=end(first_);
        for(auto i=first_;i<last;++i){auto w=tab_width(i);out.tabs.push_back({pages_[i].id,x,w,i==selected_});x+=w;if(i+1<last)x+=gap_;}
        out.hidden_left=first_>0;out.hidden_right=last<pages_.size();return out;
    }
    Request update(const input::Delta& delta,std::uint64_t time){
        prompt_family(delta.prompts);
        using A=input::Action;
        const auto nav=repeat_.update(delta,time);
        // Back always wins; contradictory commands never change a value.
        if(delta.pressed.count(A::back)){resync();return {Intent::back};}
        const bool prev=delta.pressed.count(A::page_prev),next=delta.pressed.count(A::page_next);
        if(prev||next){if(prev!=next)step_page(next);return {};}
        if(delta.pressed.count(A::accept))return request(Intent::activate);
        if(nav){switch(*nav){
            case A::up:step_row(false);break;
            case A::down:step_row(true);break;
            case A::left:return request(Intent::decrement);
            case A::right:return request(Intent::increment);
            default:break;
        }}
        return {};
    }
};
}
