#pragma once
#include "State.h"
#include "../shared/Editors.h"
#include <Spore/Simulator/SubSystem/StarManager.h>
#include <Spore/Simulator/SubSystem/SpacePlayerData.h>
#include <Spore/Simulator/SubSystem/SpaceTrading.h>
#include <Spore/Simulator/SubSystem/TerraformingManager.h>
#include <Spore/Simulator/cPlayer.h>
#include <Spore/Simulator/cPlanet.h>
#include <Spore/Simulator/cPlanetRecord.h>
#include <Spore/Simulator/cStarRecord.h>
#include <Spore/Simulator/cEmpire.h>
#include <Spore/Simulator/cSimulatorSpaceGame.h>
#include <Spore/Simulator/cSimulatorPlayerUFO.h>
#include <Spore/Simulator/cGameDataUFO.h>
#include <Spore/Simulator/cBadgeManager.h>
#include <Spore/Simulator/cMissionManager.h>
#include <Spore/Simulator/cMission.h>
#include <Spore/Simulator/cSpaceInventory.h>
#include <Spore/Simulator/cSpaceInventoryItem.h>
#include <Spore/Simulator/cPlayerInventory.h>

namespace galaxy {
using NativeRealm=Simulator::cEmpire;
using NativeStar=Simulator::cStarRecord;
using NativePlanet=Simulator::cPlanetRecord;
using Vessel=Simulator::cGameDataUFO;
using Space=Simulator::cSimulatorSpaceGame;
using Context=Simulator::SpaceContext;
using Level=Simulator::TechLevel;
using Badge=Simulator::BadgeManagerEvent;
using Event=Simulator::cMission;
using Missions=Simulator::cMissionManager;
inline bool inSpace(){
#ifdef CONTINUUM_OFFLINE
    return false;
#else
    return Simulator::GetGameModeID()==kGameSpace && Simulator::cStarManager::Get() &&
        Simulator::SpacePlayerData::Get() && Simulator::cGameNounManager::Get() && Space::Get();
#endif
}
inline bool stable(){return inSpace() && !Space::Get()->mTransitioning.any();}
inline NativeRealm* crown(){return inSpace()?Simulator::GetPlayerEmpire():nullptr;}
inline Vessel* avatar(){
    if(!inSpace() || !Simulator::cSimulatorPlayerUFO::Get())return nullptr;
    auto* ship=Simulator::GetPlayerUFO();return live::alive(ship)?ship:nullptr;
}
inline NativeRealm* native(const Empire* p){
    if(!p || p->native==None || !p->alive || !inSpace())return nullptr;
    auto* r=StarManager.GetEmpire(p->native);
    return r && r->GetEmpireID()==p->native?r:nullptr;
}
inline NativeStar* native(const System* p){
    if(!p || p->key==None || (p->key>>24))return nullptr;
#ifdef CONTINUUM_OFFLINE
    return nullptr;
#endif
    if(!Simulator::cStarManager::Get())return nullptr;
    Simulator::StarID key(p->key);
    const auto& grid=StarManager.mStarRecordGrid;
    unsigned outer=key.GetSectorIndex(),inner=key.GetStarIndex();
    if(outer>=grid.size() || inner>=grid[outer].size())return nullptr;
    auto* star=grid[outer][inner].get();
    return star && star->mKey.internalValue==p->key?star:nullptr;
}
inline NativePlanet* native(Atlas& a,const World* w){
    auto* sys=native(a.host(w));
    if(!sys || !w || w->key==None || (w->key&0xffffffu)!=sys->mKey.internalValue)return nullptr;
    for(auto& obj:sys->GetPlanetRecords())if(obj && obj->mKey.internalValue==w->key)return obj.get();
    return nullptr;
}
inline Simulator::cBadgeManager* badges(){return inSpace()?Space::Get()->mpBadgeManager.get():nullptr;}
inline int count(Badge type){
    if(auto* manager=badges()){
        auto it=manager->mEventCounts.find(type);
        if(it!=manager->mEventCounts.end())return high(it->second,0);
    }
    return 0;
}
inline void award(Badge badge,int amount=1){
    if(auto* manager=badges())if(amount>0)manager->AddToBadgeProgress(badge,amount);
}
inline Simulator::cPlayer* player(){return inSpace()?GameNounManager.GetPlayer():nullptr;}
inline bool listed(NativeStar* star){
    if(!star || !player())return false;
    for(auto& key:player()->mStarsVisited)if(key==star->mKey)return true;
    for(auto& key:player()->mStarsKnown)if(key==star->mKey)return true;
    return false;
}
inline bool protectedStar(NativeStar* g){
    if(!g || g->mFlags&(Simulator::kStarFlagPotentialSaveGame|Simulator::kStarFlagSaveGame) ||
       g==StarManager.GetSol() || g==StarManager.GetScenarioStar() || int(g->mType)<4)return true;
    for(auto& t:StarManager.mStarterStarRecords)if(t && t->mKey==g->mKey)return true;
    for(auto& t:StarManager.mSavedGameStarRecords)if(t && t->mKey==g->mKey)return true;
    for(auto& t:StarManager.mPossibleStartLocations)if(t && t->mKey==g->mKey)return true;
    return false;
}
inline bool occupied(NativePlanet* w){
    return !w || w->mbHomeWorld || w->IsDestroyed() || w->GetTechLevel()>=Level::Tribe ||
        !w->mCivData.empty() || !w->mTribeData.empty() || (w->mFlags&Simulator::kPlanetFlagHasWildlifeSanctuary) ||
        StarManager.mAdventureIDs.find(w->mKey)!=StarManager.mAdventureIDs.end();
}
inline Id spiceKey(int kind){
    // Use member IDs, never the enumeration order of installed .prop files.
    const Id ids[]={id("spice1"),id("spice2"),id("spice3"),id("spice4"),id("spice5"),id("spice6")};
    return in(kind,0,5)?ids[kind]:None;
}
inline int spiceIndex(Id instance){
    for(int i=0;i<6;i++)if(spiceKey(i)==instance)return i;
    return -1;
}
inline bool related(NativeRealm* from,NativeRealm* to,bool alliance){
    if(!from || !to)return false;
    auto& set=alliance?from->mAllies:from->mEnemies;
    for(auto& a:set)if(a.get()==to)return true;
    return false;
}
inline void relation(NativeRealm* from,NativeRealm* to,Treaty status,Treaty old){
    if(!from || !to || from==to)return;
    for(int i=0;i<2;++i){
        auto* x=i?to:from;auto* y=i?from:to;
        nations::erase(x->mAllies,y);nations::erase(x->mEnemies,y);
        if(status==Treaty::War)x->mEnemies.push_back(y);
        if(status==Treaty::Ally)x->mAllies.push_back(y);
        if(Simulator::cRelationshipManager::Get() && old!=status){
            Id event=status==Treaty::War?Simulator::kRelationshipEventSpaceStartedWar:
                status==Treaty::Ally?Simulator::kRelationshipEventSpaceCreateAlliance:
                old==Treaty::War?Simulator::kRelationshipEventSpaceWasAtWar:
                old==Treaty::Ally?Simulator::kRelationshipEventSpaceBreakAlliance:
                status==Treaty::Embargo?Simulator::kRelationshipEventBrokeDeal:Simulator::kRelationshipEventSpaceTradeComplete;
            RelationshipManager.ApplyRelationship(x->GetEmpireID(),y->GetEmpireID(),event,.5f);
        }
    }
}
inline Empire* recognize(Atlas& a,NativeRealm* c,bool reveal){
    if(!c || c->GetEmpireID()==None)return nullptr;
    Id key=c->GetEmpireID();auto* p=a.power(key);
    if(p && !p->alive)return a.faction(p->id);
    if(!p){
        p=a.powers.add(a.next());if(!p)return nullptr;
        p->native=key;p->trait=limit(int(c->mTrait),0,3);p->ideology=int(c->mArchetype);
        p->grox=key==StarManager.GetGrobEmpireID();
        if(p->grox)a.grox=p->id;
        p->doctrine=p->grox?Doctrine::Defense:Doctrine(mix(key,0xdead)%3);
        p->expand=(c!=crown() && !p->grox);p->treasury=4200+int(low(size_t(c->mStars.size()),size_t(40)))*1100;
        p->armed=4+low(20,int(c->mStars.size()));p->range=high(4.f,float(c->mTravelDistance));
        p->embargo=p->grox?0x3f:(1<<(mix(key,0xc0ad)%Goods));
        if(c==crown())p->embargo=0;
        if(auto* home=c->GetHomeStarRecord())p->species=crgame::key(home->mCitizenSpeciesKey);
    }
    if(!c->mEmpireName.empty())name(p->title,c->mEmpireName.c_str());
    p->craft=crgame::key(c->mUFOKey);
    if(reveal || c==crown() || (player() && player()->PlayerContactedEmpire(key)))p->known=1;
    return p;
}
inline void assign(Atlas& a,System& sys,Id forward,bool explicitClaim){
    if(sys.empire==forward)return;
    Id last=sys.empire;
    if(last!=None)if(auto* e=a.powers.get(last))e->active=high(0,e->active-1);
    sys.empire=forward;sys.claimed=int(explicitClaim);
    if(auto* e=a.powers.get(forward))++e->active;
    for(auto& w:a.worlds)if(w.star==sys.id && w.owner!=None){
        w.owner=forward;w.owned=forward!=None;
        w.colony.autonomous=0;w.colony.petition=0;w.colony.independent=0;
        w.colony.escort=None;w.colony.requests=None;
        w.colony.autoBuild=w.colony.autoSell=0;
    }
}
inline System* chart(Atlas& a,NativeStar* g,bool reveal,bool visit){
    if(!g || g->mKey.internalValue==None || !crgame::v(g->mPosition).good())return nullptr;
    auto* sys=a.star(g->mKey.internalValue);
    if(!sys){
        sys=a.stars.add(a.next());if(!sys)return nullptr;
        sys->key=g->mKey.internalValue;sys->pos=crgame::v(g->mPosition);
        sys->sol=StarManager.GetSol()==g;sys->core=g->mType==Simulator::StarType::GalacticCore;
        if(sys->core)a.core=sys->id;
        if(sys->sol)a.sol=sys->id;
        sys->protectedSite=protectedStar(g);
    }
    if(!g->mName.empty())name(sys->title,g->mName.c_str());
    sys->knownByAI=1;
    if(visit)sys->seen=1;
    if(reveal || visit)sys->known=1;
    if(g->mEmpireID!=None){
        auto* empire=recognize(a,StarManager.GetEmpire(g->mEmpireID),visit);
        if(empire && empire->alive)assign(a,*sys,empire->id,false);
    }else if(!sys->claimed && !(g->mFlags&Simulator::kStarFlagIsOwned) && sys->empire!=None)assign(a,*sys,None,false);
    return sys;
}
inline float score(float value,float fallback=.5f){return range(value,0.f,1.f)?value:fallback;}
inline World* map(Atlas& a,System& sys,NativePlanet* p,bool reveal,bool visit){
    if(!p || p->mKey.internalValue==None || p->GetStarID().internalValue!=sys.key ||
       int(p->mType)<int(Simulator::PlanetType::T0) || int(p->mType)>int(Simulator::PlanetType::T3))return nullptr;
    auto* world=a.mapped(p->mKey.internalValue);
    bool fresh=!world;
    if(!world){
        world=a.worlds.add(a.next());if(!world)return nullptr;
        world->key=p->mKey.internalValue;world->star=sys.id;
    }
    auto& w=*world;
    if(!p->mName.empty())name(w.title,p->mName.c_str());
    w.lost=p->IsDestroyed();w.home=p->mbHomeWorld;w.barred=sys.protectedSite;
    w.accessible=StarManager.mAdventureIDs.find(p->mKey)==StarManager.mAdventureIDs.end();
    w.wildlife=(p->mFlags&Simulator::kPlanetFlagHasWildlifeSanctuary)!=0;
    if(visit)w.visited=1;
    if(reveal || visit)w.known=sys.known=1;
    if(w.lost)return &w;
    w.heat=score(p->mTemperatureScore,w.heat);w.air=score(p->mAtmosphereScore,w.air);w.water=score(p->mWaterScore,w.water);
    w.habitat=limit(int(p->mType)-int(Simulator::PlanetType::T0),0,3);
    w.tech=limit(int(p->mTechLevel),0,5);
    int color=spiceIndex(p->mSpiceGen.instanceID);
    if(color>=0)w.spice=color;
    w.nativeCities=0;
    for(auto* c:p->mCivData)if(c)w.nativeCities=low(64,w.nativeCities+int(c->mCities.size()));
    if(w.tech>=int(Level::Tribe))w.inhabitants=crgame::key(p->GetCitizenSpeciesKey());
    if(sys.empire!=None && (w.tech==int(Level::Empire) || w.home || w.manualClaim)){
        w.owner=sys.empire;w.owned=1;
        if(auto* empire=a.powers.get(sys.empire)){
            auto* real=native(empire);
            if(real && real->mHomePlanet==p->mKey)empire->capital=w.id;
            else if(empire->capital==None)empire->capital=w.id;
        }
    }
    if(w.owner!=None){
        auto& m=w.colony;
        m.observed=w.nativeCities;m.settlements=high(m.settlements,high(1,w.nativeCities));
        if(fresh || !m.living){
            m.living=1;m.defenders=limit(p->mNumDefenderUFOs,0,64);
            m.facilities=low(128,w.nativeCities*2);
        }
    }
    return world;
}
inline const wchar_t* title(const Empire* p,const Nav& n){
    if(!p || !p->known)return n.t(L"Неизвестная держава",L"Unknown empire");
    if(p->grox)return n.t(L"Гроксы",L"Grox");
    return p->title[0]?p->title:n.t(L"Империя",L"Empire");
}
inline const wchar_t* title(const World* w,const Nav& n){
    if(!w || !w->known)return n.t(L"Неизвестный мир",L"Unknown world");
    if(w->lost)return n.t(L"Утраченный мир",L"Lost world");
    return w->title[0]?w->title:n.t(L"Планета",L"Planet");
}
inline const wchar_t* title(const System* s,const Nav& n){
    if(!s || !s->known)return n.t(L"Неизвестная звезда",L"Unknown star");
    return s->title[0]?s->title:n.t(L"Звезда",L"Star");
}
inline float distance(Atlas& a,Id first,Id second){
    auto* p=a.stars.get(first);auto* q=a.stars.get(second);
    return p && q?dist(p->pos,q->pos):1.e8f;
}
inline bool establish(Atlas& a,nations::State& old,Book& b){
    auto* owner=crown();auto* playerData=player();auto* start=Simulator::GetPlayerHomePlanet();
    if(!owner || !playerData || !start || !avatar() || owner->GetEmpireID()==None ||
       owner->GetEmpireID()!=Simulator::GetPlayerEmpireID() || start->IsDestroyed())return false;
    auto* p=recognize(a,owner,true);if(!p)return false;
    auto* g=chart(a,start->GetStarRecord(),true,true);if(!g || (g->empire!=None && g->empire!=p->id))return false;
    if(g->empire==None)assign(a,*g,p->id,false);
    g->protectedSite=1;
    auto* home=map(a,*g,start,true,true);if(!home)return false;
    if(!a.spaceReady){
        if(!balance(owner->mEmpireMoney) || a.crew.full())return false;
        auto* captain=a.crew.add(a.next());if(!captain)return false;
        a.player=captain->id;a.home=home->id;a.origin=p->id;a.started=b.second;
        a.passport=playerData->mUniqueGameID;
        p->capital=home->id;p->authority=a.player;p->controlled=1;p->known=1;p->expand=0;
        home->owner=p->id;home->founder=p->id;home->home=1;home->protectedBy=b.game;
        home->owned=1;home->colony.settlements=high(1,home->colony.settlements);
        a.accounts.personal=owner->mEmpireMoney;a.accounts.purse=p->native;a.accounts.attached=1;
        a.accounts.bridge=owner->mEmpireMoney;
        captain->duty=Duty::Ruler;captain->birth=captain->serves=p->id;captain->star=g->id;
        captain->look=crgame::key(owner->mCaptainKey);
        if(!captain->look.ok())captain->look=crgame::key(playerData->mInitCaptainKey);
        captain->craft=crgame::key(owner->mUFOKey);
        if(!captain->craft.ok())captain->craft=crgame::key(avatar()->GetModelKey());
        if(!captain->craft.ok())captain->craft=old.craft;
        a.spaceReady=1;
    }
    if(!a.me() || a.passport!=playerData->mUniqueGameID || p->id!=a.origin || home->id!=a.home ||
       a.accounts.purse!=p->native)return false;
    if(!a.me()->look.ok())a.me()->look=crgame::key(owner->mCaptainKey);
    if(!a.me()->craft.ok())a.me()->craft=crgame::key(owner->mUFOKey);
    if(a.me()->craft.ok())b.archive.record(b.family.head(),a.me()->craft,None,Type::Ship,true);
    if(a.me()->look.ok())b.sight(a.me()->look,Type::Outfit);
    if(old.mandate && old.depart)old.launched=1;
    b.grant(Stage::Space,[&](const Passage& prior){
        if(prior.who!=b.game || prior.place!=old.home || old.player==None)return true;
        for(int i=0;i<old.countries;i++){
            auto& c=old.nations[i];
            if(!c.alive || !old.count(c.id))continue;
            auto* before=a.globe.add(c.id);if(!before)continue;
            before->capital=c.capital;before->ancestor=c.ancestor;before->cities=old.count(c.id);
            before->people=c.people;before->tradition=c.traditional;before->wealth=c.wealth;
            before->representative=old.player==c.id;
            name(before->title,c.title);
            if(auto* d=old.pact(c.id,old.player,false))before->stance=int(d->status);
        }
        a.authority=int(old.path);
        if(old.path==nations::Victory::Science)cap(p->science,high(3,prior.ideas*3),100000000);
        if(old.path==nations::Victory::Federation)cap(p->esteem,prior.peace*5);
        if(old.path==nations::Victory::Control)cap(p->armed,prior.force,100000000);
        if(old.path==nations::Victory::Commerce)a.post(b,None,p->id,2500,Bill::Inheritance,home->id);
        a.adopted=1;return true;
    });
    return true;
}
inline bool syncIn(Atlas& a){
    auto* c=crown();auto& f=a.accounts;
    if(!c || !a.spaceReady || !f.attached || c->GetEmpireID()!=f.purse || !balance(c->mEmpireMoney))return false;
    // GA purchases and sales debit the personal account. No nation is remapped
    // into the game's player pointer when switching careers.
    int64_t value=int64_t(f.personal)+c->mEmpireMoney-f.bridge;
    if(value<0 || value>MaximumBalance)return false;
    if(f.bridge!=c->mEmpireMoney){
        auto& r=f.last[f.cursor];bool buy=c->mEmpireMoney<f.bridge;
        r={a.next(),buy?a.player:None,buy?None:a.player,None,Bill::Trade,abs(c->mEmpireMoney-f.bridge),a.decision};
        f.cursor=(f.cursor+1)%128;f.count=low(f.count+1,128);
    }
    f.personal=int(value);f.bridge=c->mEmpireMoney;return true;
}
inline bool syncOut(Atlas& a){
    if(!a.spaceReady)return true;
    if(!syncIn(a))return false;
    auto* c=crown();auto& f=a.accounts;
    if(!c || c->GetEmpireID()!=f.purse || !balance(f.personal))return false;
    if(c->mEmpireMoney!=f.personal)c->mEmpireMoney=f.personal;
    f.bridge=f.personal;
    return true;
}
inline void registerSystem(Atlas& a,System& sys,bool known){
    auto* raw=native(&sys);
    if(!raw || sys.core || int(raw->mType)<4 || raw==StarManager.GetScenarioStar())return;
    if(raw->mPlanets.empty() && raw->mPlanetCount<=0 && !sys.seen)return;
    for(auto& obj:raw->GetPlanetRecords())if(obj)map(a,sys,obj.get(),known,false);
}
struct View {
    int neighbor=0,tick=0,local=0;
    Id lastSystem=None,lastPlanet=None;
    bool refreshed=false;
    void sample(Atlas& a,Book& b){
        if(!inSpace())return;
        auto context=Simulator::GetCurrentContext();
        if(!in(int(context),0,2))return;
        auto* focus=Simulator::GetActiveStarRecord();
        auto* surface=context==Context::Planet?Simulator::GetActivePlanetRecord():nullptr;
        if(surface)focus=surface->GetStarRecord();
        auto* sys=focus?chart(a,focus,true,true):nullptr;
        auto* place=sys && surface?map(a,*sys,surface,true,true):nullptr;
        a.context=int(context);
        if(context!=Context::Galaxy || sys)a.system=ptrId(sys);
        a.planet=ptrId(place);
        if(a.me() && sys)a.me()->star=sys->id;
        if(sys)sys->lastSeen=b.second;
        if((a.system!=lastSystem || lastPlanet!=a.planet || !refreshed) && sys){
            registerSystem(a,*sys,true);
            if(a.system!=a.travel && context!=Context::Galaxy){
                ++a.visit;a.arrival=b.second;a.travel=a.system;
                if(auto* c=a.me())c->star=a.system;
            }
            if(a.planet!=None && a.planet!=lastPlanet){
                place->colony.lastVisit=b.turn;
                if(!place->colony.founded)place->colony.founded=b.turn;
            }
        }
        lastSystem=a.system;lastPlanet=a.planet;refreshed=true;
        // Visit one ownership record per refresh. Do not generate planets for
        // all the galaxy's stars. Reserve headroom for the current system.
        auto* original=crown();auto* localPlayer=player();
        if(!original || !localPlayer)return;
        if(!original->mStars.empty()){
            int k=wrap(local,int(original->mStars.size()),0);
            local=(k+1)%int(original->mStars.size());
            auto* star=original->mStars[k].get();
            if(auto* region=chart(a,star,true,false))registerSystem(a,*region,true);
        }
        if(++tick%3 || a.stars.size>=MaxSystems-32 || a.worlds.size>=MaxWorlds-160)return;
        auto& known=localPlayer->mStarsVisited;
        if(!known.empty()){
            int i=wrap(neighbor,int(known.size()),0);
            neighbor=wrap(i,int(known.size()));
            auto* raw=StarManager.GetStarRecord(known[i]);
            if(raw && !a.star(known[i].internalValue)){
                auto* s=chart(a,raw,true,false);if(s){s->seen=1;registerSystem(a,*s,true);}
            }
        }
    }
    void nearby(Atlas& a,Book& b){
        auto* focus=a.where();if(!focus || !stable() || focus->core || a.stars.size>=MaxSystems-48 ||
            a.worlds.size>=MaxWorlds-200 || a.powers.size>=MaxPowers-12)return;
        auto* ref=native(focus);if(!ref)return;
        Simulator::StarRequestFilter filter;
        filter.maxDistance=32.f;
        eastl::vector<cStarRecordPtr> around;
        StarManager.FindStars(ref->mPosition,filter,around);
        if(around.empty())return;
        unsigned start=b.roll(unsigned(around.size()));
        for(int i=0;i<low(16,int(around.size()));i++){
            auto* here=around[(start+i)%around.size()].get();
            if(!here || int(here->mType)<4 || a.star(here->mKey.internalValue))continue;
            auto* s=chart(a,here,listed(here),false);
            if(s && !s->protectedSite){
                if(here->mPlanetCount<=0 && here->mPlanets.empty())StarManager.RequirePlanetsForStar(here);
                registerSystem(a,*s,s->known!=0);
            }
            break;
        }
    }
};
}
