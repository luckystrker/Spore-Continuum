#pragma once
#include <stdint.h>
#include <string.h>
#include <math.h>
#include <type_traits>
#include <initializer_list>

// Serializable game rules. No engine pointers or UI state in a campaign.
namespace village {
using Id=uint32_t;
constexpr int MaxPeople=20, MaxNeighbours=8, MaxWood=60;
constexpr Id Invalid=0xffffffffu;
constexpr int SeasonMs=150000;
constexpr int DataVersion=1;

struct Point {float x=0, y=0, z=0;};
inline float distance(Point a,Point b) {
    float x=a.x-b.x,y=a.y-b.y,z=a.z-b.z;
    return sqrtf(x*x+y*y+z*z);
}
inline bool valid(Point a) {
    float d=a.x*a.x+a.y*a.y+a.z*a.z;
    return d>1 && d<1.0e12f;
}
inline int smaller(int a,int b){return a<b?a:b;}
inline int bigger(int a,int b){return a>b?a:b;}
inline int clamp(int x,int a,int b){return smaller(b,bigger(x,a));}

enum class Role: int32_t {Free, Wood, Hunter, Picker};
enum class Task: int32_t {Idle, Outbound, Cutting, Home, Hunting, Foraging, Resting};
enum class Build: uint32_t {Workshop=1, Dryer=2, Store=4};
enum class Note: int32_t {
    Welcome, Working, NoAdult, NoTarget, NoForest, Back, Unloaded, Blocked,
    Reserve, Poor, Busy, Trade, NewSeason, Storm, Protected, Built, Exists,
    NoWood, NoRoom, WildFood, DayOff, Full, Stop, Cancel, NoNeighbour,
    Direct, Overview, Lost, Return, Unknown, Checkpoint, Attack, GoodDeal,
    Rest, Ready, Supply, NoTrade, Camp, Carry, Finished, Chief, BusyHands,
    ReachGrove, WaitAtGrove, BringItHome, FinishedFull
};
enum class Action: int32_t {
    None, Fold, People, Works, Trade, Previous, Next, ReserveDown, ReserveUp,
    PickWood, Hunt, Gather, Recall, Stop, Pilot, Workshop, Dryer, Store, Picnic,
    PrevNeighbour, NextNeighbour, SellFood, BuyFood, Help, Auto, Extended, Language
};
struct Person {
    Id id=Invalid;
    Role role=Role::Free;
    Task task=Task::Idle;
    Id target=Invalid;
    Point goal{};
    int32_t timer=0, effort=0, retry=0, wood=0;
    int32_t logging=0, hunting=0, gathering=0, hadMeal=0;
    int32_t site=0;
};
struct Partner {
    Id id=Invalid;
    int32_t wood=8, wait=0, deals=0, stockTime=0;
};
struct State {
    Id tribe=Invalid;
    int32_t wood=0, reserve=10, season=0, clock=0;
    uint32_t works=0;
    int32_t delivered=0, meals=0, trades=0, feasts=0, foodProgress=0, completed=0, autoReturn=1;
    Person people[MaxPeople]{};
    Partner neighbours[MaxNeighbours]{};
    bool has(Build b) const {return (works & uint32_t(b))!=0;}
    bool rain() const {return season%3==2;}
    int need() const {return has(Build::Store)?0:4;}
    int harvest() const {return 2+(has(Build::Workshop)?1:0)+(season%3==0?1:0);}
};
static_assert(std::is_trivially_copyable<State>::value,"Only store value objects");
struct SaveHeader {uint32_t signature=0x314D4353u,version=DataVersion,bytes=sizeof(State),sum=0;};
inline uint32_t checksum(const State& s) {
    uint32_t out=2166136261u;
    const auto* p=reinterpret_cast<const unsigned char*>(&s);
    for(size_t n=0;n<sizeof(State);++n) out=(out^p[n])*16777619u;
    return out;
}
inline bool acceptable(const SaveHeader& h,const State& s) {
    if(h.signature!=SaveHeader{}.signature || h.version!=DataVersion || h.bytes!=sizeof(State) || h.sum!=checksum(s)) return false;
    if(s.wood<0 || s.wood>MaxWood || s.reserve<0 || s.reserve>40 || s.season<0 || s.season>10000000 ||
       s.clock<0 || s.clock>=SeasonMs || s.works>7 || s.autoReturn<0 || s.autoReturn>1 || s.completed<0 || s.completed>1) return false;
    for(int n:{s.delivered,s.meals,s.trades,s.feasts,s.foodProgress}) if(n<0 || n>100000000) return false;
    for(const auto& p:s.people) {
        if(int(p.role)<0 || p.role>Role::Picker || int(p.task)<0 || p.task>Task::Resting || p.wood<0 || p.wood>8) return false;
        if(p.task==Task::Outbound || p.task==Task::Cutting) if(!valid(p.goal)) return false;
        for(int n:{p.timer,p.effort,p.retry,p.logging,p.hunting,p.gathering,p.site,p.hadMeal}) if(n<0 || n>100000000)return false;
    }
    for(const auto& p:s.neighbours) if(p.wood<0 || p.wood>18 || p.wait<0 || p.wait>60000 ||
       p.deals<0 || p.deals>1000000 || p.stockTime<0 || p.stockTime>=45000) return false;
    return true;
}
struct Member {Id id=Invalid;Point pos{};bool adult=false, selected=false, carryingFood=false,hungry=false, hurt=false;};
struct Neighbour {Id id=Invalid;int food=0;bool hostile=false;};
struct Target {Id id=Invalid;Point pos{};float strength=0.f;};
struct Scene {
    Id tribe=Invalid,aim=Invalid;
    int food=0,population=0,count=0,partnerCount=0,forestCount=0,animalCount=0,plantCount=0;
    Point home{};
    Member adults[MaxPeople]{};
    Neighbour neighbours[MaxNeighbours]{};
    Point forest[16]{};
    Target animals[64]{},plants[64]{};
    bool nativeGather=false;
    const Member* byId(Id id) const {
        for(int i=0;i<count;++i)if(adults[i].id==id)return &adults[i];
        return nullptr;
    }
    int index(Id id) const {
        for(int i=0;i<count;++i)if(adults[i].id==id)return i;
        return -1;
    }
};
struct Feedback {
    Note note=Note::Welcome;
    int amount=0,visible=10500;
    void show(Note msg,int n=0,int duration=4600) {note=msg;amount=n;visible=duration;}
};
struct Ui {
    int page=0, neighbour=0, lastFood=-1, manualDelay=0, pulse=0;
    Id choice=Invalid, lastSelection=Invalid, pilot=Invalid;
    bool folded=false, english=false, manualChop=false;
    Point waypoint{};
    int chopMs=0;
    Feedback toast{};
    int lockedWood=0,managedCount=0,overrideMs=0,preferredCount=0;
    Id managed[MaxPeople]{},preferred[MaxPeople]{};
    bool outside(Id who)const{
        for(int i=0;i<managedCount;++i)if(managed[i]==who)return true;
        return false;
    }
    bool favoured(Id who)const{
        for(int i=0;i<preferredCount;++i)if(preferred[i]==who)return true;
        return false;
    }
};
struct Offer {int food,wood;};
inline Offer price(const Partner& other, int food,bool sellFood) {
    if(sellFood) return {food<12?6:8, other.deals>=2?5:4};
    return {other.deals>=2?9:7,food>22?3:4};
}
inline int cost(Build b){return b==Build::Workshop?4:b==Build::Dryer?6:8;}
inline int practice(const Person& p){
    return p.role==Role::Wood?p.logging:p.role==Role::Hunter?p.hunting:p.role==Role::Picker?p.gathering:0;
}
inline int level(int xp){return xp>=8?3:xp>=3?2:1;}
inline int cutTime(const State& s,const Person& p){
    return (s.rain()?8000:5500)-750*(level(p.logging)-1);
}
struct Orders {
    virtual bool walk(Id,Point)=0;
    virtual bool home(Id)=0;
    virtual bool pursue(Id, Id, bool hunt)=0;
    // Transfer is atomic from the point of view of the rules.
    virtual bool exchange(Id other,int localDelta)=0;
    virtual bool changeFood(int delta)=0;
    virtual void goodwill(Id other)=0;

protected:
    ~Orders()=default;
};

class Village {
    static void idle(Person& p,int cooldown=0) {
        p.task=Task::Idle;p.timer=p.effort=p.hadMeal=0;p.retry=cooldown;p.target=Invalid;
    }
    static void turnHome(Person& p,Orders& game) {
        idle(p);p.task=Task::Home;p.retry=3600;
        game.home(p.id);
    }
    bool claimed(Id id) const {
        for(const auto& p:s.people) if(p.id!=Invalid && p.target==id && p.task==Task::Hunting)return true;
        return false;
    }
    bool start(Person& p,const Member& who,const Scene& w,Orders& game,bool user) {
        p.retry=3200;
        if(p.wood) {turnHome(p,game);return true;}
        if(who.carryingFood || who.hungry || who.hurt){
            if(user) ui.toast.show(who.carryingFood?Note::BusyHands:Note::Rest);
            return false;
        }
        if(p.role==Role::Wood){
            if(s.wood>=MaxWood){if(user)ui.toast.show(Note::Full);return false;}
            if(!w.forestCount){if(user)ui.toast.show(Note::NoForest);return false;}
            p.goal=w.forest[p.site%w.forestCount];
            if(!valid(p.goal) || !game.walk(p.id,p.goal)){if(user)ui.toast.show(Note::Blocked);return false;}
            p.task=Task::Outbound;p.timer=0;p.effort=0;
        }else if(p.role==Role::Hunter || p.role==Role::Picker) {
            bool hunt=p.role==Role::Hunter;
            const auto* ts=hunt?w.animals:w.plants;
            int count=hunt?w.animalCount:w.plantCount;
            float best=hunt?220.f:105.f;
            Id id=Invalid;
            for(int i=0;i<count;++i){
                float d=distance(who.pos,ts[i].pos);
                if(ts[i].id==Invalid || (hunt && claimed(ts[i].id)))continue;
                if(user && ts[i].id==w.aim && d<(hunt?130.f:105.f)){id=ts[i].id;break;}
                if(hunt && (d>105.f || ts[i].strength>110.f))continue;
                // Solo hunters prefer a weaker, nearby animal. A deliberate selection overrides this.
                float score=d+(hunt?.85f*ts[i].strength:0.f);
                if(score<best){id=ts[i].id;best=score;}
            }
            if((id==Invalid && (hunt || !w.nativeGather)) || !game.pursue(p.id,id,hunt)) {
                if(user)ui.toast.show(Note::NoTarget);
                return false;
            }
            p.task=hunt?Task::Hunting:Task::Foraging;
            p.hadMeal=0;p.target=id;p.timer=0;
        }else return false;
        if(user)ui.toast.show(Note::Working);
        return true;
    }
    void unloading(Person& p){
        int n=smaller(MaxWood-s.wood,p.wood);
        s.wood+=n;p.wood-=n;
        if(n){s.delivered+=n;ui.toast.show(Note::Unloaded,n,3000);}
        if(!p.wood){++p.logging;idle(p,1600);}
        else {p.retry=3500;ui.toast.show(Note::Full);}
    }
    void schedule(Person& p,const Member& who,const Scene& w,Orders& game,int dt){
        if(ui.outside(p.id))return;
        if(p.id==ui.pilot) {
            if(p.wood){
                ui.manualChop=false;
                if(distance(who.pos,w.home)<12 && s.wood<MaxWood)unloading(p);
            }else if(ui.manualChop){
                if(who.carryingFood || who.hungry || who.hurt){
                    ui.manualChop=false;ui.chopMs=0;ui.toast.show(Note::Rest);return;
                }
                // A manual order marks the grove. Only another explicit press
                // may send the villager there, never a retry timer.
                if(distance(who.pos,ui.waypoint)<=6.5f){
                    if(!ui.chopMs)ui.toast.show(Note::WaitAtGrove);
                    ui.chopMs+=dt;
                    if(ui.chopMs>=cutTime(s,p)){
                        idle(p);
                        p.wood=s.harvest()+(level(p.logging)==3?1:0);
                        ui.chopMs=0;ui.manualChop=false;
                        ui.toast.show(Note::BringItHome,p.wood,10000);
                    }
                }
            }
            return;
        }
        p.retry=bigger(0,p.retry-dt);
        if(p.task==Task::Idle){
            if(p.role!=Role::Free && !p.retry)start(p,who,w,game,false);
            return;
        }
        p.timer+=dt;
        if(p.task==Task::Hunting || p.task==Task::Foraging){
            if(p.task==Task::Hunting && who.hurt && !who.carryingFood){
                p.role=Role::Free;turnHome(p,game);ui.toast.show(Note::Rest);return;
            }
            if(who.carryingFood)p.hadMeal=1;
            if(p.hadMeal && !who.carryingFood && distance(who.pos,w.home)<19.f) {
                if(p.task==Task::Hunting)++p.hunting;else ++p.gathering;
                const int trips=p.task==Task::Hunting?p.hunting:p.gathering;
                idle(p,2500-650*(level(trips)-1));
            }else if(p.timer>65000 || (p.timer>21000 && !who.carryingFood && distance(who.pos,w.home)<12.f)){
                idle(p,5000);
            }
            return;
        }
        if(p.task==Task::Home) {
            if(distance(who.pos,w.home)<12.f){
                if(p.wood){if(!p.retry || s.wood<MaxWood)unloading(p);}
                else idle(p,2500);
            }else if(!p.retry){
                if(p.timer>39000){
                    p.role=Role::Free;idle(p);ui.toast.show(Note::Carry);
                }else{
                    // Standard return orders sometimes stop at the edge of the village.
                    if(p.wood && p.timer>=8000 && !who.hurt && !who.hungry)game.walk(p.id,w.home);
                    else game.home(p.id);
                    p.retry=5500;
                }
            }
            return;
        }
        if(p.task==Task::Outbound || p.task==Task::Cutting) {
            if(who.carryingFood || who.hungry || who.hurt) {idle(p,5000);return;}
            if(p.timer>29000) {
                ++p.site;
                if(p.site%3==0){p.role=Role::Free;ui.toast.show(Note::Blocked);game.home(p.id);}
                idle(p,3000);
                return;
            }
            float d=distance(who.pos,p.goal);
            if(d<=6.5f) {
                p.task=Task::Cutting;p.effort+=dt;
                int ms=cutTime(s,p);
                if(p.effort>=ms){
                    p.wood=s.harvest()+(level(p.logging)==3?1:0);
                    turnHome(p,game);
                }
            }else if(!p.retry){
                p.task=Task::Outbound;
                game.walk(p.id,p.goal);
                p.retry=3600;
            }
        }
    }
public:
    State s{};
    Ui ui{};
    int availableWood()const{return bigger(0,s.wood-ui.lockedWood);}
    bool canSpend(int food,int amount)const{return food>=amount && (food-amount>=s.reserve || ui.overrideMs>0);}
    Person* worker(Id id) {
        if(id!=Invalid)for(auto& p:s.people)if(p.id==id)return &p;
        return nullptr;
    }
    Partner* partner(Id id) {
        if(id!=Invalid)for(auto& p:s.neighbours)if(p.id==id)return &p;
        return nullptr;
    }
    void sync(const Scene& w) {
        if(w.tribe==Invalid)return;
        if(s.tribe!=Invalid && s.tribe!=w.tribe){bool en=ui.english; s=State{};ui=Ui{};ui.english=en;}
        s.tribe=w.tribe;
        Id selected=Invalid;int picks=0;
        for(int i=0;i<w.count;++i){
            auto& m=w.adults[i];
            if(m.selected){selected=m.id;++picks;}
            if(!worker(m.id)){
                for(auto& p:s.people)if(p.id==Invalid || !w.byId(p.id)){
                    p=Person{};p.id=m.id;p.site=i;break;
                }
            }
        }
        if(picks!=1)selected=Invalid;
        if(ui.pilot!=Invalid && !w.byId(ui.pilot)){ui.pilot=Invalid;ui.manualChop=false;ui.chopMs=0;ui.toast.show(Note::Lost);}
        if(selected!=Invalid && selected!=ui.lastSelection && ui.pilot==Invalid) ui.choice=selected;
        ui.lastSelection=selected;
        if(!w.byId(ui.choice))ui.choice=w.count?w.adults[0].id:Invalid;
        for(auto& p:s.people)if(p.id!=Invalid && !w.byId(p.id))p=Person{};
        for(int i=0;i<w.partnerCount;++i){
            auto id=w.neighbours[i].id;
            if(partner(id))continue;
            for(auto& p:s.neighbours) {
                bool active=false;
                for(int j=0;j<w.partnerCount;++j)if(w.neighbours[j].id==p.id)active=true;
                if(!active){p=Partner{};p.id=id;break;}
            }
        }
        ui.neighbour=clamp(ui.neighbour,0,bigger(w.partnerCount-1,0));
    }
    void step(Scene& w,Orders& game,int dt){
        if(w.tribe==Invalid || dt<=0)return;
        sync(w);
        dt=smaller(dt,1000);
        ui.toast.visible=bigger(0,ui.toast.visible-dt);
        ui.manualDelay=bigger(0,ui.manualDelay-dt);
        ui.overrideMs=bigger(0,ui.overrideMs-dt);
        s.clock+=dt;
        if(s.clock>=SeasonMs) {
            s.clock-=SeasonMs;++s.season;
            if(s.rain()){
                int loss=smaller(availableWood(),s.need());
                s.wood-=loss;
                ui.toast.show(s.has(Build::Store)?Note::Protected:Note::Storm,loss,7000);
            }else ui.toast.show(Note::NewSeason,0,5000);
        }
        for(auto& p:s.neighbours)if(p.id!=Invalid){
            p.wait=bigger(0,p.wait-dt);
            p.stockTime+=dt;
            if(p.stockTime>=45000){p.stockTime-=45000;p.wood=smaller(18,p.wood+2);}
        }
        int food=w.food;
        // Count only gains made outside this module. Trade and bonuses set the new baseline.
        if(ui.lastFood>=0 && food>ui.lastFood && food-ui.lastFood<180){
            int delivered=food-ui.lastFood;
            s.meals+=delivered;
            if(s.has(Build::Dryer)){
                s.foodProgress+=delivered;
                int extra=smaller(150,s.foodProgress/5);
                if(extra>0 && game.changeFood(extra)){
                    s.foodProgress-=extra*5;food+=extra;
                    ui.toast.show(Note::WildFood,extra,2800);
                }
            }
        }
        ui.lastFood=w.food=food;
        // A reserve may send one helper on one trip. Never convert the whole idle
        // population into foragers on consecutive simulation updates.
        bool sentHelper=false;
        for(const auto& worker:s.people){
            if(worker.role==Role::Free && (worker.task==Task::Foraging || worker.task==Task::Hunting)){sentHelper=true;break;}
        }
        if(s.autoReturn && food<s.reserve && !sentHelper) {
            for(int pass=0;pass<2 && !sentHelper;pass++)for(int i=0;i<w.count;++i){
                const auto& who=w.adults[i];
                auto* p=worker(who.id);
                if(!p || ui.outside(who.id) || ui.favoured(who.id)!=(pass==0) || p->id==ui.pilot || p->role!=Role::Free || p->task!=Task::Idle || p->wood ||
                   p->retry>0 || who.selected || who.hungry || who.hurt || who.carryingFood || distance(who.pos,w.home)>16)continue;
                p->role=Role::Picker;
                if(start(*p,who,w,game,false)){ui.toast.show(Note::Supply);sentHelper=true;}
                else if(w.animalCount){p->role=Role::Hunter;if(start(*p,who,w,game,false)){ui.toast.show(Note::Supply);sentHelper=true;}}
                // Only one trip. Reconsider the next order after the return.
                p->role=Role::Free;
                break;
            }
        }
        for(int i=0;i<w.count;++i){
            auto& m=w.adults[i];
            if(auto* p=worker(m.id))schedule(*p,m,w,game,dt);
        }
        if(!s.completed && s.delivered>=6 && s.meals>=10 && s.works && (s.trades>0 || s.feasts>0)) {
            int awarded=smaller(5,MaxWood-s.wood);
            s.completed=1;s.wood+=awarded;
            ui.toast.show(awarded?Note::Finished:Note::FinishedFull,awarded,12000);
        }
    }
    void leavePilot(const Scene& w,Orders& game){
        auto* p=worker(ui.pilot);
        if(p && w.byId(p->id)){
            if(p->wood)turnHome(*p,game);
            else if(p->task==Task::Hunting || p->task==Task::Foraging){
                if(!w.byId(p->id)->carryingFood)idle(*p,900);
            }else if(p->task!=Task::Cutting && p->task!=Task::Outbound)idle(*p,900);
            else p->retry=0;
        }
        ui.pilot=Invalid;ui.manualChop=false;ui.chopMs=0;
        ui.toast.show(Note::Overview);
    }
    void command(Action action,Scene& w,Orders& game){
        if(w.tribe==Invalid || action==Action::None)return;
        sync(w);
        auto& toast=ui.toast;
        switch(action){
        case Action::Fold:ui.folded=!ui.folded;return;
        case Action::Language:ui.english=!ui.english;return;
        case Action::People:case Action::Works:case Action::Trade:
            ui.page=int(action)-int(Action::People);ui.folded=false;return;
        case Action::Previous:case Action::Next:
            if(ui.pilot!=Invalid)leavePilot(w,game);
            if(w.count)ui.choice=w.adults[(w.index(ui.choice)+w.count+(action==Action::Next?1:-1))%w.count].id;
            return;
        case Action::ReserveDown:case Action::ReserveUp:
            s.reserve=clamp(s.reserve+(action==Action::ReserveDown?-5:5),0,40);return;
        case Action::Auto:s.autoReturn=!s.autoReturn;return;
        case Action::Workshop:case Action::Dryer:case Action::Store:{
            auto b=action==Action::Workshop?Build::Workshop:action==Action::Dryer?Build::Dryer:Build::Store;
            if(s.has(b)){toast.show(Note::Exists);return;}
            if(availableWood()<cost(b)){toast.show(Note::NoWood,cost(b)-availableWood());return;}
            s.wood-=cost(b);s.works|=uint32_t(b);toast.show(Note::Built);return;
        }
        case Action::Picnic:{
            if(ui.manualDelay){toast.show(Note::Busy);return;}
            if(availableWood()<5){toast.show(Note::NoWood,5-availableWood());return;}
            if(!canSpend(w.food,8)){toast.show(Note::Reserve);return;}
            if(!game.changeFood(-8)){toast.show(Note::NoTrade);return;}
            s.wood-=5;ui.lastFood=w.food-=8;ui.overrideMs=0;
            // Use only our saved skills. The GA combatant maximum isn't reliable
            // for citizens and must never be written back as their health.
            for(auto& guest:s.people)if(guest.id!=Invalid && w.byId(guest.id)){
                for(auto* skill:{&guest.logging,&guest.hunting,&guest.gathering})
                    if(*skill<8)*skill=smaller(8,*skill+3);
            }
            ++s.feasts;ui.manualDelay=6000;toast.show(Note::Camp);return;
        }
        case Action::PrevNeighbour:case Action::NextNeighbour:
            if(w.partnerCount)ui.neighbour=(ui.neighbour+w.partnerCount+(action==Action::NextNeighbour?1:-1))%w.partnerCount;
            return;
        case Action::SellFood:case Action::BuyFood:{
            if(!w.partnerCount){toast.show(Note::NoNeighbour);return;}
            auto& n=w.neighbours[ui.neighbour];
            auto* p=partner(n.id);
            if(!p || n.hostile){toast.show(Note::Attack);return;}
            if(p->wait){toast.show(Note::Busy,(p->wait+999)/1000);return;}
            const bool sell=action==Action::SellFood;
            auto offer=price(*p,n.food,sell);
            if(sell && !canSpend(w.food,offer.food)){toast.show(Note::Reserve);return;}
            if(!sell && availableWood()<offer.wood){toast.show(Note::NoWood,offer.wood-availableWood());return;}
            if((sell && p->wood<offer.wood)||(!sell && n.food-offer.food<5)){toast.show(Note::Poor);return;}
            if((sell && s.wood+offer.wood>MaxWood)||(!sell && p->wood+offer.wood>18)){toast.show(Note::NoRoom);return;}
            const int df=sell?-offer.food:offer.food, dw=sell?offer.wood:-offer.wood;
            if(!game.exchange(n.id,df)){toast.show(Note::NoTrade);return;}
            w.food+=df;n.food-=df;s.wood+=dw;p->wood-=dw;ui.lastFood=w.food;
            if(sell)ui.overrideMs=0;
            ++p->deals;++s.trades;p->wait=35000;
            game.goodwill(n.id);
            toast.show(p->deals==2?Note::GoodDeal:Note::Trade);return;
        }
        case Action::Help:ui.page=3;ui.folded=false;return;
        default:break;
        }
        auto* p=worker(ui.choice);
        const auto* who=w.byId(ui.choice);
        if(!p || !who){toast.show(Note::NoAdult);return;}
        if(action==Action::Pilot){
            if(ui.pilot!=Invalid){leavePilot(w,game);return;}
            ui.pilot=p->id;ui.page=0;ui.folded=false;
            ui.manualChop=false;ui.chopMs=0;
            toast.show(p->wood?Note::BringItHome:Note::Direct,p->wood,7500);
            return;
        }
        if(ui.outside(p->id)){toast.show(Note::Busy);return;}
        if(ui.pilot==p->id && action==Action::PickWood){
            if(p->wood){toast.show(Note::BringItHome,p->wood);return;}
            if(who->carryingFood){toast.show(Note::BusyHands);return;}
            if(who->hungry || who->hurt){toast.show(Note::Rest);return;}
            if(s.wood>=MaxWood){toast.show(Note::Full);return;}
            if(ui.manualChop){
                if(distance(who->pos,ui.waypoint)<=6.5f){toast.show(Note::WaitAtGrove);return;}
                toast.show(game.walk(p->id,ui.waypoint)?Note::ReachGrove:Note::Blocked);return;
            }
            float nearest=135.f;int chosen=-1;
            for(int i=0;i<w.forestCount;++i){
                float d=distance(who->pos,w.forest[i]);
                if(valid(w.forest[i]) && d<nearest){nearest=d;chosen=i;}
            }
            if(chosen<0){toast.show(Note::NoForest);return;}
            ui.waypoint=w.forest[chosen];
            ui.manualChop=true;ui.chopMs=0;
            ui.page=0;ui.folded=false;toast.show(Note::ReachGrove,0,9000);return;
        }
        if(ui.pilot!=Invalid)leavePilot(w,game);
        if(action==Action::Stop){
            p->role=Role::Free;idle(*p,10000);
            if(p->wood)turnHome(*p,game);
            toast.show(p->wood?Note::Back:Note::Stop);
            return;
        }
        if(action==Action::Recall){
            p->role=Role::Free;turnHome(*p,game);toast.show(Note::Back);return;
        }
        if(p->wood){turnHome(*p,game);toast.show(Note::Back);return;}
        if(action!=Action::PickWood && action!=Action::Hunt && action!=Action::Gather)return;
        if(who->carryingFood){toast.show(Note::BusyHands);return;}
        const Person prev=*p;
        idle(*p);
        p->role=action==Action::PickWood?Role::Wood:action==Action::Hunt?Role::Hunter:Role::Picker;
        if(!start(*p,*who,w,game,true))*p=prev;
    }
};
}
