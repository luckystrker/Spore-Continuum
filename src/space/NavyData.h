#pragma once
#include "Atlas.h"
namespace galaxy {
constexpr int Modules=7;
enum class Hull:int {Shuttle,Explorer,Merchant,Fighter,Carrier};
enum class Part:int {Cargo,Ray,Rocket,Barrier,Drive,Lab,Hangar};
enum class VoyageType:int {Free,Trade,Survey,Roam,Return,Escort,Reserve,Raider};
enum class Formation:int {Follow,Protect,Focus,Back,Hold};
enum class Engagement:int {Idle,Travel,Space,Surface,Retreat,Finished};
enum class Outcome:int {Waiting,Won,Lost,Retreated,Resolved};
struct Stack {
    int quantity=0;
    // GA x86 aligns the 64-bit cost to eight bytes. Name the spare word so
    // resetting an empty stack can't serialize uninitialized stack memory.
    uint32_t reserved=0;
    int64_t basis=0;
    Id origin=None,empire=None;
    bool valid()const{return in(quantity,0,10000) && basis>=0 && basis<=10000000000LL && (quantity || !basis);}
    int64_t value(int n)const{return quantity>0?basis*limit(n,0,quantity)/quantity:0;}
    bool add(int n,int64_t cost,Id place,Id who){
        if(!in(n,1,10000-quantity) || cost<0 || cost>10000000000LL-basis)return false;
        if(!quantity){origin=place;empire=who;}
        else{if(origin!=place)origin=Stationary;if(empire!=who)empire=Stationary;}
        quantity+=n;basis+=cost;return true;
    }
    bool take(int n){
        if(!in(n,1,quantity))return false;
        basis-=value(n);quantity-=n;if(!quantity)*this=Stack{};
        return true;
    }
    bool move(Stack& target,int n){
        if(&target==this || !in(n,1,quantity) || !target.add(n,value(n),origin,empire))return false;
        return take(n);
    }
};
static_assert(sizeof(Stack)==24 && offsetof(Stack,basis)==8,"Keep the version 1 cargo layout");
struct Hold {
    Stack goods[Goods]{};
    Id samples[12]{};
    int used()const{int num=0;for(auto& x:goods)num+=x.quantity;for(Id id:samples)if(id)++num;return num;}
    int sample(Id kind)const{for(int j=0;j<12;++j)if(samples[j]==kind)return j;return -1;}
    bool put(Id kind){int j=sample(0);if(j<0 || !kind || kind==None)return false;samples[j]=kind;return true;}
    bool valid()const{for(auto& x:goods)if(!x.valid())return false;return true;}
};
inline int slots(Hull k){
    const int base[]={4,7,8,7,12};return base[int(k)];
}
inline int price(Hull k){
    const int base[]={1500,6500,8500,11500,38000};return base[int(k)];
}
inline int tierCost(Part k){
    const int base[]={450,1250,1900,950,900,1750,2800};return base[int(k)];
}
inline int tierSpace(Part k){return k==Part::Rocket || k==Part::Hangar || k==Part::Lab?2:1;}
struct Ship {
    Id id=None,owner=None,at=None,captain=None,assignment=None,carrier=None,policy=None,destination=None;
    Id port=None,lastOrder=None,insuredTo=None;
    Key design{};
    Hull hull=Hull::Explorer;
    VoyageType duty=VoyageType::Free;
    Hold hold{};
    int installed[Modules]{};
    int loan=0,premium=0,cost=0,reward=0,stops=0;
    int alive=1,sold=0,damaged=0,health=100,shield=0,energy=100,defending=0,defenseTime=0;
    int gunWait=0,rocketWait=0,boostWait=0,evade=0,down=0,insured=0,reported=0,value=0,drift=0,prize=0;
    uint32_t due=0,arrived=0;
    int level(Part what)const{return installed[int(what)];}
    int capacity()const{return (hull==Hull::Merchant?52:hull==Hull::Carrier?75:hull==Hull::Fighter?9:18)+level(Part::Cargo)*22;}
    int room()const{return high(0,capacity()-hold.used());}
    int shields()const{return 30*level(Part::Barrier);}
    int damage(Part kind)const{return (kind==Part::Rocket?24:11)*level(kind)+(hull==Hull::Fighter?3:0);}
    int maxEnergy()const{return hull==Hull::Carrier?180:hull==Hull::Explorer?140:100;}
    int load()const{
        int spaces=0;
        for(int i=0;i<Modules;++i)spaces+=installed[i]*tierSpace(Part(i));
        return spaces;
    }
    bool accepts(Part part)const{
        if(level(part)>=3 || load()+tierSpace(part)>slots(hull))return false;
        if(part==Part::Hangar)return hull==Hull::Carrier && level(part)<2;
        if(part==Part::Lab)return hull==Hull::Carrier || hull==Hull::Explorer;
        if(part==Part::Rocket)return hull==Hull::Fighter || hull==Hull::Carrier;
        if(part==Part::Ray && hull==Hull::Merchant)return level(part)<1;
        return true;
    }
    bool idle()const{return alive && !sold && duty==VoyageType::Free && assignment==None && captain==None && carrier==None;}
    bool valid()const{
        if(!in(int(hull),0,4) || !in(int(duty),0,7) || !bit(alive) || !bit(sold) || (sold && alive) ||
           !bit(insured) || !bit(reported) || !bit(defending) || !in(health,0,100) || !hold.valid() ||
           carrier==id || (carrier!=None && hull==Hull::Carrier))return false;
        for(int v:installed)if(!in(v,0,3))return false;
        return load()<=slots(hull) && hold.used()<=capacity() && in(shield,0,shields()) && in(energy,0,maxEnergy()) &&
            in(gunWait,0,60000) && in(rocketWait,0,60000) && in(boostWait,0,60000) && in(evade,0,8000) && balance(value);
    }
};
struct Station {
    Id id=None,system=None,owner=None,company=None,anchor=None;
    V pos{};
    Key design{};
    Id marker=None,constructor=None,visit=None,guest=None,parts[4]{None,None,None,None};
    V entry{},user{};int visits=0;uint32_t lastPaid=0;
    int alive=1,level=1,health=100,market=1,yard=0,lab=0,layout=0,guard=2;
    Hold stores{};
    bool valid()const{return system!=None && owner!=None && pos.good() && bit(alive) && in(level,1,5) && in(health,0,100) &&
        bit(market) && bit(yard) && bit(lab) && in(layout,0,5) && stores.valid() && in(guard,0,20);}
};
struct Wing {
    Id id=None,ship=None,ally=None,guard=None;
    Formation formation=Formation::Follow;
    int health=100,active=1,number=0;
    Id noun=None,anchor=None;int nativeEscort=0;V hold{};
    Key model{};
    bool valid()const{return in(int(formation),0,4) && in(health,0,100) && bit(active) && (ship!=None || ally!=None);}
};
struct Armada {
    Id id=None,owner=None,home=None,at=None,to=None,escort=None,recipient=None,context=None;
    Order task=Order::Stay;
    Engagement stage=Engagement::Idle;
    uint32_t due=0,changed=0,paid=0;
    int manual=0,size=0,reserve=0,count=0,active=1,called=0;
    int health[12]{};
    Id units[12]{},identity[12]{},orderId=None,victim=None,port=None;
    int garrison=0,resisted=0,siege=0,arrival=0,recalled=0;
    int living()const{int n=0;for(int i=0;i<size;i++)if(health[i]>0)n++;return n;}
    bool valid()const{
        if(!in(size,0,12) || !bit(manual) || !bit(active) || !bit(called) ||
           !in(int(stage),0,5) || !in(int(task),0,int(Order::Scout)))return false;
        for(int x:health)if(!in(x,0,100))return false;return true;
    }
};
struct Prize {
    Id id=None,key=None,enemy=None,at=None,ship=None,mission=None;
    Key design{};
    Outcome result=Outcome::Waiting;
    Id officer=None,world=None,sourceUnit=None,sourceFleet=None,sourceShip=None;
    int enemies=0,crew=0,roll=0,health=0,offer=0,handled=0,playing=0,attempt=0,equipment=0;
    bool valid()const{return in(int(result),0,4) && bit(offer) && bit(handled) && bit(playing) &&
        in(roll,0,99) && in(health,0,100) && in(crew,0,200) && in(enemies,0,200);}
};
struct Loss {
    Id hull=None,policy=None,port=None,ship=None;
    Id event=None;int pending=0,paid=0,units=0,amount=0,arrived=0;
    bool valid()const{return bit(pending) && bit(paid) && balance(amount) && in(units,0,500);}
};
struct Navy {
    List<Ship,96> ships{};
    List<Station,64> stations{};
    List<Wing,12> formation{};
    List<Armada,72> fleets{};
    Prize prize{};
    Loss loss{};
    Id active=None,base=None,returnPort=None,inside=None,aboard=None,lastTarget=None,tag=None,carrierCrew=None;
    int loose[Modules]{};
    int initialized=0,garage=0,activeModels=0,insidePlace=0;
    Id homePort=None,previous=None,guarded=None,selectedArmada=None;
    Key firstDesign{};
    int weapons=0,hits=0,raids=0,losses=0,missionKills=0,escapePod=0;
    uint32_t lastBattle=0;
    Ship* issue(Id fresh){
        if(!ships.full())return ships.add(fresh);
        for(auto& c:ships)if(!c.alive && c.id!=loss.ship && c.id!=prize.ship && c.id!=prize.sourceShip && c.id!=base &&
            c.id!=active && c.assignment==None && !occupied(c.id)){c=Ship{};c.id=fresh;return &c;}
        return nullptr;
    }
    Ship* flying(){auto* c=ships.get(active);return c && c->alive?c:nullptr;}
    Ship* carrier(){auto* c=ships.get(base);return c && c->alive && c->hull==Hull::Carrier?c:nullptr;}
    Station* post(Id star){for(auto& s:stations)if(s.alive && s.system==star)return &s;return nullptr;}
    int occupied(Id captain)const{
        int total=0;for(auto& s:ships)if(s.alive && s.carrier==captain)total++;
        return total;
    }
    bool valid()const{
        if(!ships.valid() || !stations.valid() || !formation.valid() || !fleets.valid() ||
           !prize.valid() || !loss.valid() || !bit(initialized))return false;
        for(int n:loose)if(!in(n,0,300))return false;
        if(active!=None && (!ships.get(active) || !ships.get(active)->alive))return false;
        for(auto& x:ships)if(x.alive && x.carrier!=None && (!ships.get(x.carrier) || ships.get(x.carrier)->hull!=Hull::Carrier))return false;
        return true;
    }
};
}
