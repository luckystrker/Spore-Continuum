#pragma once
namespace offline::economy {
using namespace galaxy;
inline int64_t cash(const State& s){
    int64_t total=s.accounts.personal;
    for(const auto& e:s.powers)total+=e.treasury;
    for(const auto& c:s.crew)total+=c.wealth;
    return total;
}
inline void market(){
    auto d=world();auto& s=d->galaxy;auto& b=d->book;
    auto& w=s.worlds[0];auto& captain=*s.navy.flying();
    auto& store=w.store;
    s.accounts.personal=3000000;
    int64_t initial=cash(s);
    for(int good=0;good<Goods;++good)for(bool black:{false,true})for(int stock:{3,7,18,47}){
        store.stock[good]=stock;store.reserve[good]=2;
        int balance=s.accounts.personal;
        Quote buy=quote(s,b,w,captain,good,3,false,black,s.player);
        EXPECT(buy.size==(stock==3?1:3) && buy.total>0);
        auto reference=s.next();
        auto altered=buy;--altered.total;
        EXPECT(!exchange(s,b,w,captain,altered,reference) && s.accounts.personal==balance);
        store.open=0;EXPECT(!exchange(s,b,w,captain,buy,reference));store.open=1;
        EXPECT(exchange(s,b,w,captain,buy,reference));
        EXPECT(s.accounts.personal==balance-buy.total && store.stock[good]==stock-buy.size);
        EXPECT(captain.hold.used()==buy.size && s.used(reference,Bill::Trade));
        Quote sell=quote(s,b,w,captain,good,3,true,black,s.player);
        EXPECT(sell.size==buy.size && sell.total<buy.total && sell.basis==buy.total);
        EXPECT(!exchange(s,b,w,captain,sell,reference));
        EXPECT(exchange(s,b,w,captain,sell,s.next()));
        EXPECT(s.accounts.personal==balance-buy.total+sell.total && store.stock[good]==stock);
        EXPECT(captain.hold.used()==0 && cash(s)==initial && d->valid());
    }
    EXPECT(!quote(s,b,w,captain,-1,1,false,false,s.player).size);
    EXPECT(!quote(s,b,w,captain,Goods,1,false,false,s.player).size);
    store.blockade=1;
    EXPECT(!quote(s,b,w,captain,0,1,false,false,s.player).size);
    EXPECT(quote(s,b,w,captain,0,1,false,true,s.player).size==1);
    store.blockade=0;
    auto& host=s.powers[0];
    host.embargo=1;
    EXPECT(!quote(s,b,w,captain,0,1,false,false,s.player).size);
    EXPECT(quote(s,b,w,captain,0,1,false,true,s.player).size==1);
    host.embargo=0;
    auto buy=quote(s,b,w,captain,1,2,false,false,s.player);
    host.treasury=history::MaximumBalance;
    auto saved=s.accounts.personal;
    EXPECT(!exchange(s,b,w,captain,buy,s.next()) && s.accounts.personal==saved && !captain.hold.used());
    EXPECT(!s.post(b,s.player,s.player,1,Bill::Trade) && !s.post(b,s.player,host.id,1,Bill::Trade));
    host.treasury=0;auto payment=s.next();
    EXPECT(s.post(b,s.player,host.id,1,Bill::Trade,payment) && !s.post(b,s.player,host.id,1,Bill::Trade,payment));
    EXPECT(s.accounts.personal==saved-1 && host.treasury==1 && d->valid());
}
inline void shipping(){
    auto d=world();auto& s=d->galaxy;auto& b=d->book;
    auto& from=s.worlds[0];auto& to=s.worlds[1];auto& captain=s.crew[1];
    auto* firm=formCompany(s,b,s.player);
    EXPECT(firm && firm->owner==s.player && firm==personal(s));
    if(!firm)return;
    EXPECT(!formCompany(s,b,s.player) && !formCompany(s,b,None) && d->valid());
    firm->owner=captain.id;EXPECT(!d->valid());firm->owner=s.player;
    auto& base=s.navy.stations[0];
    auto fullFee=transportFee(s,*firm,from,to);
    firm->station=base.id;base.company=firm->id;
    EXPECT(!stationRights(s,*firm,s.system));
    base.owner=s.player;
    EXPECT(stationRights(s,*firm,s.system) && transportFee(s,*firm,from,to)<fullFee);
    auto* ship=s.navy.ships.add(s.next());ship->at=s.system;ship->owner=s.player;ship->hull=Hull::Merchant;
    EXPECT(!freight(s,*firm,from,to,*ship,captain,0,4,b));
    captain.hire=1;captain.serves=s.origin;
    EXPECT(!freight(s,*firm,from,from,*ship,captain,0,4,b));
    EXPECT(!freight(s,*firm,from,to,*s.navy.flying(),captain,0,4,b));
    EXPECT(!freight(s,*firm,from,to,*ship,captain,0,80,b));
    EXPECT(ship->idle() && captain.assignment==None);
    auto* r=freight(s,*firm,from,to,*ship,captain,0,4,b);
    EXPECT(r && r->phase==Phase::Preparing && r->owner==s.player && d->valid());
    if(!r)return;
    EXPECT(!freight(s,*firm,from,to,*ship,captain,0,4,b));
    int64_t money=cash(s);
    int wallet=s.accounts.personal;
    int total=from.store.stock[0]+to.store.stock[0];
    auto act=[&](){
        b.turn=r->due;b.second=5*b.turn;
        schedules(s,*r,b);EXPECT(d->valid());
        EXPECT(cash(s)==money);
        EXPECT(total==from.store.stock[0]+to.store.stock[0]+ship->hold.goods[0].quantity);
    };
    schedules(s,*r,b);
    EXPECT(r->phase==Phase::Preparing && !ship->hold.used());
    to.store.blockade=1;act();
    EXPECT(r->phase==Phase::Blocked && s.accounts.personal==wallet);
    to.store.blockade=0;act();
    EXPECT(r->phase==Phase::Outbound && r->carrying() && ship->hold.used()==4 && s.accounts.personal<wallet);
    int fee=transportFee(s,*firm,from,to);
    EXPECT(captain.wealth==fee && s.accounts.personal==wallet-firm->expenses);
    Memory save;EXPECT(history::write(&save,*d));auto copy=world(0);save.cursor=0;
    EXPECT(history::read(&save,*copy));
    auto& restored=copy->galaxy;
    EXPECT(restored.exchange.routes[0].load==r->load && restored.exchange.routes[0].carrying());
    act();
    EXPECT(r->phase==Phase::Home && !r->carrying() && !ship->hold.used() && r->trips==1 && firm->sold==4);
    EXPECT(r->income==firm->revenue && firm->revenue>0 && s.accounts.personal==wallet-firm->expenses+firm->revenue);
    schedules(s,*r,b);
    EXPECT(firm->sold==4 && r->trips==1 && d->valid());
    copy->book.second=b.second;copy->book.turn=b.turn;
    schedules(restored,restored.exchange.routes[0],copy->book);
    EXPECT(!memcmp(copy.get(),d.get(),sizeof(Save)));
    act();
    EXPECT(r->carrying() && ship->hold.used()==4);
    to.store.blockade=1;r->divert=0;
    auto load=r->load;auto paid=s.accounts.personal;
    act();EXPECT(r->phase==Phase::Home && r->carrying() && paid==s.accounts.personal);
    act();EXPECT(r->phase==Phase::Blocked && r->carrying() && paid==s.accounts.personal);
    to.store.blockade=0;act();
    EXPECT(r->load==load && ship->hold.used()==4 && paid-fee==s.accounts.personal);
    recall(s,*r,b);auto due=r->due;recall(s,*r,b);EXPECT(due==r->due);
    act();EXPECT(!r->alive() && captain.assignment==None && !captain.pilot && ship->idle() && ship->hold.used()==4);
    EXPECT(!freight(s,*firm,from,to,*ship,captain,0,4,b));
}
inline void run(){puts("Markets, wallets and trade routes");market();shipping();}
}
