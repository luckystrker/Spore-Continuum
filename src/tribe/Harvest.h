#pragma once
#include "Settlement.h"
namespace district {
inline V pen(Tribe* t,State& s){
    auto* p=t->mpDomesticatedAnimalsPen.get();
    return live::alive(p)?crgame::v(p->mPosition):s.home;
}
inline Animal* tame(Tribe* t,Id id){
    auto* animals=t->mpDomesticatedAnimalsHerd.get();
    if(!crgame::present(animals))return nullptr;
    for(auto& a:animals->mHerd)if(crgame::alive(a.get()) && a->mID==id)return a.get();
    return nullptr;
}
inline bool movePet(Animal* a,V dest){
    if(!crgame::alive(a) || !dest.pos())return false;
    auto p=crgame::v(a->mPosition);
    if(dist(p,dest)>175)return false;
    if(dist(p,dest)<2)return true;
    a->WalkTo(Simulator::cCreatureBase::kStandardSpeed,crgame::vectorOf(dest),crgame::vectorOf((dest-p).unit()),2,3.8f);
    return true;
}
inline void animals(State& s,Book& b,Tribe* t){
    auto* herd=t->mpDomesticatedAnimalsHerd.get();
    if(!crgame::present(herd))return;
    for(auto& pet:s.pets)if(pet.id!=None && !tame(t,pet.id)){
        if(pet.timber || pet.food)b.record(Cause::Loss,pet.id,s.tribe,pet.timber+pet.food,Scope::Local);
        pet=Pet{};
    }
    for(auto& a:herd->mHerd)if(crgame::alive(a.get()) && !s.pet(a->mID)){
        for(auto& record:s.pets)if(record.id==None){
            record.id=a->mID;record.species=crgame::phenotype(a.get());
            s.culture.learn(b,Knowledge::Taming);s.culture.count(Way::Keepers);
            b.record(Cause::Population,s.tribe,record.id,1,Scope::Local);break;
        }
    }
}
inline void breed(State& s,Book& b,Tribe* t,Nav& n){
    if(!s.culture.learned(Knowledge::Taming) || s.tameWait>0){n.busy();return;}
    auto* herd=t->mpDomesticatedAnimalsHerd.get();
    if(!crgame::present(herd) || !live::alive(t->mpDomesticatedAnimalsPen.get())){n.missing();return;}
    if(herd->mHerd.size()>=Animals){n.fit();return;}
    Animal* parent=nullptr;
    for(auto& candidate:s.pets){
        if(candidate.job!=Job::Pen || !candidate.home)continue;
        auto* a=tame(t,candidate.id);
        if(!a || a->mAge!=1 || !a->mpSpeciesProfile || dist(crgame::v(a->mPosition),pen(t,s))>14.f)continue;
        for(auto& mate:s.pets)if(mate.id!=candidate.id && mate.job==Job::Pen && mate.home && mate.species==candidate.species){
            auto* p=tame(t,mate.id);
            if(p && p->mAge==1 && dist(crgame::v(p->mPosition),pen(t,s))<=14.f)parent=a;
        }
    }
    if(!parent){n.say(L"Нужна пара одного вида в загоне",L"Keep a breeding pair in the pen");return;}
    if(!allow(t,5,n) || !charge(t,5))return;
    V point=offset(pen(t,s),s.home-pen(t,s),2.6f);
    if(!point.pos())point=crgame::v(parent->mPosition);
    auto* young=Animal::Create(crgame::vectorOf(point),parent->mpSpeciesProfile,0,herd,false,false);
    if(!live::alive(young)){
        if(!give(t,5))profile::mark("stock-error");
        n.failed();return;
    }
    s.tameWait=70;animals(s,b,t);n.ok();
}
inline Animal* wild(Id id){
    for(auto& p:Simulator::GetData<Animal>())if(live::eligible(p.get()) && p->mID==id)return p.get();
    return nullptr;
}
inline void befriend(State& s,Tribe* t,Worker* who,Nav& n){
    if(!who || s.duty(who->mID) || s.tameWait){n.busy();return;}
    Animal* pet=wild(s.quarry);
    if(!pet || dist(location(who),crgame::v(pet->mPosition))>98){n.missing();return;}
    if(!allow(t,4,n))return;
    // GA owns the feeding cost and determines the outcome of taming.
    who->DoAction(Simulator::kCitizenActionTame,pet);
    s.tameWait=12;n.say(L"Житель идёт приручать зверя",L"Villager sent to tame the animal");
}
inline bool approachClear(State& s,V p){
    if(!passable(s.home,p))return false;
    V d=p-s.home;
    for(auto& h:s.sites)if(h.placed){
        float t=limit((h.at-s.home).dot(d)/high(.01f,d.len2()),0.f,1.f);
        if(dist(s.home+d*t,h.at)<2.9f)return false;
    }
    return true;
}
inline V landing(State& s,V water){
    if(!water.pos())return {};
    V along=creature::tangent(water.unit(),s.home-water);
    for(int r=2;r<=34;r+=2)for(int j=0;j<7;j++){
        V dir=creature::turn(along,water.unit(),(j%2?-1:1)*((j+1)/2)*.34f);
        V spot=offset(water,dir,float(r));
        if(spot.pos() && dist(s.home,spot)<137 && approachClear(s,spot))return spot;
    }
    return {};
}
inline Simulator::cFishHotSpot* fishNear(V where,float maxDist){
    Simulator::cFishHotSpot* result=nullptr;
    if(!where.pos())return nullptr;
    for(auto& area:Simulator::GetTribeFishHotSpots()){
        auto& f=area.mData;V p=crgame::v(f.mPos);
        if(!f.mbActive || !p.pos() || !creature::finite(f.mCurrentFood) || f.mCurrentFood<1.f ||
           !creature::finite(f.mMaxFood) || f.mMaxFood<1.f)continue;
        float d=dist(where,p);
        if(d<=maxDist){maxDist=d;result=&f;}
    }
    return result;
}
inline bool coast(State& s,Tribe* me,bool next=false){
    V old=s.shallows;
    s.coastReady=0;s.recheck=25;
    if(!next && s.coast() && approachClear(s,s.beach)){s.coastReady=1;return true;}
    V chosen{},wet{};
    float best=150;
    auto check=[&](V at){
        if(!at.pos() || (next && old.pos() && dist(old,at)<10.f))return;
        if(dist(s.home,at)>best+22.f || !crgame::sample(at).wet())return;
        V shore=landing(s,at);
        if(!shore.pos())return;
        float d=dist(s.home,shore);
        if(d<best){best=d;chosen=shore;wet=at;}
    };
    for(auto& area:Simulator::GetTribeFishHotSpots())if(area.mData.mbActive && area.mData.mCurrentFood>=1)
        check(crgame::v(area.mData.mPos));
    if(!chosen.pos())check(crgame::v(me->mClosestWater));
    if(!chosen.pos()){
        V up=s.home.unit(),forward=creature::tangent(up,{1,0,0});
        for(int step=0;step<24;step++){
            V dir=creature::turn(forward,up,creature::Pi*step/12.f);
            for(float r=6;r<=low(145.f,best+9.f);r+=5.f){
                V p=(s.home+dir*r).unit()*s.home.len();
                auto h=crgame::sample(p);
                if(h.wet()){check(p.unit()*h.sea);break;}
            }
        }
    }
    if(!chosen.pos()){
        if(next && s.coast() && approachClear(s,s.beach))s.coastReady=1;
        return false;
    }
    s.beach=chosen;s.shallows=wet;s.coastReady=1;
    if(!s.exchange.pos() || !approachClear(s,s.exchange))s.exchange=chosen;
    return true;
}
inline int siteCost(Kind job){return job==Kind::Shore?0:job==Kind::Fishing?3:2;}
inline bool openCamp(State& s,Book& b,Tribe* t,int idx,Kind job,V at){
    auto& c=s.camps[idx];
    if(c.serial || base().availableWood()<siteCost(job))return false;
    if(job==Kind::Fishing || job==Kind::Shore){
        if(!s.coastReady && !coast(s,t))return false;
        at=s.beach;
    }else if(job==Kind::Timber){
        if(!scene().forestCount)return false;
        float nearest=1000.f;
        V spot{};
        for(int i=0;i<scene().forestCount;++i){
            V grove=land(v(scene().forest[i]));
            float d=dist(at,grove);
            if(d<nearest && grove.pos() && approachClear(s,grove)){spot=grove;nearest=d;}
        }
        at=spot;
    }
    if(!at.pos() || !approachClear(s,at))return false;
    for(auto& other:s.camps)if(other.serial && dist(other.at,at)<7)return false;
    if(job==Kind::Hunting && dist(at,s.home)<14.f)return false;
    if(job==Kind::Shore)for(auto& it:s.camps)if(it.serial && it.kind==job)return false;
    c=Site{};c.at=at;c.owner=s.tribe;c.kind=job;
    c.serial=++s.serial;if(!c.serial)c.serial=++s.serial;
    c.capacity=job==Kind::Shore?5:12;c.supply=c.capacity;
    if(job==Kind::Fishing || job==Kind::Shore)c.fishing=s.shallows;
    base().s.wood-=siteCost(job);
    if(job!=Kind::Shore){s.culture.count(Way::Builders);s.culture.learn(b,Knowledge::Joinery);}
    b.record(Cause::Structure,s.tribe,c.serial,int(job),Scope::Local);
    return true;
}
inline void turnBack(Trip& w,Tribe* t){
    w.returning=1;w.work=0;w.retry=0;w.victim=None;
    if(base().ui.pilot!=w.worker)live::Commands(t).home(w.worker);
}
inline void cancelRoute(State& s,Tribe* t,Site& site){
    if(!site.serial)return;
    site.closed=1;
    for(auto& w:s.people)if(w.worker!=None && w.camp==site.serial){w.done=1;turnBack(w,t);}
    for(auto& pet:s.pets)if(pet.camp==site.serial){pet.camp=0;pet.home=0;pet.clock=0;}
}
inline bool signUp(State& s,Tribe* me,Worker* c,Site& site){
    if(!c || !site.serial || site.closed || site.owner!=s.tribe || s.duty(c->mID) ||
       c->mID==base().ui.pilot || live::hasFood(c))return false;
    auto* who=base().worker(c->mID);
    if(!who || who->wood || who->task!=village::Task::Idle || !passable(location(c),site.at))return false;
    for(auto& w:s.people)if(w.worker==None){
        if(!live::Commands(me).walk(c->mID,pos(site.at)))return false;
        w=Trip{};w.worker=c->mID;w.camp=site.serial;
        w.role=int(who->role);w.distance=limit(int(dist(location(c),site.at)),0,500);w.retry=5;
        reconcile(me,s);return true;
    }
    return false;
}
inline bool commitStock(State& s,Book& b,Tribe* t,Id carrier,int& food,int& wood){
    if(base().s.wood+wood>village::MaxWood || t->GetTotalFood()+food>village::MaxFood)return false;
    if(food && !give(t,food))return false;
    auto& v=base().s;
    v.wood+=wood;v.delivered+=wood;v.meals+=food;
    b.record(Cause::Convoy,carrier,s.tribe,wood+food,Scope::Local);
    food=wood=0;
    return true;
}
inline void upkeep(State& s,Site& c,Tribe* me){
    if(!c.serial)return;
    if(c.closed){
        for(auto& w:s.people)if(w.worker!=None && w.camp==c.serial)return;
        c=Site{};return;
    }
    int period=base().s.rain()?13:8;
    if(c.kind==Kind::Timber)period-=2;
    if(++c.timer>=period){
        c.timer=0;cap(c.supply,1,c.capacity);
        if(c.kind==Kind::Fishing && !fishNear(c.fishing,8)){
            // Move a missing or exhausted fishing patch without changing its ID.
            if(coast(s,me,true)){
                bool clear=true;
                for(auto& other:s.camps)if(other.serial && &c!=&other && dist(s.beach,other.at)<6.f)clear=false;
                if(clear){c.at=s.beach;c.fishing=s.shallows;}
            }
        }
    }
}
inline bool harvest(State& s,Site& site,Trip& w,Book& b){
    auto* p=base().worker(w.worker);
    bool timber=site.kind==Kind::Timber;
    int skill=p?village::level(timber?p->logging:p->gathering):1;
    if(!site.supply)return false;
    int amount=low(site.supply,2+int(skill>=2));
    if(timber)w.timber=amount;
    else{
        auto* fish=fishNear(site.fishing,12.f);
        if(fish){
            amount=low(int(fish->mCurrentFood),amount+int(s.culture.learned(Knowledge::Nets)));
            amount=low(amount,site.supply);
            if(amount<=0)return false;
            fish->mCurrentFood-=float(amount);
            if(fish->mCurrentFood<1.f)fish->mbReplenishing=true;
        }else{
            // A shore without a fish object yields a small renewable shellfish bed.
            if(!crgame::sample(site.fishing).wet())return false;
            amount=low(amount,s.culture.learned(Knowledge::Boats)?2:1);
        }
        w.food=amount;cap(s.seasonFish,1,10000);
    }
    site.supply-=amount;
    ++w.claims;
    return true;
}
inline void haul(State& s,Book& b,Tribe* t,Trip& w){
    if(w.worker==None)return;
    auto* who=live::citizen(t,w.worker);
    if(!who){w=Trip{};return;}
    auto* c=s.camp(w.camp);
    live::Commands game(t);
    bool pilot=base().ui.pilot==w.worker;
    if(!c || c->closed){w.done=1;if(!w.returning)turnBack(w,t);}
    auto* person=base().worker(w.worker);
    V at=location(who);
    if(w.returning && dist(at,s.home)<11){
        bool timber=w.timber>0;
        if(w.load()){
            if(!commitStock(s,b,t,w.worker,w.food,w.timber))return;
            ++w.runs;
            if(person)cap(timber?person->logging:person->gathering,1,90000);
            if(!timber){s.culture.learn(b,Knowledge::Nets);s.culture.count(Way::Keepers);}
        }
        if(w.done){w=Trip{};return;}
        w.work=0;w.retry=0;w.misses=0;w.returning=0;w.victim=None;
        if(pilot)return;
    }
    if(pilot)return;
    if(!c && !w.returning)return;
    V dest=w.returning?s.home:c->at;
    if(!w.returning && c->kind==Kind::Hunting && w.victim!=None){
        // Native hunting owns its carcass and stock. Our duty only dispatches
        // the next trip once the hunter has returned or the target vanished.
        w.work=low(99,w.work+1);
        if(live::hasFood(who)){w.claims=1;return;}
        if(w.claims && dist(at,s.home)<17){
            w.claims=0;++w.runs;w.victim=None;
            if(person)cap(person->hunting,1,90000);
            s.culture.learn(b,Knowledge::Tracking);s.culture.count(Way::Trackers);
            turnBack(w,t);return;
        }
        if(w.work>68 || (!wild(w.victim) && w.work>18)){w.claims=0;turnBack(w,t);}
        return;
    }
    if(w.retry>0)--w.retry;
    if(w.returning || dist(at,dest)>6.5f){
        if(!w.retry){
            int d=limit(int(dist(at,dest)),0,500);
            if(d+1>=w.distance)cap(w.misses,1,200);else w.misses=0;
            w.distance=d;
            if(w.misses>=5 && !w.returning){w.done=1;turnBack(w,t);return;}
            if(w.misses>10 && !w.load()){w=Trip{};return;}
            if(!game.walk(w.worker,pos(dest)))game.home(w.worker);
            w.retry=w.misses>10?12:4;
        }
        return;
    }
    if(live::hasFood(who) || (who->mGeneralFlags&Simulator::kCreatureFlagIsHungry)){turnBack(w,t);return;}
    if(c->kind==Kind::Hunting){
        Animal* target=nullptr;
        float best=42.f;
        for(int i=0;i<scene().animalCount;++i){
            auto& prey=scene().animals[i];float d=dist(at,v(prey.pos));
            if(d>best || prey.strength>135.f)continue;
            bool taken=false;
            for(auto& hunter:s.people)if(hunter.worker!=None && hunter.victim==prey.id)taken=true;
            for(auto& p:base().s.people)if(p.id!=None && p.target==prey.id)taken=true;
            if(!taken){target=wild(prey.id);if(target)best=d;}
        }
        if(target && game.pursue(w.worker,target->mID,true)){w.victim=target->mID;w.work=0;w.claims=0;}
        else if(++w.work>=13){w.done=1;turnBack(w,t);}
        return;
    }
    if(++w.work<5+int(base().s.rain())-int(s.highPriority(w.worker)))return;
    if(!harvest(s,*c,w,b)){if(w.work>24){w.done=1;turnBack(w,t);}return;}
    for(auto& pet:s.pets)if(pet.id!=None && pet.job==Job::Haul && pet.camp==w.camp && !pet.food && !pet.timber){
        auto* carrier=tame(t,pet.id);
        if(!carrier || dist(crgame::v(carrier->mPosition),at)>8)continue;
        pet.food=w.food;pet.timber=w.timber;pet.clock=0;pet.home=0;w.work=w.timber=w.food=0;
        if(person)cap(pet.food?person->gathering:person->logging,1,90000);
        movePet(carrier,s.home);return;
    }
    turnBack(w,t);
}
inline void journey(State& s,Book& b,Tribe* t,Pet& pet){
    if(pet.id==None)return;
    auto* a=tame(t,pet.id);
    if(!a || a->mAge!=1)return;
    V at=crgame::v(a->mPosition);
    V dest=pen(t,s);
    auto* c=s.camp(pet.camp);
    cap(pet.clock,1,100000);
    if(pet.job==Job::Haul){
        if(pet.food || pet.timber){
            dest=s.home;
            if(dist(at,s.home)<12.f){
                int food=pet.food;
                if(commitStock(s,b,t,pet.id,pet.food,pet.timber)){
                    if(food)s.culture.learn(b,Knowledge::Nets);
                    s.culture.count(Way::Keepers);pet.clock=0;
                }
            }
        }else if(c && !c->closed)dest=c->at;
    }
    if(pet.job==Job::Watch){
        for(int i=0;i<s.links;++i){
            auto& raid=s.ties[i];
            if(raid.state!=Phase::Raid || raid.attacker==s.tribe || (raid.left!=s.tribe && raid.right!=s.tribe))continue;
            auto* hostile=live::neighbour(t,raid.attacker);
            auto* raider=live::citizen(hostile,raid.agent);
            if(!raider || dist(location(raider),s.home)>40)continue;
            dest=location(raider);
            if(dist(at,dest)<6){
                raid.guard=pet.id;
                live::Commands(hostile).home(raid.agent);
                raid.state=Phase::Truce;raid.until=b.turn+9;raid.agent=None;
                b.record(Cause::Rescue,pet.id,s.tribe,0,Scope::Local);
                dest=pen(t,s);pet.clock=0;
            }
            break;
        }
    }
    if(pet.job==Job::March){
        auto* lead=live::citizen(t,pet.target);
        if(lead && dist(location(lead),s.home)<150)dest=location(lead);
        else{pet.job=Job::Pen;pet.target=None;}
    }
    pet.home=dist(at,pen(t,s))<10.f;
    if(dist(at,dest)>5.f && pet.clock%4==0)movePet(a,dest);
}
inline bool assignPet(State& s,Tribe* t,Pet& pet,Id worker,Site& site,Nav& n){
    auto* a=tame(t,pet.id);
    if(!a || a->mAge!=1 || pet.timber || pet.food){n.busy();return false;}
    Job role=Job(wrap(int(pet.job),4));
    if(role==Job::Haul && (!site.serial || site.closed || site.kind==Kind::Hunting))role=Job::Watch;
    if(role==Job::March && !live::citizen(t,worker))role=Job::Pen;
    pet.job=role;pet.camp=role==Job::Haul?site.serial:0;
    pet.target=role==Job::March?worker:None;pet.clock=3;
    n.ok();return true;
}
inline void migration(State& s,Book& b,Tribe* t){
    auto& season=base().s;
    if(season.season==s.culture.lastSeason)return;
    s.culture.lastSeason=season.season;
    s.weather=season.rain()?2:season.season%3==1?1:0;
    s.seasonHunts=s.seasonFish=0;
    int damaged=0;
    if(s.weather==2){
        bool cover=season.has(village::Build::Store) || s.culture.learned(Knowledge::Preserving) ||
            t->GetTotalFood()>=season.reserve+6 || s.culture.way==Way::Keepers;
        if(!cover && season.reserve && t->GetTotalFood()>4){
            int loss=low(2,t->GetTotalFood()-4);
            if(give(t,-loss))damaged=loss;
        }
        for(auto& site:s.camps)if(site.serial && !site.closed && !cover)cap(site.supply,-2,site.capacity);
    }else{
        // Call only free, healthy adult wild animals. Leave any marked prey
        // and all domesticated, epic and combat participants under GA control.
        int moved=0;
        for(auto& p:Simulator::GetData<Animal>()){
            auto* a=p.get();
            if(!live::eligible(a) || a->mID==s.targetPrey || a->mHealthPoints<20.f || !a->mHerd)continue;
            V start=crgame::v(a->mPosition);
            float d=dist(start,s.home);if(d<25 || d>116)continue;
            bool reserved=false;
            for(auto& trip:s.people)if(trip.victim==a->mID)reserved=true;
            for(auto& job:season.people)if(job.target==a->mID)reserved=true;
            if(reserved)continue;
            V toward=s.weather==1?start-s.home:s.home-start;
            V end=offset(start,toward,low(17.f,d-19.f));
            if(end.pos() && passable(start,end) && movePet(a,end))++moved;
            if(moved>=6)break;
        }
        b.record(Cause::Migration,s.tribe,None,moved,Scope::Local);
    }
    b.record(Cause::Weather,s.tribe,None,-damaged,Scope::Local);
}
inline void practiceTick(State& s,Book& b){
    auto& m=base().s;auto& log=s.culture;
    if(m.delivered>log.workCount){
        log.learn(b,Knowledge::Joinery);
        log.count(Way::Builders);log.workCount=m.delivered;
    }
    if(m.trades>log.tradeCount){
        log.learn(b,Knowledge::Agreements);log.count(Way::Traders);log.tradeCount=m.trades;
    }
    if(m.meals>log.mealCount){
        log.learn(b,Knowledge::Preserving);log.count(Way::Keepers);log.mealCount=m.meals;
    }
    int all=0;
    for(auto& p:m.people)if(p.id!=None)all+=p.hunting;
    if(all>log.hunts){
        log.learn(b,Knowledge::Tracking);log.count(Way::Trackers);
        cap(s.seasonHunts,1,10000);
    }
    log.hunts=all;
    if(log.learned(Knowledge::Joinery) && log.learned(Knowledge::Agreements) &&
       log.learned(Knowledge::Planning)==false && (m.delivered>0 && m.trades>0) && b.second%32==0)
        log.learn(b,Knowledge::Planning);
    if(s.seasonFish>0 && log.learned(Knowledge::Nets) && b.second%23==0)log.learn(b,Knowledge::Boats);
    log.study(b);
}
inline bool hunt(State& s,Book& b,Tribe* t,Worker* who,bool pair,Nav& n){
    auto* prey=wild(s.quarry);
    if(!who || !prey || s.duty(who->mID) || live::hasFood(who)){n.missing();return false;}
    auto& w=scene();auto& m=base();
    for(auto& route:s.people)if(route.worker!=None && route.victim==s.quarry){n.busy();return false;}
    Worker* partner=nullptr;
    auto* peer=live::neighbour(t,s.closeFriend);
    if(pair && peer && !live::conflict(t,peer)){
        auto* agreement=s.relation(s.tribe,s.closeFriend,false);
        if(agreement && (agreement->state==Phase::Ally || agreement->state==Phase::Pact)){
            for(auto& c:peer->mTribeMembers)if(live::able(c.get(),peer) && !live::hasFood(c.get()) &&
                dist(location(c.get()),crgame::v(prey->mPosition))<120){partner=c.get();break;}
        }
    }
    if(pair && !partner)for(auto& it:t->mTribeMembers){
        if(!live::able(it.get(),t) || it.get()==who || s.duty(it->mID) || live::hasFood(it.get()) || it->mID==m.ui.pilot)continue;
        auto* job=m.worker(it->mID);
        if(job && job->task==village::Task::Idle && !job->wood){partner=it.get();break;}
    }
    if(pair && !partner){n.say(L"Нужен свободный помощник",L"No free hunting partner");return false;}
    bool close=false;
    for(int i=0;i<w.animalCount;++i)if(w.animals[i].id==s.quarry && dist(location(who),v(w.animals[i].pos))<128)close=true;
    if(!close){n.missing();return false;}
    live::Commands game(t);
    m.ui.choice=who->mID;Id was=w.aim;w.aim=s.quarry;m.command(JobAction::Hunt,w,game);w.aim=was;
    auto* job=m.worker(who->mID);
    if(!job || job->target!=s.quarry || job->task!=village::Task::Hunting){n.failed();return false;}
    if(partner){
        partner->DoAction(Simulator::kCitizenActionHunt,prey);
        s.marked=partner->mID;s.leader=who->mID;s.joined=1;
        s.huntingBefore=job->hunting;s.teamTime=85;s.targetPrey=prey->mID;
        s.promised=partner->mpOwnerTribe.get()==peer?s.closeFriend:None;
        if(auto* assistant=m.worker(partner->mID))assistant->retry=12000;
    }
    for(auto& pet:s.pets)if(pet.job==Job::March && pet.target==who->mID){
        auto* a=tame(t,pet.id);
        if(a && dist(crgame::v(a->mPosition),location(who))<9)movePet(a,crgame::v(prey->mPosition));
    }
    b.record(Cause::Struggle,who->mID,s.quarry,pair?2:1,Scope::Local);n.ok();return true;
}
}
