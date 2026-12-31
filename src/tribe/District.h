#pragma once
#include "../shared/UI.h"
#include "Village.h"

namespace district {
using namespace history;
constexpr int Villages=8,Camps=4,Workers=20,Animals=8,Sheds=9;
enum class Kind:int {Hunting,Fishing,Timber,Shore};
enum class Job:int {Pen,Haul,Watch,March};
enum class Way:int {None,Trackers,Traders,Keepers,Builders};
enum class Knowledge:int {Nets,Joinery,Tracking,Preserving,Taming,Agreements,Boats,Planning,Count};
enum class Phase:int {Peace,Pact,Raid,Truce,Ally,War};
enum Button:int {
    Last=1,NextResident,Recruit,Pick,MoveCamp,NewCamp,Shut,PreviousCamp,FollowingCamp,ChangeJob,Enroll,CallHome,
    LastPet,NextPet,Domesticate,PetJob,Breed,EarlierTech,LaterTech,Study,EarlierWay,LaterWay,Adopt,Friend,
    Peace,Raid,Offer,Honour,Reject,Stay,Advance,LastNation,NextNation,SelectTool,PriorTool,Plan,Build,Cancel,
    Boat,TradePoint,ReadyFish,Hands,BestHunt,TeamHunt,StoreEmergency,Priority,AllowOnce,Lead,Direct,Settle,
    Follow,Collect,Use,AnimalHelp,PrevRole,NextRole,Practice,NextShift,TakeTool,InspectCoast,FeedChild,
    PickOff,SetCut,SetHunt,SetFood,PlusReserve,MinusReserve,Combat,SendGift,MoveLeft,MoveRight,MoveOut,MoveIn,NextFish,OfferHome,HelpHunt,FinishHunt
};
struct House {Id object=None;V at{},entry{};int type=0,placed=0;};
struct Site {
    Id owner=None,serial=0;
    Kind kind=Kind::Hunting;
    V at{};
    int capacity=0,supply=0,closed=0,timer=0;
    V fishing{};
};
struct Trip {
    Id worker=None,camp=0,victim=None;
    int role=0,goal=0,done=0,claims=0;
    int work=0,retry=0,distance=0,food=0,timber=0,returning=0,misses=0,runs=0;
    int load()const{return food+timber;}
};
struct Pet {
    Id id=None;
    Key species{};
    Job job=Job::Pen;
    int food=0,timber=0,clock=0,home=1;
    Id camp=0,target=None;
};
struct Partner {
    Id id=None;
    Key form{};
    V at{};
    int known=0,alive=1,prosperity=0,culture=0,city=0,relations=0,due=0,agreement=0,gifts=0,coalition=0;
    Id cityId=None;
};
struct Dispute {
    Id left=None,right=None;
    Phase state=Phase::Peace;
    unsigned until=0;
    Id attacker=None,agent=None;
    int progress=0,taken=0;
    Id guard=None;int violation=0;
};
struct PracticeLog {
    int points[8]{},flags=0,active=-1,timer=0;
    int habits[5]{},past=0;
    Way way=Way::None;
    int workCount=0,tradeCount=0,mealCount=0,hunts=0,lastSeason=0;
    static int cost(int id){const int effort[]={3,4,3,5,4,4,5,7};return effort[id];}
    static int needs(int id){const int requirements[]={0,0,0,1,4,0,3,34};return requirements[id];}
    bool learned(Knowledge id)const{return (flags&(1<<int(id)))!=0;}
    bool available(int id)const{return in(id,0,7) && (flags&needs(id))==needs(id);}
    bool learn(Book& b,Knowledge which,int xp=1){
        int i=int(which);
        if(learned(which))return false;
        cap(points[i],xp,cost(i));
        if(!available(i) || points[i]<cost(i))return false;
        flags|=1<<i;
        if(active==i){active=-1;timer=0;}
        b.record(Cause::Research,b.family.head(),None,i+1,Scope::Local);
        return true;
    }
    void study(Book& b){
        if(active>=0 && ++timer>=12){timer=0;learn(b,Knowledge(active));}
        // Practice that preceded its prerequisite is never thrown away.
        for(int i=0;i<8;i++)if(points[i]>=cost(i))learn(b,Knowledge(i),0);
    }
    void count(Way spirit){cap(habits[int(spirit)],1,1000000);}
    bool adopt(Book& b,Way which){
        if(which==way || (which!=Way::None && habits[int(which)]<3))return false;
        if(way!=Way::None)past|=1<<int(way);
        way=which;b.record(Cause::Inheritance,b.family.head(),None,int(which),Scope::Local);return true;
    }
    bool valid()const{
        for(int i=0;i<8;i++)if(!in(points[i],0,cost(i)) || (learned(Knowledge(i)) && !available(i)))return false;
        for(int n:habits)if(!in(n,0,1000000))return false;
        return in(flags,0,255) && in(active,-1,7) && in(timer,0,12) && in(int(way),0,4) && in(past,0,31) &&
            in(hunts,0,100000000) && in(workCount,0,100000000) && in(tradeCount,0,100000000);
    }
};
struct State {
    Id tribe=None,serial=0;
    V home{},beach{},shallows{},exchange{};
    Key form{};
    House sites[Sheds]{},proposal{};
    int hold=0,marine=0,recheck=0,tidal=0;
    Site camps[Camps]{};
    Trip people[Workers]{};
    Pet pets[Animals]{};
    PracticeLog culture{};
    Partner folk[Villages]{};
    Dispute ties[36]{};
    int nations=0,links=0,adopted=0,weather=0,households=0,tameWait=0,medicine=0;
    int avoid=0,residentGoal=0,readiness=0,choice=0,help=0;
    Id closeFriend=None,marked=None,quarry=None;
    int fishing=0,catchWait=0,joined=0;
    unsigned lastPatrol=0;
    int adults=0,small=0,selectable=0;
    Id priority[Workers]{};
    int preferred=0,seasonHunts=0,seasonFish=0;
    int meeting=0,coastReady=0,readyDelay=0,pack=0;
    Id promised=None,leader=None,targetPrey=None,assembly=None;
    int huntingBefore=0,teamTime=0,met=0,siteAge=0;
    unsigned latest=0;
    bool highPriority(Id id)const{
        for(int i=0;i<preferred;++i)if(priority[i]==id)return true;
        return false;
    }
    void prioritize(Id id){
        if(id==None)return;
        for(int i=0;i<preferred;i++)if(priority[i]==id){priority[i]=priority[--preferred];return;}
        if(preferred<Workers)priority[preferred++]=id;
    }
    bool coast()const{return beach.pos() && shallows.pos();}
    Site* camp(Id id){if(id)for(auto& it:camps)if(it.owner==tribe && it.serial==id)return &it;return nullptr;}
    Trip* duty(Id worker){if(worker!=None)for(auto& p:people)if(p.worker==worker)return &p;return nullptr;}
    Pet* pet(Id id){if(id!=None)for(auto& animal:pets)if(animal.id==id)return &animal;return nullptr;}
    Partner* find(Id id){for(int i=0;i<nations;++i)if(folk[i].id==id)return folk+i;return nullptr;}
    Dispute* relation(Id a,Id b,bool create=true){
        if(a==b || a==None || b==None)return nullptr;
        Id left=low(a,b),right=high(a,b);
        for(int i=0;i<links;++i)if(ties[i].left==left && ties[i].right==right)return ties+i;
        if(!create || links>=36)return nullptr;
        auto& next=ties[links++];next.left=left;next.right=right;return &next;
    }
    Passage exportTo(Id game)const{
        Passage out{};if(tribe==None)return out;
        out.who=game;out.place=tribe;out.body=form;out.sea=marine;out.ideas=bitCount(culture.flags);
        out.peace=culture.habits[int(Way::Traders)];out.force=culture.habits[int(Way::Trackers)];
        out.traits=(culture.flags&255)|(int(culture.way)<<8);
        out.choice=culture.way==Way::Trackers?Origin::Force:culture.way==Way::Builders?Origin::Invention:Origin::Nurture;
        return out;
    }
    bool valid()const{
        if(!home.good() || !beach.good() || !shallows.good() || !exchange.good() || !culture.valid() ||
           !in(nations,0,Villages) || !in(links,0,36) || !in(hold,0,20) || !in(marine,0,1) ||
           !in(teamTime,0,120) || !in(siteAge,0,90) || !in(preferred,0,Workers) || !in(readiness,0,100) || !in(choice,0,2) || !in(weather,0,4) ||
           !in(tameWait,0,120000) || !in(catchWait,0,120000))return false;
        auto validHouse=[](const House& h){return h.at.good() && h.entry.good() && in(h.type,0,Sheds) &&
            bit(h.placed) && (!h.placed || (h.at.pos() && h.entry.pos() && h.type));};
        if(!validHouse(proposal) || (hold>0 && !proposal.placed))return false;
        for(auto& h:sites)if(!validHouse(h))return false;
        for(auto& c:camps)if(c.serial && (c.owner!=tribe || !c.at.pos() || !in(int(c.kind),0,3) ||
          !in(c.supply,0,c.capacity) || !in(c.capacity,1,100) || !bit(c.closed) || !in(c.timer,0,100)))return false;
        for(int i=0;i<Workers;++i){
            auto& w=people[i];if(w.worker==None)continue;
            if(!in(w.food,0,20) || !in(w.timber,0,10) || !in(w.work,0,100) || !bit(w.returning) ||
               !in(w.retry,0,12) || !in(w.distance,0,500) || !in(w.misses,0,200))return false;
            for(int j=0;j<i;++j)if(people[j].worker==w.worker)return false;
        }
        for(auto& t:pets)if(t.id!=None && (!in(int(t.job),0,3) || !in(t.food,0,20) || !in(t.timber,0,12) ||
            !bit(t.home) || !in(t.clock,0,100000)))return false;
        for(int i=0;i<nations;++i){
            auto& r=folk[i];
            if(r.id==None || !r.at.pos() || !in(r.relations,-100,100) || !in(r.culture,0,100) ||
               !bit(r.alive) || !bit(r.known) || !bit(r.city) || !in(r.agreement,0,4))return false;
            for(int j=0;j<i;++j)if(folk[j].id==r.id)return false;
        }
        for(int i=0;i<links;++i)if(ties[i].left>=ties[i].right || !in(int(ties[i].state),0,5) ||
            !in(ties[i].progress,0,1000))return false;
        return true;
    }
};
inline V v(village::Point p){return {p.x,p.y,p.z};}
inline village::Point pos(V p){return {p.x,p.y,p.z};}
}
