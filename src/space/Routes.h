#pragma once
#include "Prices.h"
namespace galaxy {
inline Company* formCompany(State& s,Book& b,Id who){
    auto* c=s.crew.get(who);
    if(!c || !c->alive || s.exchange.companies.full() || c->company!=None)return nullptr;
    auto* firm=s.exchange.companies.add(s.next());if(!firm)return nullptr;
    firm->owner=who;c->company=firm->id;b.record(Cause::Industry,who,firm->id,0,Scope::Private);return firm;
}
inline Company* personal(State& s){return s.me()?s.exchange.companies.get(s.me()->company):nullptr;}
inline bool stationRights(State& s,Company& co,Id place){
    auto* base=s.navy.stations.get(co.station);
    if(!base || !base->alive || !base->market || base->company!=co.id || base->owner!=co.owner || base->system!=place)return false;
    return true;
}
inline int travelTime(Atlas& a,Id from,Id to){return limit(2+int(low(80.f,distance(a,from,to)*.5f)),2,82);}
inline int transportFee(State& s,Company& company,World& src,World& dst){
    int rate=stationRights(s,company,src.star) || stationRights(s,company,dst.star)?2:4;
    return 32+rate*travelTime(s,src.star,dst.star);
}
inline bool bindCarrier(State& s,Run& run,Ship& vessel,Officer& c){
    if(c.assignment!=None || !c.alive || c.job!=None || c.id==s.player || !vessel.idle() || vessel.id==s.navy.active ||
       vessel.owner!=run.owner || vessel.hold.used()!=0 || c.pilot || (!c.hire && c.id!=run.owner))return false;
    run.ship=vessel.id;run.captain=c.id;run.at=vessel.at;
    c.assignment=run.id;c.ship=vessel.id;c.pilot=1;
    vessel.captain=c.id;vessel.assignment=run.id;vessel.duty=VoyageType::Trade;
    return true;
}
inline Run* freight(State& a,Company& company,World& src,World& dst,Ship& vessel,Officer& captain,int good,int size,Book& b){
    auto* owner=a.crew.get(company.owner);auto& runs=a.exchange.routes;
    if(!owner || !owner->alive || owner->company!=company.id || a.exchange.companies.get(company.id)!=&company ||
        !company.active || src.star==dst.star || !src.known || !dst.known || !in(good,0,Goods-1) ||
        !in(size,1,low(200,vessel.room())) || !accessible(a,src,owner->serves) || !accessible(a,dst,owner->serves) ||
        contraband(a,src,good) || contraband(a,dst,good,src.owner) || vessel.at!=captain.star)return nullptr;
    Run* slot=nullptr;
    for(auto& l:runs)if(!l.alive()){slot=&l;break;}
    if(!slot && runs.full())return nullptr;
    Run plan{};plan.id=a.next();plan.company=company.id;plan.owner=company.owner;
    plan.from=src.id;plan.to=plan.current=dst.id;
    plan.good=good;plan.size=size;plan.due=b.turn+1;
    if(!bindCarrier(a,plan,vessel,captain))return nullptr;
    if(!slot)slot=runs.add(plan.id);
    *slot=plan;
    if(plan.at!=src.star){slot->phase=Phase::Home;slot->due=b.turn+travelTime(a,plan.at,src.star);}
    b.record(Cause::Convoy,company.owner,src.id,0,Scope::Private,plan.id);return slot;
}
inline void release(State& s,Run& r){
    if(auto* ship=s.navy.ships.get(r.ship))if(ship->assignment==r.id){
        ship->duty=VoyageType::Free;ship->captain=ship->assignment=None;
    }
    if(auto* c=s.crew.get(r.captain))if(c->assignment==r.id){
        c->assignment=c->ship=None;c->pilot=0;
    }
    // Any undelivered units stay inside the ship's own hold.
    r.left=0;r.phase=Phase::Retired;r.escort=None;
}
inline void recall(State& a,Run& r,Book& b){
    if(!r.alive() || r.recall)return;
    r.recall=1;r.phase=Phase::Recall;
    auto* x=a.worlds.get(r.from);
    r.due=b.turn+unsigned(x?travelTime(a,r.at,x->star):2);
}
inline World* alternate(State& a,Run& r,Officer& c){
    auto* end=a.worlds.get(r.to);auto* src=a.worlds.get(r.from);
    if(!end || !src || !r.divert)return nullptr;
    World* best=nullptr;float closest=1.e7f;
    for(auto& w:a.worlds)if(w.known && w.id!=r.current && w.star!=src->star && w.owner!=None &&
       storage(w)-w.store.stock[r.good]>=r.left && accessible(a,w,c.serves) && !contraband(a,w,r.good,src->owner)){
        float d=distance(a,w.star,r.at);if(d<closest){best=&w;closest=d;}
    }
    return best;
}
inline void schedules(State& a,Run& r,Book& b){
    if(!r.alive() || r.due>b.turn)return;
    auto* c=a.crew.get(r.captain);auto* ship=a.navy.ships.get(r.ship);
    auto* co=a.exchange.companies.get(r.company);auto* boss=a.crew.get(r.owner);
    auto* start=a.worlds.get(r.from);auto* to=a.worlds.get(r.to);
    if(!c || !c->alive || c->assignment!=r.id || !ship || !ship->alive || ship->assignment!=r.id ||
       !boss || !boss->alive || !co || !co->active || co->owner!=r.owner || !start || !to){
        if(ship && !ship->alive)ship->hold=Hold{};
        release(a,r);return;
    }
    auto arriveAt=[&](Id where){ship->at=c->star=r.at=where;};
    auto wait=[&](Obstacle what){r.reason=what;r.phase=Phase::Blocked;r.due=b.turn+3;};
    if(r.phase==Phase::Recall){
        arriveAt(start->lost?a.system:start->star);
        release(a,r);b.record(Cause::Return,c->id,r.at,ship->hold.used(),Scope::Private,r.id);return;
    }
    if(r.phase==Phase::Home){
        arriveAt(start->star);
        if(r.carrying()){
            // A returned, paid-for load may ship again, but is never purchased twice.
            if(!accessible(a,*start,boss->serves)){wait(Obstacle::Closed);return;}
        }
        r.phase=Phase::Preparing;
    }
    if(r.phase==Phase::Preparing || r.phase==Phase::Blocked){
        if(!accessible(a,*start,boss->serves)){wait(Obstacle::Closed);return;}
        if(!accessible(a,*to,boss->serves)){wait(Obstacle::Sanctions);return;}
        if(contraband(a,*start,r.good) || contraband(a,*to,r.good,start->owner)){wait(Obstacle::Outlaw);return;}
        int cost=transportFee(a,*co,*start,*to);
        if(!r.carrying()){
            auto ticket=quote(a,b,*start,*ship,r.good,r.size,false,false,r.owner);
            if(!ticket.size){wait(start->store.stock[r.good]<=start->store.reserve[r.good]?Obstacle::Inventory:Obstacle::Credits);return;}
            if(*a.purse(r.owner)<ticket.total+cost){wait(Obstacle::Credits);return;}
            Id next=a.next();
            if(!exchange(a,b,*start,*ship,ticket,next)){wait(Obstacle::Inventory);return;}
            r.left=ticket.size;r.load=next;r.robbed=None;
            cap(r.cost,ticket.total,MaximumBalance);cap(co->expenses,ticket.total,MaximumBalance);
        }
        Id destination=c->id==r.owner?None:c->id;
        if(!a.post(b,r.owner,destination,cost,Bill::Supply)){wait(Obstacle::Credits);return;}
        cap(co->expenses,cost,MaximumBalance);cap(r.cost,cost,MaximumBalance);
        r.current=r.to;r.phase=Phase::Outbound;r.reason=Obstacle::Clear;r.depart=b.turn;
        r.due=b.turn+unsigned(travelTime(a,start->star,to->star));
        r.risk=limit(42-c->skill*3-ship->level(Part::Barrier)*8-(r.escort!=None?23:0),1,90);
        return;
    }
    if(r.phase!=Phase::Outbound && r.phase!=Phase::Diverting && r.phase!=Phase::Seized)return;
    auto* dst=a.worlds.get(r.current);
    if(dst)arriveAt(dst->star);
    int left=ship->hold.goods[r.good].quantity;
    if(r.left>left)r.left=left;
    if(!r.left){r.reason=Obstacle::Stolen;}
    else if(!dst || !accessible(a,*dst,boss->serves) || contraband(a,*dst,r.good,ship->hold.goods[r.good].empire)){
        r.reason=Obstacle::Closed;
    }else{
        auto sale=quote(a,b,*dst,*ship,r.good,r.left,true,false,r.owner);
        if(sale.size!=r.left)r.reason=Obstacle::Capacity;
        else if(r.delivered!=r.load && exchange(a,b,*dst,*ship,sale,a.next())){
            int quantity=r.left;r.left=0;r.delivered=r.load;
            cap(r.income,sale.total,MaximumBalance);cap(co->revenue,sale.total,MaximumBalance);
            cap(co->sold,quantity,100000000);cap(r.trips,1,100000000);cap(co->trips,1,100000000);
            r.reason=Obstacle::Clear;
            if(r.owner==a.player)a.publish(b,Cause::Convoy,a.player,dst->id,sale.total,r.load);
        }else r.reason=Obstacle::Credits;
    }
    if(r.carrying() && r.phase==Phase::Outbound && r.divert){
        if(auto* backup=alternate(a,r,*boss)){
            r.current=backup->id;r.phase=Phase::Diverting;r.due=b.turn+travelTime(a,r.at,backup->star);return;
        }
    }
    r.phase=Phase::Home;r.due=b.turn+travelTime(a,r.at,start->star);
}
inline void competitor(State& a,Book& b){
    if(a.exchange.companies.size>=4 || b.turn%9!=0 || a.navy.ships.size>=70)return;
    for(auto& c:a.crew)if(c.alive && c.id!=a.player && !c.hire && !c.pilot && c.job==None && c.assignment==None &&
        c.company==None && c.wealth>=1000){
        auto* from=a.worlds.cycle(None,1,[&](World& w){return w.star==c.star && w.known && accessible(a,w,c.serves);});
        if(!from)continue;
        int g=from->spice;
        auto* to=a.worlds.cycle(None,1,[&](World& w){return w.star!=from->star && w.known && accessible(a,w,c.serves) &&
            !contraband(a,w,g,from->owner) && localCost(w,g,w.store.stock[g]+1,false)>localCost(*from,g,from->store.stock[g],true);});
        if(!to || contraband(a,*from,g))continue;
        auto* co=formCompany(a,b,c.id);if(!co)return;
        auto* vessel=a.navy.ships.add(a.next());if(!vessel)return;
        vessel->design=c.craft;vessel->owner=c.id;vessel->hull=Hull::Merchant;vessel->at=c.star;
        vessel->value=price(vessel->hull);vessel->installed[int(Part::Cargo)]=1;
        if(!freight(a,*co,*from,*to,*vessel,c,g,10,b)){
            c.company=None;a.navy.ships.undo(vessel);a.exchange.companies.undo(co);
        }
        return;
    }
}
}
