#pragma once
#include "settings_panel.hpp"
#include <imgui.h>

namespace enh::settings::panel {
// Draw only inside the host's active ImGui window/frame. Borrow its current
// font/style; no context, atlas, GL/Vulkan state, font files, or host callbacks.
inline bool mouse_button(const char* label,ImVec2 size=ImVec2(0,0)){
    const bool clicked=ImGui::Button(label,size);
    return clicked&&ImGui::IsMouseReleased(ImGuiMouseButton_Left);
}
struct HitRect {CommandKind kind;Id id;ImVec2 min,max;bool enabled;};
struct RenderTrace {std::vector<HitRect> hits;};
inline std::optional<Command> draw(Mailbox& box,RenderTrace* trace=nullptr){
    if(trace)trace->hits.clear();
    if(!ImGui::GetCurrentContext())return {};
    const auto s=box.snapshot();if(!s.attached)return {};
    ImGui::PushID("enh-settings-panel");
    std::optional<Command> out;
    auto emit=[&](CommandKind kind,Id id=0){if(!out)out=Command{s.revision,kind,id};};
    auto hit=[&](CommandKind k,Id id,bool enabled){if(trace)trace->hits.push_back({k,id,ImGui::GetItemRectMin(),ImGui::GetItemRectMax(),enabled});};
    const auto size=ImGui::GetContentRegionAvail();
    const float h=ImGui::GetFrameHeight(),spacing=ImGui::GetStyle().ItemSpacing.x;
    const float arrows=2*(h+spacing);
    if(size.x<arrows+32||size.y<h*4){ImGui::TextUnformatted("Settings: enlarge the panel");ImGui::PopID();return {};}
    auto width=[](float x){return static_cast<unsigned>(std::clamp(x,1.0f,8192.0f));};
    const float padding=2*ImGui::GetStyle().FramePadding.x+12;
    Layout l;
    l.width=static_cast<unsigned>(std::clamp(size.x-arrows,32.0f,16384.0f));
    l.rows=static_cast<unsigned>(std::clamp(std::floor((size.y-h*5-spacing*3)/(h+ImGui::GetStyle().ItemSpacing.y)),1.0f,64.0f));
    l.display=width(ImGui::CalcTextSize("Display").x+padding);
    l.graphics=width(ImGui::CalcTextSize("Graphics").x+padding);
    l.audio=width(ImGui::CalcTextSize("Audio").x+padding);
    box.request_layout(l);

    // Keep arrow positions stable. The Navigator chooses the visible tabs;
    // a child clip rectangle guards the first frame after a resize.
    ImGui::BeginDisabled(!s.nav.hidden_left||s.draft.has_value());
    if(mouse_button("<##prev",ImVec2(h,0)))emit(CommandKind::previous);
    hit(CommandKind::previous,0,s.nav.hidden_left&&!s.draft);
    ImGui::EndDisabled();ImGui::SameLine();
    ImGui::BeginChild("tab-strip",ImVec2(static_cast<float>(l.width),h),ImGuiChildFlags_None,
                      ImGuiWindowFlags_NoScrollbar|ImGuiWindowFlags_NoScrollWithMouse);
    const auto origin=ImGui::GetCursorPos();
    for(const auto& t:s.nav.tabs){
        ImGui::SetCursorPos(ImVec2(origin.x+static_cast<float>(t.x),origin.y));
        ImGui::PushID(static_cast<int>(t.id));
        if(t.selected)ImGui::PushStyleColor(ImGuiCol_Button,ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
        ImGui::BeginDisabled(s.draft.has_value());
        if(mouse_button(section_label(t.id),ImVec2(static_cast<float>(t.width),h)))emit(CommandKind::tab,t.id);
        hit(CommandKind::tab,t.id,!s.draft);
        ImGui::EndDisabled();
        if(t.selected)ImGui::PopStyleColor();
        ImGui::PopID();
    }
    ImGui::EndChild();ImGui::SameLine();
    ImGui::BeginDisabled(!s.nav.hidden_right||s.draft.has_value());
    if(mouse_button(">##next",ImVec2(h,0)))emit(CommandKind::next);
    hit(CommandKind::next,0,s.nav.hidden_right&&!s.draft);
    ImGui::EndDisabled();

    ImGui::Separator();
    if(s.draft){
        auto d=descriptor(s.draft->id);
        if(d){
            ImGui::TextUnformatted(d->label);
            ImGui::Text("%s  ->  %s",value_label(d->id,s.draft->original).c_str(),value_label(d->id,s.draft->desired).c_str());
            ImGui::BeginDisabled(s.draft->desired<=d->minimum);
            if(mouse_button("-##decrease",ImVec2(h*1.5f,h)))emit(CommandKind::minus);
            hit(CommandKind::minus,0,s.draft->desired>d->minimum);
            ImGui::EndDisabled();ImGui::SameLine();
            ImGui::BeginDisabled(s.draft->desired>=d->maximum);
            if(mouse_button("+##increase",ImVec2(h*1.5f,h)))emit(CommandKind::plus);
            hit(CommandKind::plus,0,s.draft->desired<d->maximum);
            ImGui::EndDisabled();
            if(mouse_button("Apply"))emit(CommandKind::apply);
            hit(CommandKind::apply,0,true);
            ImGui::SameLine();if(mouse_button("Cancel"))emit(CommandKind::cancel);
            hit(CommandKind::cancel,0,true);
        }
    }else{
        const float row_space=std::max(h,size.y-h*4);
        ImGui::BeginChild("rows",ImVec2(0,row_space),ImGuiChildFlags_None,ImGuiWindowFlags_NoScrollbar|ImGuiWindowFlags_NoScrollWithMouse);
        if(ImGui::IsWindowHovered()&&ImGui::GetIO().MouseWheel!=0)
            emit(ImGui::GetIO().MouseWheel>0?CommandKind::scroll_up:CommandKind::scroll_down);
        const auto first=std::min(s.nav.first_row,s.rows.size());
        const auto last=std::min(s.nav.last_row,s.rows.size());
        for(auto i=first;i<last;++i){
            const auto& r=s.rows[i];ImGui::PushID(static_cast<int>(r.id));
            const auto pos=ImGui::GetCursorScreenPos();
            const auto room=ImGui::GetContentRegionAvail().x;
            const float value_width=ImGui::CalcTextSize(r.value.c_str()).x;
            ImGui::BeginDisabled(!r.enabled);
            // Draw text over an actual selectable button; use clipping so labels
            // cannot obscure the value on narrow windows or large host fonts.
            const bool selected=ImGui::Selectable("##option",r.selected,ImGuiSelectableFlags_None,ImVec2(0,h));
            if(selected&&ImGui::IsMouseReleased(ImGuiMouseButton_Left))emit(CommandKind::row,r.id);
            hit(CommandKind::row,r.id,r.enabled);
            auto* dl=ImGui::GetWindowDrawList();
            const auto col=ImGui::GetColorU32(r.enabled?ImGuiCol_Text:ImGuiCol_TextDisabled);
            const float pad=ImGui::GetStyle().FramePadding.x;
            const float value_x=std::max(pos.x+pad,pos.x+room-value_width-pad);
            dl->PushClipRect(ImVec2(pos.x,pos.y),ImVec2(std::max(pos.x,value_x-pad),pos.y+h),true);
            dl->AddText(ImVec2(pos.x+pad,pos.y+(h-ImGui::GetFontSize())*.5f),col,r.label.c_str());dl->PopClipRect();
            dl->PushClipRect(ImVec2(pos.x,pos.y),ImVec2(pos.x+std::max(0.0f,room),pos.y+h),true);
            dl->AddText(ImVec2(value_x,pos.y+(h-ImGui::GetFontSize())*.5f),col,r.value.c_str());dl->PopClipRect();
            ImGui::EndDisabled();ImGui::PopID();
        }
        if(s.rows.empty())ImGui::TextUnformatted("No settings reported by runtime");
        ImGui::EndChild();
        if(s.pending){
            ImGui::BeginDisabled(s.result.state==ApplyState::restart_required);
            if(mouse_button("Check runtime"))emit(CommandKind::refresh);
            hit(CommandKind::refresh,0,s.result.state!=ApplyState::restart_required);
            ImGui::EndDisabled();ImGui::SameLine();
        }
        if(mouse_button("Back"))emit(CommandKind::close);
        hit(CommandKind::close,0,true);
    }
    const auto status=status_label(s.result.state);
    if(!status.empty())ImGui::TextUnformatted(status.c_str());
    // Text prompts use actual local physical bindings when caller supplies them.
    if(!s.accept.empty()||!s.back.empty()){
        const auto action=s.draft?"Apply":s.pending?(s.result.state==ApplyState::restart_required?"Pending":"Check runtime"):"Select";
        const auto hint=s.accept+"  "+action+"    "+s.back+(s.draft?"  Cancel":"  Back");
        ImGui::TextDisabled("%s",hint.c_str());
        if(!s.draft&&(!s.previous.empty()||!s.next.empty())){
            const auto tabs=s.previous+" / "+s.next+"  Tabs";
            if(ImGui::GetContentRegionAvail().x>ImGui::CalcTextSize(hint.c_str()).x+ImGui::CalcTextSize(tabs.c_str()).x+spacing){
                ImGui::SameLine();ImGui::TextDisabled("%s",tabs.c_str());
            }else ImGui::TextDisabled("%s",tabs.c_str());
        }
    }
    ImGui::PopID();
    if(out&&!box.submit(*out))return {};
    return out;
}
}
