#pragma once
#include "Forces.h"
namespace nations {
inline bool treaty(State& s,Country& state,Country& peer,Agreement kind,Book& b,int reason=1){
    auto* a=owner(&state);auto* c=owner(&peer);
    auto* rule=s.pact(state.id,peer.id);
    if(!a || !c || !rule || rule->status==kind)return false;
    if(kind==Agreement::War && rule->safe())return false;
    if(kind==Agreement::Trade && (rule->status==Agreement::War || rule->trust<-25))return false;
    if(kind==Agreement::Ally && (rule->status==Agreement::War || rule->trust<15 || !rule->open()))return false;
    if(kind==Agreement::Peace && rule->status!=Agreement::War && rule->status!=Agreement::Embargo)return false;
    if(kind==Agreement::Embargo && rule->status==Agreement::War)return false;
    rule->status=kind;rule->issuer=state.id;rule->reason=reason;
    rule->expires=kind==Agreement::Peace?b.turn+12:kind==Agreement::Embargo?b.turn+18:0;
    rule->trust=limit(rule->trust+(kind==Agreement::War?-35:kind==Agreement::Embargo?-14:kind==Agreement::Ally?10:4),-100,100);
    if(kind!=Agreement::War){
        for(int i=0;i<s.vehicles;i++){
            auto& v=s.units[i];if(!v.active || !rule->contains(v.owner))continue;
            auto* target=s.city(v.target);
            if(!target || target->owner!=rule->partner(v.owner))continue;
            if(v.order==Order::Strike || v.order==Order::Block || (kind==Agreement::Embargo && v.order==Order::Preach)){
                halt(v);order(s,v,nullptr,Order::Return);
            }
        }
    }
    if(Simulator::cRelationshipManager::Get() && a->mPoliticalID!=None && c->mPoliticalID!=None){
        Id effect=kind==Agreement::War?Simulator::kRelationshipEventDeclaredWar:
            kind==Agreement::Embargo?Simulator::kRelationshipEventBrokeDeal:
            kind==Agreement::Ally?Simulator::kRelationshipEventJoinedAlliance:
            kind==Agreement::Trade?Simulator::kRelationshipEventTrade:Simulator::kRelationshipEventGift;
        RelationshipManager.ApplyRelationship(a->mPoliticalID,c->mPoliticalID,effect,.8f);
        RelationshipManager.ApplyRelationship(c->mPoliticalID,a->mPoliticalID,effect,.8f);
    }
    b.record(kind==Agreement::War?Cause::Struggle:Cause::Accord,state.id,peer.id,int(kind),Scope::Local);
    return true;
}
inline void clean(State& s,Country& retired){
    for(int i=0;i<s.pairs;i++){
        auto& rel=s.treaties[i];if(!rel.contains(retired.id))continue;
        rel.status=Agreement::Open;rel.expires=rel.paid=0;rel.trust=0;rel.issuer=None;
    }
    retired.capital=None;retired.alive=0;
}
inline void transferUnit(State& s,Vehicle& unit,Country& previous,Country& next){
    auto* c=vehicleOf(&unit);auto* from=owner(&previous);auto* to=owner(&next);
    if(!c || !from || !to)return;
    cVehiclePtr held=c;
    halt(unit);unit.group=0;
    erase(from->mVehicles,c);erase(from->mSelectableObjectVector,c);
    if(!contains(to->mVehicles,c))to->mVehicles.push_back(c);
    if(!contains(to->mSelectableObjectVector,c))to->mSelectableObjectVector.push_back(c);
    c->SetGameDataOwner(to);c->SetIsSelected(false);
    unit.owner=next.id;
    if(auto* t=s.city(unit.home))if(t->owner==next.id)return;
    unit.home=next.capital;
}
inline bool handover(State& s,Town& town,Country& next,Book& b,bool voluntary,bool force=false){
    if(!town.alive || town.owner==next.id || (!force && town.changed && b.turn<=town.changed+4))return false;
    auto* prior=s.side(town.owner);auto* old=owner(prior);auto* fresh=owner(&next);auto* city=cityOf(&town);
    if(!old || !fresh || !city || city->mpCivilization.get()!=old || !contains(old->mCities,city) || contains(fresh->mCities,city))return false;
    if(prior->id==s.player && s.count(prior->id)<=1 && voluntary)return false;
    cCityPtr held=city;
    fresh->mCities.push_back(city);erase(old->mCities,city);
    erase(old->mSelectableObjectVector,city);
    if(!contains(fresh->mSelectableObjectVector,city))fresh->mSelectableObjectVector.push_back(city);
    city->SetGameDataOwner(fresh);city->mpCivilization=fresh;city->SetIsPlayerCity(s.player==next.id);
    city->mCaptureID=city->mBuyID=city->mConvertID=None;
    city->mCapturePercent=city->mBuyPercent=city->mConvertPercent=0;
    for(auto& house:city->mBuildings)if(live::alive(house.get()))house->SetPoliticalID(fresh->mPoliticalID);
    if(city->mpCityHall)city->mpCityHall->SetPoliticalID(fresh->mPoliticalID);
    town.owner=next.id;town.opinion=0;town.converter=None;town.changed=b.turn;
    town.fort=voluntary?75:35;town.unrest=voluntary?0:3;
    if(voluntary)cap(next.conversion,1,10000000);else cap(next.victories,1,10000000);
    capital(s,*prior);capital(s,next);
    for(int i=0;i<s.vehicles;++i){
        auto& unit=s.units[i];
        if(!unit.active)continue;
        if(unit.target==town.id && unit.order!=Order::Deliver)halt(unit);
        if(unit.owner!=prior->id)continue;
        if((voluntary && town.id==unit.home) || prior->capital==None)transferUnit(s,unit,*prior,next);
        else if(unit.home==town.id)unit.home=prior->capital;
    }
    if(prior->capital==None){
        int sum=money(old);
        if(sum>0)wire(*prior,next,sum);
        old->mSurrendered=true;clean(s,*prior);
    }
    City::ProcessBuildingUpdate(city);
    b.record(voluntary?Cause::Union:Cause::Conquest,next.id,town.id,0,Scope::Local,prior->id);
    return true;
}
inline bool separate(State& s,Town& t,Book& b){
    auto* country=s.side(t.owner);
    auto* from=owner(country);
    if(!from || s.countries>=Countries || s.count(t.owner)<2 || t.id==country->capital || !cityOf(&t))return false;
    cCivilizationPtr created=simulator_new<Civ>();
    if(!created || created->mID==None)return false;
    auto* child=created.get();
    child->mSpeciesKey=from->mSpeciesKey;child->mVehicleTechLevel=from->mVehicleTechLevel;
    child->mPrimaryColor=from->mPrimaryColor;child->mWealth=0;
    child->mInitialized=true;child->mIsNeutral=false;child->mIsPlayerOwned=false;child->mSurrendered=false;
    child->mName=cityOf(&t)->mName;
    child->mCultureSet.mModelTypeToKeyMap=from->mCultureSet.mModelTypeToKeyMap;
    if(child->mPoliticalID==None || child->mPoliticalID==from->mPoliticalID)child->SetPoliticalID(child->mID);
    auto* fresh=bind(s,child);
    int share=money(from)/s.count(t.owner);
    if(!fresh || (share && !wire(*country,*fresh,share)) || !handover(s,t,*fresh,b,true,true)){
        if(fresh && money(child)>0)wire(*fresh,*country,money(child));
        if(fresh && fresh==s.nations+s.countries-1){*fresh=Country{};--s.countries;}
        GameNounManager.DestroyInstance(child);return false;
    }
    fresh->era=country->era;fresh->insight=country->insight/3;country->insight-=fresh->insight;
    fresh->traditional=country->traditional;fresh->capital=t.id;
    b.record(Cause::Separation,fresh->id,country->id,share,Scope::Local);
    auto* rel=s.pact(fresh->id,country->id);if(rel){rel->trust=18;rel->status=Agreement::Trade;}
    return true;
}
inline bool unite(State& s,Country& core,Country& peer,Book& b){
    auto* link=s.pact(core.id,peer.id);
    if(!link || link->status!=Agreement::Ally || link->trust<35 || peer.id==s.player || !owner(&core) || !owner(&peer))return false;
    int count=s.count(peer.id);
    if(!count || int64_t(core.wealth)+peer.wealth>MaximumBalance)return false;
    for(int i=0;i<s.cities;++i){
        auto& t=s.towns[i];if(t.owner!=peer.id || !t.alive)continue;
        auto* raw=cityOf(&t);
        if(!raw || raw->mpCivilization.get()!=owner(&peer) || !contains(owner(&peer)->mCities,raw) || contains(owner(&core)->mCities,raw))
            return false;
    }
    for(int i=0;i<s.cities;++i){
        auto& t=s.towns[i];
        if(t.owner==peer.id && t.alive && !handover(s,t,core,b,true,true))return false;
    }
    cap(core.insight,peer.insight,50000);peer.insight=0;
    b.record(Cause::Union,core.id,peer.id,count,Scope::Local);return true;
}
inline int pressure(State& s,Town& city,Country& source){
    auto* relation=s.pact(source.id,city.owner,false);
    if(!city.alive || city.owner==source.id || (relation && !relation->open()))return 0;
    return limit(11-city.morale/10+source.era-city.theatres-int(city.custom>0)*2,1,18);
}
inline bool influence(State& s,Town& town,Country& who,int gain,Book& b){
    if(!town.alive || town.owner==who.id || !gain || (town.changed && b.turn-town.changed<=4))return false;
    if(town.converter!=None && town.converter!=who.id){
        cap(town.opinion,-gain);
        if(town.opinion==0)town.converter=None;
        return true;
    }
    int old=town.opinion;
    town.converter=who.id;cap(town.opinion,gain);
    if(old<65 && town.opinion>=65){town.defended=b.turn+3;b.record(Cause::Threat,town.id,who.id,town.opinion,Scope::Local);}
    if(auto* c=cityOf(&town)){
        auto* source=owner(&who);
        if(source){
            c->mConvertID=source->mPoliticalID;
            c->mConvertPercent=low(.98f,town.opinion*.01f);
        }
    }
    return true;
}
inline bool summit(State& s,Country& x,Town& place,Book& b){
    int net=pressure(s,place,x);
    if(!net || !change(x,-90))return false;
    if(!influence(s,place,x,net*2,b)){change(x,90);return false;}
    cap(x.insight,1,50000);return true;
}
inline void warFront(State& s,Vehicle& v,Town& t,Book& b){
    auto* car=vehicleOf(&v);auto* country=s.side(v.owner);
    if(!car || !country)return;
    bool hostile=engaged(s.pact(v.owner,t.owner,false));
    if((v.order==Order::Strike || v.order==Order::Block) && !hostile){halt(v);return;}
    if(v.order==Order::Preach && !s.legal(v.owner,t.owner)){halt(v);return;}
    if(!v.stock){
        if(!order(s,v,nullptr,Order::Return))halt(v);
        return;
    }
    if(v.order==Order::Guard || v.order==Order::Block)hit(s,v,car,None,b);
    bool near=dist(v.at,v.dest)<(v.road==Road::Air?24:16);
    if(!near || v.waiting>0)return;
    if(v.order==Order::Return || v.order==Order::Travel){halt(v);return;}
    if(v.order==Order::Preach){
        if(!influence(s,t,*country,pressure(s,t,*country),b))halt(v);
        else{cap(v.stock,-7);v.waiting=4;}
    }
    if(v.order==Order::Strike && v.ammo){
        if(hit(s,v,car,t.owner,b)){v.waiting=2;return;}
        cap(t.fort,-high(1,(v.supplied()?12:5)+v.era*2-t.mills));--v.ammo;cap(v.stock,-9);v.waiting=4;
        if(auto* city=cityOf(&t)){city->mCaptureID=car->mPoliticalID;city->mCapturePercent=low(.98f,(100-t.fort)*.01f);}
        if(!t.fort){handover(s,t,*country,b,false);halt(v);}
    }
}
inline Car* transport(State& s,Line& l,Town& start,Town& end,Road road){
    Vehicle* found=nullptr;float closest=100000.f;
    for(int i=0;i<s.vehicles;i++){
        auto& v=s.units[i];if(!v.active || v.owner!=start.owner || v.role!=Purpose::Trade ||
            v.road!=road || v.group || (v.order!=Order::Wait && v.id!=l.carrier) || (assigned(s,v.id) && v.id!=l.carrier))continue;
        V via{};if(!track(point(start,road),point(end,road),road,via) || !track(v.at,point(start,road),road,via))continue;
        float d=dist(v.at,point(start,road));
        if(d<closest && vehicleOf(&v)){closest=d;found=&v;}
    }
    if(!found)return nullptr;
    auto* was=s.unit(l.carrier);if(was && was!=found)halt(*was);
    l.carrier=found->id;l.road=road;found->order=Order::Deliver;
    return vehicleOf(found);
}
inline void disconnect(State& s,Line& l){
    if(auto* v=s.unit(l.carrier))if(v->order==Order::Deliver)halt(*v);
    auto* t=s.city(l.from);
    if(l.cargo && t && t->alive)cap(t->spice,l.cargo,1000);
    l.cargo=0;l.active=0;l.carrier=None;l.returning=0;l.problem=Halt::Closed;
}
inline Line* connect(State& s,Town& start,Town& end,Road road,Nav& n){
    if(start.id==end.id || start.owner!=s.player || !s.legal(start.owner,end.owner)){n.failed();return nullptr;}
    Line* vacant=nullptr;
    for(int i=0;i<s.lines;i++){
        auto& link=s.routes[i];
        if(!link.active){vacant=&link;continue;}
        if((link.from==start.id && link.to==end.id) || (link.from==end.id && link.to==start.id)){n.busy();return nullptr;}
    }
    if(!vacant && s.lines>=Routes){n.fit();return nullptr;}
    V path{};
    if(!track(point(start,road),point(end,road),road,path)){n.say(L"Нет пути по этой среде",L"Route inaccessible for this vehicle");return nullptr;}
    Line draft{};draft.id=s.next();draft.from=start.id;draft.to=end.id;
    if(!transport(s,draft,start,end,road)){n.say(L"Нужен свободный торговый транспорт",L"Free trade vehicle required");return nullptr;}
    if(!vacant)vacant=s.routes+s.lines++;
    *vacant=draft;n.ok();return vacant;
}
inline void shipping(State& s,Line& l,Book& b){
    if(!l.active)return;
    auto* src=s.city(l.from);auto* dst=s.city(l.to);
    if(!src || !dst || !src->alive || !dst->alive){disconnect(s,l);return;}
    auto* from=s.side(src->owner);auto* to=s.side(dst->owner);
    if(!from || !to || !from->alive || !to->alive){disconnect(s,l);return;}
    auto* v=s.unit(l.carrier);auto* c=vehicleOf(v);
    if(v && (!c || v->owner!=src->owner)){
        if(l.cargo)b.record(Cause::Loss,l.id,l.carrier,l.cargo,Scope::Local);
        l.carrier=None;l.cargo=0;l.returning=0;v=nullptr;c=nullptr;
    }
    if(!s.legal(src->owner,dst->owner)){
        if(c && l.problem!=Halt::Sanctions)c->StopMovement();
        l.problem=Halt::Sanctions;return;
    }
    bool closed=l.road==Road::Water && (!src->open || !dst->open || besieged(s,*src) || besieged(s,*dst));
    if(closed){
        if(c && l.problem!=Halt::Closed)c->StopMovement();
        // Replacement transport must physically collect a returned shipment.
        if(!l.backup){l.problem=Halt::Closed;return;}
        if(c && l.cargo){
            if(dist(v->at,src->port)>15.f){
                if(!v->waiting)move(c,*v,src->port);
                l.problem=Halt::Closed;return;
            }
            cap(src->spice,l.cargo,1000);l.cargo=0;
        }
        c=transport(s,l,*src,*dst,Road::Land);
        if(!c){l.problem=Halt::Closed;return;}
        l.returning=0;
    }
    if(!c)c=transport(s,l,*src,*dst,l.road);
    v=s.unit(l.carrier);
    if(!v || !c){l.problem=Halt::Missing;return;}
    Town* end=l.cargo && !l.returning?dst:src;
    V dest=point(*end,l.road);
    if(!dest.pos()){l.problem=Halt::NoRoad;return;}
    if(dist(v->at,dest)>14.f){
        if(!v->waiting && !move(c,*v,dest)){l.problem=Halt::NoRoad;return;}
        l.problem=Halt::Moving;return;
    }
    if(l.returning){l.returning=0;l.wait=3;}
    if(l.wait){--l.wait;l.problem=Halt::Waiting;return;}
    if(!l.cargo){
        if(!src->spice){l.problem=Halt::NoGoods;return;}
        l.cargo=low(3+from->era,src->spice);src->spice-=l.cargo;++l.generation;
        v->waiting=0;l.problem=Halt::Moving;return;
    }
    if(l.settled>=l.generation){l.cargo=0;l.returning=1;return;}
    auto* deal=s.pact(src->owner,dst->owner,false);
    int income=l.cargo*(28+int(src->owner!=dst->owner)*18+int(deal && deal->status==Agreement::Trade)*10);
    if(!change(*from,income))return;
    // Posted once per cargo generation, independent of the GA partner list.
    l.settled=l.generation;l.cargo=0;l.returning=1;l.problem=Halt::Moving;v->waiting=0;
    cap(from->delivered,1,10000000);cap(from->insight,1,50000);
    if(deal){deal->trust=limit(deal->trust+3,-100,100);change(*to,income/5);}
    b.record(Cause::Convoy,l.from,l.to,income,Scope::Local,l.id);
}
inline void activity(State& s,Book& b,Id pilot){
    for(int i=0;i<s.vehicles;i++){
        auto& v=s.units[i];auto* car=vehicleOf(&v);if(!car)continue;
        if(v.waiting>0)--v.waiting;
        if((b.second+i)%4==0)provision(s,v,car);
        if(v.id==pilot || v.order==Order::Deliver || v.order==Order::Wait)continue;
        auto* town=s.city(v.target);
        if(!town || !town->alive){halt(v);continue;}
        if(dist(v.at,v.dest)>14 && !v.waiting && !move(car,v,v.dest)){halt(v);continue;}
        warFront(s,v,*town,b);
    }
    for(int j=0;j<s.lines;j++)shipping(s,s.routes[j],b);
}
inline void cycle(State& s,Book& b){
    for(int i=0;i<s.pairs;i++){
        auto& rel=s.treaties[i];
        auto* a=s.side(rel.first);auto* c=s.side(rel.second);
        if(!a || !c || !a->alive || !c->alive || (rel.expires && rel.expires<=b.turn)){
            rel.status=Agreement::Open;rel.expires=0;
        }
    }
    for(int i=0;i<s.countries;i++)s.nations[i].income=0;
    for(int i=0;i<s.cities;i++){
        auto& t=s.towns[i];auto* owner=s.side(t.owner);
        if(!t.alive || !owner || !owner->alive)continue;
        t.trade=0;
        for(int j=0;j<s.lines;j++){
            auto& line=s.routes[j];
            if(line.active && line.problem==Halt::Moving && (line.from==t.id || line.to==t.id))++t.trade;
        }
        if(t.ritual)--t.ritual;
        t.morale=t.health();
        if(t.morale>=60 && t.unrest>0)--t.unrest;
        if(auto* c=cityOf(&t)){
            c->mbPartyOn=t.ritual>0;
            if(t.morale<20)c->mbRiotOn=true;
            else if(t.morale>=55)c->mbRiotOn=false;
        }
        if(t.fort<100 && t.morale>=40 && !besieged(s,t))cap(t.fort,3+owner->era);
        int mined=0;
        for(auto& spot:Simulator::GetData<Simulator::cCommodityNode>()){
            auto* raw=nations::owner(owner);
            if(!raw || !live::alive(spot.get()) || !spot->mbMineInitialized || spot->mPoliticalID!=raw->mPoliticalID)continue;
            if(dist(crgame::v(spot->mPosition),t.at)<=90.f)++mined;
        }
        cap(t.spice,1+mined*2+t.mills,1000);
        // The native building economy remains in GA. Pay only the extra
        // marginal contribution managed by Continuum.
        int extra=high(0,t.revenue()-low(t.revenue(),t.rawIncome)+t.trade*2);
        if(extra && change(*owner,extra))owner->income+=extra;
        if(t.morale>=60 && (t.mills || t.theatres) && b.turn%3==0)cap(owner->insight,1,50000);
        if(t.opinion>=100 && t.converter!=None && b.turn>=t.defended){
            auto* other=s.side(t.converter);
            if(other && other->alive && t.morale<66 && s.legal(other->id,t.owner))
                handover(s,t,*other,b,true);
            else cap(t.opinion,-15);
        }else if(t.opinion>0 && t.morale>65)cap(t.opinion,-5);
        if(t.morale<=20 && ++t.advance>=9){t.advance=0;separate(s,t,b);}
        else if(t.morale>20)t.advance=0;
    }
    if(s.countries<2)return;
    auto& ai=s.nations[b.turn%unsigned(s.countries)];
    if(!ai.alive || ai.id==s.player)return;
    Country* other=nullptr;
    for(int i=0;i<s.countries;i++){
        auto& possible=s.nations[(i+int(b.roll(unsigned(s.countries))))%s.countries];
        if(possible.id!=ai.id && possible.alive && possible.capital!=None){other=&possible;break;}
    }
    if(!other)return;
    auto* capitalCity=s.city(other->capital);
    if(!capitalCity)return;
    auto* accord=s.pact(ai.id,other->id);if(!accord)return;
    auto* raw=owner(&ai);auto* peer=owner(other);if(!raw || !peer)return;
    int affinity=district::mood(raw->mPoliticalID,peer->mPoliticalID);
    if(accord->status==Agreement::War){
        if(affinity>=0 && ai.wealth<300)treaty(s,ai,*other,Agreement::Peace,b,4);
        else for(int i=0;i<s.vehicles;i++){
            auto& v=s.units[i];
            if(v.owner==ai.id && v.active && v.order==Order::Wait && v.role==Purpose::Military){
                order(s,v,capitalCity,capitalCity->open && v.road==Road::Water?Order::Block:Order::Strike);break;
            }
        }
    }else if(affinity<-45 && !accord->safe())treaty(s,ai,*other,Agreement::War,b,3);
    else if(affinity>25 && accord->status==Agreement::Open)treaty(s,ai,*other,Agreement::Trade,b,2);
    else if(capitalCity->morale<50 && ai.wealth>630)summit(s,ai,*capitalCity,b);
}
}
