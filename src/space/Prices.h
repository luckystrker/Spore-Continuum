#pragma once
#include "Society.h"
namespace galaxy {
inline const wchar_t* goodName(int good,Nav& n){
    const wchar_t* ru[]={L"Красная",L"Синяя",L"Жёлтая",L"Зелёная",L"Розовая",L"Фиолетовая",L"Лекарства",L"Оборудование"};
    const wchar_t* en[]={L"Red",L"Blue",L"Yellow",L"Green",L"Pink",L"Purple",L"Medicine",L"Equipment"};
    return n.en?en[good]:ru[good];
}
inline int basePrice(int g){
    constexpr int price[]={110,245,165,310,360,485,210,345};
    return in(g,0,Goods-1)?price[g]:0;
}
inline int storage(const World& w){return limit(20+14*w.colony.settlements+2*w.colony.facilities,20,900);}
inline int localCost(const World& w,int g,int quantity,bool ask){
    const auto& d=w.store;
    int target=d.demand[g];
    int scarcity=limit(5*(target-quantity),-53,135);
    int stress=(g>=Medicine?d.war:0)+(g==Medicine?d.shortage:0)+d.shock;
    int percent=limit(100+scarcity+stress-(g==w.spice?21:0),32,270);
    // The two directions use exactly the same inventory level. Combined
    // with the spread this rules out a profitable immediate round trip.
    int mid=basePrice(g)*percent/100;
    return ask?(mid*109+99)/100:high(1,mid*91/100);
}
inline bool contraband(Atlas& a,World& w,int good,Id origin=None){
    auto* e=a.faction(w.owner);if(!e || !in(good,0,Goods-1))return false;
    auto* from=a.faction(origin);
    bool exempt=e->passage && from && from->passage;
    if(!exempt && (e->embargo&(1<<good)))return true;
    if(origin==None || origin==e->id)return false;
    auto* d=a.bond(e->id,origin);
    return d && !d->open();
}
inline bool accessible(Atlas& a,World& w,Id allegiance,bool illegal=false){
    if(!w.usable() || !w.store.on || !w.store.open || w.owner==None || !a.faction(w.owner))return false;
    if(w.store.blockade && !illegal)return false;
    auto* host=a.faction(w.owner);auto* pilot=a.faction(allegiance);
    if(!illegal && ((host->restricted && pilot && pilot->federation) || (host->federation && pilot && pilot->restricted)))return false;
    auto* d=a.bond(w.owner,allegiance);
    if(pilot && pilot->passage && host->passage && (!d || d->open()))return host->wanted<60 || illegal;
    if(d && !d->open() && (!illegal || d->status==Treaty::War))return false;
    auto* e=a.faction(w.owner);if(e->wanted>=60 && !illegal)return false;
    return true;
}
inline void remember(World& w,Book& b){
    auto& d=w.store;
    for(int i=0;i<Goods;i++){
        d.quoted[i]=localCost(w,i,d.stock[i],true);
        d.spread[i]=localCost(w,i,d.stock[i]+1,false);
    }
    d.date=high(1u,b.second);
}
inline void market(Atlas& a,World& w,Book& b){
    if(!w.usable() || !w.owned || !a.faction(w.owner))return;
    auto& d=w.store;
    if(!d.on){
        d.on=1;d.updated=b.turn;
        for(int i=0;i<Goods;i++){
            int normal=4+int(mix(w.key,0x640+i)%8);
            d.stock[i]=normal+(w.spice==i?14:0);
            d.demand[i]=10+int(mix(w.key,0x660+i)%8);
            d.reserve[i]=2;
        }
    }
    if(!d.date && a.docked(&w))remember(w,b);
}
inline void pricing(Atlas& a,World& w,Book& b){
    market(a,w,b);
    auto& d=w.store;
    if(!d.on || d.updated>=b.turn || w.lost || !w.owned)return;
    d.updated=b.turn;
    cap(d.war,a.war(w.owner)?5:-4);
    cap(d.shortage,w.event.live()?12:-5);
    d.shock=limit(d.shock+(d.shock>0?-1:d.shock<0?1:0),-35,65);
    if(b.turn%3==0){
        int need=low(80,10+3*w.colony.settlements);
        for(int i=0;i<Goods;++i){
            int target=need+int(mix(w.key,i)%5)+(i==Equipment && w.colony.damage?10:0);
            cap(d.demand[i],d.demand[i]<target?1:d.demand[i]>target?-1:0,10000);
            if(i!=w.spice && d.stock[i]>d.reserve[i] && (b.turn+i+w.key)%4==0)--d.stock[i];
        }
    }
    if(a.docked(&w))remember(w,b);
}
struct Quote {
    Id world=None,buyer=None,ship=None;
    int good=0,size=0,total=0;
    int64_t basis=0;
    int sale=0,illegal=0;
    uint32_t when=0;
    bool same(const Quote& other)const{
        return world==other.world && buyer==other.buyer && ship==other.ship && good==other.good &&
            size==other.size && total==other.total && basis==other.basis && sale==other.sale && illegal==other.illegal;
    }
};
inline int fee(int unit,bool black,bool sell){
    if(!black)return unit;
    return sell?high(1,unit*84/100):(unit*118+99)/100;
}
inline Quote quote(State& a,Book& b,World& w,Ship& ship,int good,int requested,bool sale,bool black,Id account){
    Quote out{};out.world=w.id;out.ship=ship.id;out.buyer=account;out.sale=sale;out.illegal=black;out.good=good;out.when=b.second;
    if(!in(good,0,Goods-1) || requested<=0 || !ship.alive || ship.sold || !a.purse(account))return out;
    auto& goods=ship.hold.goods[good];auto& market=w.store;
    auto* officer=a.crew.get(account);
    Id allegiance=officer?officer->serves:account;
    if(!accessible(a,w,allegiance,black) || (contraband(a,w,good,sale?goods.empire:None) && !black))return out;
    auto* p=a.faction(w.owner);if(!p || account==p->id)return out;
    int money=sale?p->treasury:*a.purse(account);
    int limitCount=sale?low(storage(w)-market.stock[good],goods.quantity):
        low(market.stock[good]-market.reserve[good],ship.room());
    int n=low(requested,limitCount);
    for(int i=0;i<n;++i){
        int level=market.stock[good]+(sale?i+1:-i);
        int marginal=fee(localCost(w,good,level,!sale),black,sale);
        if(marginal>money-out.total || out.total>MaximumBalance-marginal)break;
        out.total+=marginal;++out.size;
    }
    out.basis=sale?goods.value(out.size):out.total;
    return out;
}
inline bool exchange(State& a,Book& b,World& w,Ship& ship,const Quote& expected,Id payment=None){
    if(expected.size<=0 || expected.total<=0 || !in(expected.good,0,Goods-1) || expected.world!=w.id || expected.ship!=ship.id)return false;
    auto fresh=quote(a,b,w,ship,expected.good,expected.size,expected.sale!=0,expected.illegal!=0,expected.buyer);
    if(!fresh.same(expected))return false;
    int q=fresh.size,g=fresh.good;auto& stack=ship.hold.goods[g];
    Stack after=stack;
    if(fresh.sale?!after.take(q):!after.add(q,fresh.total,w.id,w.owner))return false;
    Id from=fresh.sale?w.owner:fresh.buyer,to=fresh.sale?fresh.buyer:w.owner;
    if(!a.post(b,from,to,fresh.total,Bill::Trade,payment))return false;
    stack=after;
    w.store.stock[g]+=fresh.sale?q:-q;
    if(fresh.sale && g==Medicine)cap(w.store.shortage,-q*3);
    if(a.docked(&w))remember(w,b);
    if(fresh.buyer==a.player){
        b.record(Cause::Trade,a.player,w.id,fresh.sale?fresh.total:-fresh.total,Scope::Private,unsigned(g));
        if(fresh.sale && fresh.total>fresh.basis)a.xp(1,1);
    }
    if(fresh.sale)cap(a.exchange.units,q,100000000);
    return true;
}
inline Simulator::cPlayerInventory* inventory(){return stable()?Space::Get()->GetPlayerInventory():nullptr;}
inline Simulator::cSpaceInventoryItem* merchandise(int good){
    if(!in(good,0,Spices-1))return nullptr;
    auto* inv=inventory();if(!inv)return nullptr;
    for(auto& obj:inv->mInventoryItems){
        if(!obj || obj->mItemType!=Simulator::SpaceInventoryItemType::TradingObject || !obj->mItemCount)continue;
        if(obj->GetItemID().instanceID==spiceKey(good))return obj.get();
    }
    return nullptr;
}
inline int quantity(int good){
    auto* inv=inventory();if(!inv || !in(good,0,Spices-1))return 0;
    int total=0;
    for(auto& obj:inv->mInventoryItems)if(obj && obj->mItemType==Simulator::SpaceInventoryItemType::TradingObject &&
        obj->GetItemID().instanceID==spiceKey(good) && obj->mItemCount<100000u)total+=int(obj->mItemCount);
    return total;
}
// GA has six physical spice objects. Medicines and machinery remain on the
// vessel manifest and never occupy a plant, quest or creature cargo slot.
inline bool pack(State& a,Ship& ship,int g,int asked,bool into,Book& b){
    auto* inv=inventory();
    if(!inv || !Simulator::cSpaceTrading::Get() || !in(g,0,5) || asked<1 || !ship.alive ||
       a.navy.active!=ship.id || ship.owner!=a.player || ship.assignment!=None)return false;
    int before=quantity(g);auto& lot=ship.hold.goods[g];
    int n=into?low(asked,low(before,ship.room())):low(asked,lot.quantity);
    if(n<=0)return false;
    if(into){
        cSpaceInventoryItemPtr entry=merchandise(g);
        if(!entry || entry->mItemCount>10000u || inv->mpActiveCargoItem.get()==entry.get())return false;
        n=low(n,int(entry->mItemCount));
        if(!n)return false;
        if(n==int(entry->mItemCount)){if(!inv->RemoveItem(entry.get()))return false;}
        else entry->mItemCount-=size_t(n);
        n=limit(before-quantity(g),0,n);
        if(!n || !lot.add(n,0,a.planet,ptrId(a.state())))return false;
    }else{
        auto* entry=merchandise(g);
        if(!entry && inv->GetAvailableCargoSlotsCount()==0)return false;
        if(inv->mMaxItemCountPerItem>0)n=low(n,inv->mMaxItemCountPerItem-(entry?int(entry->mItemCount):0));
        if(n<=0)return false;
        ResourceKey key(spiceKey(g),TypeIDs::prop,GroupIDs::SpaceTrading_);
        SpaceTrading.ObtainTradingObject(key,n);
        n=limit(quantity(g)-before,0,n);
        if(!lot.take(n))return false;
    }
    b.record(Cause::Convoy,ship.id,a.planet,into?n:-n,Scope::Private,unsigned(g));return true;
}
inline int inspection(Atlas& a,World& w){
    auto* e=a.faction(w.owner);if(!e)return 0;
    return limit(10+e->wanted/3+w.colony.defenders*4+w.colony.vigilance,5,92);
}
inline void border(State& a,Book& b,Nav& n){
    auto* s=a.navy.flying();auto* star=a.where();if(!s || !star || a.context==2)return;
    auto& entry=a.exchange.customs;if(entry.star==star->id && entry.visit==a.visit && entry.inspected)return;
    auto* empire=a.faction(star->empire);if(!empire || a.rules(empire->id))return;
    auto* world=a.worlds.cycle(None,1,[&](World& w){return w.star==star->id && w.owned && !w.lost;});
    if(!world)return;
    int amount=0;
    for(int i=0;i<Goods;++i)if(contraband(a,*world,i,s->hold.goods[i].empire))amount+=s->hold.goods[i].quantity;
    entry={star->id,s->id,empire->id,a.visit,inspection(a,*world),1,0,amount,0};
    if(!amount || int(mix(star->key,mix(s->id,unsigned(a.visit)))%100)>=entry.risk)return;
    entry.caught=1;entry.charge=low(a.accounts.personal,80+amount*45);
    if(entry.charge && !a.post(b,a.player,empire->id,entry.charge,Bill::Levy))entry.charge=0;
    for(int i=0;i<Goods;++i)if(contraband(a,*world,i,s->hold.goods[i].empire))s->hold.goods[i]=Stack{};
    cap(empire->wanted,12,10000);improve(a,*empire,-6);
    b.record(Cause::Interference,a.player,world->id,-entry.charge,Scope::Private);
    n.say(L"Досмотр. Контрабанда конфискована",L"Inspection. Contraband seized",6700);
}
inline bool deliver(State& a,Book& b,Contract& j,Officer& c,Nav& n){
    auto* dst=a.worlds.get(j.at);auto* ship=a.navy.flying();
    if(!dst || !ship || !a.docked(dst) || !possible(a,j) || !in(j.good,0,Goods-1) ||
       c.job!=j.id || c.id!=a.player || j.runner!=a.player){n.missing();return false;}
    auto& goods=ship->hold.goods[j.good];
    if(goods.quantity<j.quantity || storage(*dst)-dst->store.stock[j.good]<j.quantity ||
       (j.kind==Job::Delivery && contraband(a,*dst,j.good,goods.empire))){n.say(L"Проверь груз и законность",L"Check cargo and permits");return false;}
    if(!finish(a,b,j,Result::Done,c.id)){n.failed();return false;}
    goods.take(j.quantity);dst->store.stock[j.good]+=j.quantity;
    if(j.kind==Job::Smuggle)for(auto& r:a.exchange.rings)if(r.employer==j.sponsor){
        r.standing=limit(r.standing+15,-100,100);cap(r.contracts,1,100000000);break;
    }
    remember(*dst,b);n.ok();return true;
}
}
