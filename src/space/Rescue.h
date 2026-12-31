#pragma once
#include "Diplomacy.h"
#include <Spore/App/Property.h>
namespace galaxy {
// Spore_Game and PatchData. Group 02ae1a8e, BiosphereCollapse.prop,
// missionConversation -> a5423d2b. Neither a localized title nor the
// presence of a target animal is a safe event identifier.
constexpr Id Collapse=0x311cc10fu,CollapseConversation=0xa5423d2bu,ConversationProperty=0x7c9601b0u;
constexpr Badge RescueBadge=Badge::ReqEcoDisasterMissionsComplete;
inline bool ecological(Event* m){
    if(!live::alive(m) || m->mSystemsShutdown || m->mID==None ||
       (m->mFlags&(Simulator::kMissionFlagIsTutorial|Simulator::kMissionFlagIsAdventure)) || m->mpParentMission)return false;
    bool running=m->mState==Simulator::MissionState::Active || m->mState==Simulator::MissionState::Accepted ||
        (m->mState==Simulator::MissionState::Unaccepted && (m->mFlags&Simulator::kMissionFlagIsEvent));
    if(!running)return false;
    ResourceKey key{};
    bool found=m->mpPropList && App::Property::GetKey(m->mpPropList.get(),ConversationProperty,key);
    if(found && key.instanceID!=CollapseConversation)return false;
    return m->mMissionID==Collapse || (found && (m->mFlags&Simulator::kMissionFlagIsEvent));
}
inline NativePlanet* affected(Event* m){
    if(!m)return nullptr;
    auto* place=m->mpTargetPlanet?m->mpTargetPlanet.get():m->mpSourcePlanet.get();
    return place?place->mpPlanetRecord.get():nullptr;
}
inline Event* disaster(World& w){
    if(!Missions::Get() || w.event.mission==None)return nullptr;
    for(auto& obj:Missions::Get()->mTrackedMissions)if(obj && obj->mID==w.event.mission &&
        ecological(obj.get()) && obj->mMissionID==w.event.missionType){
        auto* p=affected(obj.get());
        if(p && p->mKey.internalValue==w.key)return obj.get();
    }
    return nullptr;
}
inline int reliefCost(World& w){return 240+5*w.event.risk;}
inline int defenses(World& w){return limit(w.colony.facilities*8+w.colony.defenders*3+w.habitat*7+
    w.store.stock[Medicine]*4+(w.colony.use==Service::Science?18:0),0,100);}
inline void alarm(Atlas& a,World& w,Book& b,Event* m,int risk){
    if(w.event.live() || w.lost || !w.owned || !w.known)return;
    w.event=Emergency{};
    auto& e=w.event;
    e.id=a.next();e.risk=limit(risk,1,100);e.since=b.second;e.due=b.second+100;
    e.status=w.colony.emergency && defenses(w)>=e.risk?Distress::Local:Distress::Major;
    if(m){
        e.mission=m->mID;e.missionType=m->mMissionID;
        int time=m->GetRemainingTime();
        if(time>1000)e.due=b.second+unsigned(high(5,time/1000));
    }
    e.badgeBefore=count(RescueBadge);
    if(e.status==Distress::Major){
        e.announced=1;a.publish(b,Cause::Emergency,w.owner,w.id,e.risk,e.id);
    }
}
inline void rescued(Atlas& a,World& w,Book& b,bool done,bool byPlayer,bool nativeMission){
    auto& event=w.event;
    if(!event.live() || event.closed)return;
    event.contributed=byPlayer && done;event.closed=1;
    event.status=done?Distress::Resolved:Distress::Lost;
    if(!done){
        cap(w.colony.loyalty,-8);cap(w.store.shortage,18);
        if(!nativeMission)cap(w.colony.damage,14);
        a.publish(b,Cause::Loss,w.owner,w.id,event.risk,event.id);
        return;
    }
    if(byPlayer){
        a.xp(0,5);
        // Only a confirmed native response may advance GA's ecological
        // counter. The direct completion path first lets GA add it itself.
        if(nativeMission && count(RescueBadge)==event.badgeBefore && event.manual==1)award(RescueBadge);
    }
    cap(w.colony.loyalty,byPlayer?6:1);
    if(event.announced || byPlayer)a.publish(b,Cause::Rescue,byPlayer?a.player:w.owner,w.id,byPlayer?1:0,event.id);
    else b.record(Cause::Rescue,w.owner,w.id,0,Scope::Private,event.id);
}
inline bool relief(Atlas& a,World& w,Book& b,bool byPlayer,bool local=false){
    auto& x=w.event;auto* owner=a.faction(w.owner);
    if(!owner || !x.live() || x.closed || x.paid || !stable() || w.lost || (local && a.planet!=w.id))return false;
    if(!byPlayer && (!w.colony.emergency || defenses(w)<x.risk || w.id==a.planet))return false;
    cMissionPtr active=disaster(w);
    if(x.mission!=None && !active)return false;
    if(active && local)return false; // GA handles on-site hunting via its own mission
    if(active && byPlayer && (!badges() || active->mState!=Simulator::MissionState::Active))return false;
    int amount=byPlayer?(local?0:reliefCost(w)):w.store.stock[Medicine]?0:55;
    Id payer=byPlayer?a.player:owner->id;
    if(amount && !a.post(b,payer,None,amount,Bill::Relief,x.id))return false;
    x.paid=1;x.manual=int(byPlayer);x.badgeBefore=count(RescueBadge);
    if(active){
        // Hold the reference even if GA removes the mission from its vector.
        // An unattended resolution retires the event without completing an
        // objective on the captain's behalf.
        if(byPlayer)active->CompleteMission();
        else active->SetState(Simulator::MissionState::Finished);
        if(active->mState!=Simulator::MissionState::Completed && active->mState!=Simulator::MissionState::Finished &&
           !active->mSystemsShutdown && !active->mbIsDestroyed){
            if(amount)a.post(b,None,payer,amount,Bill::Reversal,x.id);
            x.paid=x.manual=0;x.id=a.next();return false;
        }
    }
    if(!byPlayer && !amount && w.store.stock[Medicine]>0)--w.store.stock[Medicine];
    rescued(a,w,b,true,byPlayer,active!=nullptr);return true;
}
inline void observeAlarms(Atlas& a,Book& b,Nav& n){
    auto* manager=Missions::Get();if(!manager || !stable())return;
    for(auto& mission:manager->mTrackedMissions){
        auto* m=mission.get();if(!ecological(m))continue;
        auto* world=affected(m);if(!world || world->IsDestroyed())continue;
        auto* w=a.mapped(world->mKey.internalValue);
        if(!w){
            auto* g=chart(a,world->GetStarRecord(),true,false);
            if(!g || g->empire!=a.origin)continue;
            w=map(a,*g,world,true,false);
        }
        if(!w || w->owner!=a.origin || !w->known || w->event.mission==m->mID)continue;
        if(w->event.live() && w->event.mission!=None)continue;
        // A GA emergency replaces a local forecast, never the other way round.
        if(w->event.live())w->event=Emergency{};
        int risk=limit(42+7*(3-w->habitat)+w->colony.damage/2,1,95);
        alarm(a,*w,b,m,risk);
        if(w->event.status==Distress::Major)n.say(L"Колонии нужна помощь. Открой спасателей",L"Colony needs aid. Open Relief");
    }
}
inline void emergencyStep(Atlas& a,Book& b,Nav& n){
    if(!stable())return;
    observeAlarms(a,b,n);
    for(auto& w:a.worlds)if(w.event.live()){
        auto& e=w.event;
        if(w.lost || !w.owned){rescued(a,w,b,false,false,false);continue;}
        if(e.mission!=None && !disaster(w)){
            if(!Missions::Get() || b.second<e.since+2)continue;
            // Do not infer completion from an unrelated badge obtained in
            // another system. Native play already accounts for its own award.
            bool helped=a.planet==w.id && count(RescueBadge)>e.badgeBefore;
            rescued(a,w,b,helped,helped,true);continue;
        }
        if(w.colony.emergency && !e.manual && b.second>=e.since+3 && defenses(w)>=e.risk){
            if(relief(a,w,b,false))continue;
            if(!e.announced && a.planet!=w.id){
                e.announced=1;e.status=Distress::Major;a.publish(b,Cause::Emergency,w.owner,w.id,e.risk,e.id);
            }
        }
        if(e.due<b.second && e.mission==None)rescued(a,w,b,false,false,false);
    }
}
}
