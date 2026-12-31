#pragma once
#include "Voyage.h"
namespace galaxy {
inline const wchar_t* hullName(Hull k,Nav& n){
    const wchar_t* ru[]={L"Челнок",L"Исследователь",L"Грузовой",L"Истребитель",L"Носитель"};
    const wchar_t* en[]={L"Shuttle",L"Explorer",L"Freighter",L"Fighter",L"Carrier"};
    return n.en?en[int(k)]:ru[int(k)];
}
inline const wchar_t* partName(Part k,Nav& n){
    const wchar_t* ru[]={L"Трюм",L"Луч",L"Ракета",L"Щит",L"Двигатель",L"Лаборатория",L"Ангар"};
    const wchar_t* en[]={L"Hold",L"Beam",L"Missile",L"Shield",L"Engine",L"Lab",L"Hangar"};
    return n.en?en[int(k)]:ru[int(k)];
}
inline const wchar_t* assignmentName(VoyageType k,Nav& n){
    const wchar_t* ru[]={L"В порту",L"Рейс",L"Разведка",L"Вольный наём",L"Отзыв",L"Прикрытие",L"Резерв",L"Налёт"};
    const wchar_t* en[]={L"Docked",L"Freight",L"Survey",L"Freelance",L"Recall",L"Escort",L"Reserve",L"Raid"};
    return n.en?en[int(k)]:ru[int(k)];
}
inline bool inPort(State& s,Id system){
    if(system==None)return false;
    auto* post=s.navy.post(system);
    if(post && post->yard && (post->owner==s.player || s.rules(post->owner) || s.ally(post->owner,s.origin)))return true;
    for(auto& w:s.worlds)if(w.known && w.usable() && w.star==system && (w.id==s.home ||
        ((w.colony.use==Service::Yard || w.nativeCities>0 || w.colony.settlements>0) && w.owner!=None &&
        (s.rules(w.owner) || s.allows(w.owner,s.me()->serves)))))return true;
    auto* base=s.navy.carrier();return base && base->at==system && base->level(Part::Hangar)>0;
}
inline Id nearestPort(State& s,Id from){
    Id port=None;float dist=1.e10f;
    if(inPort(s,from))return from;
    for(auto& w:s.worlds)if(w.known && w.usable() && (w.id==s.home || s.rules(w.owner) || w.colony.use==Service::Yard)){
        float d=distance(s,from,w.star);
        if(d<dist && inPort(s,w.star)){port=w.star;dist=d;}
    }
    for(auto& t:s.navy.stations)if(t.alive && t.yard && t.owner==s.player){
        float d=distance(s,from,t.system);if(d<dist){dist=d;port=t.system;}
    }
    return port==None?s.navy.homePort:port;
}
inline bool lockedShip(State& s){
    auto& a=s.navy;
    return s.journey.visit.landed() || s.journey.scenario!=None || a.inside!=None || a.loss.pending ||
        a.prize.playing || (a.prize.offer && !a.prize.handled) || !stable();
}
inline bool refit(State& s){
    return !lockedShip(s) && s.context!=2 && s.system!=None && inPort(s,s.system);
}
inline Key shipDesign(State& s,Book& b){
    auto chosen=availableDesign(b,Type::Ship);
    if(chosen.ok())return chosen;
    auto* active=s.navy.flying();if(active && workshop::available(active->design))return active->design;
    if(auto* c=s.me())if(workshop::available(c->craft))return c->craft;
    if(workshop::available(s.navy.firstDesign))return s.navy.firstDesign;
    if(avatar() && workshop::available(crgame::key(avatar()->GetModelKey())))return crgame::key(avatar()->GetModelKey());
    return legacyModel(s,kVehicleUFO);
}
inline void defaults(Ship& v,State& s,Key design,Hull hull,int health=100){
    v.hull=hull;v.owner=s.player;v.at=s.system;v.port=s.system;v.design=design;v.value=price(hull);v.health=limit(health,1,100);
    v.installed[int(Part::Ray)]=1;
    v.installed[int(Part::Barrier)]=1;
    v.installed[int(hull==Hull::Merchant?Part::Cargo:Part::Drive)]=1;
    if(hull==Hull::Fighter)v.installed[int(Part::Rocket)]=1;
    if(hull==Hull::Carrier){v.installed[int(Part::Hangar)]=1;v.installed[int(Part::Lab)]=1;}
    if(hull==Hull::Explorer)v.installed[int(Part::Lab)]=1;
    v.shield=v.shields();v.energy=v.maxEnergy();
}
inline int marketValue(Ship& ship){
    if(ship.loan || !ship.alive || ship.sold)return 0;
    int price=ship.value;
    for(int i=0;i<Modules;++i)price+=ship.installed[i]*tierCost(Part(i))/3;
    return price*ship.health/170;
}
inline int repairCost(Ship& v){
    return low(50000,(100-v.health)*high(3,v.value/260)+v.damaged*18);
}
inline int premium(Ship& v){return high(150,int(v.value*.11f));}
inline int payout(Ship& v){return v.insured && v.policy!=None?int(v.value*.65f):0;}
inline int boardingStrength(State& s){
    auto& j=s.journey;auto* v=s.navy.flying();
    return limit(2+j.members()+int(j.talent(Talent::Combat))*2+int(j.help(Role::Guard))*2+
        int(j.wears(Gear::Armor))+int(j.known&1)+(v?v->level(Part::Hangar):0)+int(j.blueprints&1),1,20);
}
inline void setModuleMask(State& s){
    auto* v=s.navy.flying();s.navy.weapons=0;
    if(v)for(int i=0;i<Modules;++i)if(v->installed[i])s.navy.weapons|=1<<i;
}
inline void releaseAssignment(State& s,Ship& v){
    if(auto* trade=s.exchange.routes.get(v.assignment))if(trade->alive() && trade->ship==v.id)release(s,*trade);
    if(auto* c=s.crew.get(v.captain))if(c->ship==v.id && c->assignment==v.assignment){
        c->ship=c->assignment=None;c->pilot=0;
        if(c->alive)c->star=v.at;
    }
    v.assignment=v.captain=v.destination=None;
    v.duty=VoyageType::Free;v.due=0;v.stops=0;
}
inline void lost(State& s,Book& b,Ship& v){
    if(!v.alive || v.sold || v.reported)return;
    auto& fleet=s.navy;bool main=fleet.active==v.id;
    auto key=s.next();int units=v.hold.used();int value=payout(v);
    Id rescue=nearestPort(s,v.at);
    Id cover=v.policy;
    releaseAssignment(s,v);
    for(auto& wing:fleet.formation)if(wing.ship==v.id || wing.guard==v.id){
        if(wing.ship==v.id)wing.active=0;
        wing.guard=None;wing.formation=Formation::Follow;
    }
    for(auto& other:fleet.ships)if(other.carrier==v.id && other.alive){
        other.carrier=None;other.at=rescue;other.duty=VoyageType::Free;
        other.health=high(1,other.health-25);other.port=rescue;
    }
    if(fleet.base==v.id){fleet.base=None;fleet.returnPort=rescue;}
    if(fleet.aboard==v.id)fleet.aboard=None;
    for(auto& p:s.journey.team)if(p.cabin==v.id)p.cabin=None;
    v.alive=0;v.health=0;v.reported=1;v.insured=0;v.policy=None;v.hold=Hold{};
    if(v.owner==s.player){
        ++fleet.losses;
        int sum=low(value,MaximumBalance-s.accounts.personal);
        bool paid=!sum || s.post(b,None,s.player,sum,Bill::Insurance,cover);
        if(main){
            fleet.active=None;fleet.previous=v.id;fleet.inside=fleet.guarded=None;
            fleet.loss=Loss{};
            auto& loss=fleet.loss;loss.event=key;loss.ship=v.id;loss.hull=Id(v.hull);loss.port=rescue;loss.policy=cover;
            loss.pending=1;loss.paid=paid;loss.amount=sum;loss.units=units;fleet.escapePod=1;
            s.me()->ship=None;
            if(fleet.prize.offer && !fleet.prize.handled){fleet.prize.offer=0;fleet.prize.playing=0;fleet.prize.handled=1;}
        }
        b.record(Cause::Loss,v.id,rescue,-units,Scope::Private,key);
    }else s.publish(b,Cause::Loss,v.owner,None,-units,key);
    setModuleMask(s);
}
inline bool equip(State& s,Book& b,Ship& v,Part part,bool install,Nav& n){
    auto& fleet=s.navy;
    if(!refit(s) || !v.alive || v.owner!=s.player || v.at!=s.system || (v.id!=fleet.active && !v.idle())){n.busy();return false;}
    int idx=int(part);auto& num=v.installed[idx];auto& stored=fleet.loose[idx];
    if(install){
        if(!v.accepts(part)){n.say(L"Проверь класс и доступное место",L"Check class and free slots");return false;}
        if(!stored && !s.post(b,s.player,None,tierCost(part),Bill::Ship)){n.funds();return false;}
        if(stored)--stored;
        ++num;
    }else{
        if(!num || stored>=300){n.failed();return false;}
        if((part==Part::Cargo && v.capacity()-22<v.hold.used()) ||
           (part==Part::Hangar && (fleet.occupied(v.id)>(num-1)*3 || (num==1 && fleet.aboard==v.id)))){
            n.say(L"Сначала освободи место",L"Empty the bay first");return false;
        }
        --num;++stored;
    }
    v.shield=low(v.shield,v.shields());
    if(!v.shields())v.defending=0;
    setModuleMask(s);
    b.record(Cause::Fleet,s.player,v.id,(install?1:-1)*(idx+1),Scope::Private);
    n.ok();return true;
}
inline bool buyShip(State& s,Book& b,Hull hull,Nav& n,Id& selected){
    if(!refit(s)){n.say(L"Для покупки нужна верфь",L"Dock at a shipyard first");return false;}
    if(price(hull)>s.accounts.personal){n.funds();return false;}
    auto design=shipDesign(s,b);if(!workshop::available(design)){n.say(L"Выбери проект корабля",L"Select a ship design");return false;}
    auto* v=s.navy.issue(s.next());if(!v){n.fit();return false;}
    defaults(*v,s,design,hull);
    if(!s.post(b,s.player,None,price(hull),Bill::Ship,v->id)){v->alive=0;v->sold=1;n.funds();return false;}
    v->cost=price(hull);selected=v->id;
    if(hull==Hull::Carrier && !s.navy.carrier())s.navy.base=v->id;
    b.record(Cause::Fleet,s.player,v->id,int(hull),Scope::Private);
    n.say(L"Корабль ожидает в ангаре",L"New ship in the hangar");return true;
}
inline bool availableHull(State& s,const Ship& v){
    if(v.id==s.navy.active || !v.idle() || v.owner!=s.player || v.at!=s.system || s.navy.occupied(v.id) ||
        v.id==s.navy.aboard || v.hold.used())return false;
    for(auto& w:s.navy.formation)if(w.active && w.ship==v.id)return false;
    return true;
}
inline void sell(State& s,Book& b,Ship& v,Helm& h,Nav& n,int command){
    if(!refit(s) || !availableHull(s,v) || !s.navy.flying()){
        n.say(L"Нужен пустой свободный корабль",L"Select an empty idle ship");return;
    }
    if(!h.ask(command,v.id,n))return;
    int sum=marketValue(v);
    if(sum && !s.post(b,None,s.player,sum,Bill::Ship,s.next())){n.failed();return;}
    v.alive=0;v.sold=1;v.insured=0;v.policy=None;v.health=0;
    if(v.id==s.navy.base)s.navy.base=None;
    b.record(Cause::Trade,s.player,v.id,sum,Scope::Private);n.ok();
}
inline int percent(float value,float max){
    return creature::finite(value) && creature::finite(max) && max>.01f?limit(int(value*100.f/max+.5f),0,100):100;
}
inline bool changeAppearance(State& s,Ship& v){
    if(!stable() || !avatar() || !workshop::available(v.design) || !s.me() || !v.alive)return false;
    auto model=workshop::resource(v.design);
    auto* a=avatar();auto* p=player();
    if(p)p->mSelectedUFOKey=model;
    if(auto* realm=crown())if(s.birthplace() && s.birthplace()->native==realm->GetEmpireID() && s.rules(s.origin))
        realm->mUFOKey=model;
    if(crgame::key(a->GetModelKey())!=v.design){a->SetModelKey(model);a->SetHasModelChanged(true);}
    a->mDesiredModelKey=model;s.me()->craft=v.design;return true;
}
inline bool dockCarrier(State& s,Ship& v,Ship& target){
    if(v.hull==Hull::Carrier || !target.alive || target.hull!=Hull::Carrier || !target.level(Part::Hangar) ||
       s.navy.occupied(target.id)>=target.level(Part::Hangar)*3 || target.at!=v.at || target.owner!=v.owner ||
       v.owner!=s.player || v.id==target.id || (!v.idle() && s.navy.active!=v.id))return false;
    v.carrier=target.id;v.duty=VoyageType::Reserve;v.captain=None;v.assignment=None;
    return true;
}
// Ship health is recorded in whole percent of its hull. Native destruction
// is final and is handled separately by Hangar before reconciling live hits.
inline int absorb(Ship& v,int hit){
    hit=limit(hit,0,100);
    if(v.evade>0)return 0;
    if(v.defending && v.shield>0){
        int blocked=low(v.shield,hit);v.shield-=blocked;hit-=blocked;
        if(!v.shield)v.defending=0;
    }
    if(hit){cap(v.health,-hit);v.damaged=low(99,v.damaged+hit/8);}
    return hit;
}
struct Hangar {
    Id nativeId=None,bound=None,oldSystem=None,current=None;
    int context=-1;
    float beforeHealth=-1,beforeEnergy=-1;
    bool attached=false;
    void detach(){nativeId=bound=oldSystem=None;attached=false;beforeHealth=beforeEnergy=-1;context=-1;}
    void writeLevels(Ship& v,Vessel* obj){
        if(!obj || obj->mbIsDestroyed || obj->mHealthPoints<=0)return;
        if(obj->mMaxHealthPoints>0)obj->SetHealthPoints(high(.1f,obj->mMaxHealthPoints*v.health*.01f));
        if(obj->mMaxEnergy>0)obj->mEnergy=obj->mMaxEnergy*v.energy/high(1.f,float(v.maxEnergy()));
        beforeHealth=obj->mHealthPoints;beforeEnergy=obj->mEnergy;
    }
    void attach(State& s,Ship& v){
        auto* obj=avatar();if(!obj || !v.alive)return;
        changeAppearance(s,v);writeLevels(v,obj);
        nativeId=obj->mID;bound=v.id;attached=true;oldSystem=s.system;context=s.context;
        v.at=s.system;v.captain=s.player;s.me()->ship=v.id;setModuleMask(s);
    }
    void enter(State& s,Book& b,Nav& n){
        auto& fleet=s.navy;detach();auto* obj=avatar();
        if(!obj || !s.me())return;
        if(!fleet.initialized){
            fleet.firstDesign=shipDesign(s,b);
            auto* start=fleet.issue(s.next());if(!start){n.fit();return;}
            defaults(*start,s,fleet.firstDesign,Hull::Explorer,percent(obj->mHealthPoints,obj->mMaxHealthPoints));
            start->energy=percent(obj->mEnergy,obj->mMaxEnergy)*start->maxEnergy()/100;
            auto* home=s.worlds.get(s.home);fleet.homePort=home?home->star:s.system;
            fleet.initialized=1;fleet.active=start->id;
        }
        if(auto* v=fleet.flying()){attach(s,*v);current=v->id;}
        if(fleet.loss.pending)n.focus(Flight,4);
    }
    void monitor(State& s,Book& b,Nav& n){
        auto& fleet=s.navy;auto* v=fleet.flying();auto* obj=avatar();
        if(!fleet.initialized && obj)enter(s,b,n);
        if(!v || !obj)return;
        bool same=attached && v->id==bound && obj->mID==nativeId;
        if(obj->mHealthPoints<=0 && same && obj->mMaxHealthPoints>0){
            lost(s,b,*v);detach();n.focus(Flight,4);
            n.say(L"Капсула покинула корабль",L"Escape pod launched");return;
        }
        if(!same || context!=s.context || oldSystem!=s.system){
            // Context transitions can rebuild the native ship. Never let a
            // fresh native health bar replace an existing damaged hull.
            attach(s,*v);return;
        }
        if(obj->mMaxHealthPoints>0 && beforeHealth>=0 && fabsf(obj->mHealthPoints-beforeHealth)>.0001f){
            float delta=(obj->mHealthPoints-beforeHealth)*100.f/obj->mMaxHealthPoints;
            if(delta<0){
                int hit=limit(int(-delta+.5f),1,100);
                if(absorb(*v,hit))fleet.lastBattle=b.second;
            }else cap(v->health,int(delta+.5f));
        }
        if(obj->mMaxEnergy>0 && beforeEnergy>=0 && fabsf(obj->mEnergy-beforeEnergy)>.0001f){
            float delta=(obj->mEnergy-beforeEnergy)*v->maxEnergy()/obj->mMaxEnergy;
            if(fabsf(delta)>.49f)cap(v->energy,int(delta+(delta<0?-.5f:.5f)),v->maxEnergy());
        }
        if(!v->health){
            lost(s,b,*v);detach();n.focus(Flight,4);return;
        }
        if(v->at!=s.system)v->at=s.system;
        if(fleet.active==fleet.base)for(auto& x:fleet.ships)if(x.alive && x.carrier==v->id)x.at=s.system;
        writeLevels(*v,obj);
    }
    void flush(State& s){
        auto* v=s.navy.flying();if(!v || !avatar() || v->id!=bound || avatar()->mID!=nativeId)return;
        if(avatar()->mHealthPoints==beforeHealth && avatar()->mEnergy==beforeEnergy)writeLevels(*v,avatar());
    }
    bool activate(State& s,Ship& target,Book& b,Nav& n,bool emergency=false,bool launch=false){
        auto& a=s.navy;auto* old=a.flying();
        if(!target.alive || !avatar() || target.owner!=s.player || target.sold || target.id==a.active ||
           !workshop::available(target.design) || (!emergency && lockedShip(s)) ||
           (!emergency && target.at!=s.system) || (!target.idle() && !(launch && old && target.carrier==old->id &&
           target.duty==VoyageType::Reserve))){n.busy();return false;}
        if(old && !launch && target.id!=a.aboard && !inPort(s,s.system)){
            n.say(L"Сначала доберись до верфи",L"Reach a shipyard first");return false;
        }
        if(!changeAppearance(s,target)){n.failed();return false;}
        if(old){
            old->at=s.system;old->captain=None;old->defending=0;old->evade=0;
            if(old->hull==Hull::Carrier && launch){
                a.base=a.aboard=old->id;a.returnPort=nearestPort(s,s.system);
                for(auto& c:s.journey.team)if(!c.onDuty)c.cabin=old->id;
            }else if(target.id==a.aboard){
                dockCarrier(s,*old,target);a.aboard=None;a.returnPort=None;
            }
        }
        if(target.hull==Hull::Carrier)a.base=target.id;
        target.carrier=None;target.duty=VoyageType::Free;target.at=s.system;
        for(auto& c:s.journey.team)if(c.onDuty || c.cabin==target.id)c.cabin=target.id;
        a.previous=a.active;a.active=current=target.id;
        attach(s,target);
        b.record(Cause::Fleet,s.player,target.id,1,Scope::Private,a.previous);
        n.say(L"Управление передано",L"Ship switched");return true;
    }
    void rescue(State& s,Book& b,Ship* reserve,bool pod,Nav& n){
        auto& a=s.navy;auto& claim=a.loss;
        if(!claim.pending || !avatar() || avatar()->mHealthPoints<=0 || !stable()){n.failed();return;}
        if(!claim.paid && claim.amount>0 && !s.used(claim.policy,Bill::Insurance))
            claim.paid=s.post(b,None,s.player,claim.amount,Bill::Insurance,claim.policy);
        if(pod){
            if(claim.arrived){n.busy();return;}
            auto design=shipDesign(s,b);
            if(!workshop::available(design)){n.say(L"Нужен доступный проект",L"Need an available design");return;}
            auto* boat=a.issue(s.next());
            if(!boat){
                // Refit the retired hull's storage slot, keeping a distinct
                // identity for the destroyed ship and its exhausted policy.
                boat=a.ships.get(claim.ship);
                if(!boat || boat->alive || a.occupied(boat->id)){n.fit();return;}
                *boat=Ship{};boat->id=s.next();
            }
            defaults(*boat,s,design,Hull::Shuttle,65);
            boat->loan=1;boat->value=0;boat->port=claim.port;reserve=boat;
        }else if(!reserve || !reserve->idle() || reserve->owner!=s.player ||
                 (reserve->at!=s.system && reserve->at!=claim.port)){
            n.say(L"Выбери резерв в порту спасения",L"Choose a reserve at the escape port");return;
        }
        if(!activate(s,*reserve,b,n,true)){
            if(pod){reserve->alive=0;reserve->sold=1;}return;
        }
        claim.pending=0;claim.arrived=1;a.escapePod=0;
        b.record(Cause::Return,s.player,reserve->id,claim.amount,Scope::Private,claim.event);
        n.focus(Flight,0);
    }
    void repair(State& s,Book& b,Ship& v,Nav& n){
        int cost=repairCost(v);if(s.journey.help(Role::Engineer))cost=cost*3/4;
        if(!refit(s) || v.at!=s.system || (!v.idle() && s.navy.active!=v.id) || !cost){n.failed();return;}
        if(!s.post(b,s.player,None,cost,Bill::Repair)){n.funds();return;}
        v.health=100;v.damaged=0;flush(s);n.ok();
    }
    void insure(State& s,Book& b,Ship& v,Nav& n){
        if(!refit(s) || v.at!=s.system || v.insured || v.loan || !v.alive || v.owner!=s.player ||
            (!v.idle() && v.id!=s.navy.active)){n.failed();return;}
        auto id=s.next();int cost=premium(v);
        if(!s.post(b,s.player,None,cost,Bill::Insurance,id)){n.funds();return;}
        // Policy number differs from the premium transaction key.
        v.policy=s.next();v.insured=1;v.premium=cost;v.insuredTo=s.player;n.ok();
    }
};
}
