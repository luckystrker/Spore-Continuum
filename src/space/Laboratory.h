#pragma once
#include "Life.h"
namespace galaxy {
struct Laboratory {
    LifeOffice biology;
    Toolbox items;
    Sculptor terrain;
    ClimateOffice project;
    Consent consent;
    void enter(State& s,Book& b,Nav& n){
        terrain.reset();items=Toolbox{};project=ClimateOffice{};consent.reset();
        for(auto& w:s.worlds)if(w.owner!=None)capacity(s,w);
    }
    void leave(State& s){biology.visit.close();terrain.reset();consent.reset();}
    void observe(State& s,Book& b,Nav& n,workshop::Session& workshop){
        biology.creator.finish(s,b,n,workshop);
        terrain.observe(s);
        if(auto* w=s.here())capacity(s,*w);
    }
    void pulse(State& s,Book& b,Nav& n){project.pulse(s,b);biology.visit.pulse(s,b);}
    void round(State& s,Book& b){crossing.note(s,b);upwell(s,b);}
    void act(State& s,Book& b,Helm& h,Nav& n,int k,workshop::Session& workshop){
        if(k!=consent.action)consent.reset();
        if(k==LDeny){n.say(L"Вмешательство отменено",L"Action cancelled");return;}
        if(k==LClimate){n.focus(Climate,1);return;}
        if(k==LEdit){n.focus(Climate,2);return;}
        if(k==LFromShelf){items.group=1;n.focus(Climate,0);return;}
        if(k==LEnterLife){n.focus(Life);return;}
        if(k==LToSample){n.focus(Life,2);return;}
        if(k==LColonies){n.focus(Colonies);return;}
        if(k==LDismiss){terrain.invalidate();n.ok();return;}
        auto* p=h.target(s);
        if(n.area==Climate){
            if(!n.page)items.choose(s,n,k);
            else if(n.page==1)project.act(s,b,p,n,k,consent);
            else terrain.act(s,b,p,n,k,items,consent);
        }else biology.act(s,b,h,n,k,workshop,consent);
    }
    void panel(State& s,Book& b,Helm& h,Nav& n,Sheet& q){
        auto* p=h.target(s);
        if(n.area==Climate){
            const wchar_t* ru[]={L"Инструменты",L"Климат",L"Рельеф и цвет",L"Шаблон планеты"};
            const wchar_t* en[]={L"Tools",L"Climate",L"Terrain and color",L"Planet template"};
            if(!n.start(q,n.en?en[limit(n.page,0,3)]:ru[limit(n.page,0,3)],4))return;
            if(n.page)h.pick(s,n,q);
            if(!n.page)items.draw(s,n,q);
            else if(n.page==1)project.panel(s,p,n,q);
            else terrain.panel(s,p,n,q);
            consent.explain(s,p,b,n,q);
            n.end(q,n.page==1?n.t(L"Смена цели в проекте бесплатна",L"Change project target for free"):nullptr);
        }else biology.panel(s,b,h,n,q,consent);
    }
    void pin(State& s,sheets::Native& root,sheets::Markers& pins,Nav& n){terrain.pin(s,root,pins,n);biology.pin(s,root,pins,n);}
};
}
