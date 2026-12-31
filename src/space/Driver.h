#pragma once
#include "Charter.h"
#include "Society.h"
#include "Trade.h"
#include "Colony.h"
#include "Away.h"
#include "Voyage.h"
#include "Fleet.h"
#include "Laboratory.h"
#include "Grox.h"
#include "Destiny.h"
#include "../story/Threads.h"

namespace galaxy {
inline bool storytelling(){static const bool flag=crgame::enabled(L"CONTINUUM_STORY");return flag;}
struct Driver {
    Helm h;
    View view;
    Charter bridge;
    Society policy;
    TradeOffice trade;
    ColonyOffice colonies;
    Landing party;
    Voyage story;
    Fleet fleet;
    Laboratory lab;
    Grox campaign;
    Destiny future;
    bool open=false,first=false;
    void enter(State& s,nations::State& prior,Book& b,Nav& n){
        open=true;first=true;
        h.reset();view=View{};bridge.enter(prior);
        n.focus(Deck);
    }
    void leave(State& s){
        if(!open)return;
        party.leave(s);fleet.leave(s);policy.leave();lab.leave(s);future.leave();
        h.reset();view=View{};bridge.previous=nullptr;
        open=first=false;
    }
    bool frame(State& s,narrative::Threads& threads,Book& b,Nav& n,Controls controls,int dt,bool refresh,workshop::Session& editor){
        if(!open || !stable() || !bridge.begin(s,b)){
            if(open){party.pause();fleet.pause();}
            return false;
        }
        s.decision=b.second;
        if(first || refresh)view.sample(s,b);
        if(first){
            first=false;
            fleet.enter(s,b,n);trade.enter(s,b,n);policy.enter(s,b,n);
            lab.enter(s,b,n);story.resume(s,b,n);party.resume(s,b,n);
            if(s.adopted && b.second<=s.started+3)n.say(L"Страны родного мира сохранены",L"Homeworld nations recorded");
        }
        h.sync(s,dt);
        if(refresh){
            policy.observe(s,b,n);trade.observe(s,b,n);colonies.observe(s,b,n);
            lab.observe(s,b,n,editor);story.observe(s,b,n);
            if(storytelling())campaign.observe(s,threads,b,n);
            future.observe(s,b,n);
        }
        party.frame(s,b,h,n,controls,dt,refresh);
        fleet.frame(s,b,h,n,controls,dt,refresh);
        return true;
    }
    void pulse(State& s,narrative::Threads& threads,Book& b,Nav& n){
        if(!open || first || !s.spaceReady)return;
        policy.pulse(s,b,n);trade.pulse(s,b,n);
        party.pulse(s,b,n);fleet.pulse(s,b,n);lab.pulse(s,b,n);
        if(storytelling())campaign.pulse(s,threads,b,n);
    }
    void round(State& s,narrative::Threads& threads,Book& b,uint32_t turn){
        if(!open || first || !s.spaceReady)return;
        if(turn%2==1)view.nearby(s,b);
        policy.round(s,b);colonies.round(s,b);trade.round(s,b);story.round(s,b);
        fleet.round(s,b);lab.round(s,b);
        if(storytelling())campaign.round(s,threads,b);
        future.round(s,b);
    }
    bool knows(State& s,Id campaignId){return s.known(campaignId);}
    void act(State& s,narrative::Threads& threads,Book& b,Nav& n,int k,workshop::Session& editor){
        if(!open || first || !s.spaceReady || !stable())return;
        if(h.act(s,n,k))return;
        switch(n.area){
        case Deck:
            if(n.page<3 || n.page==4)bridge.act(s,b,h,n,k);
            else policy.act(s,b,h,n,k);break;
        case Council:policy.act(s,b,h,n,k);break;
        case Markets:trade.act(s,b,h,n,k);break;
        case Colonies:colonies.act(s,b,h,n,k);break;
        case Surface:party.act(s,b,h,n,k,editor);break;
        case Adventures:story.act(s,b,h,n,k,editor);break;
        case Flight:case Operations:fleet.act(s,b,h,n,k,editor);break;
        case Climate:case Life:lab.act(s,b,h,n,k,editor);break;
        case Conflict:if(storytelling())campaign.act(s,threads,b,h,n,k);break;
        case Future:future.act(s,threads,b,h,n,k);break;
        }
    }
    void section(State& s,Nav& n,int id){
        if(!in(id,0,11) || (id==Conflict && !storytelling()))return;
        n.focus(id);
        if(id==Surface && s.here())h.look(s.here());
    }
    void index(Sheet& q,Nav& n){
        for(int i=0;i<12;i+=2){
            if(i==Conflict && !storytelling())q.row({{FirstBook+Future,areaTitle(n,Future)}});
            else q.row({{FirstBook+i,areaTitle(n,i)},{FirstBook+i+1,areaTitle(n,i+1)}});
        }
    }
    void panel(State& s,narrative::Threads& threads,Book& b,Nav& n,Sheet& q){
        if(!s.spaceReady || !s.me())return;
        switch(n.area){
        case Deck:{
            const wchar_t* ru[]={L"Капитан",L"Звёздная карта",L"Счета",L"Контракты",L"Родной мир",L"Вестник",L"Спасатели",L"Соперники"};
            const wchar_t* en[]={L"Captain",L"Star chart",L"Accounts",L"Contracts",L"Homeworld",L"Bulletin",L"Relief",L"Rivals"};
            if(!n.start(q,n.en?en[limit(n.page,0,7)]:ru[limit(n.page,0,7)],8))return;
            if(n.page<3 || n.page==4)bridge.panel(s,b,h,n,q);
            else policy.deck(s,b,h,n,q);break;
        }
        case Council:policy.panel(s,b,h,n,q);break;
        case Markets:trade.panel(s,b,h,n,q);break;
        case Colonies:colonies.panel(s,b,h,n,q);break;
        case Surface:party.panel(s,b,h,n,q);break;
        case Adventures:story.panel(s,b,h,n,q);break;
        case Flight:case Operations:fleet.panel(s,b,h,n,q);break;
        case Climate:case Life:lab.panel(s,b,h,n,q);break;
        case Conflict:campaign.panel(s,threads,b,h,n,q);break;
        case Future:future.panel(s,threads,b,h,n,q);break;
        }
    }
    void pin(State& s,sheets::Native& root,sheets::Markers& pins,Nav& n){
        if(!s.spaceReady || first)return;
        h.pin(s,root,pins,n);colonies.pin(s,h,root,pins,n);
        party.pin(s,root,pins,n);fleet.pin(s,root,pins,n);
        if(n.area==Future)future.network.pin(s,root,pins,n);
        if(n.area==Climate || n.area==Life)lab.pin(s,root,pins,n);
    }
    void scenario(State& s,Book& b,bool enter){
        if(s.spaceReady && b.mode==Stage::Space)story.scenario(s,b,enter);
    }
};
}
