#pragma once
#include <psx_menu_host.h>
#include <recomp_launcher.h>
#include <array>
#include <cstring>
#include <string>

namespace enh {
// Uses the original mod's catalog, not a second resolution engine or file.
// All catalog reads happen during attach or explicit owner-side refresh.
class StockResolution {
    static constexpr const char* package="psx.enhancement.internal-resolution";
    static constexpr const char* feature="internal-resolution";
    static constexpr const char* option="resolution";
    static constexpr int limit=128;
    const PsxMenuHost* host_=nullptr;
    const RecompLauncherCModProvider* mods_=nullptr;
    std::array<std::string,limit> values_{},labels_{};
    std::array<const char*,limit> pointers_{};
    int count_=0,current_=-1,pending_=-1;
    bool enabled_=false, catalog_=false, dirty_=false;
    bool find(RecompLauncherCModFeature& f,RecompLauncherCModOption& o) const {
        if(!mods_||!mods_->feature_count||!mods_->feature_get||!mods_->feature_option_get)return false;
        int n=mods_->feature_count(mods_->ctx);
        if(n<0||n>4096)return false;
        for(int i=0;i<n;++i){
            f={};
            if(!mods_->feature_get(mods_->ctx,i,&f)||std::strcmp(f.package_id,package)||std::strcmp(f.id,feature))continue;
            if(f.has_error||f.option_count<1||f.option_count>512)return false;
            for(int j=0;j<f.option_count;++j){
                o={};
                if(mods_->feature_option_get(mods_->ctx,package,feature,j,&o)&&!std::strcmp(o.id,option))
                    return o.type==RECOMP_MOD_OPTION_CHOICE;
            }
        }
        return false;
    }
    bool offline()const{return host_&&host_->netplay_active&&!host_->netplay_active();}
public:
    enum class Request { refused, queued, uncertain };
    StockResolution()=default;
    StockResolution(const StockResolution&)=delete;
    StockResolution& operator=(const StockResolution&)=delete;
    void detach(){host_=nullptr;mods_=nullptr;count_=0;current_=pending_=-1;enabled_=catalog_=dirty_=false;}
    void attach(const PsxMenuHost* host,const RecompLauncherCModProvider* mods){
        detach();host_=host;mods_=mods;
        catalog_=mods&&mods->feature_count&&mods->feature_get;
        if(!catalog_)return;
        RecompLauncherCModFeature f{};RecompLauncherCModOption o{};
        if(!find(f,o)||!mods_->feature_choice_get||o.choice_count<2||o.choice_count>limit)return;
        for(int i=0;i<o.choice_count;++i){
            RecompLauncherCModChoice c{};
            if(!mods_->feature_choice_get(mods_->ctx,package,feature,option,i,&c)||!c.value[0])return;
            for(int j=0;j<i;++j)if(values_[j]==c.value)return;
            values_[i]=c.value;labels_[i]=c.label[0]?c.label:c.value;
            pointers_[i]=labels_[i].c_str();
        }
        count_=o.choice_count;refresh();
    }
    bool catalog()const{return catalog_;}
    int count()const{return count_;}
    const char*const* choices()const{return pointers_.data();}
    int current()const{return current_;}
    bool writable()const{return count_>1&&current_>=0&&pending_<0&&enabled_&&offline()&&host_->mod_set;}
    // Selected catalog value, NOT effective GPU allocation or persistence ack.
    bool refresh(){
        current_=-1;enabled_=false;
        RecompLauncherCModFeature f{};RecompLauncherCModOption o{};
        if(!count_||!find(f,o)||o.choice_count!=count_||!f.enabled||o.disabled)return false;
        // Changing catalog contents requires reattachment; never apply stale indices.
        for(int i=0;i<count_;++i){
            RecompLauncherCModChoice c{};
            if(!mods_->feature_choice_get(mods_->ctx,package,feature,option,i,&c)||values_[i]!=c.value)return false;
        }
        for(int i=0;i<count_;++i)if(values_[i]==o.value){current_=i;break;}
        enabled_=current_>=0;
        if(pending_>=0&&pending_==current_){pending_=-1;return true;}
        return false;
    }
    Request request(int index){
        if(!writable()||index<0||index>=count_||index==current_)return Request::refused;
        pending_=index;
        // Host ABI posts to main thread. A 0 can mean restart-only or refusal;
        // never infer persistence, restart the game, or send a duplicate request.
        return host_->mod_set(package,feature,option,values_[index].c_str())?
            Request::queued:Request::uncertain;
    }
    void opened(){pending_=-1;enabled_=false;dirty_=true;}
    bool owner_tick(){
        if(!dirty_&&pending_<0)return false;
        dirty_=false;
        return refresh();
    }
};
}
