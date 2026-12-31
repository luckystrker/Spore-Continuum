#pragma once
#include "Charter.h"
namespace galaxy {
inline bool groxLand(const Empire& e,const World& w){return e.grox?w.habitat==0:w.habitat>0;}
inline bool locked(Atlas& a,System& sys,Id by=None){
    if(sys.protectedSite || (sys.lease!=None && sys.lease!=by))return true;
    for(const auto& w:a.worlds)if(w.star==sys.id && (w.protectedBy!=None || w.home || w.barred))return true;
    return protectedStar(native(&sys));
}
inline bool freeSite(Atlas& a,World& w,Id owner=None,bool emergence=false){
    auto* sys=a.host(&w);
    if(w.protectedWorld() || w.owner!=None || w.wildlife || (!emergence && w.tech>1) ||
       !sys || locked(a,*sys,owner) || (sys->empire!=None && sys->empire!=owner))return false;
    auto* star=native(sys);auto* planet=native(a,&w);auto* e=a.faction(owner);
    if(!star || !planet || planet->IsDestroyed() || planet->mbHomeWorld ||
       (star->mEmpireID!=None && (!e || star->mEmpireID!=e->native)) ||
       (star->mFlags&Simulator::kStarFlagIsOwned && !e))return false;
    if(!emergence && occupied(planet))return false;
    if(star->mEmpireID==None)for(auto& it:star->GetPlanetRecords()){
        if(!it || it.get()==planet || it->IsDestroyed())continue;
        if(it->mbHomeWorld || it->GetTechLevel()>=Level::Tribe || !it->mCivData.empty() ||
           StarManager.mAdventureIDs.find(it->mKey)!=StarManager.mAdventureIDs.end())return false;
    }
    return true;
}
inline void installColony(Atlas& a,World& w,Empire& e,Book& b,bool capital,bool seed){
    auto* sys=a.host(&w);auto* raw=native(sys);auto* place=native(a,&w);
    if(!raw || !place)return;
    w.owner=e.id;w.owned=w.manualClaim=1;w.founder=e.id;
    auto& colony=w.colony;
    colony.living=1;colony.settlements=high(1,colony.settlements);
    colony.founded=b.turn;colony.loyalty=75;colony.facilities=high(colony.facilities,1);
    raw->mTechLevel=Level::Empire;
    if(!raw->mCitizenSpeciesKey.instanceID && e.species.ok())raw->mCitizenSpeciesKey=workshop::resource(e.species);
    if(seed && place->mCivData.empty() && place->mTribeData.empty())NativePlanet::FillPlanetDataForTechLevel(place,Level::Empire);
    place->mTechLevel=Level::Empire;
    if(capital){
        place->mbHomeWorld=true;
        e.capital=w.id;w.home=1;
        if(auto* r=native(&e)){
            r->mHomePlanet=place->mKey;r->mHomeStar=raw->mKey;
            StarManager.mEmpireHomeStarRecords[r->GetEmpireID()]=raw;
        }
    }
    w.inhabitants=e.species;w.tech=int(Level::Empire);
    sys->lease=None;
    a.publish(b,Cause::Colony,e.id,w.id,capital?2:1,w.id);
}
inline bool colonize(Atlas& a,Empire& e,World& w,Book& b,int cost){
    if(!stable() || !e.alive || !balance(cost) || e.treasury<cost || !groxLand(e,w) ||
       (e.grox && w.star!=e.origin) || !freeSite(a,w,e.id))return false;
    auto* host=a.host(&w);auto* sys=native(host);auto* empire=native(&e);auto* place=native(a,&w);
    if(!host || !sys || !empire || !place || a.planet==w.id)return false;
    if(sys->mEmpireID==None)empire->AddStarOwnership(sys);
    if(sys->mEmpireID!=e.native)return false;
    assign(a,*host,e.id,true);
    if(cost && !a.post(b,e.id,None,cost,Bill::Construction,w.id))return false;
    installColony(a,w,e,b,false,true);
    return true;
}
// Only an unclaimed, non-starter star is eligible. A native registry entry
// is created through the game's own factory, never by assigning a fabricated
// player ID. The original player's empire remains intact.
inline Empire* newPower(Atlas& a,World& w,Book& b,Id origin,Key species,Id payer,int cash,bool uplift=false){
    if(!stable() || a.powers.full() || !balance(cash) || !species.ok() || !workshop::available(species) ||
       (cash && (!a.purse(payer) || *a.purse(payer)<cash)) ||
       !freeSite(a,w,None,uplift) || a.planet==w.id || w.habitat==0)return nullptr;
    auto* host=a.host(&w);auto* sys=native(host);auto* p=native(a,&w);
    if(!sys || !p || sys->mEmpireID!=None || host->empire!=None || (sys->mFlags&Simulator::kStarFlagIsOwned))return nullptr;
    const auto oldSpecies=sys->mCitizenSpeciesKey;
    auto oldTech=sys->mTechLevel;
    sys->mCitizenSpeciesKey=workshop::resource(species);sys->mTechLevel=Level::Empire;
    cEmpirePtr realm=StarManager.GetEmpireForStar(sys);
    if(!realm || realm->GetEmpireID()==None || realm.get()==crown() ||
       a.power(realm->GetEmpireID()) || realm->GetEmpireID()==StarManager.GetGrobEmpireID()){
        sys->mCitizenSpeciesKey=oldSpecies;sys->mTechLevel=oldTech;return nullptr;
    }
    if(sys->mEmpireID==None)realm->AddStarOwnership(sys);
    if(sys->mEmpireID!=realm->GetEmpireID()){
        sys->mCitizenSpeciesKey=oldSpecies;sys->mTechLevel=oldTech;return nullptr;
    }
    auto* created=recognize(a,realm.get(),w.known!=0);
    if(!created)return nullptr;
    created->origin=origin;created->species=species;created->treasury=0;
    if(cash)a.post(b,payer,created->id,cash,Bill::Career,w.id);
    created->opinion=20;created->expand=0;
    assign(a,*host,created->id,true);
    installColony(a,w,*created,b,true,!uplift);
    if(auto* d=a.bond(origin,created->id,true)){
        d->reason=Motive::Secession;d->affinity=18;d->signedAt=b.turn;
    }
    return created;
}
inline bool foundRealm(Atlas& a,World& w,Book& b,Nav& n){
    auto* c=a.me();auto* root=a.powers.get(a.origin);
    if(!c || !root || c->duty!=Duty::Free || c->job!=None || !a.local(&w) || !w.known || !freeSite(a,w)){
        n.say(L"Нужна свободная система и капитан",L"Need a free system and captain");return false;
    }
    if(a.context!=int(Context::SolarSystem)){n.say(L"Поднимись на орбиту",L"Enter solar system view");return false;}
    if(a.accounts.personal<8000){n.funds();return false;}
    Key species=root->species;
    if(!species.ok())if(auto* home=a.worlds.get(a.home))species=home->inhabitants;
    auto* child=newPower(a,w,b,root->id,species,c->id,8000);
    if(!child){n.say(L"GA не приняла новую державу",L"GA declined the new realm");return false;}
    child->controlled=1;child->known=1;
    return changeRole(a,b,child,Duty::Ruler,n,true);
}
inline bool switchOwner(Atlas& a,System& s,Empire& next,bool allowSeat=false){
    auto* prior=a.faction(s.empire);
    auto* x=native(prior);auto* y=native(&next);auto* r=native(&s);
    if(!r || !x || !y || x==y || s.empire!=prior->id || r->mEmpireID!=prior->native ||
       s.protectedSite || protectedStar(r) || s.lease!=None)return false;
    if(!allowSeat && (r->mKey==x->mHomeStar || x->mStars.size()<2))return false;
    for(auto& w:a.worlds)if(w.star==s.id && (w.protectedBy!=None || w.id==a.home))return false;
    NativeRealm::CaptureSystem(r,next.native);
    if(r->mEmpireID!=next.native)return false;
    assign(a,s,next.id,true);
    if(auto* cap=a.worlds.get(prior->capital))if(cap->star==s.id){
        prior->capital=None;
        for(auto& w:a.worlds)if(w.owner==prior->id && !w.lost){prior->capital=w.id;break;}
    }
    return true;
}
inline bool agree(Atlas& a,Empire& p,Empire& q,Treaty status,Motive why,Book& b,bool final=false){
    if(p.id==q.id || !p.alive || !q.alive)return false;
    auto* d=a.bond(p.id,q.id,true);
    if(!d || d->status==status)return false;
    auto old=d->status;
    if(!final){
        if(status==Treaty::War && (d->safe() || d->pledge || d->expires>b.turn))return false;
        if(status==Treaty::Ally && (!d->open() || d->affinity<18 || p.grox || q.grox))return false;
        if(status==Treaty::Trade && (old==Treaty::War || d->affinity< -15))return false;
        if(status==Treaty::Ceasefire && old!=Treaty::War && old!=Treaty::Embargo)return false;
        if(status==Treaty::None && (old==Treaty::War || old==Treaty::Ceasefire))return false;
        if(status==Treaty::Embargo && old==Treaty::War)return false;
    }
    d->status=status;d->reason=why;d->signedAt=b.turn;d->sponsor=p.id;
    d->expires=status==Treaty::Ceasefire?b.turn+35:status==Treaty::Embargo?b.turn+60:0;
    if(status==Treaty::Ally || status==Treaty::Trade)d->affinity=limit(d->affinity+8,-100,100);
    if(status==Treaty::War){
        d->affinity=limit(d->affinity-32,-100,100);d->tension=85;
        p.nextWar=q.nextWar=b.turn+24;
    }else{
        d->tension=status==Treaty::Embargo?48:5;
        auto cancel=[&](Empire& x,Empire& target){
            auto* w=a.worlds.get(x.plan.to);
            if(x.plan.kind==Order::Invasion && w && w->owner==target.id)x.plan=Plan{};
        };
        cancel(p,q);cancel(q,p);
    }
    relation(native(&p),native(&q),status,old);
    a.publish(b,status==Treaty::War?Cause::Struggle:Cause::Accord,p.id,q.capital,int(status),a.next(),None,q.id);
    return true;
}
inline float borders(Atlas& a,Empire& e,Empire& q){
    float d=1.e7f;
    // Keep comparisons local to the tracked neighbourhood. Never ask the
    // game to generate worlds on the other side of the galaxy for a treaty.
    for(const auto& x:a.stars)if(x.empire==e.id)
        for(const auto& y:a.stars)if(y.empire==q.id)d=low(d,dist(x.pos,y.pos));
    return d;
}
inline void diplomacy(Atlas& a,Empire& e,Empire& q,Book& b){
    if(!e.alive || !q.alive || e.id==q.id || e.grox || q.grox)return;
    float d=borders(a,e,q);
    auto* p=a.bond(e.id,q.id,d<40.f || related(native(&e),native(&q),false) || related(native(&e),native(&q),true));
    if(!p)return;
    if(p->signedAt==0 && p->status==Treaty::None){
        if(related(native(&e),native(&q),false))p->status=Treaty::War;
        else if(related(native(&e),native(&q),true))p->status=Treaty::Ally;
        if(auto* x=native(&e))if(auto* y=native(&q))if(Simulator::cRelationshipManager::Get()){
            auto score=RelationshipManager.CalculateRelationship(x->GetEmpireID(),y->GetEmpireID(),true);
            if(range(score,-10000.f,10000.f))p->affinity=limit(int(score),-90,90);
        }
        p->signedAt=high(1u,b.turn);
    }
    if(p->safe() || a.rules(e.id) || !e.automatic)return;
    int difference=e.ideology==q.ideology?3:-1;
    int pressure=(d<18.f && e.doctrine==Doctrine::Expand?5:0)+(e.trait==1?1:0);
    bool backing=false;
    for(auto& t:a.pairs)if(t.status==Treaty::Ally && t.other(e.id)!=None && a.atWar(t.other(e.id),q.id)){backing=true;break;}
    p->affinity=limit(p->affinity+difference-pressure-(backing?7:0)+(p->status==Treaty::Trade?3:0),-100,100);
    cap(p->tension,pressure+(backing?6:-1));
    if(p->status==Treaty::War){
        if((e.armed<2 || e.treasury<200 || b.turn>p->signedAt+100) && b.turn>p->signedAt+8)
            agree(a,e,q,Treaty::Ceasefire,Motive::Victory,b);
        return;
    }
    if(d<40.f && !a.rules(q.id) && p->affinity>=35 && p->open())agree(a,e,q,Treaty::Ally,Motive::Trade,b);
    else if(d<40.f && p->affinity<=-40 && p->tension>=40 && b.turn>=e.nextWar && e.armed>2)
        agree(a,e,q,Treaty::War,backing?Motive::Backing:pressure?Motive::Border:Motive::Ideology,b);
}
inline Empire* secede(Atlas& a,World& w,Book& b,bool friendly){
    auto* before=a.faction(w.owner);auto* parent=native(before);auto* sys=a.host(&w);
    auto* star=native(sys);auto* planet=native(a,&w);
    if(!parent || !planet || !star || a.powers.full() || !stable() || w.id==a.home || w.home ||
       !w.owned || w.lost || sys->empire!=before->id || locked(a,*sys) ||
       a.holding(before->id)<2 || star->mKey==parent->mHomeStar || parent->mStars.size()<2)return nullptr;
    auto* species=parent->GetSpeciesProfile();
    if(!species)return nullptr;
    cEmpirePtr child=simulator_new<NativeRealm>();
    if(!child)return nullptr;
    Id key=StarManager.NextPoliticalID(true);
    if(key==None || StarManager.GetEmpire(key))return nullptr;
    child->mPoliticalID=int(key);child->mFlags=Simulator::kEmpireFlagNeedsEmpireLines;
    child->mCurrentGameMode=kGameSpace;child->mArchetype=parent->mArchetype;child->mTrait=parent->mTrait;
    child->mUFOKey=parent->mUFOKey;child->mCaptainKey=parent->mCaptainKey;
    child->mCultureSet.mModelTypeToKeyMap=parent->mCultureSet.mModelTypeToKeyMap;
    child->mEmpireName=planet->mName;child->mEmpireMoney=0;
    child->mHomeStar=star->mKey;child->mHomePlanet=planet->mKey;child->mTravelDistance=parent->mTravelDistance;
    child->SetSpeciesProfile(species);
    StarManager.GetEmpires()[key]=child;
    auto* born=recognize(a,child.get(),w.known!=0);
    int parts=a.holding(before->id);int share=before->treasury/parts;
    if(!born || !switchOwner(a,*sys,*born)){
        if(born)a.powers.undo(born);
        StarManager.GetEmpires().erase(key);return nullptr;
    }
    StarManager.mEmpireHomeStarRecords[key]=star;
    born->origin=before->id;born->treasury=0;born->capital=w.id;born->debt=before->debt/parts;
    before->debt-=born->debt;born->species=before->species;
    if(share)a.post(b,before->id,born->id,share,Bill::Inheritance,born->id);
    born->armed=before->armed/parts;before->armed-=born->armed;
    planet->mbHomeWorld=true;
    w.home=1;w.colony.independent=1;w.colony.autonomous=1;w.colony.loyalty=friendly?84:48;
    w.colony.petition=w.colony.unhappy=0;
    for(auto& c:a.crew)if(c.star==sys->id && !c.pilot && c.serves==before->id && c.id!=a.player)c.serves=born->id;
    for(auto& j:a.jobs)if(j.active() && j.sponsor==before->id){
        auto* p=a.worlds.get(j.at);if(p && p->owner==born->id && j.kind!=Job::War)j.sponsor=born->id;
    }
    if(auto* d=a.bond(born->id,before->id,true))d->affinity=friendly?22:-55;
    agree(a,*born,*before,friendly?Treaty::Trade:Treaty::War,Motive::Secession,b,true);
    a.publish(b,Cause::Separation,born->id,w.id,share,born->id,None,before->id);return born;
}
inline bool unite(Atlas& a,Empire& to,Empire& from,Book& b){
    auto* d=a.bond(to.id,from.id);
    auto* src=native(&from);auto* dst=native(&to);
    if(!stable() || !src || !dst || src==dst || from.id==a.origin || src==crown() || from.grox || to.grox ||
       !d || d->status!=Treaty::Ally || d->affinity<40 || a.war(from.id) ||
       to.treasury>MaximumBalance-from.treasury || to.debt>MaximumBalance-from.debt ||
       src->mStars.empty() || src->mStars.size()>size_t(MaxSystems))return false;
    Id transfer[MaxSystems]{};int total=0;Id seat=None;
    cEmpirePtr holdSrc=src,holdDst=dst;
    for(auto& raw:src->mStars){
        if(!raw || protectedStar(raw.get()) || raw->mEmpireID!=from.native)return false;
        auto* sys=chart(a,raw.get(),false,false);
        if(!sys || sys->empire!=from.id || sys->lease!=None)return false;
        for(auto& w:a.worlds)if(w.star==sys->id && w.protectedBy!=None)return false;
        if(raw->mKey==src->mHomeStar)seat=sys->id;
        else transfer[total++]=sys->id;
    }
    if(seat!=None)transfer[total++]=seat;
    int missing=0;
    for(auto& pair:a.pairs)if(pair.other(from.id)!=None && pair.other(from.id)!=to.id &&
        !a.bond(pair.other(from.id),to.id))++missing;
    if(missing+int(a.pairs.size)>MaxDiplomacy)return false;
    for(int i=0;i<total;++i){
        auto* sys=a.stars.get(transfer[i]);
        if(sys && switchOwner(a,*sys,to,true))continue;
        // Transfer the original seat last. It still exists if a preceding
        // change failed, so GA can receive the previous stars back.
        for(int j=i-1;j>=0;--j)if(auto* prev=a.stars.get(transfer[j]))
            if(!switchOwner(a,*prev,from,true))profile::mark("union-rollback-incomplete");
        return false;
    }
    const int pairs=a.pairs.size;
    for(int i=0;i<pairs;++i){
        auto& old=a.pairs[i];Id whom=old.other(from.id);if(whom==None)continue;
        if(whom!=to.id){
            auto* next=a.bond(to.id,whom,true);
            if(next && next->status==Treaty::None && old.status!=Treaty::None){
                next->status=old.status;next->reason=old.reason;next->expires=old.expires;next->affinity=old.affinity;
                next->signedAt=b.turn;next->sponsor=to.id;
                relation(dst,native(a.faction(whom)),next->status,Treaty::None);
            }
        }
        old.status=Treaty::None;old.expires=0;
    }
    to.debt+=from.debt;from.debt=0;
    if(from.treasury)a.post(b,from.id,to.id,from.treasury,Bill::Inheritance,a.next());
    cap(to.armed,from.armed,100000000);from.armed=0;
    cap(to.science,from.science,100000000);from.science=0;
    for(auto& c:a.crew)if(c.serves==from.id){c.serves=to.id;if(c.duty==Duty::Ruler)c.duty=Duty::Officer;}
    for(auto& j:a.jobs)if(j.active()){
        if(j.sponsor==from.id)j.sponsor=to.id;
        if(j.recipient==from.id)j.recipient=to.id;
    }
    from.successor=to.id;from.alive=0;from.authority=None;from.plan=Plan{};
    a.publish(b,Cause::Union,to.id,to.capital,total,from.id,None,from.id);return true;
}
inline World* potential(Atlas& a,Empire& e){
    int best=-1000000;World* winner=nullptr;
    auto* home=a.worlds.get(e.capital);
    if(!home || !e.expand || e.grox)return nullptr;
    for(auto& w:a.worlds){
        if(!w.usable() || w.owner!=None || w.protectedWorld() || w.wildlife || w.tech>=2 ||
           a.planet==w.id || !groxLand(e,w))continue;
        auto* group=a.host(&w);
        if(!group || (group->empire!=None && group->empire!=e.id) || group->protectedSite || group->lease!=None)continue;
        float range=distance(a,home->star,w.star);
        if(range>high(18.f,e.range*3.f))continue;
        int points=26*w.habitat+2*w.spice-int(range*2.f);
        if(points>best && freeSite(a,w,e.id)){best=points;winner=&w;}
    }
    return winner;
}
inline void cancel(Atlas& a,Empire& x){
    if(auto* sys=a.host(a.worlds.get(x.plan.to)))if(sys->lease==x.id)sys->lease=None;
    x.plan=Plan{};
}
inline bool queue(Atlas& a,Empire& e,World& w,Order kind,int cost,Book& b,bool manual){
    if((!manual && e.plan.kind!=Order::Stay) || cost>e.treasury || !balance(cost) ||
       (manual && !a.rules(e.id)) || !w.usable() || e.grox || (manual && !w.known))return false;
    auto* sys=a.host(&w);if(!sys)return false;
    if(kind==Order::Settle){
        if(!groxLand(e,w) || (!manual && !e.expand) || !freeSite(a,w,e.id))return false;
    }else if(w.owner!=e.id)return false;
    cancel(a,e);
    if(kind==Order::Settle)sys->lease=e.id;
    e.plan={w.id,manual?a.player:e.id,kind,b.turn+(manual?1u:3u),manual?1:0,cost};return true;
}
inline void policyStep(Atlas& a,Empire& e,Book& b){
    if(!e.alive || e.grox)return;
    auto* home=a.worlds.get(e.capital);
    auto plan=e.plan;
    if(plan.kind!=Order::Stay){
        if(plan.due>b.turn)return;
        auto* town=a.worlds.get(plan.to);
        if(!town || town->lost || (plan.kind!=Order::Settle && town->owner!=e.id)){cancel(a,e);return;}
        bool ok=false;
        if(plan.kind==Order::Settle){
            if(a.planet==town->id && plan.manual){e.plan.due=b.turn+1;return;}
            ok=colonize(a,e,*town,b,plan.price);
        }else if(plan.kind==Order::Build && town->colony.facilities<128){
            if((ok=a.post(b,e.id,None,plan.price,Bill::Construction))){
                ++town->colony.facilities;cap(e.science,3,100000000);
            }
        }else if(plan.kind==Order::Guard && town->colony.defenders<12){
            if((ok=a.post(b,e.id,None,plan.price,Bill::Ship))){
                ++town->colony.defenders;cap(e.armed,1,100000000);
                if(auto* game=native(a,town))game->mNumDefenderUFOs=town->colony.defenders;
            }
        }
        if(plan.manual)b.record(ok?Cause::Structure:Cause::Loss,e.id,plan.to,ok?-plan.price:0,Scope::Private);
        cancel(a,e);return;
    }
    if(!e.automatic || !home || b.turn<e.lastPolicy+8 || e.treasury<400)return;
    e.lastPolicy=b.turn;
    if(e.doctrine==Doctrine::Expand && e.treasury>=2500){
        if(auto* colony=potential(a,e))if(queue(a,e,*colony,Order::Settle,2100,b,false))return;
    }
    World* weakest=nullptr;
    for(auto& w:a.worlds)if(w.owner==e.id && w.usable() && !w.colony.handsOff && !w.colony.autonomous){
        if(!weakest || (e.doctrine==Doctrine::Defense?w.colony.defenders<weakest->colony.defenders:
            w.colony.facilities<weakest->colony.facilities))weakest=&w;
    }
    if(!weakest)return;
    if(e.doctrine==Doctrine::Defense && weakest->colony.defenders<5)queue(a,e,*weakest,Order::Guard,300,b,false);
    else if(weakest->colony.facilities<low(128,weakest->colony.settlements*4))queue(a,e,*weakest,Order::Build,350,b,false);
}
}
