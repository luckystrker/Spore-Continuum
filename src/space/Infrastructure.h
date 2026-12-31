#pragma once
#include "Trade.h"
#include <Spore/ICoreAllocator.h>

namespace galaxy {
inline const wchar_t* service(Service v,Nav& n){
    const wchar_t* ru[]={L"Поселение",L"Добыча",L"Наука",L"Верфь",L"Курорт"};
    const wchar_t* en[]={L"Outpost",L"Mining",L"Science",L"Shipyard",L"Resort"};
    return n.en?en[int(v)]:ru[int(v)];
}
inline int citySlots(World& w){
    if(w.lost || !w.owned || w.colony.damage>=85)return 0;
    return low(8,1+w.habitat+(w.colony.facilities>=6?1:0)+(w.colony.use==Service::Resort?1:0));
}
inline int populationCost(World& w){return 1350+low(12,w.colony.settlements)*425;}
inline int newServiceCost(World& w){return 220+low(18,w.colony.facilities)*45;}
inline bool protectedPlace(World& w){return w.home || w.protectedBy!=None || w.wildlife || w.lost;}
inline bool flat(V pos){
    V t{},up=pos.unit();if(!pos.pos() || !nations::validSurface(pos,nations::Road::Land,t))return false;
    auto front=creature::tangent(up,{1,0,0});
    for(int i=0;i<16;++i){
        auto h=crgame::sample(pos+creature::turn(front,up,i*creature::Pi/8)*13.f);
        if(!h.valid() || h.wet() || fabsf(h.floor-pos.len())>3.1f)return false;
    }
    return true;
}
inline bool clear(NativePlanet* w,V pos){
    if(!w || !pos.pos())return false;
    for(auto* civ:w->mCivData)if(civ)for(auto* city:civ->mCities)if(city && dist(crgame::v(city->mPosition),pos)<54.f)return false;
    for(auto& obj:w->mPlanetObjects)if(dist(crgame::v(obj.mObjectPosition),pos)<22.f)return false;
    return true;
}
inline bool survey(State& a,World& w,int branch){
    if(w.id!=a.planet || a.context!=0 || !w.owned || protectedPlace(w) || w.colony.site>=8)return false;
    auto* place=native(a,&w);auto* vessel=avatar();
    if(!place || !vessel)return false;
    V center=crgame::v(vessel->mPosition);
    V up=center.unit(),front=creature::tangent(up,{1,0,0});auto& m=w.colony;
    for(int i=0;i<22;i++){
        V dir=creature::turn(front,up,(i+branch)*2.39996323f);
        V chosen=district::land(center+dir*(i==0?0.f:19.f+(i%6)*15.f));
        if(!chosen.pos() || !flat(chosen) || !clear(place,chosen))continue;
        bool room=true;
        for(int j=0;j<m.site;++j)if(m.position[j].pos() && dist(m.position[j],chosen)<54.f)room=false;
        for(auto& x:Simulator::GetData<Simulator::cCity>())if(live::alive(x.get()) && dist(crgame::v(x->mPosition),chosen)<54.f)room=false;
        for(auto& x:Simulator::GetData<Simulator::cCommodityNode>())if(live::alive(x.get()) && dist(crgame::v(x->mPosition),chosen)<24.f)room=false;
        if(!room)continue;
        m.position[m.site++]=chosen;m.available=m.site;return true;
    }
    return false;
}
inline bool expand(State& a,World& w,Book& b){
    auto* owner=a.faction(w.owner);auto* ruler=native(owner);auto* place=native(a,&w);
    auto& colony=w.colony;
    if(!stable() || !owner || !ruler || !place || a.planet==w.id || protectedPlace(w) || !w.usable() ||
       !colony.site || citySlots(w)<=colony.settlements || owner->treasury<populationCost(w))return false;
    Simulator::cCivData* civ=nullptr;
    for(auto* row:place->mCivData)if(row && row->mPoliticalID==ruler->GetEmpireID()){civ=row;break;}
    if(!civ && place->mCivData.size()==1 && place->GetStarRecord()->mEmpireID==ruler->GetEmpireID())civ=place->mCivData[0];
    if(!civ || civ->mCities.empty() || !civ->mCities[0] || int(civ->mCities.size())>=citySlots(w))return false;
    auto* base=civ->mCities[0];
    int i=0;while(i<colony.site && !clear(place,colony.position[i]))++i;
    if(i>=colony.site){colony.available=colony.site=0;return false;}
    V p=colony.position[i];
    auto* heap=ICoreAllocator::GetDefaultAllocator();if(!heap)return false;
    using Data=Simulator::cCityData;
    auto* raw=heap->Alloc(sizeof(Data),"ContinuumColony",0);
    if(!raw)return false;
    auto* entry=new(raw) Data{};
    auto erase=[&](){entry->~Data();heap->Free(entry,sizeof(Data));};
    entry->mPosition=crgame::vectorOf(p);
    entry->mOrientation=Math::Quaternion::GetRotationTo({0,0,1},crgame::vectorOf(p.unit()),{1,0,0});
    entry->mVehicleSpecialty=base->mVehicleSpecialty;entry->mCaptureID=None;
    entry->mMaxSize=high(1,base->mMaxSize);entry->mSize=1;entry->mHappiness=.6f;
    entry->mWallStyle=base->mWallStyle;entry->mLevelHandle=base->mLevelHandle;entry->mTextureHandle=base->mTextureHandle;
    wchar_t placeName[52]{};
    swprintf_s(placeName,L"%.30ls %d",w.title,colony.settlements+1);
    entry->mName.assign(reinterpret_cast<const char16_t*>(placeName));
    for(auto& house:base->mBuilding)if(house.mClassId==Simulator::cBuildingCityHall::NOUN_ID){
        auto data=house;
        data.mPosition=entry->mPosition;data.mOrientation=entry->mOrientation;
        data.mDamageState=0;data.mConnected=true;data.mFreezeCount=0;data.mIrradiated=false;
        entry->mBuilding.push_back(data);break;
    }
    int cost=populationCost(w);Id job=a.next();
    if(!a.post(b,owner->id,None,cost,Bill::Construction,job)){erase();return false;}
    size_t before=civ->mCities.size();civ->AddCityData(entry);
    bool added=false;for(auto* city:civ->mCities)if(city==entry)added=true;
    if(!added){erase();a.post(b,None,owner->id,cost,Bill::Reversal,job);return false;}
    colony.position[i]=colony.position[--colony.site];colony.position[colony.site]={};
    colony.available=colony.site;
    colony.settlements=colony.observed=w.nativeCities=limit(int(civ->mCities.size()),1,64);
    if(civ->mCities.size()!=before+1)profile::mark("colony-registry-delta");
    a.publish(b,Cause::Population,owner->id,w.id,colony.settlements,job);return true;
}
inline bool facility(State& a,Book& b,World& w,bool automatic){
    auto& m=w.colony;auto* e=a.faction(w.owner);
    if(!e || m.facilities>=low(128,5*m.settlements) || !w.owned || w.lost || m.damage>=90 ||
        (automatic && (!m.autoBuild || m.handsOff)) || b.turn==m.lastPaid)return false;
    int cost=newServiceCost(w);
    if(!a.post(b,e->id,None,cost,Bill::Construction))return false;
    ++m.facilities;m.lastPaid=b.turn;
    if(m.use==Service::Science)cap(e->science,2,100000000);
    b.record(Cause::Structure,e->id,w.id,-cost,w.known?Scope::Local:Scope::Known);
    return true;
}
inline bool fix(State& a,Book& b,World& w){
    auto& m=w.colony;auto* e=a.faction(w.owner);
    if(!e || !w.owned || w.lost || m.lastPaid==b.turn || (!m.damage && !m.broken))return false;
    int cost=low(m.damage,20)*5+80;
    if(!a.post(b,e->id,None,cost,Bill::Repair))return false;
    cap(m.damage,-20);cap(m.broken,-1,128);m.lastPaid=b.turn;
    if(auto* planet=native(a,&w))if(a.planet!=w.id)for(auto* row:planet->mCivData)
        if(row && row->mPoliticalID==e->native)for(auto* t:row->mCities)if(t)for(auto& part:t->mBuilding)if(part.mDamageState>0){
            part.mDamageState=0;part.mHealthPoints=high(50.f,part.mHealthPoints);return true;
        }
    return true;
}
inline bool growBuilding(State& a,Book& b,World& w){
    auto* e=a.faction(w.owner);auto* government=native(e);
    auto& m=w.colony;
    if(!e || !government || w.id!=a.planet || !m.autoBuild || m.handsOff || w.id==a.home ||
       m.lastPaid==b.turn || b.turn<m.restored+4 || e->treasury<350)return false;
    // Fill an empty native slot only. The identity and transform of every
    // existing building remain controlled by the player's layout.
    for(auto& item:Simulator::GetData<nations::City>()){
        auto* raw=item.get();
        if(!live::alive(raw) || raw->mPoliticalID!=e->native || !raw->mpCityHall || raw->mBuildings.size()>=10)continue;
        auto kind=raw->mHousingAmount<3?nations::Building::Homes:
            (raw->mUnhappyCount>raw->mHappyCount || m.use==Service::Resort)?nations::Building::Arts:nations::Building::Industry;
        auto* model=government->mCultureSet.GetCreation(nations::model(kind));
        if(!model || !workshop::available(crgame::key(*model)))continue;
        for(auto& slot:raw->mBuildingsLayout.mSlots){
            if(slot.mIsOccupied || slot.mpObject || !district::land(crgame::v(slot.mPosition)).pos())continue;
            Id id=a.next();
            if(!a.post(b,e->id,None,350,Bill::Construction,id))return false;
            V spot=crgame::v(slot.mPosition);
            auto* made=nations::createBuilding(raw,kind,crgame::key(*model),spot);
            if(!made){a.post(b,None,e->id,350,Bill::Reversal,id);return false;}
            bool assigned=false;
            for(auto& next:raw->mBuildingsLayout.mSlots)if(next.mpObject.get()==made)assigned=true;
            if(!assigned)for(auto& next:raw->mBuildingsLayout.mSlots)if(!next.mpObject && !next.mIsOccupied &&
                dist(crgame::v(next.mPosition),spot)<.5f){next.SetObject(made);break;}
            nations::City::ProcessBuildingUpdate(raw);
            m.lastPaid=m.restored=b.turn;b.record(Cause::Structure,e->id,w.id,-350,Scope::Local,id);return true;
        }
    }
    return false;
}
inline void output(State& a,Book& b,Empire& e,World& w){
    auto& m=w.colony;auto& depot=w.store;
    int resources=high(0,m.facilities-m.broken);
    int income=(14*m.settlements+resources*5+(m.use==Service::Resort?26:0))*(100-m.damage)/100;
    int levy=income*m.dues/10;
    if(m.autonomous)levy=levy/2;
    if(levy>0)a.post(b,None,e.id,levy,Bill::Industry);
    if(!resources || m.damage>=90)return;
    auto produce=[&](int kind,int count){
        int space=storage(w)-depot.stock[kind];if(space>0)depot.stock[kind]+=low(count,space);
    };
    produce(w.spice,1+(m.use==Service::Mine?resources/2+1:0));
    if(m.use==Service::Science){produce(Medicine,1+resources/3);cap(e.science,1+resources/5,100000000);}
    if(m.use==Service::Yard){produce(Equipment,1+resources/3);cap(m.vigilance,2,35);}
    else cap(m.vigilance,-1,35);
    if(m.use==Service::Resort)cap(m.loyalty,3);
}
inline bool surplus(State& a,Book& b,World& w){
    auto& depot=w.store;auto* e=a.faction(w.owner);
    if(!e || !w.known || !depot.open || !w.colony.autoSell)return false;
    int kind=w.spice;
    int available=depot.stock[kind]-high(depot.reserve[kind],depot.demand[kind]);
    if(available<2)return false;
    World* chosen=nullptr;int best=0;
    for(auto& d:a.worlds)if(d.id!=w.id && d.known && d.store.date && d.store.open && d.owner!=e->id &&
        accessible(a,d,e->id) && !contraband(a,d,kind,e->id) && d.store.stock[kind]<d.store.demand[kind]){
        int price=low(d.store.spread[kind],localCost(d,kind,d.store.stock[kind]+1,false));
        int net=price-high(15,travelTime(a,w.star,d.star)*2);
        if(net>best){best=net;chosen=&d;}
    }
    if(!chosen || best<=0)return false;
    int size=low(available,low(3,storage(*chosen)-chosen->store.stock[kind]));if(size<=0)return false;
    int sum=0;
    for(int i=1;i<=size;++i)sum+=low(best,localCost(*chosen,kind,chosen->store.stock[kind]+i,false));
    if(!a.post(b,chosen->owner,e->id,sum,Bill::Trade))return false;
    chosen->store.stock[kind]+=size;depot.stock[kind]-=size;
    cap(a.exchange.units,size,100000000);
    b.record(Cause::Trade,e->id,w.id,sum,Scope::Known,chosen->id);return true;
}
inline bool garrison(State& a,World& w,Book& b){
    auto* p=native(a,&w);auto* e=a.faction(w.owner);auto& m=w.colony;
    if(!p || !e || !w.usable() || m.defenders>=low(12,1+high(0,m.facilities-m.broken)) ||
        m.lastPaid==b.turn || w.id==a.planet || !a.post(b,e->id,None,m.use==Service::Yard?220:350,Bill::Ship))return false;
    m.lastPaid=b.turn;++m.defenders;p->mNumDefenderUFOs=m.defenders;
    return true;
}
inline void freeCall(State& a,World& w){
    auto* f=a.navy.fleets.get(w.colony.escort);
    if(f && !f->manual && f->to==w.id){
        f->task=Order::Patrol;f->to=f->home;f->called=0;f->stage=Engagement::Idle;
    }
    w.colony.escort=w.colony.requests=None;
}
inline bool summon(State& a,World& w,Book& b){
    auto* e=a.faction(w.owner);auto& m=w.colony;
    if(!e || !w.usable() || m.escort!=None)return false;
    Armada* best=nullptr;float closest=1.e7f;
    for(auto& f:a.navy.fleets)if(f.active && !f.manual && !f.called && f.living() && f.owner==w.owner &&
       (f.stage==Engagement::Idle || f.task==Order::Patrol)){
        float d=distance(a,w.star,f.at);if(d<closest){closest=d;best=&f;}
    }
    if(!best)return false;
    m.lastRequest=b.turn;m.requests=a.next();m.escort=best->id;
    best->stage=Engagement::Travel;best->to=w.id;best->task=Order::Guard;best->called=1;
    best->due=b.turn+travelTime(a,w.star,best->at);
    return true;
}
inline void politics(State& a,Book& b,World& w,Empire& e){
    auto& m=w.colony;if(protectedPlace(w) || w.id==e.capital || m.independent || w.id==a.home)return;
    int hardship=m.dues>17?2:0;
    if(m.damage>30 || m.broken>m.facilities/2)hardship+=2;
    if(m.defenders==0 && a.war(w.owner))hardship+=2;
    if(w.event.live())hardship+=2;
    if((w.tolerance<0?w.habitat:w.tolerance)==0 && !e.grox)++hardship;
    int help=(m.autonomous?4:0)+int(m.use==Service::Resort)+int(m.facilities>=m.settlements*2 && m.damage<10);
    if(hardship>help){cap(m.unhappy,1,10000);cap(m.loyalty,help-hardship);}
    else{cap(m.unhappy,-2,10000);cap(m.loyalty,1+help-hardship);}
    if(!m.petition && m.loyalty<37 && m.unhappy>=10 && a.holding(e.id)>1){
        m.petition=1;m.deadline=b.turn+22;
        a.publish(b,Cause::Resolution,e.id,w.id,m.loyalty,a.next());
    }
    if(!m.petition)return;
    if(m.loyalty>53 || m.unhappy==0){m.petition=0;m.deadline=0;return;}
    if(m.deadline>b.turn)return;
    if(!a.rules(e.id) && e.doctrine==Doctrine::Develop){
        m.petition=0;m.unhappy=0;m.autonomous=1;m.dues=low(9,m.dues);cap(m.loyalty,20);return;
    }
    if(!secede(a,w,b,m.loyalty>=25))m.deadline=b.turn+8;
}
struct GuardView {
    Id world=None;
    int seen=0,total=0;
    void observe(State& a,Book& b){
        auto* w=a.here();if(!w || w->owner==None || !stable()){
            world=None;seen=total=0;return;
        }
        auto* e=a.faction(w->owner);auto* raw=native(a,w);if(!e || !raw)return;
        auto& m=w->colony;
        // GA owns the visible garrison. Count only its native defenders,
        // never the carrier, civilian drones or an expedition escort.
        int guards=0;
        for(auto& ptr:Space::Get()->mNPC_UFOs)if(live::alive(ptr.get()) && ptr->mHealthPoints>0 &&
           ptr->mUFOType==int(Simulator::UfoType::Defender) && ptr->mPoliticalID==e->native && ptr->mOwnerMission<=0)++guards;
        if(world!=w->id){
            seen=0;world=w->id;total=0;
            m.defenders=limit(raw->mNumDefenderUFOs,0,64);
        }
        if(++seen<=12){total=high(total,guards);return;}
        if(guards<total && guards<=m.defenders){
            int casualties=low(total-guards,m.defenders);
            m.defenders-=casualties;
            if(casualties){
                raw->mNumDefenderUFOs=m.defenders;cap(m.damage,casualties*4);
                b.record(Cause::Loss,e->id,w->id,casualties,Scope::Local);
            }
        }
        total=guards;
    }
};
}
