#pragma once
#include "State.h"
#include <Spore/Simulator/cCivilization.h>
#include <Spore/Simulator/cCity.h>
#include <Spore/Simulator/cCityWalls.h>
#include <Spore/Simulator/cCityTerritory.h>
#include <Spore/Simulator/cBuildingHouse.h>
#include <Spore/Simulator/cBuildingCityHall.h>
#include <Spore/Simulator/cBuildingEntertainment.h>
#include <Spore/Simulator/cBuildingIndustry.h>
#include <Spore/Simulator/cVehicle.h>
#include <Spore/Simulator/cCommodityNode.h>
#include <psapi.h>
#pragma comment(lib,"psapi.lib")

namespace nations {
using Civ=Simulator::cCivilization;
using City=Simulator::cCity;
using Car=Simulator::cVehicle;
using Block=Simulator::cBuilding;
using Vec=Math::Vector3;
inline Civ* own(){
    if(!Simulator::IsCivGame() || !Simulator::cGameNounManager::Get())return nullptr;
    auto* player=GameNounManager.GetPlayerCivilization();
    return live::alive(player) && player->mID!=None?player:nullptr;
}
template<class T>T* find(Id id){
    if(id==None)return nullptr;
    for(auto& obj:Simulator::GetData<T>())if(live::alive(obj.get()) && obj->mID==id)return obj.get();
    return nullptr;
}
inline Civ* owner(Country* country){return country && country->alive?find<Civ>(country->native):nullptr;}
inline City* cityOf(Town* city){return city && city->alive?find<City>(city->native):nullptr;}
inline Car* vehicleOf(Vehicle* unit){
    auto* c=unit && unit->active?find<Car>(unit->id):nullptr;
    return c && !c->mbDead && c->mHealthPoints>0?c:nullptr;
}
inline int money(Civ* c){
    if(!c || !creature::finite(c->mWealth) || c->mWealth<0 || c->mWealth>1000000000.f)return -1;
    return int(c->mWealth);
}
inline bool change(Country& which,int delta){
    auto* c=owner(&which);
    int prior=money(c);
    if(prior<0 || delta< -prior || delta>MaximumBalance-prior)return false;
    float old=c->mWealth;
    c->mWealth+=float(delta);
    if(money(c)!=prior+delta){c->mWealth=old;return false;}
    which.wealth=prior+delta;
    return true;
}
inline bool wire(Country& from,Country& to,int price){
    if(price<=0 || from.id==to.id || !change(from,-price))return false;
    if(change(to,price))return true;
    if(!change(from,price))profile::mark("treasury-error");
    return false;
}
inline bool paid(Country& c,int cost,Nav& n){
    if(!change(c,-cost)){n.funds();return false;}
    return true;
}
inline bool validSurface(V p,Road way, V& on){
    auto h=crgame::sample(p);if(!h.valid())return false;
    if(way!=Road::Air && h.wet()!=(way==Road::Water))return false;
    on=p.unit()*(way==Road::Air?high(h.floor,h.sea)+18.f:way==Road::Water?h.sea:h.floor);
    return on.pos();
}
inline V portAt(V at){
    if(!at.pos())return {};
    V up=at.unit(),dir=creature::tangent(up,{1,0,0});
    for(float d=8;d<=38;d+=4){
        for(int i=0;i<16;++i){
            V spot=at+creature::turn(dir,up,i*creature::Pi/8)*d;
            auto h=crgame::sample(spot);if(h.valid() && h.depth()>1.4f)return spot.unit()*h.sea;
        }
    }
    return {};
}
inline V point(Town& town,Road road){
    if(!town.alive)return {};
    if(road==Road::Water)return town.open?town.port:V{};
    if(road==Road::Air){V out{};validSurface(town.at,road,out);return out;}
    return town.at;
}
inline bool direct(V a,V b,Road way){
    float len=dist(a,b);if(!a.pos() || !b.pos() || !creature::finite(len) || a.unit().dot(b.unit())<-.96f)return false;
    if(way==Road::Air)return true;
    int steps=limit(int(len/5)+2,2,110);
    V last=a;
    for(int i=1;i<=steps;i++){
        V sample=(a+(b-a)*(float(i)/steps)).unit()*a.len(),on{};
        if(!validSurface(sample,way,on) || (way==Road::Land && fabsf(last.len()-on.len())>4.5f))return false;
        last=on;
    }
    return true;
}
inline bool track(V a,V b,Road way,V& middle){
    if(direct(a,b,way)){middle=b;return true;}
    if(!a.pos() || !b.pos() || (a+b).len()<2)return false;
    V half=(a+b).unit()*a.len();
    V axis=creature::tangent(half.unit(),b-a).cross(half.unit());
    for(float side:{16.f,-16.f,36.f,-36.f,68.f,-68.f}){
        V p{};
        if(validSurface(half+axis*side,way,p) && direct(a,p,way) && direct(p,b,way)){
            middle=p;return true;
        }
    }
    return false;
}
inline bool clearSite(State& s,V p){
    V at{};if(!validSurface(p,Road::Land,at))return false;
    for(int i=0;i<s.cities;i++)if(s.towns[i].alive && dist(s.towns[i].at,at)<49.f)return false;
    for(auto& node:Simulator::GetData<Simulator::cCommodityNode>())if(live::alive(node.get()) && dist(crgame::v(node->mPosition),at)<19)return false;
    auto up=at.unit();auto dir=creature::tangent(up,{0,1,0});
    for(int i=0;i<16;++i){
        V spot=at+creature::turn(dir,up,i*creature::Pi/8)*12.f;
        auto h=crgame::sample(spot);
        if(!h.valid() || h.wet() || fabsf(h.floor-at.len())>4.2f)return false;
    }
    return true;
}
inline V stepSite(State& s,V center,int direction, float radius=65.f){
    if(!center.pos())return {};
    V up=center.unit(),front=creature::tangent(up,{0,1,0});
    for(int i=0;i<30;i++){
        float rad=(direction+i)*creature::Pi/15.f;
        V raw=center+creature::turn(front,up,rad)*radius;
        V p=district::land(raw);
        if(!clearSite(s,p))continue;
        V via{};if(track(center,p,Road::Land,via) || portAt(p).pos() || s.side(s.player)->era>=2)return p;
    }
    return {};
}
template<class Container,class Object>bool contains(const Container& data,Object* p){
    for(auto& obj:data)if(obj.get()==p)return true;
    return false;
}
template<class Container,class Object>void erase(Container& data,Object* p){
    for(auto it=data.begin();it!=data.end();){
        if(it->get()==p)it=data.erase(it);else ++it;
    }
}
inline Country* bind(State& s,Civ* c){
    if(!live::alive(c) || c->mID==None)return nullptr;
    auto* country=s.byNation(c->mID);
    if(!country){
        if(s.countries>=Countries)return nullptr;
        country=&s.nations[s.countries++];country->id=s.next();country->native=c->mID;
        country->era=limit(c->mVehicleTechLevel,0,2);
    }
    auto& p=*country;
    if(!c->mName.empty())wcsncpy_s(p.title,reinterpret_cast<const wchar_t*>(c->mName.c_str()),_TRUNCATE);
    p.people=crgame::key(c->mSpeciesKey);p.wealth=high(0,money(c));p.alive=!c->mSurrendered;
    if(c==own()){
        s.player=p.id;
        if(!s.body.ok())s.body=p.people;
    }
    return country;
}
inline void reconcileBuildings(Town& t,City* c){
    t.homes=t.mills=t.theatres=0;
    for(auto& obj:c->mBuildings){
        if(!live::alive(obj.get()) || !obj->mbIsOn || !obj->mbConnected)continue;
        switch(obj->GetNounID()){
        case Simulator::kBuildingHouse:++t.homes;break;
        case Simulator::kBuildingIndustry:++t.mills;break;
        case Simulator::kBuildingEntertainment:++t.theatres;break;
        }
    }
    t.rawMood=limit(c->mHappyCount-c->mUnhappyCount,-100,100);
    t.rawIncome=limit(c->mFinalIncome,0,10000000);
    if(c->mpCityHall)t.hall=crgame::key(c->mpCityHall->GetModelKey());
}
inline Town* bind(State& s,Country& side,City* c,Book& b){
    if(!live::alive(c) || c->mID==None || !crgame::v(c->mPosition).pos())return nullptr;
    auto* town=s.byTown(c->mID);
    if(!town){
        if(s.cities>=Cities)return nullptr;
        town=&s.towns[s.cities++];town->id=s.next();town->native=c->mID;
        town->at=crgame::v(c->mPosition);town->port=portAt(town->at);
        town->open=town->coast=town->port.pos();town->owner=side.id;
        if(side.capital==None)side.capital=town->id;
        if(side.id==s.player){town->custom=s.tradition;if(s.home==None)s.home=town->id;}
    }
    if(town->owner!=side.id){
        Id prior=town->owner;
        town->owner=side.id;town->changed=b.turn;town->opinion=0;town->converter=None;
        b.record(Cause::Conquest,side.id,town->id,0,Scope::Local,prior);
    }
    town->species=crgame::key(c->mSpeciesKey);town->alive=1;
    reconcileBuildings(*town,c);return town;
}
inline void connectAncestors(State& s,Book& b){
    for(int i=0;i<s.predecessors;i++){
        auto& old=s.past[i];if(old.matched)continue;
        float range=old.established?1.e7f:88.f;
        Town* nearest=nullptr;
        for(int j=0;j<s.cities;j++){
            auto& at=s.towns[j];
            if(!at.alive || at.ancestor!=None || at.owner==s.player)continue;
            auto* region=s.side(at.owner);
            if(!region || region->ancestor!=None || !region->alive)continue;
            bool same=old.species.ok() && at.species==old.species;
            float d=dist(old.at,at.at)+(same?0.f:old.established?100000.f:24.f);
            if(d<range){range=d;nearest=&at;}
        }
        if(!nearest)continue;
        auto* country=s.side(nearest->owner);if(!country)continue;
        nearest->ancestor=old.tribe;
        nearest->custom=old.custom>40?1:0;country->ancestor=old.tribe;
        country->settled=old.established;country->traditional=old.custom;
        if(old.established)cap(country->insight,2,50000);
        old.matched=1;old.city=nearest->id;
        auto* contact=s.pact(country->id,s.player);
        if(contact){
            auto was=district::Phase(old.treaty);
            if(was==district::Phase::Ally){contact->status=Agreement::Ally;contact->trust=44;}
            if(was==district::Phase::Pact){contact->status=Agreement::Trade;contact->trust=26;}
            if(was==district::Phase::War || was==district::Phase::Raid)contact->trust=-18;
            contact->reason=6;
        }
        b.record(Cause::Inheritance,old.tribe,nearest->id,old.custom,Scope::Local);
    }
}
inline Vehicle* bind(State& s,Country& side,Car* c,Book& b){
    if(!live::alive(c) || c->mbDead || c->mID==None || !crgame::v(c->mPosition).pos() ||
       !in(int(c->mLocomotion),0,2) || !in(int(c->mPurpose),0,2))return nullptr;
    auto* unit=s.unit(c->mID);
    if(!unit){
        for(int i=0;i<s.vehicles;i++)if(!s.units[i].active){unit=s.units+i;break;}
        if(!unit && s.vehicles<Units)unit=s.units+s.vehicles++;
        if(!unit)return nullptr;
        *unit=Vehicle{};unit->id=c->mID;unit->era=side.era;
        unit->owner=side.id;
        auto* town=c->mpNearestCity?s.byTown(c->mpNearestCity->mID):nullptr;
        unit->home=town && town->owner==side.id?town->id:side.capital;
    }
    if(unit->owner!=side.id){unit->order=Order::Wait;unit->owner=side.id;unit->group=0;unit->home=side.capital;}
    unit->at=crgame::v(c->mPosition);unit->role=Purpose(c->mPurpose);unit->road=Road(c->mLocomotion);
    unit->model=crgame::key(c->GetModelKey());unit->seen=b.second;unit->active=1;
    return unit;
}
inline void capital(State& s,Country& x){
    auto* old=s.city(x.capital);
    if(old && old->owner==x.id && old->alive)return;
    x.capital=None;
    int maxIncome=-1;
    for(int i=0;i<s.cities;i++){
        auto& t=s.towns[i];
        if(!t.alive || t.owner!=x.id)continue;
        if(t.revenue()>maxIncome){maxIncome=t.revenue();x.capital=t.id;}
    }
    if(s.player==x.id)s.home=x.capital;
}
inline bool observe(State& s,Book& b){
    auto* me=own();if(!me || me->mCities.empty())return false;
    for(int i=0;i<s.cities;i++)s.towns[i].alive=0;
    auto* player=bind(s,me);if(!player)return false;
    for(auto& raw:Simulator::GetData<Civ>()){
        auto* civ=raw.get();
        if(!live::alive(civ) || civ->mIsNeutral)continue;
        auto* side=bind(s,civ);if(!side)continue;
        for(auto& c:civ->mCities)if(c && c->mpCivilization.get()==civ)bind(s,*side,c.get(),b);
        for(auto& v:civ->mVehicles)bind(s,*side,v.get(),b);
    }
    for(int i=0;i<s.vehicles;i++)if(s.units[i].seen!=b.second && !find<Car>(s.units[i].id)){
        s.units[i].active=0;s.units[i].group=0;
    }
    for(int i=0;i<s.countries;i++){
        auto& country=s.nations[i];
        capital(s,country);
        if(country.capital==None && country.id!=s.player)country.alive=0;
    }
    if(!s.count(s.player))return false;
    if(!s.adopted){cap(player->insight,s.boost,50000);s.adopted=1;}
    connectAncestors(s,b);
    return true;
}
inline ModelTypes model(Building kind){
    if(kind==Building::Industry)return kBuildingIndustry;
    if(kind==Building::Arts)return kBuildingEntertainment;
    return kBuildingHouse;
}
inline ModelTypes model(Road road,Purpose role){
    const ModelTypes choices[][3]={{kVehicleMilitaryLand,kVehicleMilitaryWater,kVehicleMilitaryAir},
        {kVehicleCulturalLand,kVehicleCulturalWater,kVehicleCulturalAir},
        {kVehicleEconomicLand,kVehicleEconomicWater,kVehicleEconomicAir}};
    return choices[int(role)][int(road)];
}
inline Key design(Book& b,Civ* c,ModelTypes kind,Type type,bool allowSaved=true){
    if(allowSaved && b.archive.chosen[int(type)]){
        auto* record=b.archive.find(b.archive.chosen[int(type)]);
        if(record && record->compatible && record->owned &&
           record->editor==Editors::cEditor::GetEditorForAssetType(kind) && workshop::available(record->asset))return record->asset;
    }
    const auto* asset=c?c->mCultureSet.GetCreation(kind):nullptr;
    if(asset && workshop::available(crgame::key(*asset)))return crgame::key(*asset);
    return {};
}
inline bool permitted(State& s,Country& who,V at){
    if(!clearSite(s,at) || s.cities==Cities)return false;
    V harbor=portAt(at),via{};
    for(int i=0;i<s.cities;i++){
        auto& old=s.towns[i];if(!old.alive || old.owner!=who.id)continue;
        if(track(old.at,at,Road::Land,via) || (old.open && harbor.pos() && track(old.port,harbor,Road::Water,via)) ||
           (who.era>=2 && dist(old.at,at)<220.f))return true;
    }
    return false;
}
inline Block* createBuilding(City* c,Building type,Key key,V where,bool hall=false){
    if(!workshop::available(key) || !where.pos())return nullptr;
    Block* obj=nullptr;
    if(hall)obj=simulator_new<Simulator::cBuildingCityHall>();
    else if(type==Building::Homes)obj=simulator_new<Simulator::cBuildingHouse>();
    else if(type==Building::Industry)obj=simulator_new<Simulator::cBuildingIndustry>();
    else if(type==Building::Arts)obj=simulator_new<Simulator::cBuildingEntertainment>();
    if(!obj)return nullptr;
    obj->SetGameDataOwner(c);obj->SetOwnerCity1(c);obj->mpOwnerCity=c;
    obj->SetModelWorld(c->GetModelWorld());obj->mNormalModelKey=workshop::resource(key);
    obj->SetModelKey(obj->mNormalModelKey);
    obj->SetPosition(crgame::vectorOf(where));
    obj->SetOrientation(hall?c->mOrientation:obj->GetOrientationYawTowards(c->mPosition));
    obj->mbConnected=true;obj->SetIsOn(true);
    if(hall)c->mpCityHall=obj;
    if(!contains(c->mBuildings,obj))c->AddBuilding(obj,false);
    if(!hall && !contains(c->mBuildings,obj)){GameNounManager.DestroyInstance(obj);return nullptr;}
    return obj;
}
inline bool found(State& s,Country& side,Book& b,V site,Nav& n){
    auto* player=owner(&side);
    auto* origin=cityOf(s.city(side.capital));
    if(!player || !origin || !permitted(s,side,site)){n.say(L"Нужен ровный участок со связью",L"Find flat land with a supply link");return false;}
    Key model=design(b,player,kBuildingCityHall,Type::Building,false);
    if(!model.ok() && origin->mpCityHall)model=crgame::key(origin->mpCityHall->GetModelKey());
    if(!workshop::available(model)){n.say(L"Нужен проект ратуши в редакторе GA",L"Create a city hall design in GA");return false;}
    int cost=s.blueprint?900:1200;
    if(!paid(side,cost,n))return false;
    cCityPtr next=simulator_new<City>();
    if(!next){change(side,cost);n.failed();return false;}
    auto* c=next.get();
    c->SetGameDataOwner(player);c->mpCivilization=player;c->mSpeciesKey=player->mSpeciesKey;
    c->SetModelWorld(origin->GetModelWorld());c->SetPosition(crgame::vectorOf(site));
    c->SetOrientation(c->GetOrientationYawTowards(origin->mPosition));
    c->SetIsPlayerCity(side.id==s.player);
    c->mVehicleSpecialty=origin->mVehicleSpecialty;c->mAngle=0;c->mBuildingPlacementRadius=11.f;
    c->mHousingAmount=0;c->mCapturePercent=c->mConvertPercent=c->mBuyPercent=0.f;
    wchar_t place[40]{};swprintf_s(place,n.t(L"Поселение %d",L"Settlement %d"),s.cities+1);
    c->mName.assign(reinterpret_cast<const char16_t*>(place));
    auto dir=creature::tangent(site.unit(),crgame::v(origin->mPosition)-site);
    c->mBuildingsLayout.SetParameters(c->mPosition,11.f,crgame::vectorOf(dir),3.f);
    eastl::vector<Vec> sites;
    for(int i=0;i<8;i++){
        auto p=district::offset(site,creature::turn(dir,site.unit(),i*creature::Pi/4),11);
        if(p.pos())sites.push_back(crgame::vectorOf(p));
    }
    c->mBuildingsLayout.InitializeSlots(sites,3.f);
    if(sites.size()<5 || c->mID==None || !createBuilding(c,Building::Homes,model,site,true)){
        c->mpCivilization=nullptr;GameNounManager.DestroyInstance(c);change(side,cost);n.failed();return false;
    }
    if(!contains(player->mCities,c))player->mCities.push_back(c);
    auto* added=bind(s,side,c,b);
    if(!added){
        erase(player->mCities,c);
        if(c->mpCityHall)GameNounManager.DestroyInstance(c->mpCityHall.get());
        GameNounManager.DestroyInstance(c);change(side,cost);n.failed();return false;
    }
    c->mWaterFraction=added->coast?.25f:0.f;
    City::ProcessBuildingUpdate(c);
    s.blueprint=0;cap(side.insight,2,50000);b.record(Cause::Structure,side.id,added->id,-cost,Scope::Local);
    n.ok();return true;
}
inline void improve(State& s,Country& x,Town& town,Book& b,Building what,Nav& n){
    auto* c=cityOf(&town);auto* parent=owner(&x);
    if(!c || !parent || town.owner!=x.id){n.failed();return;}
    int cost=town.price(what);
    if(what==Building::Port){
        if(town.open || !town.coast || !town.port.pos()){n.failed();return;}
        if(!paid(x,cost,n))return;
        town.open=1;
    }else{
        auto key=design(b,parent,model(what),Type::Building);
        if(!key.ok()){n.say(L"Сначала сохрани проект здания",L"Save a building design first");return;}
        Simulator::cLayoutSlot* slot=nullptr;
        for(auto& place:c->mBuildingsLayout.mSlots){
            if(!place.mIsOccupied && !place.mpObject && district::land(crgame::v(place.mPosition)).pos()){slot=&place;break;}
        }
        if(!slot){n.fit();return;}
        V site=crgame::v(slot->mPosition);
        if(!paid(x,cost,n))return;
        auto* part=createBuilding(c,what,key,site);
        if(!part){change(x,cost);n.failed();return;}
        for(auto& place:c->mBuildingsLayout.mSlots)if(!place.mpObject && dist(crgame::v(place.mPosition),site)<.5f){
            bool linked=false;for(auto& it:c->mBuildingsLayout.mSlots)if(it.mpObject.get()==part)linked=true;
            if(!linked)place.SetObject(part);break;
        }
        City::ProcessBuildingUpdate(c);
        reconcileBuildings(town,c);town.morale=town.health();
    }
    cap(x.insight,1,50000);b.record(Cause::Structure,x.id,town.id,-cost,Scope::Local);n.ok();
}
struct Sampling {
    int accepted=0,reachable=0,rejected=0,frames=0;
    unsigned memory=0,worst=0,last=0;
    bool running=false,limited=false;
    void measure(){
        DWORD now=GetTickCount();
        if(last && now-last<1000u){worst=high(worst,unsigned(now-last));frames++;}
        last=now;
        if(frames%45)return;
        PROCESS_MEMORY_COUNTERS pm{};pm.cb=sizeof(pm);
        if(GetProcessMemoryInfo(GetCurrentProcess(),&pm,sizeof(pm)))memory=unsigned(pm.WorkingSetSize>>20);
        if(memory>1650 || (worst>240 && frames>=45))limited=true;
    }
    static Id digest(State& s){
        Id code=0;
        for(int i=0;i<s.cities;i++){
            const auto& t=s.towns[i];if(!t.alive)continue;
            auto* c=s.side(t.owner);
            if(!c || !c->alive || !cityOf(&s.towns[i]))return 0;
            code^=mix(mix(t.native,c->native),mix(t.id,c->capital));
        }
        return code;
    }
    static int connected(State& s){
        int total=0;
        for(int i=0;i<s.cities;++i){
            auto& t=s.towns[i];if(!t.alive)continue;
            auto* region=s.side(t.owner);
            auto* cap=region?s.city(region->capital):nullptr;
            if(!cap || !cap->alive)continue;
            V mid{};
            if(t.id==cap->id || track(t.at,cap->at,Road::Land,mid) ||
              (cap->open && t.open && track(t.port,cap->port,Road::Water,mid)) ||
              (region->era>=2 && track(t.at,cap->at,Road::Air,mid)))total++;
        }
        return total;
    }
    bool compare=false;
    V firstSite{};
    int coastal=0;
    bool sweep=false;
    void restore(State& s){
        if(!compare)return;
        if(!profile::session.practice){compare=false;return;}
        auto& m=s.checkpoint;
        if(m.loaded!=1){compare=false;return;}
        // Skip the first few partial lists while GA restores city members.
        if(s.count(None)<m.total && ++settling<18)return;
        compare=false;
        if(!m.fingerprint || m.fingerprint!=digest(s) || s.count(None)!=m.total || s.living()!=m.sides ||
            connected(s)!=m.total || m.memory>1650 || m.worst>240 || !m.memory || !m.worst){
            m.loaded=3;
            m.failed=m.failed?low(m.failed,m.total):m.total;
            limited=true;profile::mark("civ-census-rejected");return;
        }
        firstSite=m.firstSite;sweep=true;worst=m.worst;memory=m.memory;reachable=m.sites;coastal=m.coast;
        m.passed=high(m.passed,m.total);m.loaded=2;profile::mark("civ-census-accepted");
    }
    int settling=0;
    bool envelope(State& s){
        auto& m=s.checkpoint;int count=s.count(None);
        if(!profile::session.practice || limited || !firstSite.pos() || !sweep)return false;
        if(m.loaded!=2 || m.passed<count || m.total!=count || m.fingerprint!=digest(s))return false;
        return (!m.failed || count+1<m.failed) && s.cities<Cities;
    }
    void report(State& s){
        if(!profile::session.practice || !running || sweep || (!limited && accepted+rejected<180))return;
        auto& m=s.checkpoint;
        m.total=s.count(None);m.sides=s.living();m.coast=coastal;m.fingerprint=digest(s);
        m.firstSite=firstSite;m.connected=connected(s);m.memory=memory;m.worst=worst;m.sites=reachable;
        m.loaded=limited || m.connected!=m.total || !m.fingerprint?3:1;
        if(m.loaded==3)m.failed=m.failed?low(m.failed,m.total):m.total;
        running=false;sweep=true;
        profile::mark(m.loaded==1?"civ-census-save-required":"civ-census-stopped");
    }
    void inspect(State& s,V center,Country& x){
        if(!center.pos() || !running || limited || accepted+rejected>=180)return;
        int i=accepted+rejected;
        float angle=i*2.39996323f;
        V dir=creature::turn(creature::tangent(center.unit(),{0,1,0}),center.unit(),angle);
        auto p=district::land(center+dir*(46.f+(i%11)*12.f));
        if(!clearSite(s,p))++rejected;
        else{
            ++accepted;
            if(portAt(p).pos())++coastal;
            if(permitted(s,x,p)){++reachable;if(!firstSite.pos())firstSite=p;}
        }
        if(accepted+rejected==180)profile::mark("civ-scan-finished");
    }
};
}
