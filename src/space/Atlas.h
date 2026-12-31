#pragma once
#include "../shared/UI.h"
#include "../civilization/State.h"

namespace galaxy {
using namespace history;
constexpr int MaxPowers=160,MaxSystems=1024,MaxWorlds=2048,MaxCaptains=128,MaxJobs=96,MaxDiplomacy=1536;
constexpr int Goods=8,Spices=6,Medicine=6,Equipment=7;
constexpr Id Stationary=0x9fffffffu;
inline bool balance(int money){return in(money,0,MaximumBalance);}
inline bool counter(int n){return in(n,0,100000000);}
inline bool range(float v,float low,float high){return creature::finite(v) && v>=low && v<=high;}
template<class T,int Count>struct List {
    T fields[Count]{};
    int size=0;
    bool full()const{return size>=Count;}
    T* begin(){return fields;}T* end(){return fields+size;}
    const T* begin()const{return fields;}const T* end()const{return fields+size;}
    T& operator[](int i){return fields[i];}
    const T& operator[](int i)const{return fields[i];}
    T* get(Id id){
        if(id!=None)for(auto& it:*this)if(it.id==id)return &it;
        return nullptr;
    }
    const T* get(Id id)const{
        if(id!=None)for(auto& it:*this)if(it.id==id)return &it;
        return nullptr;
    }
    T* add(Id id){
        if(full() || id==None || get(id))return nullptr;
        T& it=fields[size++];it=T{};it.id=id;return &it;
    }
    void undo(T* it){
        if(size && it==fields+size-1){*it=T{};--size;}
    }
    template<class Allow>T* cycle(Id selected,int direction,Allow allow){
        if(!size)return nullptr;
        int i=direction<0?0:-1;
        if(auto* item=get(selected))i=int(item-fields);
        for(int j=0;j<size;++j){
            i=wrap(i,size,direction<0?-1:1);
            if(allow(fields[i]))return &fields[i];
        }
        return nullptr;
    }
    bool valid()const{
        if(!in(size,0,Count))return false;
        for(int i=0;i<size;++i){
            auto& o=fields[i];if(o.id==None || !o.valid())return false;
            for(int j=0;j<i;++j)if(o.id==fields[j].id)return false;
        }
        return true;
    }
};
template<class T>inline Id ptrId(const T* t){return t?t->id:None;}
template<int N>inline void name(wchar_t (&dst)[N],const wchar_t* text){
    wcsncpy_s(dst,text?text:L"",_TRUNCATE);
    for(auto& c:dst)if(c && c<32)c=L' ';
}
template<int N>inline void name(wchar_t (&dst)[N],const char16_t* text){
    name(dst,reinterpret_cast<const wchar_t*>(text));
}
enum class Duty:int {Ruler,Officer,Free,Hired};
enum class Doctrine:int {Defense,Develop,Expand};
enum class Order:int {Stay,Guard,Build,Settle,Repair,Relief,Escort,Invasion,Patrol,Scout};
enum class Treaty:int {None,Trade,Ally,Ceasefire,War,Embargo};
enum class Motive:int {Peaceful,Border,Ideology,Backing,Trade,Insult,Victory,Grox,Law,Crime,Invasion,Rescue,Secession,Debt};
enum class Job:int {Delivery,Survey,Defense,War,Recovery,Smuggle,Raid,Humanitarian};
enum class Result:int {Open,Taken,Done,Recalled,Failed,Deserted};
enum class Service:int {Ordinary,Mine,Science,Yard,Resort};
enum class Distress:int {Quiet,Local,Major,Resolved,Lost};
enum class Bill:int {Trade,Construction,Relief,Contract,Career,Levy,Reversal,Ship,Robbery,Industry,Supply,
    Salvage,Expedition,Climate,Lab,Law,Inheritance,Insurance,Repair,Recovery,Toll};
struct Account {
    Id serial=0,from=None,to=None,source=None;
    Bill reason=Bill::Trade;
    int amount=0;
    uint32_t when=0;
};
struct Finance {
    Account last[128]{};
    int cursor=0,count=0;
    int personal=0,bridge=0;
    Id purse=None;
    int attached=0;
    bool valid()const{
        if(!in(cursor,0,127) || !in(count,0,128) || !balance(personal) || !balance(bridge) || !bit(attached))return false;
        for(auto& x:last)if(!balance(x.amount) || !in(int(x.reason),0,int(Bill::Toll)))return false;
        return true;
    }
};
struct Plan {
    Id to=None,agent=None;
    Order kind=Order::Stay;
    uint32_t due=0;
    int manual=0,price=0;
    bool valid()const{return bit(manual) && balance(price) && in(int(kind),0,int(Order::Scout));}
};
struct Empire {
    Id id=None,native=None,origin=None,successor=None,capital=None,authority=None;
    wchar_t title[40]{};
    Key species{},craft{};
    Doctrine doctrine=Doctrine::Develop;
    Plan plan{};
    int alive=1,known=0,trait=0,ideology=0,grox=0,treasury=0,debt=0;
    int opinion=0,wanted=0,armed=0,science=0,protect=1,embargo=0,controlled=0,esteem=0;
    int federation=0,restricted=0,passage=0;
    int automatic=1,expand=1,active=0,collapse=0;
    uint32_t lastPolicy=0,nextWar=0;
    float range=10;
    bool valid()const{
        return id!=None && successor!=id && !title[39] && bit(alive) && bit(known) && bit(grox) &&
            balance(treasury) && balance(debt) && in(opinion,-100,100) && in(wanted,0,10000) &&
            counter(armed) && counter(science) && bit(protect) && in(embargo,0,255) && bit(controlled) &&
            bit(federation) && bit(restricted) && bit(passage) && bit(automatic) && bit(expand) && in(int(doctrine),0,2) && galaxy::range(range,0,100000) && plan.valid();
    }
};
struct System {
    Id id=None,key=None,empire=None,lease=None;
    V pos{};
    wchar_t title[36]{};
    int known=0,seen=0,protectedSite=0,sol=0,core=0,knownByAI=0,claimed=0;
    uint32_t lastSeen=0;
    bool valid()const{return key!=None && pos.good() && !title[35] && bit(known) && bit(seen) && bit(protectedSite) &&
        bit(sol) && bit(core) && bit(knownByAI) && bit(claimed);}
};
struct Emergency {
    Id id=None,mission=None,missionType=None;
    Distress status=Distress::Quiet;
    uint32_t since=0,due=0;
    int risk=0,manual=0,contributed=0,paid=0,badgeBefore=0,announced=0,closed=0;
    bool live()const{return status==Distress::Local || status==Distress::Major;}
    bool valid()const{return in(int(status),0,4) && in(risk,0,100) && bit(manual) && bit(contributed) &&
        bit(paid) && bit(announced) && bit(closed) && badgeBefore>=0;}
};
struct Depot {
    int stock[Goods]{},demand[Goods]{},quoted[Goods]{},reserve[Goods]{},spread[Goods]{};
    uint32_t date=0,updated=0;
    int blockade=0,open=1,on=0,war=0,shortage=0,shock=0;
    bool valid()const{
        if(!bit(blockade) || !bit(on) || !bit(open) || !in(war,0,100) || !in(shortage,0,100))return false;
        for(int i=0;i<Goods;i++){
            if(!in(stock[i],0,10000) || !in(demand[i],0,10000) || !in(quoted[i],0,1000000) ||
               !in(reserve[i],0,10000) || !in(spread[i],0,1000000))return false;
        }
        return true;
    }
};
struct Colony {
    Service use=Service::Ordinary;
    int settlements=0,observed=0,available=0,facilities=0,broken=0,autoBuild=0,autoSell=0;
    int loyalty=70,unhappy=0,autonomous=0,dues=10,petition=0,handsOff=0,defenders=0,damage=0;
    int independent=0,emergency=1,living=0,bonus=0,disputed=0,site=0,vigilance=0;
    uint32_t founded=0,deadline=0,lastPaid=0,lastVisit=0,restored=0,lastRequest=0;
    Id escort=None,requests=None,claimant=None;
    V position[8]{};
    bool valid()const{
        if(!in(int(use),0,4) || !in(settlements,0,64) || !in(available,0,64) || !in(observed,0,64) ||
           !in(facilities,0,128) || !in(broken,0,128) || !bit(autoBuild) || !bit(autoSell) ||
           !in(loyalty,0,100) || !in(unhappy,0,10000) || !bit(autonomous) || !in(dues,0,30) ||
           !bit(petition) || !bit(handsOff) || !in(defenders,0,64) || !in(damage,0,100) ||
           !bit(independent) || !bit(emergency) || !in(site,0,8))return false;
        for(auto p:position)if(!p.good())return false;
        return true;
    }
};
struct World {
    Id id=None,key=None,star=None,owner=None,protectedBy=None,founder=None;
    wchar_t title[36]{};
    Key inhabitants{};
    int known=0,visited=0,habitat=0,tech=0,home=0,barred=0,spice=0,owned=0,lost=0,wildlife=0;
    int accessible=1,manualClaim=0,nativeCities=0,artificial=0;
    float heat=.5f,air=.5f,water=.5f;
    int tolerance=-1;
    Colony colony{};
    Depot store{};
    Emergency event{};
    bool protectedWorld()const{return home || protectedBy!=None || barred || lost || !accessible;}
    bool usable()const{return !lost && accessible;}
    bool valid()const{
        return key!=None && star!=None && !title[35] && bit(known) && bit(visited) && in(habitat,0,3) &&
            in(tech,0,5) && bit(home) && bit(barred) && bit(owned) && bit(lost) && bit(wildlife) &&
            bit(accessible) && in(spice,0,Spices-1) && bit(manualClaim) && in(nativeCities,0,64) && bit(artificial) &&
            in(tolerance,-1,3) && range(heat,0.f,1.f) && range(air,0.f,1.f) && range(water,0.f,1.f) &&
            colony.valid() && store.valid() && event.valid();
    }
};
struct TreatyPair {
    Id id=None,first=None,second=None,sponsor=None;
    Treaty status=Treaty::None;
    Motive reason=Motive::Peaceful;
    int affinity=0,tension=0,pledge=0,level=0;
    uint32_t signedAt=0,expires=0;
    Id other(Id a)const{return first==a?second:second==a?first:None;}
    bool open()const{return status!=Treaty::War && status!=Treaty::Embargo;}
    bool safe()const{return status==Treaty::Ally || status==Treaty::Ceasefire;}
    bool valid()const{return first<second && second!=None && in(int(status),0,5) && in(int(reason),0,int(Motive::Debt)) &&
        in(affinity,-100,100) && in(tension,0,100) && bit(pledge);}
};
struct Officer {
    Id id=None,birth=None,serves=None,job=None,ship=None,star=None,company=None,assignment=None;
    Key look{},craft{};
    Duty duty=Duty::Free;
    int alive=1,hire=0,wealth=0,skill=1,standing=0,loss=0,contracts=0,armed=0,pilot=0;
    uint32_t moveAt=0;
    int xp[4]{};
    bool valid()const{
        if(!bit(alive) || !bit(hire) || !balance(wealth) || !in(skill,1,100) || !in(standing,-100,100) ||
           !in(int(duty),0,3) || !counter(contracts) || !bit(pilot))return false;
        for(int v:xp)if(!counter(v))return false;
        return true;
    }
};
struct Contract {
    Id id=None,sponsor=None,recipient=None,runner=None,at=None,against=None,shipment=None;
    Job kind=Job::Survey;
    Result result=Result::Open;
    int reward=0,held=0,negotiated=0,quantity=0,good=0;
    uint32_t due=0,claimed=0,finished=0;
    bool active()const{return result==Result::Open || result==Result::Taken;}
    bool valid()const{return in(int(kind),0,7) && in(int(result),0,5) && balance(reward) && in(held,0,reward) &&
        bit(negotiated) && in(quantity,0,2000) && in(good,0,Goods-1);}
};
struct News {
    Id id=None,actor=None,where=None,job=None,source=None,subject=None;
    Cause cause=Cause::Begin;
    uint32_t date=0;
    int amount=0,read=0;
    bool valid()const{return bit(read) && in(int(cause),0,int(Cause::Count)-1);}
};
struct Precursor {
    Id id=None,ancestor=None,capital=None;
    Key people{};
    wchar_t title[40]{};
    int wealth=0,cities=0,tradition=0,stance=0,representative=0;
    bool valid()const{return !title[39] && bit(representative) && balance(wealth) && in(cities,0,nations::Cities) && in(stance,0,5);}
};
struct Atlas {
    List<Empire,MaxPowers> powers{};
    List<System,MaxSystems> stars{};
    List<World,MaxWorlds> worlds{};
    List<Officer,MaxCaptains> crew{};
    List<TreatyPair,MaxDiplomacy> pairs{};
    List<Contract,MaxJobs> jobs{};
    List<Precursor,nations::Countries> globe{};
    News feed[128]{};
    int published=0,head=0;
    Finance accounts{};
    Id nextId=0xb0000000u,accountKey=None,player=None,home=None,system=None,planet=None,origin=None,sol=None,core=None,grox=None;
    Id objective=None,tracking=None,passport=None;
    uint32_t started=0,arrival=0,travel=0,decision=0;
    int spaceReady=0,adopted=0,context=-1,recovered=0,visit=0,authority=0,stress=0;
    Id next(){if(nextId>=0xf0000000u)return None;return ++nextId;}
    Officer* me(){return crew.get(player);}
    Empire* faction(Id id){
        auto* e=powers.get(id);
        int limit=powers.size;
        while(e && !e->alive && e->successor!=None && limit-->0)e=powers.get(e->successor);
        return e && e->alive?e:nullptr;
    }
    Empire* state(){return me()?faction(me()->serves):nullptr;}
    Empire* birthplace(){return me()?faction(me()->birth):nullptr;}
    Empire* sovereign(){auto* c=me();auto* e=state();return c && c->duty==Duty::Ruler && e && e->authority==player?e:nullptr;}
    bool rules(Id id){auto* s=sovereign();return s && s->id==id;}
    Empire* power(Id native){if(native!=None)for(auto& it:powers)if(it.native==native)return &it;return nullptr;}
    World* mapped(Id key){if(key!=None)for(auto& it:worlds)if(it.key==key)return &it;return nullptr;}
    System* star(Id key){if(key!=None)for(auto& it:stars)if(it.key==key)return &it;return nullptr;}
    World* here(){return worlds.get(planet);}
    System* where(){return stars.get(system);}
    System* host(const World* w){return w?stars.get(w->star):nullptr;}
    bool local(const World* w)const{return w && w->star==system && w->usable() && context>=0 && context<2;}
    bool docked(const World* w)const{return local(w) && (planet==w->id || context==1);}
    int holding(Id owner)const{
        int sum=0;for(auto& sys:stars)if(sys.empire==owner)++sum;return sum;
    }
    TreatyPair* bond(Id a,Id b,bool make=false){
        if(a==None || b==None || a==b)return nullptr;
        Id first=low(a,b),second=high(a,b);
        for(auto& d:pairs)if(d.first==first && d.second==second)return &d;
        if(!make || pairs.full() || !powers.get(a) || !powers.get(b))return nullptr;
        auto* d=pairs.add(next());if(!d)return nullptr;
        d->first=first;d->second=second;return d;
    }
    bool atWar(Id a,Id b){auto* d=bond(a,b);return d && d->status==Treaty::War;}
    bool war(Id empire)const{
        if(empire==None)return false;
        for(auto& d:pairs)if(d.other(empire)!=None && d.status==Treaty::War)return true;
        return false;
    }
    bool allows(Id a,Id b){auto* d=bond(a,b);return !d || d->open();}
    bool ally(Id a,Id b){if(a==None || b==None)return false;if(a==b)return true;auto* d=bond(a,b);return d && d->status==Treaty::Ally;}
    bool known(Id id)const{
        if(id==None || id==player)return true;
        if(auto* w=worlds.get(id))return w->known!=0;
        if(auto* p=powers.get(id))return p->known!=0;
        if(auto* sys=stars.get(id))return sys->known!=0;
        if(auto* c=crew.get(id))return c->star!=None && (c->star==system || c->hire);
        if(auto* j=jobs.get(id))return powers.get(j->sponsor) && powers.get(j->sponsor)->known && worlds.get(j->at) && worlds.get(j->at)->known;
        return false;
    }
    News* story(int index){
        if(index<0 || index>=published)return nullptr;
        return &feed[(head+127-index)%128];
    }
    void publish(Book& b,Cause why,Id actor,Id where,int amount=0,Id source=None,Id job=None,Id subject=None){
        if((where!=None && !known(where)) || (actor!=None && !known(actor)) || (subject!=None && !known(subject)))return;
        for(int i=0;i<published;++i){
            auto* old=story(i);
            if(old->cause==why && old->actor==actor && old->where==where && old->subject==subject &&
                ((source!=None && old->source==source) || (old->job==job && old->date+7>=b.second)))return;
        }
        auto& log=b.record(why,actor,where,amount,Scope::Known,source);
        auto& item=feed[head];
        item={log.sequence,actor,where,job,source,subject,why,b.second,amount,0};
        published=low(published+1,128);head=(head+1)%128;
    }
    int* purse(Id id){
        if(id==None)return nullptr;
        if(id==player)return &accounts.personal;
        if(auto* p=powers.get(id))return &p->treasury;
        if(auto* c=crew.get(id))return &c->wealth;
        return nullptr;
    }
    bool used(Id event,Bill kind)const{
        if(event==None)return false;
        for(const auto& x:accounts.last)if(x.serial && x.source==event && x.reason==kind)return true;
        return false;
    }
    // A reference identifies a single payment. Long-lived settlements also
    // retire their contract or mark its leg paid before it can be reused.
    bool post(Book& b,Id from,Id to,int amount,Bill reason,Id reference=None){
        if(from==to || amount<=0 || !balance(amount) || used(reference,reason))return false;
        auto* a=purse(from);auto* z=purse(to);
        if((from!=None && (!a || *a<amount)) || (to!=None && (!z || *z>MaximumBalance-amount)))return false;
        Id op=next();if(op==None)return false;
        if(a)*a-=amount;if(z)*z+=amount;
        auto& r=accounts.last[accounts.cursor];
        r={op,from,to,reference,reason,amount,b.second};
        accounts.cursor=(accounts.cursor+1)%128;
        accounts.count=low(accounts.count+1,128);
        return true;
    }
    void xp(int kind,int amount){
        auto* captain=me();
        if(!captain || !in(kind,0,3) || amount<=0)return;
        cap(captain->xp[kind],amount,100000000);
        int total=0;for(int score:captain->xp)total+=score;
        captain->skill=low(100,1+total/25);
    }
    bool valid()const{
        if(!in(published,0,128) || !in(head,0,127) || !bit(spaceReady) || !bit(adopted) || !in(context,-1,2) ||
           nextId<0xb0000000u || nextId>0xf0000000u || !accounts.valid() ||
           !powers.valid() || !stars.valid() || !worlds.valid() || !pairs.valid() || !crew.valid() || !jobs.valid() || !globe.valid())return false;
        if(spaceReady && (!crew.get(player) || !crew.get(player)->alive || !powers.get(origin) || !worlds.get(home)))return false;
        for(auto& news:feed)if(!news.valid())return false;
        for(auto& p:powers){
            if(p.successor!=None && (!powers.get(p.successor) || p.alive))return false;
            if(p.capital!=None && !worlds.get(p.capital))return false;
            int depth=0;
            for(auto* q=&p;q && q->successor!=None;q=powers.get(q->successor))if(++depth>powers.size)return false;
        }
        for(auto& sys:stars)if(sys.empire!=None && !powers.get(sys.empire))return false;
        for(auto& w:worlds){
            auto* sys=stars.get(w.star);
            if(!sys || (w.owner!=None && (!powers.get(w.owner) || w.owner!=sys->empire)))return false;
        }
        for(auto& d:pairs)if(!powers.get(d.first) || !powers.get(d.second))return false;
        for(auto& c:crew){
            if(c.serves!=None && !powers.get(c.serves))return false;
            if(c.job!=None){auto* j=jobs.get(c.job);if(!j || j->runner!=c.id || j->result!=Result::Taken)return false;}
        }
        for(auto& j:jobs)if(j.active() && (!powers.get(j.sponsor) || !worlds.get(j.at) ||
            (j.result==Result::Taken && (!crew.get(j.runner) || crew.get(j.runner)->job!=j.id))))return false;
        return true;
    }
};
}
