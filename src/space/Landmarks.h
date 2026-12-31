#pragma once
#include "Infrastructure.h"
#include <Spore/Editors/SpeciesManager.h>
#include <Spore/Simulator/cOrnament.h>
#include <Spore/Simulator/cCreatureCitizen.h>
#include <Spore/Simulator/cCreatureAnimal.h>
#include <Spore/Simulator/cSpeciesProfile.h>

namespace galaxy {
using Person=Simulator::cCreatureAnimal;
using Ornament=Simulator::cOrnament;
using Resident=Simulator::cCreatureCitizen;
using Species=Simulator::cSpeciesProfile;
inline Species* profileOf(Key asset){
    if(!asset.ok() || !Editors::cSpeciesManager::Get() || !workshop::available(asset))return nullptr;
    return SpeciesManager.GetSpeciesProfile(workshop::resource(asset));
}
inline Key availableDesign(Book& b,Type t){
    auto* choice=b.archive.find(b.archive.chosen[int(t)]);
    return choice && choice->owned && choice->compatible && workshop::available(choice->asset)?choice->asset:Key{};
}
inline Key legacyModel(Atlas& a,ModelTypes kind){
    auto* original=native(a.birthplace());if(!original)return {};
    auto* key=original->mCultureSet.GetCreation(kind);
    return key && workshop::available(crgame::key(*key))?crgame::key(*key):Key{};
}
inline const wchar_t* wonder(Wonder k,Nav& n){
    const wchar_t* ru[]={L"Обычный мир",L"Сады отлива",L"Пики ветров",L"Затонувший город",L"Звонкие камни",L"Лес семян",L"Тихая гавань"};
    const wchar_t* en[]={L"Ordinary world",L"Tidal gardens",L"Wind spires",L"Drowned city",L"Ringing stones",L"Seed forest",L"Quiet haven"};
    return n.en?en[int(k)]:ru[int(k)];
}
inline const wchar_t* place(Place k,Nav& n){
    const wchar_t* ru[]={L"Скалы",L"Под водой",L"Руины",L"Поселение",L"Сигнал",L"Заповедник",L"Образец",L"Место аварии",L"Личная база"};
    const wchar_t* en[]={L"Outcrop",L"Underwater",L"Ruins",L"Settlement",L"Signal",L"Reserve",L"Specimen",L"Crash site",L"Personal base"};
    return n.en?en[int(k)]:ru[int(k)];
}
inline const wchar_t* job(Role k,Nav& n){
    const wchar_t* ru[]={L"Учёный",L"Медик",L"Инженер",L"Разведчик",L"Защитник"};
    const wchar_t* en[]={L"Scientist",L"Medic",L"Engineer",L"Scout",L"Guard"};
    return n.en?en[int(k)]:ru[int(k)];
}
inline const wchar_t* assignment(Purpose k,Nav& n){
    const wchar_t* ru[]={L"Дом",L"Лаборатория",L"Музей",L"Заповедник"};
    const wchar_t* en[]={L"Home",L"Laboratory",L"Museum",L"Reserve"};
    return n.en?en[int(k)]:ru[int(k)];
}
inline bool inhabited(const World& world){
    return (world.tech>=2 || world.owned || world.nativeCities>0) && !world.lost;
}
inline Wonder classification(const World& w,Id seed){
    unsigned odds=seed%100;
    return w.wildlife?Wonder::Refuge:odds<63?Wonder::Common:
        w.water>.58f?(odds%2?Wonder::Reef:Wonder::Sunken):w.habitat>=2 && odds<78?Wonder::Orchard:
        w.air<.37f?Wonder::Spire:Wonder::Obelisk;
}
inline Landscape* scan(State& s,Book& b,World& w){
    if(!s.local(&w) || !w.known || !w.usable())return nullptr;
    auto& j=s.journey;
    if(auto* old=j.survey(w.id))return old;
    auto* t=j.scans.add(s.next());if(!t)return nullptr;
    t->world=w.id;t->seed=mix(w.key,0xadc315u);t->first=b.second;t->mapped=1;
    t->type=classification(w,t->seed);
    s.xp(0,j.help(Role::Scientist)?5:3);
    b.record(Cause::Discovery,s.player,w.id,int(t->type),Scope::Local,t->id);
    return t;
}
inline V level(V raw,bool sea,float depth=0){
    auto h=crgame::sample(raw);
    if(!h.valid() || h.wet()!=sea || (sea && h.depth()<1.25f))return {};
    return raw.unit()*(sea?h.sea-limit(depth,0.f,high(0.f,h.depth()-.7f)):h.floor+.05f);
}
inline V explore(V center,Id seed,bool sea,float depth,int attempts=64){
    if(!center.pos())return {};
    V up=center.unit();auto dir=creature::tangent(up,{1,.5f,0});
    for(int k=0;k<attempts;k++){
        unsigned v=mix(seed,k+1);
        V ray=creature::turn(dir,up,(v%6283)*.001f);
        V at=level(center+ray*(11.f+float(v%1200)*.07f),sea,depth);
        if(!at.pos())continue;
        if(!sea){
            auto u=at.unit();auto forward=creature::tangent(u,dir);
            V start=level(at+forward*1.6f,false),left=level(at+forward.cross(u)*1.6f,false);
            if(!start.pos() || !left.pos() || fabsf(at.len()-start.len())>1.3f || fabsf(at.len()-left.len())>1.3f)continue;
        }
        return at;
    }
    return {};
}
inline V foot(V center){
    if(!center.pos())return {};
    auto current=level(center,false);if(current.pos())return current;
    return explore(center,0xc0ad,false,0,100);
}
inline Resident* citizen(Id noun){
    return noun==None?nullptr:nations::find<Resident>(noun);
}
inline Curiosity* landmark(State& s,Landscape& l,Place k,V pos,Id source=None,Key key={}){
    auto& j=s.journey;
    auto* old=j.site(l.world,k);if(old)return old;
    if(!pos.pos() || l.sites>=10)return nullptr;
    auto* t=j.sites.add(s.next());if(!t)return nullptr;
    t->world=l.world;t->type=k;t->pos=pos;t->ready=1;t->source=source;t->model=key;
    if(k==Place::Ruins || k==Place::Ocean || k==Place::Signal){
        t->story=1;t->index=int(mix(l.seed,unsigned(k))%3);
        if(auto* p=s.worlds.get(l.world))if(auto* raw=native(s,p))if(!raw->mAnimalSpecies.empty())
            t->model=crgame::key(raw->mAnimalSpecies[mix(l.seed,0x412)%raw->mAnimalSpecies.size()]);
    }
    if(k==Place::Ocean)t->depth=int(high(0.f,crgame::sample(pos).sea-pos.len()));
    ++l.sites;return t;
}
inline void mapSites(State& s,Book& b,World& w,V center){
    if(!center.pos() || !s.here() || s.planet!=w.id || s.context!=0)return;
    auto* l=s.journey.survey(w.id);if(!l)return;
    auto* raw=native(s,&w);if(!raw)return;
    if(!l->observed){
        l->observed=1;
        V plain=explore(center,l->seed,false,0,44);
        V wet=explore(center,l->seed+2,true,4.f,95);
        if(plain.pos())landmark(s,*l,Place::Rock,plain);
        if(wet.pos())landmark(s,*l,Place::Ocean,wet);
        if(!plain.pos() && !wet.pos())l->observed=0;
        if(l->type==Wonder::Sunken || l->type==Wonder::Obelisk || l->seed%3u==1u){
            V ruin=l->type==Wonder::Sunken?explore(center,l->seed+3,true,6.5f):explore(center,l->seed+3,false,0);
            if(ruin.pos())landmark(s,*l,Place::Ruins,ruin);
        }
        if(l->type!=Wonder::Common || w.event.live() || l->seed%4<2){
            auto signal=explore(center,l->seed+5,false,0);
            if(!signal.pos())signal=explore(center,l->seed+5,true,1.8f);
            if(signal.pos())landmark(s,*l,Place::Signal,signal);
        }
        if(w.wildlife && plain.pos())landmark(s,*l,Place::Sanctuary,plain);
        if(!raw->mAnimalSpecies.empty()){
            auto sample=explore(center,l->seed+6,false,0);
            if(sample.pos())landmark(s,*l,Place::Specimen,sample,None,crgame::key(raw->mAnimalSpecies[0]));
        }
    }
    if(inhabited(w)){
        Resident* closest=nullptr;float best=1.e7f;
        for(auto& obj:Simulator::GetData<Resident>())if(live::alive(obj.get()) && !obj->mbDead && obj->mHealthPoints>0){
            float d=dist(center,crgame::v(obj->mPosition));if(d<best){closest=obj.get();best=d;}
        }
        if(closest){
            auto* t=landmark(s,*l,Place::Hamlet,crgame::v(closest->mPosition),closest->mID,crgame::key(closest->mSpeciesKey));
            if(t && !citizen(t->source)){t->source=closest->mID;t->model=crgame::key(closest->mSpeciesKey);}
            if(t)if(auto* c=citizen(t->source))t->pos=crgame::v(c->mPosition);
        }
    }
    if(auto* home=s.journey.base(w.id))landmark(s,*l,Place::Base,home->pos,home->id,home->house);
}
inline Companion* recruit(State& s,Book& b,Key body,Role career,Id source){
    auto& j=s.journey;
    for(auto& c:j.team)if(c.source==source)return &c;
    if(!body.ok() || !workshop::available(body) || source==None || j.team.full())return nullptr;
    auto* member=j.team.add(s.next());if(!member)return nullptr;
    member->asset=body;member->role=career;member->joined=1;member->source=source;
    if(auto* profile=profileOf(body))if(!profile->mCreatureName.empty())name(member->title,profile->mCreatureName.c_str());
    b.record(Cause::Contact,s.player,member->id,int(career),Scope::Private,source);return member;
}
inline void fragment(State& s,Book& b,Curiosity& t){
    auto& r=s.journey.relics;
    if(!t.story || !in(t.index,0,2) || r.places[t.index])return;
    r.places[t.index]=t.world;r.signals[t.index]=t.id;r.pattern|=1<<t.index;
    if(t.model.ok() && (!r.vanished.ok() || t.model.instance<r.vanished.instance))r.vanished=t.model;
    b.record(Cause::Relic,s.player,t.world,t.index+1,Scope::Local,t.id);
}
inline bool decode(State& s,Book& b){
    auto& r=s.journey.relics;
    if(r.learned || r.pattern!=7 || r.found()!=3)return false;
    for(int i=0;i<3;i++){
        auto* p=s.journey.sites.get(r.signals[i]);
        if(!p || p->index!=i || !p->studied || p->world!=r.places[i])return false;
    }
    r.learned=1;r.translated=1;
    s.journey.gear|=1<<int(Gear::Translator);
    s.xp(0,14);b.record(Cause::Research,s.player,r.places[0],3,Scope::Private,0xad013);
    return true;
}
inline int reach(const Journey& j){
    return 5+int(j.wears(Gear::Scanner))*4+int(j.help(Role::Scout))*5+int(j.talent(Talent::Biology))*3;
}
inline bool investigate(State& a,Book& b,Curiosity& t,Nav& n){
    auto& j=a.journey;auto& walk=j.visit;
    if(!walk.landed() || t.world!=walk.world || walk.world!=a.planet || !t.ready ||
        dist(t.pos,walk.pos)>float(reach(j))){n.say(L"Подойди ближе к месту",L"Move closer to the site");return false;}
    t.seen=1;
    if(!walk.ground() && (t.type==Place::Hamlet || t.story || t.type==Place::LostParty)){
        n.say(L"Для контакта нужна личная высадка",L"Land in person to interact");return false;
    }
    if(t.studied){n.say(L"Уже исследовано",L"Already examined");return false;}
    auto* w=a.here();if(!w)return false;
    if(t.type==Place::Hamlet){
        auto* p=citizen(t.source);
        if(!inhabited(*w) || !p || p->mbDead || dist(walk.pos,crgame::v(p->mPosition))>float(reach(j))){n.missing();return false;}
        if(!j.wears(Gear::Translator) && !j.talent(Talent::Language) && !j.help(Role::Scientist)){
            n.say(L"Житель ждёт переводчика или учёного",L"Bring a translator or scientist");return false;
        }
        auto* empire=a.faction(w->owner);if(empire)improve(a,*empire,7);
        a.xp(1,6);
        if(!j.site(w->id,Place::Signal))if(auto* l=j.survey(w->id))landmark(a,*l,Place::Signal,explore(t.pos,l->seed+124,false,0));
        n.say(L"Житель указал путь к передатчику",L"The local points to a transmitter");
    }else if(t.type==Place::LostParty){
        n.say(L"Открой задание на спасение",L"Open the rescue job");return false;
    }else{
        fragment(a,b,t);a.xp(0,t.story?6:3);
        n.say(L"Наблюдение записано в журнал",L"Observation entered in the log");
    }
    t.studied=1;
    b.record(t.type==Place::Hamlet?Cause::Contact:Cause::Expedition,a.player,w->id,int(t.type),Scope::Local,t.id);
    return true;
}
}
