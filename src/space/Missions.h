#pragma once
#include "Scenario.h"

namespace galaxy {
inline World* episodeWorld(State& s){
    auto* w=s.here();if(w && w->known && w->usable())return w;
    for(auto& p:s.worlds)if(p.known && p.star==s.system && p.usable())return &p;
    return nullptr;
}
inline Mission* newMission(State& s,Book& b,World& w,Format format,Id source,Key asset={}){
    auto& j=s.journey;
    if(b.game==None || b.mode!=Stage::Space || !s.spaceReady || !w.known || !w.usable() || source==None)return nullptr;
    if(format==Format::Adventure){
        for(auto& p:j.missions)if(p.asset==asset && p.format==format && p.game==b.game)return &p;
    }else if(auto* prev=j.mission(w.id,format,source))return prev;
    auto* m=j.missions.add(s.next());if(!m)return nullptr;
    m->game=b.game;m->world=w.id;m->sponsor=w.owner;m->format=format;m->source=source;
    m->asset=asset;m->started=b.second;
    if(auto* empire=s.faction(w.owner))m->reward=empire->species;
    if(!workshop::available(m->reward))m->reward=captainAsset(s);
    return m;
}
inline bool validPrize(State& s){
    auto& p=s.navy.prize;auto* target=s.faction(p.enemy);
    return p.offer && !p.handled && p.id!=None && p.ship==s.navy.active && p.at==s.system &&
        p.result==Outcome::Waiting && target && target->known && s.navy.flying();
}
// This is the single transition from a boarding attempt. Hull transfer
// or scrapping is a later explicit choice shared by both paths.
inline bool boardResult(State& s,Book& b,Id id,Outcome result){
    auto& p=s.navy.prize;
    if(p.id!=id || p.handled || p.result!=Outcome::Waiting || !p.offer || result==Outcome::Waiting)return false;
    p.playing=0;p.result=result;++p.attempt;
    auto* ship=s.navy.ships.get(p.ship);
    if(result==Outcome::Won){
        p.health=limit(p.health,8,42);s.xp(2,12);
        if(auto* f=s.faction(p.enemy))improve(s,*f,-6);
    }else{
        p.offer=0;p.handled=1;
        if(result==Outcome::Lost && ship && ship->alive)ship->health=high(1,ship->health-15);
    }
    b.record(Cause::Boarding,s.player,p.enemy,int(result),Scope::Local,id);
    return true;
}
inline bool applyMission(State& s,Book& b,Mission& m,Verdict result){
    auto& j=s.journey;
    if(m.game!=b.game || m.quick || b.mode!=Stage::Space || m.paid || m.result!=Verdict::Open ||
       !s.me() || result==Verdict::Open || !s.spaceReady)return false;
    auto* w=s.worlds.get(m.world);if(!w)return false;
    bool won=result==Verdict::Complete;
    if(m.format==Format::Boarding){
        if(!boardResult(s,b,m.source,won?Outcome::Won:result==Verdict::Failed?Outcome::Lost:Outcome::Retreated))return false;
    }
    m.paid=1;m.result=result;m.finished=b.second;m.interrupted=0;m.waiting=0;
    j.lastAward=m.id;j.report=m.id;
    if(j.job==m.id)j.job=None;
    if(j.chapter==m.id)j.chapter=None;
    if(j.scenario==m.id){j.scenario=None;j.scenarioKey={};j.scenarioReturn=0;j.stowed=0;}
    if(m.format==Format::Job){
        if(auto* site=j.sites.get(m.target)){
            if(site->type==Place::LostParty && site->world==w->id){
                site->ready=0;site->studied=1;
                if(site->attachment!=None)dismiss<Ornament>(site->artifact,site->attachment);
                site->attachment=None;
            }
        }
        if(j.visit.activeSite==m.target){j.visit.activeSite=None;j.visit.flight=0;}
        if(w->event.id==m.source && w->event.live()){
            if(won || result==Verdict::Rescued){
                cap(w->event.risk,-23);w->event.contributed=1;
            }else if(result==Verdict::Failed)cap(w->event.risk,6);
        }
    }
    if(auto* source=s.faction(m.sponsor))if(source->known && m.format!=Format::Boarding){
        if(won)improve(s,*source,m.format==Format::Job?9:5);
        else if(result!=Verdict::Rescued)improve(s,*source,result==Verdict::Declined?-1:-3);
    }
    if(won){
        int score=m.format==Format::Adventure?limit(10+m.grade/4,10,35):m.format==Format::Boarding?10:13;
        s.xp(3,score);
        if(m.format==Format::Adventure){
            if(j.authorScore<100000000)cap(j.authorScore,m.grade,100000000);
            ++j.adventure;
        }
        bool rescue=m.format==Format::Job || (m.format==Format::Text && m.step==Scene::Rescued) || m.asset==episodes::beacon;
        if(rescue){
            Role role=m.format==Format::Text?Role::Engineer:m.format==Format::Job?Role::Scientist:Role::Medic;
            auto* p=recruit(s,b,m.reward,role,m.id);
            if(p)m.member=p->id;
            ++j.rescues;
        }
        if(m.format==Format::Text && m.step==Scene::Sealed){
            s.journey.blueprints|=1;s.xp(0,9);
            if(w->event.live())cap(w->event.risk,-12);
        }
        if(m.format==Format::Job && m.choice==2)s.xp(1,5);
    }else if(result==Verdict::Failed && (m.format==Format::Adventure || m.format==Format::Boarding)){
        // A GA defeat returns the party to the ship. It never invokes the
        // surface evacuation or an insurance claim on the same mission.
        for(auto& c:j.team)if(c.onDuty && m.asset.group==episodes::privateGroup)cap(c.fatigue,15);
        cap(j.suit,-10);j.suit=high(40,j.suit);
    }
    if(auto* info=j.survey(w->id))++info->events;
    if(result==Verdict::Rescued && m.rival!=None)if(auto* person=s.crew.get(m.rival)){
        person->standing=limit(person->standing+4,-100,100);
        if(person->assignment==m.id)person->assignment=None;
    }
    if(auto* person=s.crew.get(m.rival))if(person->assignment==m.id)person->assignment=None;
    s.publish(b,result==Verdict::Rescued?Cause::Rescue:Cause::Adventure,
        result==Verdict::Rescued && s.known(m.rival)?m.rival:s.player,w->id,int(result),m.id);
    return true;
}
inline bool recoveryTarget(State& s,Mission& m){
    auto* w=s.worlds.get(m.world);auto* t=s.journey.sites.get(m.target);
    return w && w->usable() && t && t->world==m.world && t->type==Place::LostParty && t->ready &&
        t->pos.pos() && (!s.journey.sites.get(m.source) || s.journey.sites.get(m.source)->ready);
}
inline Mission* offerRescue(State& s,Book& b,World& w){
    auto& j=s.journey;auto* survey=j.survey(w.id);
    auto* clue=j.site(w.id,Place::Signal);
    if(!surface(s) || s.planet!=w.id || !survey || (!w.event.live() && (!clue || !clue->studied)))return nullptr;
    if(auto* old=j.site(w.id,Place::LostParty)){
        for(auto& m:j.missions)if(m.target==old->id && m.world==w.id && m.format==Format::Job)return &m;
        return nullptr;
    }
    if(j.missions.full() || j.sites.full() || !avatar())return nullptr;
    auto source=w.event.live()?w.event.id:clue->id;
    V origin=j.visit.landed()?j.visit.pos:crgame::v(avatar()->mPosition);
    V point=explore(origin,survey->seed^0xad091,false,0,90);
    if(!point.pos())return nullptr;
    auto* t=landmark(s,*survey,Place::LostParty,point,source);if(!t)return nullptr;
    auto* m=newMission(s,b,w,Format::Job,source);
    if(!m){--survey->sites;j.sites.undo(t);return nullptr;}
    m->deadline=b.second+240;m->target=t->id;
    t->model=legacyModel(s,kVehicleMilitaryLand);
    if(!t->model.ok())t->model=legacyModel(s,kBuildingHouse);
    t->artifact=marker(point,creature::tangent(point.unit(),{1,.4f,0}),t->model,.8f,avatar(),false);
    t->attachment=avatar()->mID;
    if(t->artifact==None){
        --survey->sites;j.sites.undo(t);j.missions.undo(m);return nullptr;
    }
    s.publish(b,Cause::Emergency,s.player,w.id,1,source);return m;
}
inline void rescueRound(State& s,Book& b){
    auto& j=s.journey;
    for(auto& m:j.missions){
        if(m.format!=Format::Job || m.game!=b.game || m.paid || m.result!=Verdict::Open)continue;
        auto* w=s.worlds.get(m.world);
        if(!recoveryTarget(s,m) || !w || (w->event.id==m.source && !w->event.live())){
            applyMission(s,b,m,w && w->event.status==Distress::Resolved?Verdict::Rescued:Verdict::Failed);continue;
        }
        if(b.second>=m.deadline){applyMission(s,b,m,Verdict::Failed);continue;}
        if(m.opened)continue;
        if(auto* opponent=s.crew.get(m.rival)){
            if(!opponent->alive || opponent->assignment!=m.id || opponent->star!=w->star){
                if(opponent->assignment==m.id)opponent->assignment=None;
                m.rival=None;continue;
            }
            if(b.second>=m.started+95)applyMission(s,b,m,Verdict::Rescued);
        }else if(b.second>=m.started+35){
            auto* rival=s.crew.cycle(None,1,[&](Officer& p){
                return p.alive && p.id!=s.player && p.star==w->star && p.assignment==None && p.job==None && p.duty!=Duty::Ruler;
            });
            if(rival){rival->assignment=m.id;m.rival=rival->id;}
        }
    }
}
inline bool engineer(const Journey& j){return j.talent(Talent::Engineering) || j.help(Role::Engineer);}
inline void decide(State& s,Book& b,Mission& m,int action,Nav& n){
    auto& j=s.journey;
    if(m.game!=b.game || m.id!=j.chapter || m.result!=Verdict::Open || m.format!=Format::Text ||
       !s.local(s.worlds.get(m.world))){n.failed();return;}
    if(action==3){applyMission(s,b,m,Verdict::Declined);return;}
    switch(m.step){
    case Scene::Waiting:
        if(action==0)m.step=Scene::Listening;
        else if(action==1 && engineer(j)){m.choice=1;m.step=Scene::Doors;}
        else n.failed();
        break;
    case Scene::Listening:
        if(action==0){m.choice=2;m.step=Scene::Flooded;}
        else if(action==1 && (j.relics.learned || j.talent(Talent::Language) || j.wears(Gear::Translator))){
            m.choice=3;m.step=Scene::Doors;
        }else n.failed();
        break;
    case Scene::Doors:
        if(action==0){m.step=Scene::Rescued;applyMission(s,b,m,Verdict::Complete);}
        else if(action==1){m.step=Scene::Sealed;applyMission(s,b,m,Verdict::Complete);}
        break;
    case Scene::Flooded:
        if(action==0 && (j.wears(Gear::Diving) || j.help(Role::Scout))){m.choice=4;m.step=Scene::Doors;}
        else if(action==1){
            auto* c=s.navy.flying();if(!c || c->energy<20){n.say(L"Для насоса нужно 20 энергии",L"Pump requires 20 energy");return;}
            c->energy-=20;m.choice=5;m.step=Scene::Doors;
        }else if(action==2){m.step=Scene::Lost;applyMission(s,b,m,Verdict::Failed);}
        else n.failed();
        break;
    default:break;
    }
}
}
