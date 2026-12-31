#pragma once
#include "Pilot.h"
namespace galaxy {
inline bool sendPilot(State& s,Book& b,Ship* v,Officer* pilot,World* w,VoyageType order,Nav& n){
    if(!v || !pilot || !w || !w->usable() || !w->known || !v->idle() || pilot->star!=v->at || pilot->id==s.player ||
       v->owner!=s.player || v->id==s.navy.active || !pilot->hire || !pilot->alive || pilot->assignment!=None ||
       pilot->job!=None || pilot->ship!=None || pilot->pilot || (order!=VoyageType::Survey && order!=VoyageType::Roam) ||
       s.navy.occupied(v->id) || (v->id==s.navy.aboard && order!=VoyageType::Survey)){
        n.say(L"Нужны свободные судно и капитан",L"Need an idle ship and captain");return false;
    }
    Id ticket=s.next();int time=travelTime(s,v->at,w->star);int cost=100+time*8;
    if(!s.post(b,s.player,pilot->id,cost,Bill::Career,ticket)){n.funds();return false;}
    v->duty=order;v->captain=pilot->id;v->assignment=ticket;v->destination=w->id;v->port=v->at;
    v->due=b.turn+time;v->stops=0;v->lastOrder=ticket;
    pilot->assignment=ticket;pilot->ship=v->id;pilot->pilot=1;
    b.record(Cause::Fleet,pilot->id,w->id,int(order),Scope::Private,ticket);n.ok();return true;
}
inline bool recallPilot(State& s,Book& b,Ship& v){
    if(!v.alive || v.owner!=s.player || v.id==s.navy.active)return false;
    if(v.duty==VoyageType::Trade){
        if(auto* r=s.exchange.routes.get(v.assignment))if(r->ship==v.id && r->alive()){recall(s,*r,b);return true;}
        return false;
    }
    if(v.duty!=VoyageType::Roam && v.duty!=VoyageType::Survey)return false;
    v.duty=VoyageType::Return;v.destination=None;v.due=b.turn+travelTime(s,v.at,v.port);return true;
}
inline void pilotRound(State& s,Book& b,Ship& v){
    if(!v.alive || v.owner!=s.player || v.id==s.navy.active ||
       (v.duty!=VoyageType::Roam && v.duty!=VoyageType::Survey && v.duty!=VoyageType::Return))return;
    auto* p=s.crew.get(v.captain);
    if(!p || !p->alive || p->ship!=v.id || p->assignment!=v.assignment){
        // The hull stays at the last confirmed berth if its captain is lost.
        if(!s.stars.get(v.at))v.at=nearestPort(s,v.port);
        releaseAssignment(s,v);return;
    }
    if(b.turn<v.due)return;
    if(v.duty==VoyageType::Return){
        auto* port=s.stars.get(v.port);
        v.at=p->star=port && port->known?port->id:nearestPort(s,v.at);
        b.record(Cause::Return,p->id,v.id,v.hold.used(),Scope::Private,v.assignment);
        releaseAssignment(s,v);return;
    }
    auto* w=s.worlds.get(v.destination);
    if(!w || w->lost || !w->usable() || !w->known){recallPilot(s,b,v);return;}
    v.at=p->star=w->star;
    if(s.atWar(p->serves,w->owner)){
        int hit=limit(int(b.roll(30))+9-p->skill-v.level(Part::Barrier)*4,0,42);
        cap(v.health,-hit);if(!v.health){lost(s,b,v);return;}
        recallPilot(s,b,v);return;
    }
    ++v.stops;
    if(v.duty==VoyageType::Survey){
        if(!s.journey.survey(w->id)){
            auto* r=s.journey.scans.add(s.next());
            if(r){
                r->world=w->id;r->seed=mix(w->key,0xadc315u);r->first=b.second;r->mapped=1;
                r->type=classification(*w,r->seed);
                s.xp(0,2);b.record(Cause::Discovery,p->id,w->id,int(r->type),Scope::Private,r->id);
            }
        }
        // A carrier called away on survey remains at the destination for
        // rendezvous. A normal surveyor returns to its dispatch port.
        if(v.id==s.navy.aboard)releaseAssignment(s,v);
        else recallPilot(s,b,v);
        return;
    }
    Id invoice=s.next();int fee=75+25*p->skill+v.level(Part::Cargo)*15;
    if(w->store.on && w->owner!=None && w->owner!=s.player && s.post(b,w->owner,s.player,fee,Bill::Career,invoice))
        b.record(Cause::Contract,p->id,w->id,fee,Scope::Private,invoice);
    if(v.stops>=5){recallPilot(s,b,v);return;}
    auto* next=s.worlds.cycle(w->id,1,[&](World& place){
        return place.known && place.star!=v.at && place.usable() && place.owner!=None && place.store.on && !s.atWar(p->serves,place.owner);
    });
    if(!next){recallPilot(s,b,v);return;}
    v.destination=next->id;v.due=b.turn+travelTime(s,v.at,next->star);
}
inline const wchar_t* fleetTask(Order job,Nav& n){
    switch(job){
    case Order::Guard:return n.t(L"Оборона",L"Defence");
    case Order::Patrol:return n.t(L"Патруль",L"Patrol");
    case Order::Escort:return n.t(L"Сопровождение",L"Escort");
    case Order::Invasion:return n.t(L"Вторжение",L"Invasion");
    default:return n.t(L"Стоянка",L"Idle");
    }
}
inline const wchar_t* fleetStatus(Engagement stage,Nav& n){
    const wchar_t* ru[]={L"На месте",L"В пути",L"Перехват",L"На планете",L"Отзыв",L"Завершено"};
    const wchar_t* en[]={L"At port",L"En route",L"Intercept",L"Surface",L"Recall",L"Finished"};
    return n.en?en[int(stage)]:ru[int(stage)];
}
inline void disengage(State& s,Armada& f){
    if(auto* run=s.exchange.routes.get(f.escort))if(run->escort==f.id)run->escort=None;
    if(auto* w=s.worlds.get(f.to))if(w->colony.escort==f.id)w->colony.escort=w->colony.requests=None;
    f.escort=f.recipient=f.victim=None;f.called=0;f.manual=0;
}
inline void retire(State& s,Book& b,Armada& f,bool erased=false){
    disengage(s,f);
    f.task=Order::Stay;f.stage=Engagement::Finished;f.active=0;f.due=0;
    f.recalled=1;
    if(erased || !f.living())s.publish(b,Cause::Loss,f.owner,f.to,f.size,f.orderId);
}
inline void standDown(State& s,Book& b,Armada& f){
    if(!f.active || f.stage==Engagement::Retreat)return;
    disengage(s,f);
    auto* e=s.faction(f.owner);auto* port=e?s.worlds.get(e->capital):nullptr;
    if(!port || !port->usable() || !f.living()){retire(s,b,f);return;}
    f.home=f.to=port->id;f.task=Order::Stay;f.recalled=1;
    f.stage=Engagement::Retreat;f.due=b.turn+travelTime(s,f.at,port->star);
    f.orderId=s.next();f.changed=b.turn;
}
inline Armada* commission(State& s,Book& b,Empire& e,bool personal){
    auto* home=s.worlds.get(e.capital);
    if(!home || home->owner!=e.id || !e.alive || !home->usable() || !workshop::available(e.craft))return nullptr;
    int count=0;for(auto& it:s.navy.fleets)if(it.owner==e.id && it.active)++count;
    if(count>=(personal?8:1))return nullptr;
    int size=personal?5:limit(2+e.armed/16+s.holding(e.id)/4,2,7);
    int cost=450*size;if(e.treasury<cost)return nullptr;
    auto& fleets=s.navy.fleets;
    Armada* f=nullptr;
    for(auto& slot:fleets)if(!slot.active){
        bool clean=true;
        for(auto id:slot.units)if(id && id!=None)clean=false;
        if(clean){f=&slot;break;}
    }
    Id key=s.next();
    if(!f)f=fleets.add(key);
    if(!f)return nullptr;
    *f=Armada{};f->id=key;
    if(!s.post(b,e.id,None,cost,Bill::Ship,key)){f->active=0;return nullptr;}
    f->owner=e.id;f->at=home->star;f->home=f->to=home->id;f->size=size;
    f->changed=b.turn;f->task=Order::Patrol;f->paid=cost;f->orderId=key;
    for(int i=0;i<size;++i){f->identity[i]=s.next();f->health[i]=100;f->units[i]=None;}
    if(personal)s.navy.selectedArmada=f->id;
    s.publish(b,Cause::Fleet,e.id,home->id,size,key);return f;
}
inline int supplyCost(State& s,Armada& f,World& w){return 40+travelTime(s,f.at,w.star)*4;}
inline bool canDispatch(State& s,Armada& f,Order task,World& w,Run* escort,bool manual,bool pendingWar=false){
    auto* e=s.faction(f.owner);auto* where=s.host(&w);
    if(!e || !where || !f.active || !f.living() || (manual && !s.rules(e->id)) || !w.known || !w.usable() ||
       f.stage==Engagement::Retreat || f.stage==Engagement::Travel || e->treasury<supplyCost(s,f,w) ||
       s.nextId>0xf0000000u-(pendingWar?7u:2u))return false;
    if(task==Order::Invasion){
        if(where->protectedSite || where->lease!=None || w.protectedWorld() || (!pendingWar && !s.atWar(e->id,w.owner)) ||
           !s.faction(w.owner) || w.owner==e->id)return false;
    }else if(task==Order::Guard && !s.ally(e->id,w.owner))return false;
    else if(task==Order::Escort && (!escort || !escort->alive() || escort->owner!=s.player ||
        (escort->escort!=None && escort->escort!=f.id)))return false;
    return true;
}
inline bool dispatch(State& s,Book& b,Armada& f,Order task,World& w,Run* escort,bool manual){
    if(!canDispatch(s,f,task,w,escort,manual))return false;
    auto* e=s.faction(f.owner);
    int turns=travelTime(s,f.at,w.star);int fee=supplyCost(s,f,w);
    Id receipt=s.next();
    if(!s.post(b,e->id,None,fee,Bill::Supply,receipt))return false;
    disengage(s,f);
    f.task=task;f.orderId=receipt;f.to=w.id;f.stage=Engagement::Travel;f.manual=manual;f.recalled=0;
    f.siege=f.arrival=f.resisted=0;f.victim=w.owner;f.due=b.turn+turns;f.changed=b.turn;
    if(task==Order::Escort){f.escort=escort->id;escort->escort=f.id;}
    if(task==Order::Guard && w.colony.escort==None)w.colony.escort=f.id;
    s.publish(b,Cause::Fleet,f.owner,w.id,int(task),receipt);return true;
}
inline void attrition(Armada& f,Book& b,int amount){
    if(!f.size || !amount)return;
    int start=int(b.roll(f.size));
    for(int k=0;k<f.size && amount>0;++k){
        int& hull=f.health[(start+k)%f.size];
        int hit=low(hull,amount);hull-=hit;amount-=hit;
    }
}
inline bool deployed(State& s,const Armada& f){
    auto* w=s.worlds.get(f.to);
    return f.active && f.at==s.system && in(s.context,0,1) && w && w->star==f.at &&
        (s.context!=0 || w->id==s.planet) &&
        (f.stage==Engagement::Space || f.stage==Engagement::Surface || f.stage==Engagement::Idle);
}
inline void operations(State& s,Book& b,Armada& f){
    if(!f.active)return;
    auto* empire=s.faction(f.owner);auto* goal=s.worlds.get(f.to);
    if(!empire || !f.living()){retire(s,b,f,true);return;}
    f.owner=empire->id;
    if(!goal || !goal->usable()){standDown(s,b,f);return;}
    if(f.stage==Engagement::Retreat){
        if(b.turn>=f.due){
            f.at=goal->star;f.stage=Engagement::Idle;f.due=0;f.task=Order::Stay;f.changed=b.turn;
            s.publish(b,Cause::Return,f.owner,goal->id,f.living(),f.orderId);
        }
        return;
    }
    if(f.task==Order::Escort){
        auto* run=s.exchange.routes.get(f.escort);
        if(!run || !run->alive() || run->escort!=f.id){standDown(s,b,f);return;}
        if(f.stage!=Engagement::Travel){
            f.at=run->at;
            auto* destination=s.worlds.get(run->current);
            if(destination)f.to=destination->id;
            return;
        }
    }
    if(f.task==Order::Invasion && (!s.atWar(f.owner,f.victim) || goal->owner!=f.victim || goal->protectedWorld())){
        standDown(s,b,f);return;
    }
    if(f.stage==Engagement::Travel){
        if(b.turn<f.due)return;
        f.at=goal->star;f.changed=b.turn;f.arrival=1;f.stage=Engagement::Space;
        if(f.task==Order::Invasion)f.garrison=high(16,goal->colony.defenders*28+goal->nativeCities*14);
    }
    if(f.stage==Engagement::Idle){
        if(!f.manual && !f.called && !f.recalled && !s.rules(f.owner) && empire->automatic && b.turn%9==0){
            auto* enemy=s.worlds.cycle(f.to,1,[&](World& p){return p.usable() && p.known && s.atWar(f.owner,p.owner) && !p.protectedWorld();});
            if(enemy && !empire->grox && empire->doctrine==Doctrine::Expand && enemy->owner!=s.grox)dispatch(s,b,f,Order::Invasion,*enemy,nullptr,false);
        }
        return;
    }
    if(f.task==Order::Guard || f.task==Order::Patrol || f.task==Order::Escort){
        if(f.task==Order::Guard){
            if(!s.ally(f.owner,goal->owner)){standDown(s,b,f);return;}
            if(goal->event.live())cap(goal->event.risk,-low(5,f.living()));
            if(f.called && !goal->event.live() && !goal->colony.damage){standDown(s,b,f);return;}
        }
        if(!deployed(s,f))for(auto& foe:s.navy.fleets)if(foe.active && foe.at==f.at &&
            foe.task==Order::Invasion && s.atWar(f.owner,foe.owner) && foe.living()){
            attrition(foe,b,3*f.living());attrition(f,b,2*foe.living());break;
        }
        if(f.task==Order::Patrol && b.turn>f.changed+6){
            Id dest=f.port==None?goal->id:f.port;f.port=goal->id==f.home?dest:goal->id;
            auto* end=s.worlds.get(goal->id==f.home?dest:f.home);
            if(end && end->usable() && end->star!=f.at){
                f.to=end->id;f.stage=Engagement::Travel;f.due=b.turn+travelTime(s,f.at,end->star);f.changed=b.turn;
            }
        }
        return;
    }
    if(f.task!=Order::Invasion)return;
    if(f.living()<=1 && f.garrison>0){standDown(s,b,f);return;}
    if(f.changed==b.turn)return;
    // A visible fleet takes hull damage from its actual objects. Distant
    // engagements are resolved only if there are no projected combatants.
    bool real=false;
    if(deployed(s,f))for(auto id:f.units)if(id && id!=None)real=true;
    if(!real)attrition(f,b,limit(f.garrison/4+int(b.roll(9)),2,42));
    if(!f.living()){retire(s,b,f,true);return;}
    if(f.stage==Engagement::Space){
        f.garrison=high(0,f.garrison-5*f.living());++f.resisted;
        if(f.garrison==0){
            f.stage=Engagement::Surface;f.changed=b.turn;f.garrison=20+goal->colony.settlements*26+goal->colony.defenders*7;
            s.publish(b,Cause::Struggle,f.owner,goal->id,1,s.next());
        }
        return;
    }
    if(f.stage==Engagement::Surface){
        ++f.siege;f.garrison=high(0,f.garrison-4*f.living());
        if(f.garrison)return;
        auto* star=s.host(goal);Id original=goal->owner;
        if(star && !star->protectedSite && s.atWar(f.owner,original) && switchOwner(s,*star,*empire)){
            cap(goal->colony.damage,22);s.publish(b,Cause::Conquest,f.owner,goal->id,f.living(),f.orderId,None,original);
        }
        standDown(s,b,f);
    }
}
}
