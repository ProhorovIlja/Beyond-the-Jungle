#include "stock_save_controls.hpp"
#include <iostream>
using C=enh::StockSaveControls;
static int online=0,allowed=1,count=12,calls=0,last_slot=-1,last_load=-1,accept=1,info_calls=0;
static bool exists[12]{};
static long long times[12]{};
static int net(){return online;}
static int available(){return allowed;}
static int slots(){return count;}
static int info(int s,long long* t){++info_calls;if(s<0||s>=12||!exists[s])return 0;*t=times[s];return 1;}
static int save(int s){++calls;last_slot=s;last_load=0;return accept;}
static int load(int s){++calls;last_slot=s;last_load=1;return accept;}
#define T(x) do{++checks;if(!(x)){std::cerr<<#x<<" line "<<__LINE__<<"\n";return 1;}}while(0)
int main(){
    unsigned checks=0;C c;PsxMenuHost h{};h.abi_version=PSX_MENU_ABI_VERSION;h.netplay_active=net;
    T(!c.attach(nullptr));T(!c.attach(&h));h.state_available=available;h.state_slot_count=slots;h.state_info=info;h.state_save=save;h.state_load=load;
    count=0;T(!c.attach(&h));count=256;T(!c.attach(&h));count=12;T(c.attach(&h));T(c.count()==12&&c.slot()==1);
    c.opened(false);T(c.available()&&!c.can_load());T(c.request(true,false,false)==C::Result::empty);T(calls==0);
    T(!c.select(0,false));T(!c.select(13,false));T(c.select(12,false));T(c.slot()==12);
    T(c.request(false,false,true)==C::Result::confirm);T(calls==0); // stale UI consent alone insufficient
    T(c.request(false,false,false)==C::Result::confirm);T(calls==0); // expired UI prompt
    T(c.request(false,false,true)==C::Result::queued);T(calls==1&&last_slot==11&&last_load==0);
    exists[11]=true;times[11]=100;c.opened(false);T(c.can_load());
    T(c.request(true,false,false)==C::Result::confirm);times[11]=101;
    T(c.request(true,false,true)==C::Result::changed);T(calls==1);
    T(c.request(true,false,true)==C::Result::queued);T(calls==2&&last_load==1&&last_slot==11);
    T(c.request(false,false,false)==C::Result::confirm);T(c.cancel());T(c.request(false,false,true)==C::Result::confirm);T(calls==2);
    online=1;T(c.request(false,false,true)==C::Result::unavailable);T(!c.available());
    online=0;c.refresh_policy(false);T(c.can_load());T(c.request(false,false,true)==C::Result::confirm);T(calls==2);
    T(c.request(false,true,true)==C::Result::unavailable);T(calls==2);
    allowed=0;c.opened(false);T(!c.can_load());allowed=1;c.refresh_policy(false);T(c.can_load());
    T(c.request(true,false,false)==C::Result::confirm);exists[11]=false;T(c.request(true,false,true)==C::Result::empty);T(calls==2);
    count=8;c.refresh_policy(false);T(!c.available());count=12;c.refresh_policy(false);T(c.available());
    T(c.select(1,false));const int before=info_calls;for(int i=0;i<100;++i)c.refresh_policy(false);T(info_calls==before);
    accept=0;T(c.request(false,false,false)==C::Result::confirm);T(c.request(false,false,true)==C::Result::refused);T(calls==3&&last_slot==0);
    T(c.request(false,false,true)==C::Result::confirm);T(calls==3);
    c.detach();T(c.count()==0);T(c.request(false,false,true)==C::Result::unavailable);
    std::cout<<"STOCK_SAVE_CONTROLS_PASS checks="<<checks<<"\n";
}
