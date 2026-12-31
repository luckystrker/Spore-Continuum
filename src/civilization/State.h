#pragma once
#include "../shared/History.h"
#include "../tribe/District.h"

namespace nations {
using namespace history;
// Serialization capacity, not a claim about a playable or stable world size.
constexpr int Cities=64,Countries=32,Routes=104,Units=192,Treaties=Countries*(Countries-1)/2;
enum class Road:int {Land,Water,Air};
enum class Purpose:int {Military,Cultural,Trade};
enum class Building:int {Homes,Industry,Arts,Port};
enum class Order:int {Wait,Travel,Strike,Guard,Return,Preach,Deliver,Block};
enum class Agreement:int {Open,Trade,Ally,Embargo,War,Peace};
enum class Victory:int {Science,Commerce,Federation,Control};
enum class Halt:int {Moving,NoRoad,Closed,Sanctions,Missing,NoGoods,Waiting};
enum Code:int {
    PreviousCity=10,NextCity,PreviousSide,NextSide,OlderUnit,OtherUnit,NextPlace,BuildCity,Left,Right,Farther,Nearer,
    PreviousBuilding,NextBuilding,Raise,EditBuilding,Upgrade,ChangeHull,ChangeRole,Create,EditVehicle,
    Group,Go,CallBack,Defend,Fight,Preach,Drive,NextDestination,LastDestination,Connect,Blockade,Alternate,
    EarlierRoute,LaterRoute,CloseRoute,Trade,Aid,Ally,Sanctions,War,Peace,Convince,Festival,Capital,Split,Join,
    Study,Rocket,NextPath,PreviousPath,Launch,Confirm,Cancel,Sample,Less,More,Mark,Adopt,RemovePort,Scout,
    AllUnits,Repair,ChangeCourse,NextAuthority,LastAuthority,ChooseTarget,OtherCountry,LeaveGroup,AcceptPlan,ApplyModel,Dense
};
struct Town {
    Id id=None,native=None,owner=None,ancestor=None,converter=None;
    Key species{},hall{};
    V at{},port{};
    int alive=1,coast=0,open=0,homes=0,mills=0,theatres=0,rawMood=0,rawIncome=0;
    int morale=60,trade=0,spice=0,opinion=0,unrest=0,fort=100,custom=0,ritual=0,advance=0;
    uint32_t changed=0,defended=0;
    int delta(Building kind)const{
        return kind==Building::Homes?4:kind==Building::Industry?-9:kind==Building::Arts?14:2;
    }
    int health()const{
        return limit(55+homes*4+theatres*14-mills*9+limit(rawMood,-16,16)+int(ritual>0)*15+
            int(custom!=0)*5-3*unrest+(open?2:0),0,100);
    }
    int revenue()const{return high(0,5+homes*2+mills*12+trade*3+open*4+(morale-50)/6);}
    int price(Building which)const{return (which==Building::Port?400:which==Building::Industry?280:200)+25*(homes+mills+theatres);}
    int extra(Building which)const{return (which==Building::Port?4:which==Building::Industry?12:which==Building::Homes?2:0);}
    bool valid()const{
        return id!=None && owner!=None && at.pos() && port.good() && bit(alive) && bit(coast) && bit(open) &&
           (!open || (port.pos() && coast)) && in(homes,0,200) && in(mills,0,200) && in(theatres,0,200) &&
           in(morale,0,100) && in(spice,0,1000) && in(opinion,0,100) && in(fort,0,100) &&
           in(unrest,0,20) && in(ritual,0,100);
    }
};
struct Country {
    Id id=None,native=None,capital=None,ancestor=None;
    Key people{};wchar_t title[40]{};
    int alive=1,wealth=0,era=0,insight=0,income=0,traditional=0,settled=0,policy=0;
    int victories=0,delivered=0,conversion=0,seat=0;
    bool valid()const{return id!=None && !title[39] && bit(alive) && in(wealth,0,MaximumBalance) && in(era,0,3) && in(insight,0,50000) &&
        in(victories,0,10000000) && in(delivered,0,10000000) && in(conversion,0,10000000);}
};
struct Vehicle {
    Id id=None,owner=None,home=None,target=None,base=None;
    Key model{};
    V at{},dest{};
    Road road=Road::Land;
    Purpose role=Purpose::Military;
    Order order=Order::Wait;
    int group=0,era=0,stock=100,ammo=3,damage=0,waiting=0,active=1,custom=0;
    uint32_t seen=0;
    bool supplied()const{return base!=None && stock>0;}
    bool valid()const{return id!=None && owner!=None && at.pos() && dest.good() && in(int(road),0,2) && in(int(role),0,2) &&
        in(int(order),0,7) && bit(group) && bit(active) && in(stock,0,100) && in(ammo,0,8) && in(era,0,3);}
};
struct Accord {
    Id first=None,second=None,issuer=None;
    Agreement status=Agreement::Open;
    int trust=0,reason=0;
    uint32_t expires=0,paid=0;
    bool open()const{return status!=Agreement::Embargo && status!=Agreement::War;}
    bool safe()const{return status==Agreement::Ally || status==Agreement::Peace;}
    bool contains(Id side)const{return first==side || second==side;}
    Id partner(Id a)const{return first==a?second:second==a?first:None;}
};
struct Line {
    Id id=None,from=None,to=None,carrier=None;
    Road road=Road::Land;Halt problem=Halt::Waiting;
    int active=1,backup=0,cargo=0,returning=0,wait=0;
    uint32_t generation=0,settled=0;
};
struct Heritage {
    Id tribe=None,city=None;
    Key species{};V at{};
    int established=0,custom=0,treaty=0,matched=0;
};
struct Census {
    V firstSite{};
    uint32_t fingerprint=0;
    int total=0,sides=0,passed=0,failed=0,connected=0,sites=0,coast=0;
    unsigned memory=0,worst=0;
    int loaded=0; // 0 incomplete, 1 saved, 2 restored and compared, 3 rejected
    bool valid()const{
        return firstSite.good() && in(total,0,Cities) && in(sides,0,Countries) && in(passed,0,Cities) &&
            in(failed,0,Cities+1) && in(connected,0,total) && in(sites,0,180) && in(coast,0,180) && in(loaded,0,3);
    }
};
struct State {
    Census checkpoint{};
    Country nations[Countries]{};
    Town towns[Cities]{};
    Vehicle units[Units]{};
    Line routes[Routes]{};
    Accord treaties[Treaties]{};
    Heritage past[district::Villages]{};
    int countries=0,cities=0,vehicles=0,lines=0,pairs=0,predecessors=0;
    Id player=None,serial=0,home=None,rocketCity=None;
    Key craft{},body{};
    int adopted=0,tradition=0,blueprint=0,launched=0,mandate=0,reserve=0;
    Victory path=Victory::Science;
    uint32_t depart=0;int program=0,boost=0;
    Id next(){
        do{serial++;}while(!serial || serial==None);
        return serial;
    }
    Country* side(Id id){for(int i=0;i<countries;i++)if(nations[i].id==id)return nations+i;return nullptr;}
    Country* byNation(Id id){if(id!=None)for(int i=0;i<countries;i++)if(nations[i].native==id)return nations+i;return nullptr;}
    Town* city(Id id){for(int i=0;i<cities;i++)if(towns[i].id==id)return towns+i;return nullptr;}
    Town* byTown(Id id){if(id!=None)for(int i=0;i<cities;i++)if(towns[i].native==id)return towns+i;return nullptr;}
    Vehicle* unit(Id id){for(int i=0;i<vehicles;i++)if(units[i].id==id)return units+i;return nullptr;}
    Accord* pact(Id a,Id b,bool create=true){
        if(a==b || a==None || b==None)return nullptr;
        Id first=low(a,b),second=high(a,b);
        for(int i=0;i<pairs;++i)if(treaties[i].first==first && treaties[i].second==second)return treaties+i;
        if(!create || pairs==Treaties)return nullptr;
        auto& next=treaties[pairs++];next.first=first;next.second=second;return &next;
    }
    bool legal(Id from,Id to){
        if(from==to)return true;auto* p=pact(from,to,false);return !p || p->open();
    }
    int count(Id owner)const{
        int total=0;for(int i=0;i<cities;i++)if(towns[i].alive && (owner==None || towns[i].owner==owner))++total;return total;
    }
    int allies(Id owner)const{
        int total=0;for(int i=0;i<pairs;i++)if(treaties[i].contains(owner) && treaties[i].status==Agreement::Ally)++total;
        return total;
    }
    int living()const{int total=0;for(int i=0;i<countries;i++)if(nations[i].alive && count(nations[i].id)>0)total++;return total;}
    bool qualified(Country& side,Victory which)const{
        if(!count(side.id))return false;
        switch(which){
        case Victory::Science:return side.era>=3 && side.insight>=8;
        case Victory::Commerce:return side.delivered>=8 && side.wealth>=4000;
        case Victory::Federation:return living()>=2 && (1+allies(side.id))*2>living();
        case Victory::Control:return count(None)>=2 && count(side.id)*3>=count(None)*2;
        default:return false;
        }
    }
    Passage exportTo(Id game)const{
        Passage p{};if(player==None)return p;
        p.who=game;p.place=home;p.body=body;p.peace=allies(player);
        p.force=count(player);p.traits=(tradition&7)|(int(path)<<4);
        for(int i=0;i<countries;i++)if(nations[i].id==player)p.ideas=nations[i].era;
        p.choice=path==Victory::Control?Origin::Force:path==Victory::Science?Origin::Invention:Origin::Nurture;
        return p;
    }
    bool valid()const{
        if(!checkpoint.valid() || !in(countries,0,Countries) || !in(cities,0,Cities) || !in(vehicles,0,Units) || !in(lines,0,Routes) ||
           !in(pairs,0,Treaties) || !in(predecessors,0,district::Villages) || !in(int(path),0,3) || !bit(adopted) ||
           !bit(launched) || !in(program,0,100) || !in(mandate,0,1))return false;
        auto known=[&](Id id){for(int i=0;i<countries;i++)if(nations[i].id==id)return true;return false;};
        if(player!=None && !known(player))return false;
        for(int i=0;i<countries;i++){
            const auto& c=nations[i];if(!c.valid())return false;
            for(int j=0;j<i;j++)if(c.id==nations[j].id || (c.native!=None && c.native==nations[j].native))return false;
        }
        for(int i=0;i<cities;i++){
            auto& t=towns[i];if(!t.valid() || !known(t.owner))return false;
            for(int j=0;j<i;j++)if(t.id==towns[j].id || (t.native!=None && t.native==towns[j].native))return false;
        }
        for(int i=0;i<vehicles;i++)if(!units[i].valid() || !known(units[i].owner))return false;
        for(int i=0;i<lines;i++){
            auto& l=routes[i];if(!l.id || l.from==l.to || !in(int(l.road),0,2) || !in(int(l.problem),0,6) ||
                !bit(l.active) || !bit(l.returning) || !bit(l.backup) || !in(l.cargo,0,12) || l.settled>l.generation)return false;
        }
        for(int i=0;i<pairs;i++){
            auto& p=treaties[i];if(p.first>=p.second || !known(p.first) || !known(p.second) ||
               !in(int(p.status),0,5) || !in(p.trust,-100,100))return false;
        }
        for(int i=0;i<predecessors;i++)if(!past[i].at.pos() || !bit(past[i].matched))return false;
        return true;
    }
};
inline void inherit(State& s,district::State& previous,Book& b){
    b.grant(Stage::City,[&](const Passage& p){
        if(p.who==None || p.place!=previous.tribe || previous.tribe==None)return true;
        s.tradition=int(previous.culture.way);s.body=previous.form;
        s.blueprint=previous.choice==2?1:0;
        s.boost=low(9,p.ideas+2*s.blueprint);s.reserve=low(p.peace,5);
        for(int pass=1;pass>=0;--pass)for(int i=0;i<previous.nations;i++){
            auto& q=previous.folk[i];if(!q.alive || !q.at.pos() || int(q.city!=0)!=pass)continue;
            auto& h=s.past[s.predecessors++];h.tribe=q.id;h.at=q.at;h.city=q.cityId;h.species=q.form;
            h.custom=q.culture;h.established=q.city;
            auto* rel=previous.relation(previous.tribe,q.id,false);
            if(rel)h.treaty=int(rel->state);
        }
        return true;
    });
}
}
