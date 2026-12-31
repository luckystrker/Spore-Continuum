#pragma once
#include "Admiralty.h"

namespace galaxy {
inline const wchar_t* formationName(Formation k,Nav& n){
    const wchar_t* ru[]={L"Следовать",L"Защищать",L"Одна цель",L"Отойти",L"Стой"};
    const wchar_t* en[]={L"Follow",L"Protect",L"Focus fire",L"Fall back",L"Hold position"};
    return n.en?en[int(k)]:ru[int(k)];
}
inline int wingSize(const Navy& navy){
    int active=0;for(auto& x:navy.formation)if(x.active)++active;return active;
}
inline Wing* joinWing(State& s,Book& b,Ship* friendShip,Empire* ally,Nav& n){
    if(lockedShip(s) || !s.navy.flying() || wingSize(s.navy)>=5){n.fit();return nullptr;}
    auto& wings=s.navy.formation;
    if(friendShip){
        if(!friendShip->idle() || friendShip->owner!=s.player || friendShip->at!=s.system || friendShip->id==s.navy.active ||
           friendShip->id==s.navy.aboard || friendShip->hull==Hull::Carrier){n.say(L"Нужен свободный корабль рядом",L"Need an idle ship nearby");return nullptr;}
        for(auto& c:wings)if(c.active && c.ship==friendShip->id)return nullptr;
    }else{
        if(!ally || !ally->known || !ally->alive || !s.ally(commandSide(s),ally->id) || !native(ally) || !workshop::available(ally->craft)){
            n.say(L"Нужен договор о союзе",L"An alliance is required");return nullptr;
        }
        for(auto& c:wings)if(c.active && c.ally==ally->id){n.busy();return nullptr;}
    }
    Wing* wing=nullptr;
    for(auto& slot:wings)if(!slot.active && slot.noun==None){wing=&slot;break;}
    Id id=s.next();if(!wing)wing=wings.add(id);
    if(!wing){n.fit();return nullptr;}
    *wing=Wing{};wing->id=id;wing->number=int(wing-wings.begin());
    if(friendShip){
        wing->ship=friendShip->id;wing->health=friendShip->health;wing->model=friendShip->design;
        friendShip->assignment=wing->id;friendShip->duty=VoyageType::Escort;
    }else{
        wing->ally=ally->id;wing->model=ally->craft;
    }
    b.record(Cause::Fleet,s.player,wing->id,1,Scope::Private,id);n.ok();return wing;
}
inline void unlinkGuard(State& s,Wing& wing){
    if(auto* guarded=s.navy.ships.get(wing.guard)){
        if(auto* run=s.exchange.routes.get(guarded->assignment))if(run->escort==wing.id)run->escort=None;
    }
    wing.guard=None;
}
inline void disband(State& s,Book& b,Wing& wing,bool dead=false){
    if(!wing.active)return;
    wing.active=0;unlinkGuard(s,wing);
    if(auto* hull=s.navy.ships.get(wing.ship))if(hull->assignment==wing.id){
        hull->health=limit(wing.health,0,100);
        if(dead || hull->health<=0)lost(s,b,*hull);
        else releaseAssignment(s,*hull);
    }
    if(dead && wing.ally!=None)if(auto* e=s.faction(wing.ally))improve(s,*e,-3);
    b.record(dead?Cause::Loss:Cause::Return,s.player,wing.id,wing.health,Scope::Private);
}
inline bool instruct(State& s,Wing& wing,Formation next,Ship* target,Nav& n){
    if(!wing.active)return false;
    Run* route=nullptr;
    if(next==Formation::Protect){
        if(!target || !target->alive || target->owner!=s.player || wing.ship==target->id || target->sold){n.missing();return false;}
        if(target->duty==VoyageType::Trade){
            route=s.exchange.routes.get(target->assignment);
            if(!route || !route->alive() || (route->escort!=None && route->escort!=wing.id)){n.busy();return false;}
        }else if(target->id!=s.navy.active && target->duty!=VoyageType::Escort){n.failed();return false;}
        for(auto& w:s.navy.formation)if(w.active && w.ship==target->id && w.formation==Formation::Protect && w.guard==wing.ship){
            n.failed();return false;
        }
    }
    unlinkGuard(s,wing);
    if(next==Formation::Protect){wing.guard=target->id;if(route)route->escort=wing.id;}
    wing.formation=next;wing.hold=position(avatar());n.ok();return true;
}
inline bool validateGuard(State& s,Wing& wing){
    if(wing.formation!=Formation::Protect || wing.guard==None)return true;
    auto* target=s.navy.ships.get(wing.guard);
    auto* route=target?s.exchange.routes.get(target->assignment):nullptr;
    if(target && target->alive && target->owner==s.player){
        if(target->id==s.navy.active || target->duty==VoyageType::Escort)return true;
        if(route && route->alive() && route->ship==target->id && route->escort==wing.id){
            if(auto* escort=s.navy.ships.get(wing.ship))escort->at=target->at;
            return target->at==s.system;
        }
    }
    unlinkGuard(s,wing);wing.formation=Formation::Follow;return true;
}
inline V spread(State& s,V at,int number,int distance){
    V up=s.context==0?at.unit():V{0,0,1};
    V forward=creature::tangent(up,{1,.2f,0});
    float angle=(number%8)*creature::Pi*.25f;
    return flightPoint(s,at+creature::turn(forward,up,angle)*(distance*(s.context==1?2.45f:1.f)+float(number/8)*4.f));
}
struct LocalUnit {
    Id key=None,nation=None;
    cGameDataUFOPtr actor;
    bool borrowed=false;
    cCombatantPtr priorTarget;
    Math::Vector3 originalRoute{};
    void drop(){
        if(actor && live::alive(actor.get()) && inSpace()){
            if(!borrowed)unlinkVessel(actor.get());
            else{
                actor->mDestination=originalRoute;
                auto* prior=priorTarget?priorTarget->ToGameData():nullptr;
                actor->SetTarget(prior && !prior->mbIsDestroyed?priorTarget.get():nullptr);
            }
        }
        actor=nullptr;priorTarget=nullptr;borrowed=false;key=nation=None;
    }
    bool matches(Vessel* obj,Id side,Key model)const{
        return obj && live::alive(obj) && obj!=avatar() && obj->mPoliticalID==side &&
           !missionOwned(obj) && (crgame::key(obj->GetModelKey())==model || crgame::key(obj->mDesiredModelKey)==model);
    }
    bool bind(State& s,Id unique,Id& saved,Empire* owner,Key model,V spot,int health,Simulator::UfoType type,bool allowAlly){
        if(!owner || !native(owner) || !workshop::available(model) || health<1 || !spot.pos())return false;
        if(actor && unique==key && matches(actor.get(),owner->native,model))return true;
        drop();
        if(!allowAlly && saved && saved!=None){
            auto* prior=nations::find<Vessel>(saved);
            if(matches(prior,owner->native,model) && prior->mUFOType==int(type) &&
               nations::contains(Space::Get()->mNPC_UFOs,prior))actor=prior;
        }
        if(!actor && allowAlly && Simulator::cSimulatorPlayerUFO::Get()){
            auto& posse=Simulator::cSimulatorPlayerUFO::Get()->mPosseUFOList;
            for(auto& ship:Space::Get()->mNPC_UFOs){
                if(!matches(ship.get(),owner->native,model) || ship->mHealthPoints<=0)continue;
                for(uint32_t id:posse)if(id==ship->mID || id==ship->mPoliticalID){actor=ship;borrowed=true;priorTarget=ship->mpTarget;originalRoute=ship->mDestination;break;}
                if(actor)break;
            }
        }
        if(!actor){
            actor=Simulator::SpawnUFO(type,owner->native,workshop::resource(model));
            if(!actor || actor.get()==avatar() || !actor->mMaxHealthPoints){drop();return false;}
            actor->SetPosition(crgame::vectorOf(spot));actor->mDestination=actor->mNextPosition=actor->mPosition;
            actor->mDesiredModelKey=workshop::resource(model);actor->mbDesiredVisible=true;
            actor->SetHealthPoints(high(.1f,actor->mMaxHealthPoints*health*.01f));
            if(!nations::contains(Space::Get()->mNPC_UFOs,actor.get()))Space::Get()->mNPC_UFOs.push_back(actor);
        }
        key=unique;nation=owner->id;saved=actor->mID;
        return true;
    }
    int hull(int prior){
        if(!actor)return prior;
        if(actor->mHealthPoints<=0)return 0;
        if(!live::alive(actor.get()) || actor->mMaxHealthPoints<=0)return prior;
        return limit(percent(actor->mHealthPoints,actor->mMaxHealthPoints),1,100);
    }
    void route(V dst){
        if(!actor || !live::alive(actor.get()) || !dst.pos())return;
        actor->mDestination=crgame::vectorOf(dst);actor->mbAtDestination=false;
    }
};
struct Flotilla {
    LocalUnit wing[12]{},force[24]{};
    Id star=None,planet=None;
    int context=-1,delay=0;
    void record(State& s,Book& b){
        for(int i=0;i<12;++i){
            auto& obj=wing[i];auto* item=s.navy.formation.get(obj.key);
            if(!obj.actor || !item || !item->active)continue;
            item->health=obj.hull(item->health);
            if(auto* ship=s.navy.ships.get(item->ship))ship->health=item->health;
            if(!item->health)disband(s,b,*item,true);
        }
        for(auto& unit:force)if(unit.actor)for(auto& f:s.navy.fleets)if(f.active){
            for(int i=0;i<f.size;++i)if(f.identity[i]==unit.key && f.health[i]>0)f.health[i]=unit.hull(f.health[i]);
        }
    }
    void clear(State& s){
        for(auto& unit:wing){
            if(auto* w=s.navy.formation.get(unit.key)){w->health=unit.hull(w->health);w->noun=None;w->nativeEscort=0;}
            unit.drop();
        }
        for(auto& unit:force)if(unit.key!=None){
            for(auto& f:s.navy.fleets)for(int i=0;i<f.size;++i)if(f.identity[i]==unit.key){
                if(f.health[i]>0)f.health[i]=unit.hull(f.health[i]);f.units[i]=None;
            }
            unit.drop();
        }
        star=planet=None;context=-1;delay=0;
    }
    void follow(State& s,Book& b,HelmView& pilot,Nav& n){
        auto* company=s.birthplace();V here=position(avatar());
        for(int i=0;i<s.navy.formation.size;++i){
            auto& w=s.navy.formation[i];auto& u=wing[i];
            if(!w.active || !w.health || !validateGuard(s,w)){
                if(!w.health && w.active)disband(s,b,w,true);
                w.noun=None;u.drop();continue;
            }
            auto* e=w.ship==None?s.faction(w.ally):company;
            if(!e || (w.ally!=None && !s.ally(e->id,commandSide(s)))){disband(s,b,w);u.drop();w.noun=None;continue;}
            if(auto* own=s.navy.ships.get(w.ship)){
                if(!own->alive || own->assignment!=w.id){disband(s,b,w);u.drop();w.noun=None;continue;}
                own->at=s.system;
            }
            V center=here;
            if(w.formation==Formation::Protect){
                for(auto& other:wing)if(other.actor && live::alive(other.actor.get()))
                    if(auto* c=s.navy.formation.get(other.key))if(c->ship==w.guard)center=position(other.actor.get());
            }
            V target=spread(s,center,i+2,w.formation==Formation::Back?25:w.formation==Formation::Protect?5:10);
            if(w.formation==Formation::Hold && w.hold.pos())target=flightPoint(s,w.hold);
            if(!u.bind(s,w.id,w.noun,e,w.model,target,w.health,Simulator::UfoType::SecurityDrone,w.ally!=None))continue;
            w.nativeEscort=u.borrowed;
            auto* hostile=pilot.target(s);
            if(w.formation==Formation::Focus && hostile && isHostile(s,hostile)){
                u.actor->SetTarget(hostile);u.route(spread(s,position(hostile),i,9));
            }else{
                if(w.formation==Formation::Focus || w.formation==Formation::Back || w.formation==Formation::Hold)u.actor->SetTarget(nullptr);
                u.route(target);
            }
        }
    }
    void engage(State& s){
        bool needed[24]{};
        // Retire old projections before allocating newly arrived waves.
        for(auto& unit:force)if(unit.key!=None){
            bool keep=false;
            for(auto& f:s.navy.fleets)for(int i=0;i<f.size;++i)if(f.identity[i]==unit.key){
                keep=f.health[i]>0 && deployed(s,f) && unit.nation==f.owner;
                if(!keep)f.units[i]=None;
            }
            if(!keep)unit.drop();
        }
        for(auto& f:s.navy.fleets){
            if(!deployed(s,f))continue;
            auto* e=s.faction(f.owner);if(!e || !e->known)continue;
            bool attacker=f.task==Order::Invasion;
            int side=friendly(s,e->id)?0:4;
            V spot=position(avatar());
            if(s.context==1){
                auto* w=s.worlds.get(f.to);
                for(auto& planetObj:Simulator::GetData<Simulator::cPlanet>())if(planetObj && planetObj->mpPlanetRecord && w &&
                    planetObj->mpPlanetRecord->mKey.internalValue==w->key){spot=crgame::v(planetObj->mPosition);break;}
            }
            for(int i=0;i<f.size;++i){
                if(!f.health[i])continue;
                int slot=-1;
                for(int k=0;k<24;k++){
                    if(force[k].key==f.identity[i]){slot=k;break;}
                    if(!needed[k] && force[k].key==None && slot==-1)slot=k;
                }
                if(slot<0)continue;
                auto& unit=force[slot];V at=spread(s,spot,i+side,attacker?30:19);
                if(!unit.bind(s,f.identity[i],f.units[i],e,e->craft,at,f.health[i],
                       attacker?Simulator::UfoType::Raider:Simulator::UfoType::Defender,false))continue;
                needed[slot]=true;
                if(attacker && s.atWar(e->id,commandSide(s)) && isHostile(s,unit.actor.get()))unit.actor->SetTarget(avatar());
                else{
                    Vessel* victim=nullptr;float closest=Limits::at(s.context).lock;
                    for(auto& rival:force)if(rival.actor && rival.nation!=e->id && s.atWar(e->id,rival.nation) && live::alive(rival.actor.get())){
                        float d=dist(position(rival.actor.get()),position(unit.actor.get()));
                        if(d<closest){closest=d;victim=rival.actor.get();}
                    }
                    unit.actor->SetTarget(victim);
                }
                if(!unit.actor->mpTarget)unit.route(at);
            }
        }
    }
    void update(State& s,Book& b,Nav& n,HelmView& pilot,int dt){
        if(!stable())return;
        if(star!=s.system || planet!=s.planet || context!=s.context){record(s,b);clear(s);star=s.system;planet=s.planet;context=s.context;}
        delay=remaining(delay,dt);
        if(delay || !in(s.context,0,1) || !avatar())return;
        delay=260;record(s,b);follow(s,b,pilot,n);engage(s);
    }
};
}
