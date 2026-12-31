#pragma once
#include "Routes.h"
namespace galaxy {
inline bool pirateWork(State& a,Run& r){
    if(!r.carrying() || r.owner==a.player || r.load==r.robbed || r.recall ||
       (r.phase!=Phase::Outbound && r.phase!=Phase::Diverting))return false;
    auto* start=a.worlds.get(r.from);auto* target=a.worlds.get(r.current);
    return start && start->known && target && target->known;
}
inline Ring* guild(State& a){
    auto* r=a.exchange.rings.get(a.exchange.group);return r && r->member?r:nullptr;
}
inline Ring* ringAt(State& a,Id star){
    for(auto& q:a.exchange.rings)if(auto* p=a.worlds.get(q.base))if(p->star==star)return &q;
    return nullptr;
}
inline void underworld(State& a,Book& b){
    auto& rings=a.exchange.rings;
    if(rings.full())return;
    for(auto& w:a.worlds)if(w.known && w.owned && !w.home && w.store.on && w.usable() && !ringAt(a,w.star)){
        auto* e=a.faction(w.owner);if(!e || e->grox)continue;
        auto* q=rings.add(a.next());if(!q)break;
        q->base=w.id;q->employer=e->id;q->standing=0;
        if(rings.full())break;
    }
}
inline void wanted(State& a,Book& b,World& src,Run& r,int units){
    auto* seller=a.faction(src.owner);
    if(auto* buyer=a.worlds.get(r.current))if(auto* e=a.faction(buyer->owner))if(e!=seller)improve(a,*e,-4);
    if(seller){cap(seller->wanted,10+units*2,10000);improve(a,*seller,-14);}
    if(auto* owner=a.crew.get(r.owner))owner->standing=limit(owner->standing-4,-100,100);
    a.publish(b,Cause::Pirate,a.player,src.id,units,r.load);
}
inline int risk(State& a,Run& r,Ship& active){
    auto* carrier=a.crew.get(r.captain);
    return limit(40+(carrier?carrier->armed*6:0)+(r.escort!=None?26:0)-active.level(Part::Ray)*9-
        active.level(Part::Rocket)*6-a.me()->skill*2,6,90);
}
inline bool rob(State& a,Book& b,Run& r,int n,bool attack,bool remote,Nav* notice=nullptr){
    if(!pirateWork(a,r) || n<=0)return false;
    auto* src=a.worlds.get(r.from);auto* dst=a.worlds.get(r.current);
    auto* carrier=a.navy.ships.get(r.ship);auto* me=a.navy.flying();
    if(!me || !carrier || !carrier->alive || !src || !dst || carrier==me || !me->room())return false;
    if(!remote && (a.context==2 || (src->star!=a.system && dst->star!=a.system)))return false;
    auto* ring=guild(a);
    Station* cache=nullptr;
    if(remote){
        if(!ring || !ring->member || ring->convoy!=r.id || ring->fleet==None)return false;
        auto* home=a.worlds.get(ring->base);if(!home)return false;
        cache=a.navy.post(home->star);if(!cache || cache->owner!=a.player || !cache->alive)return false;
    }
    int adverse=risk(a,r,*me);
    unsigned roll=mix(r.load,attack?0xb10c:0xc411u)%100;
    r.robbed=r.load;
    if(int(roll)<adverse+(attack?0:18)){
        if(attack){
            if(cache){cap(cache->guard,-1,20);if(ring)cap(ring->loss,1,100000000);}
            else cap(me->health,-low(me->health-1,12+adverse/6));
        }
        wanted(a,b,*src,r,0);
        if(notice)notice->say(L"Конвой ушёл. Получено предупреждение",L"Convoy escaped. Warning issued");
        return true;
    }
    int take=low(n,low(r.left,cache?10000-cache->stores.goods[r.good].quantity:me->room()));
    if(!attack)take=low(take,high(1,r.left/3));
    auto& cargo=cache?cache->stores.goods[r.good]:me->hold.goods[r.good];
    if(!take || !carrier->hold.goods[r.good].move(cargo,take))return false;
    r.left-=take;r.reason=Obstacle::Stolen;++r.raids;
    if(!r.left)r.phase=Phase::Seized;
    if(attack && int(roll)>94){
        cap(carrier->health,-45);
        if(!carrier->health){
            carrier->alive=0;carrier->hold=Hold{};r.left=0;r.phase=Phase::Seized;
            if(auto* c=a.crew.get(r.captain))fallen(a,*c,b);
        }
    }
    wanted(a,b,*src,r,take);
    auto* job=a.jobs.get(a.me()->job);
    if(job && job->kind==Job::Raid && job->shipment==r.load && job->result==Result::Taken &&
       finish(a,b,*job,Result::Done,a.player)){
        for(auto& q:a.exchange.rings)if(q.employer==job->sponsor){
            cap(q.contracts,1,100000000);q.standing=limit(q.standing+14,-100,100);break;
        }
    }
    if(ring)ring->standing=limit(ring->standing+4,-100,100);
    if(notice)notice->say(L"Часть груза перешла в твой трюм",L"Cargo moved to your hold");
    return true;
}
inline Contract* criminal(State& a,Book& b,Ring& q,Run* prey){
    auto* client=a.faction(q.employer);auto* base=a.worlds.get(q.base);
    if(!client || !base || !base->known || a.me()->duty!=Duty::Free || a.me()->job!=None || q.standing< -25)return nullptr;
    Contract* j=nullptr;
    if(prey && pirateWork(a,*prey)){
        auto* end=a.worlds.get(prey->current);
        if(end)j=issue(a,b,*client,*end,Job::Raid,1600,prey->load);
    }else{
        for(auto& w:a.worlds)if(w.known && w.usable() && w.owner!=None && w.owner!=q.employer && w.store.open){
            auto* ruler=a.faction(w.owner);if(!ruler || !ruler->embargo)continue;
            int banned=0;while(banned<Goods && !(ruler->embargo&(1<<banned)))++banned;
            if(banned==Goods)continue;
            j=issue(a,b,*client,w,Job::Smuggle,2800);
            if(j){j->good=banned;break;}
        }
    }
    if(!j || !accept(a,b,*j,*a.me()))return nullptr;
    return j;
}
inline bool sponsorBase(State& a,Book& b,Ring& q){
    auto* nest=a.worlds.get(q.base);
    if(!nest || !q.member || !a.docked(nest) || a.navy.post(nest->star) || a.navy.stations.full() ||
       !a.navy.flying() || !a.navy.flying()->design.ok() || a.accounts.personal<4200)return false;
    auto* stat=a.navy.stations.add(a.next());if(!stat)return false;
    if(!a.post(b,a.player,None,4200,Bill::Construction,stat->id)){a.navy.stations.undo(stat);return false;}
    stat->owner=a.player;stat->system=nest->star;stat->anchor=nest->id;
    stat->design=a.navy.flying()->design;stat->layout=4;stat->guard=4;
    stat->pos={32.f,48.f,17.f};q.fleet=stat->id;
    b.record(Cause::Structure,a.player,nest->id,-4200,Scope::Private);return true;
}
inline void raids(State& a,Book& b){
    for(auto& j:a.jobs)if(j.active() && j.kind==Job::Raid){
        bool exists=false;
        for(auto& run:a.exchange.routes)if(run.load==j.shipment && pirateWork(a,run)){exists=true;break;}
        if(!exists)finish(a,b,j,Result::Recalled);
    }
    for(auto& r:a.exchange.rings)if(r.convoy!=None && r.due<=b.turn){
        auto* run=a.exchange.routes.get(r.convoy);
        if(r.member && run && run->load==a.exchange.robbery)rob(a,b,*run,3,true,true);
        r.convoy=None;r.due=0;
    }
    for(auto& r:a.exchange.routes){
        if(!r.alive() || r.owner!=a.player || r.robbed==r.load || r.phase!=Phase::Outbound ||
           !r.carrying() || b.turn<r.depart+1 || b.turn>=r.due)continue;
        r.robbed=r.load;
        if(int(mix(r.load,r.ship)%100)>=r.risk/3)continue;
        auto* ship=a.navy.ships.get(r.ship);if(!ship || !ship->alive)continue;
        int taken=low(r.left,1+int(b.roll(3)));
        if(!ship->hold.goods[r.good].take(taken))continue;
        r.left-=taken;r.reason=Obstacle::Stolen;
        if(!r.left)r.phase=Phase::Seized;
        a.publish(b,Cause::Pirate,a.player,r.from,-taken,r.load);
    }
}
}
