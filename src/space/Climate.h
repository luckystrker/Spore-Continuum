#pragma once
#include "Instruments.h"

namespace galaxy {
inline float approachScore(float current,float target){
    return limit(current+limit(target-current,-.035f,.035f),0.f,1.f);
}
inline ClimatePair climateStep(ClimatePair was,ClimatePair goal){
    return {approachScore(was.heat,goal.heat),approachScore(was.air,goal.air)};
}
inline void capacity(State& s,World& w){
    w.tolerance=-1;
    auto* p=s.faction(w.owner);if(!p)return;
    if(p->grox){w.tolerance=comfort(w,Niche::Ash);return;}
    for(auto& k:s.life.catalog)if(k.asset==p->species && k.diet!=Feeding::Plant){w.tolerance=comfort(w,k.niche);return;}
    if(p->capital!=None)if(auto* home=s.worlds.get(p->capital))
        w.tolerance=comfort(w,home->water>.69f?Niche::Reef:home->heat<.34f?Niche::Polar:
            home->water<.29f && home->heat>.56f?Niche::Desert:Niche::Plains);
}
inline bool publishClimate(State& s,World& w,ClimatePair next){
    if(!next.valid() || !mutableWorld(s,w) || !Simulator::cTerraformingManager::Get())return false;
    auto* p=native(s,&w);if(!p || climate(w).near(next,.000001f))return false;
    int index=TerraformingManager.CalculateTScore(next.air,next.heat);
    if(!in(index,0,3))return false;
    w.heat=p->mTemperatureScore=next.heat;w.air=p->mAtmosphereScore=next.air;
    w.habitat=index;p->mType=Simulator::PlanetType(int(Simulator::PlanetType::T0)+index);
    capacity(s,w);
    return true;
}
inline bool enroll(State& s,World& w,Book& b,ClimatePair goal){
    if(!goal.valid() || climate(w).near(goal))return false;
    auto* t=s.life.work(w.id);
    bool paid=t && !t->complete && t->owner==w.owner && t->authority==s.player && t->receipt!=None && t->paid>0;
    if(!t && s.life.projects.full())return false;
    if(s.nextId>=0xeffffffcu)return false;
    Id receipt=paid?t->receipt:s.next();
    if(receipt==None || (!paid && !s.post(b,s.player,None,3500,Bill::Climate,receipt)))return false;
    if(!t)t=s.life.projects.add(s.next());
    if(!t)return false;
    if(!paid){t->first=b.second;t->receipt=receipt;t->paid=3500;t->reported=0;}
    t->owner=w.owner;t->authority=s.player;t->world=w.id;t->running=1;t->target=goal;
    t->complete=t->hand=t->stable=0;t->last=climate(w);t->checked=b.second;
    return true;
}
template<class Change>
inline bool advanceProject(State& s,World& w,Weather& t,Book& b,bool manual,Change change){
    if(!t.running || t.checked>=b.second)return false;
    t.checked=b.second;
    if(t.owner!=w.owner || t.authority!=s.player || protectedLife(w) || manual || !t.last.near(climate(w),.012f)){
        t.running=0;t.hand=manual?1:0;return false;
    }
    if(t.target.near(climate(w))){
        if(++t.stable==4){
            t.running=0;t.complete=1;
            b.record(Cause::Climate,t.authority,w.id,w.habitat,Scope::Local,t.receipt);s.xp(0,3);
        }
        return true;
    }
    ClimatePair next=climateStep(climate(w),t.target);
    if(!change(next)){t.running=0;return false;}
    if(!t.reported){witness(s,w,b,12,t.receipt);t.reported=1;}
    t.last=climate(w);t.stable=0;return true;
}
struct ClimateOffice {
    Id chosen=None;
    ClimatePair goal{};
    Niche viewer=Niche::Plains;
    void select(State& s,World* p){
        if(ptrId(p)==chosen)return;
        chosen=ptrId(p);goal=preferred(viewer);
        if(p)if(auto* t=s.life.work(p->id))goal=t->target;
    }
    void pulse(State& s,Book& b){
        bool beam=climateBeam();
        for(auto& t:s.life.projects)if(t.running){
            auto* p=s.worlds.get(t.world);
            if(!p || !mutableWorld(s,*p)){t.running=0;continue;}
            if(auto* raw=native(s,p)){
                p->air=score(raw->mAtmosphereScore,p->air);p->heat=score(raw->mTemperatureScore,p->heat);
            }
            advanceProject(s,*p,t,b,p->id==s.planet && beam,[&](ClimatePair next){return publishClimate(s,*p,next);});
        }
    }
    void act(State& s,Book& b,World* p,Nav& n,int k,Consent& c){
        select(s,p);
        if(k==LKind){viewer=Niche(wrap(int(viewer),5));goal=preferred(viewer);return;}
        if(k==LPickClimate){
            if(auto* x=s.life.selected()){viewer=x->niche;goal=preferred(viewer);n.ok();}else n.missing();
            return;
        }
        if(!p){n.missing();return;}
        auto* t=s.life.work(p->id);
        if(k==LHold && t && t->running){t->running=0;n.ok();return;}
        if(k==LGoal){goal=climate(*p);return;}
        if(k==LPay){
            if(goal.near(climate(*p))){n.say(L"Целевой климат уже достигнут",L"Already at target");return;}
            if(!c.allow(s,p,b,n,k,12,false))return;
            if(!enroll(s,*p,b,goal)){n.funds();return;}
            n.say(L"Проект работает до стабилизации",L"Running until stable");return;
        }
        if(k==LCool || k==LHeat || k==LLessAir || k==LMoreAir){
            float d=k==LCool || k==LLessAir?-.05f:.05f;
            float& value=(k==LCool || k==LHeat)?goal.heat:goal.air;
            value=limit(value+d,0.f,1.f);return;
        }
        if(k!=LActive || !c.allow(s,p,b,n,k,4))return;
        auto* vessel=s.navy.flying();
        if(!vessel || vessel->energy<3 || climateBeam()){n.say(L"Нужно 3 энергии и свободный луч",L"Need 3 energy and a free beam");return;}
        if(!publishClimate(s,*p,climateStep(climate(*p),goal))){n.failed();return;}
        vessel->energy-=3;if(t){t->hand=1;t->running=0;}
        auto seq=s.next();witness(s,*p,b,4,seq);
        b.record(Cause::Climate,s.player,p->id,p->habitat,Scope::Local,seq);n.ok();
    }
    void panel(State& s,World* p,Nav& n,Sheet& q){
        select(s,p);
        auto* t=p?s.life.work(p->id):nullptr;
        if(p)q.format(clearText,n.t(L"Тепло %d > %d    Воздух %d > %d",L"Heat %d > %d   Air %d > %d"),
            int(p->heat*100+.5f),int(goal.heat*100+.5f),int(p->air*100+.5f),int(goal.air*100+.5f));
        q.row({{LCool,n.t(L"Холод",L"Cool")},{LHeat,n.t(L"Тепло",L"Heat")},{LLessAir,n.t(L"Газ −",L"Air −")},{LMoreAir,n.t(L"Газ +",L"Air +")}});
        if(p)q.format(accent,n.t(L"Пригодность T%d    Вода %d%%",L"Suitability T%d    Water %d%%"),comfort(*p,viewer),int(p->water*100));
        q.row({{LKind,habitatName(viewer,n)},{LPickClimate,n.t(L"Из вида",L"Species")},{LGoal,n.t(L"Сброс",L"Reset")}});
        bool held=t && t->paid && t->authority==s.player && t->owner==p->owner && !t->complete;
        q.row({{LActive,n.t(L"Луч  3",L"Beam  3")},{LPay,held?n.t(L"К цели",L"Resume"):L"§ 3500"},{LHold,n.t(L"Пауза",L"Pause"),false,t && t->running}});
        if(t)q.text(t->complete?n.t(L"Проект завершён",L"Project complete"):t->running?
            n.t(L"Идёт терраформирование",L"Terraforming in progress"):n.t(L"Работы приостановлены",L"Project on hold"),muted);
    }
};
}
