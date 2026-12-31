#pragma once
#include "Assembly.h"
namespace galaxy {
inline const wchar_t* dangerName(int index,Nav& n){
    const wchar_t* ru[]={L"Блокада",L"Мор",L"Наступление"};
    const wchar_t* en[]={L"Blockade",L"Blight",L"Offensive"};
    return n.en?en[index]:ru[index];
}
inline void prepareAge(State& s,Book& b){
    auto& a=s.age;if(a.ready)return;
    for(int i=0;i<3;++i){auto& wave=a.waves[i];wave.type=Danger(i);wave.id=s.next();}
    a.ready=1;a.owner=s.origin;a.when=b.turn;
    if(auto* p=s.powers.get(s.origin))a.original=p->species;
}
inline bool threatened(State& s,Id star){
    for(auto& d:s.age.waves)if(d.ongoing){
        auto* p=s.worlds.get(d.world);if(p && p->star==star)return true;
    }
    return false;
}
inline bool mayStrike(State& s,World& w,Danger which){
    auto* p=s.faction(w.owner);auto* g=s.host(&w);
    if(!p || !g || p->grox || !w.known || w.protectedWorld() || g->protectedSite || g->lease!=None ||
       w.event.live() || threatened(s,w.star) || w.id==p->capital || w.id==s.home || !w.colony.settlements)return false;
    switch(which){
    case Danger::Blight:return w.habitat>0 && !w.wildlife;
    case Danger::Blockade:return w.store.on && w.store.open && !w.store.blockade;
    case Danger::Offensive:
        return s.grox!=None && s.front.detected && s.front.result==AccordType::Open && !w.habitat &&
            !treatyShield(s,s.grox,p->id) && !s.front.active;
    }
    return false;
}
inline bool outbreak(State& s,Book& b,Calamity& d,World& w){
    if(!d.allowed || d.ongoing || !mayStrike(s,w,d.type))return false;
    for(auto& old:s.age.waves)if(old.ongoing && !s.age.combined)return false;
    d.victim=w.owner;d.world=w.id;d.unit=d.order=d.offender=None;d.temporary=0;
    if(d.type==Danger::Offensive){
        auto* enemy=s.faction(s.grox);auto* target=s.faction(w.owner);
        if(!enemy || !target)return false;
        auto* fleet=idleFleet(s,b,*enemy,true);if(!fleet)return false;
        if(!canDispatch(s,*fleet,Order::Invasion,w,nullptr,false,true))return false;
        auto* pact=s.bond(enemy->id,w.owner,true);if(!pact)return false;
        d.prior=pact->status;
        if(!s.atWar(enemy->id,w.owner)){
            if(!agree(s,*enemy,*target,Treaty::War,Motive::Invasion,b))return false;
            d.temporary=1;
        }
        if(!dispatch(s,b,*fleet,Order::Invasion,w,nullptr,false)){
            if(d.temporary)agree(s,*enemy,*target,d.prior,Motive::Peaceful,b,true);
            d.temporary=0;return false;
        }
        d.offender=enemy->id;d.unit=fleet->id;d.order=fleet->orderId;
    }
    d.ongoing=1;d.contributed=0;d.challenge=0;d.risk=60;d.start=b.turn;d.end=b.turn+(d.type==Danger::Offensive?30:19);
    if(d.type==Danger::Blockade)w.store.blockade=1;
    s.publish(b,Cause::Threat,w.owner,w.id,int(d.type)+1,s.next());return true;
}
inline void resolveDanger(State& s,Book& b,Calamity& d,bool success,bool aborted=false){
    if(!d.ongoing)return;
    auto* w=s.worlds.get(d.world);
    if(w && d.type==Danger::Blockade)w->store.blockade=0;
    if(d.type==Danger::Offensive){
        auto* armed=s.navy.fleets.get(d.unit);
        if(armed && armed->orderId==d.order && armed->active && armed->victim==d.victim)standDown(s,b,*armed);
        auto* edge=s.bond(d.offender,d.victim);
        if(edge && d.temporary && edge->reason==Motive::Invasion && edge->status==Treaty::War && edge->signedAt==d.start){
            auto* prior=s.powers.get(d.offender);auto* other=s.powers.get(d.victim);
            if(prior && other && prior->alive && other->alive)agree(s,*prior,*other,d.prior,Motive::Peaceful,b,true);
        }
    }
    if(!aborted && w){
        if(success){
            cap(s.age.success,1,100000000);cap(w->colony.loyalty,3);
            if(d.contributed){s.xp(1,6);cap(s.age.savedLives,1,100000000);}
        }else if(w->owner==d.victim && !w->protectedWorld()){
            cap(w->colony.damage,12);cap(w->colony.loyalty,-8);
            if(d.type==Danger::Blight)for(auto& x:s.life.herds)if(x.world==w->id && !x.extinct && !x.intelligent)
                x.count=high(1,x.count*2/3);
        }
        s.publish(b,Cause::Resolution,d.victim,w->id,success?1:-1,s.next());
        cap(d.history,1,100000000);
    }
    d.again=b.turn+60;d.ongoing=0;d.temporary=0;d.unit=None;
}
inline void riskTurn(State& s,Book& b){
    auto& a=s.age;
    for(auto& d:a.waves){
        if(!d.ongoing){
            if(!d.allowed || b.turn<d.again || b.turn<a.when+(a.delay==0?0u:a.delay==1?30u:120u))continue;
            auto* chosen=s.worlds.cycle(d.world,1,[&](World& w){return mayStrike(s,w,d.type);});
            if(!chosen || !outbreak(s,b,d,*chosen))d.again=b.turn+6;
            continue;
        }
        auto* w=s.worlds.get(d.world);auto* boss=s.faction(d.victim);
        if(!d.allowed || !w || !boss || w->protectedWorld() || boss->id!=d.victim){
            resolveDanger(s,b,d,false,true);continue;
        }
        if(w->owner!=d.victim){resolveDanger(s,b,d,false);continue;}
        if(d.type==Danger::Offensive){
            auto* f=s.navy.fleets.get(d.unit);
            if(!f || !f->active || f->orderId!=d.order || !s.atWar(d.offender,d.victim) ||
               s.front.result!=AccordType::Open){resolveDanger(s,b,d,true);continue;}
        }
        int defense=1+low(3,w->colony.defenders/3);
        if(d.type==Danger::Blight)defense=1+int(w->colony.use==Service::Science)*3;
        if(b.turn%3==0 && boss->automatic && boss->treasury>=200 && s.post(b,boss->id,None,120,Bill::Relief)){
            defense+=5;cap(d.challenge,1,100000000);
        }
        if(a.house.defense && a.house.includes(d.victim))++defense;
        cap(d.risk,-defense);
        if(!d.risk || d.end<=b.turn)resolveDanger(s,b,d,d.risk==0);
    }
}
inline void reinforce(State& s,Book& b,Calamity& d,Nav& n){
    if(!d.ongoing || d.contributed){n.failed();return;}
    if(!s.post(b,s.player,None,950,Bill::Relief)){n.funds();return;}
    d.contributed=1;cap(d.risk,-29);n.ok();
    if(!d.risk)resolveDanger(s,b,d,true);
}
}
