#pragma once
#include <cstdint>
#include <cmath>
#include <cstring>
#include <type_traits>
#include <initializer_list>

// Simulation expressed in planet-space metres and game milliseconds.
// Nothing in these types owns a GA pointer, a renderer, or a wall clock.
namespace creature {
using Id=uint32_t;
constexpr Id None=0xffffffffu;
constexpr int Groups=96, Sites=48, Species=128, Family=8, Relationships=192;
constexpr int Homes=5, Pieces=8, Buddies=16, LivePack=8, Neighbours=8;
constexpr int Gatherables=80, Actors=96, Fields=18, Memory=64, Lessons=8;
constexpr int MaxStep=250, MindMax=100, Reach=6;
constexpr float Pi=3.14159265f;
template<class T> T low(T a,T b){return a<b?a:b;}
template<class T> T high(T a,T b){return a>b?a:b;}
template<class T> T limit(T x,T a,T b){return x<a?a:x>b?b:x;}
inline bool finite(float x){return std::isfinite(x);}
inline int remaining(int timer,int dt){return timer<=dt?0:timer-dt;}
inline int bitCount(uint32_t bits){int n=0;while(bits){++n;bits&=bits-1;}return n;}
inline uint32_t mix(uint32_t a,uint32_t b){
    uint32_t n=(a^0x9e3779b9u)+(b<<6)+(b>>2);
    n=(n^(n>>15))*0x85ebca6bu;
    n^=n>>13;
    return n==None || !n?0x4ca3def1u:n;
}
struct V {
    float x=0,y=0,z=0;
    V operator+(V b) const {return {x+b.x,y+b.y,z+b.z};}
    V operator-(V b) const {return {x-b.x,y-b.y,z-b.z};}
    V operator*(float f) const {return {x*f,y*f,z*f};}
    float dot(V b) const {return x*b.x+y*b.y+z*b.z;}
    V cross(V b) const {return {y*b.z-z*b.y,z*b.x-x*b.z,x*b.y-y*b.x};}
    float len2() const {return dot(*this);}
    float len() const {return sqrtf(len2());}
    bool good() const {return finite(len2()) && len2()<1.e10f;}
    bool pos() const {return good() && len2()>4.f;}
    V unit() const {float n=len();return n>0.0001f && finite(n)?*this*(1.f/n):V{};}
    V plane(V up) const {return *this-up*dot(up);}
};
inline float dist(V a,V b){return (a-b).len();}
inline V tangent(V up,V heading){
    V t=heading.plane(up);
    return t.len2()>.0001f?t.unit():up.cross(fabsf(up.z)<.87f?V{0,0,1}:V{0,1,0}).unit();
}
inline V turn(V head,V axis,float radians){
    return head*cosf(radians)+axis.cross(head)*sinf(radians)+axis*(axis.dot(head)*(1-cosf(radians)));
}
inline V approach(V from,V to,float distance){
    V d=to-from;float len=d.len();
    return len<.0001f || len<=distance?to:from+d*(distance/len);
}
struct Key {
    Id instance=None,type=0,group=0;
    bool ok() const {return instance!=None && instance!=0;}
    bool operator==(const Key& k)const{return instance==k.instance && type==k.type && group==k.group;}
    bool operator!=(const Key& k)const{return !(*this==k);}
};
enum class Medium:int {Land,Water,Air,Landing};
enum class Work:int {Follow,Scout,Guard,Hunt};
enum class Trait:int {Endurance,Empathy,Strength};
enum class Part:int {Empty,Branch,Bone,Stone,Reed,Shell};
enum class Path:int {Wait,Tools,Group};
enum class Event:int {None,Move,LocalLoss,LostSpecies,Branch,Discovery,Camp,Birth,Settlement,Alliance,Learn,Adapt,Spawn};
enum class Skill:int {Collect,Nest,Tool,Teach,Scout,Guard,Hunt,Share};
enum class Page:int {Field,Body,Pack,Home,Species,Legacy,Help};
enum class Action:int {
    None,Fold,PrevPage,NextPage,Help,Language,
    Look,Survey,Eat,Share,Mark,NextTarget,
    Camera,Swim,Fly,Grow,Reduce,Land,
    Strike,Dodge,Grab,Throw,
    PrevBuddy,NextBuddy,Scout,Guard,Hunt,Recall,Teach,
    Pick,Place,MovePiece,NextPiece,MakeHome,Colony,Child,Inherit,Tool,
    PrevHerd,NextHerd,Stories,Visit,ChooseTools,ChooseGroup,Defer,Advance,Drop,SwitchHome,Route,ClearRoute,More,
    Count
};
enum class Hint:int {
    Ready,FindCoast,InWater,InAir,Landing,Grounded,NoWings,WrongPlace,Blocked,NoEnergy,
    NoTarget,TooFar,TooBig,Busy,NoHands,WindUp,Miss,Hit,Evaded,Held,Released,
    NoFood,Fed,Given,Rest,Careful,NewGroup,Scarce,NewSpecies,NewTribe,
    NeedPack,Ordered,Recalled,Trained,Learned,Already,NeedHome,HomeSet,MoveCloser,Occupied,
    Picked,HandsFull,BuildFirst,Placed,Moved,NewColony,NoAdults,Full,NewChild,Childhood,Adult,
    Knowledge,Delay,Legacy,UseSpore,UseNative,NoLesson,NoCost,Growing,Normal,NotAvailable,
    NeedItem,FindRock,Scan,NoGrowth,SwimmingBlocked,Habitat,Drop,NoRoute,Sky,Family,Count
};
struct Surface {
    float floor=0,sea=0;
    bool valid()const{return finite(floor)&&finite(sea)&&floor>2 && floor<50000 && sea>=0 && sea<50000;}
    float depth()const{return sea-floor;}
    bool wet()const{return valid() && depth()>.35f;}
};
// A scene snapshot is rebuilt by the host. A missing group may be asleep or
// outside the streaming radius. Only an explicit loss is an extinction.
struct Actor {
    Id id=None,herd=None;
    Key species{};
    V pos{},forward{},velocity{};
    float radius=1,mass=1,scale=1,health=0,hunger=0,energy=0,attack=1;
    int age=1;
    bool alive=false,owned=false,friendOfPlayer=false,giant=false,predator=false;
    bool wings=false,hands=false,eatsPlants=true,eatsMeat=true,flying=false;
    Id attacker=None;
    bool live()const{return id!=None && pos.pos() && alive && health>0;}
};
struct Herd {
    Id id=None;
    Key species{};
    V position{},feeding[4]{};
    int count=0,target=0,generation=0,feedCount=0;
    float territory=24;
    bool hungry=false,carnivore=false,owned=false,friendOfPlayer=false,extinct=false,active=false;
    bool giant=false,toolUser=false,canFly=false;
};
struct Find {
    Id id=None;
    V pos{};
    Part part=Part::Empty;
    bool loose=false;
};
struct Frame {
    Id game=None;
    Actor hero{};
    V home{},aim{},look{};
    Id target=None;
    Actor local[Actors]{};
    Herd herds[Groups]{};
    Find objects[Gatherables]{};
    Id pack[LivePack]{};
    int count=0,herdCount=0,itemCount=0,packCount=0,brain=0;
    bool canAdvance=false;
    const Actor* unit(Id id)const{
        if(id==None)return nullptr;
        if(hero.id==id)return &hero;
        for(int i=0;i<count;++i)if(local[i].id==id)return &local[i];
        return nullptr;
    }
    const Herd* herd(Id id)const{
        for(int i=0;i<herdCount;++i)if(herds[i].id==id)return &herds[i];
        return nullptr;
    }
    bool inPack(Id id)const{
        for(int i=0;i<packCount;++i)if(pack[i]==id)return true;
        return false;
    }
};
struct Input {float forward=0,right=0,rise=0,yaw=0;bool move()const{return forward!=0 || right!=0 || rise!=0;}};
struct View {V eye{},focus{},up{};float distance=0;};
// Each method must resolve IDs in the current world, reject stale targets
// and return success before the simulation grants a reward.
struct Host {
    virtual Surface surface(V point)=0;
    virtual bool clear(V from,V to,float radius,Id actor,Id target=None)=0;
    virtual bool walk(Id who,V dest)=0;
    virtual bool move(Id who,V dest,V direction,bool freeMotion)=0;
    virtual void release(Id who)=0;
    virtual bool dive(bool on)=0;
    virtual bool camera(const View* view)=0;
    virtual bool scale(Id who,float absolute)=0;
    virtual bool spend(Id who,float energy)=0;
    virtual bool feed(Id who,float amount)=0;
    virtual bool share(Id from,Id to,float amount)=0;
    virtual bool harm(Id from,Id to,float damage,V contact)=0;
    virtual void windup(Id who,Id target)=0;
    virtual bool placeItem(Id item,V dest)=0;
    virtual bool nest(V dest)=0;
    virtual Id offspring(Id herd,V point)=0;
    virtual bool growUp(Id who)=0;
    virtual Id establish(V point,Key form,int count,bool marine)=0;
    virtual bool progress()=0;
protected:
    ~Host()=default;
};

// Persistent values use explicitly sized or four-byte fields. No addresses,
// UI, key presses or in-flight grabs are ever persisted.
struct Patch {
    V at{};
    int vegetation=60,prey=35,capacity=85,sea=0,visits=0;
};
struct Line {
    Id id=None,parent=None;
    Key form{};
    int extinct=0,trait=0,depth=0,years=0;
};
struct Group {
    Id id=None,line=None;
    V center{},dest{};
    int site=-1,moving=-1,population=0,generation=0,forage=0,crisis=0;
    int evolvedAt=-1,knowledge=0,evidence=0,extinct=0,owned=0;
    int initiative=0,travelTime=0;
};
struct Relation {
    Id observer=None,subject=None;
    int trust=0,fear=0,intrusions=0,help=0,cooldown=0;
};
struct Landmark {
    Id id=None,group=None,line=None;
    Key form{};
    V at{};
    int sea=0,trust=0,fear=0;
    Id village=None;
};
struct Companion {
    Id id=None;
    Key form{};
    uint32_t firstSeen=0;
    Work role=Work::Follow,command=Work::Follow;
    int xp[4]{},lessons=0;
    Id target=None;
    V anchor{},dest{};
    int ms=0,wait=0,bravery=0;
    V post{};
    Id threat=None;
    int lessonWait=0,departed=0,guest=0,witness=0;
};
struct Component {Id id=None;Part part=Part::Empty;V offset{};int loose=0;};
struct Home {
    V at{};
    Id founders[6]={None,None,None,None,None,None};
    int count=0,founderCount=0,coast=0,loft=0,pantry=0;
    Component parts[Pieces]{};
    bool complete()const{return count>=2 && at.pos();}
};
struct Harvest {
    Id id=None;
    V at{};
    int cooldown=0;
};
struct Zone {
    V at{};
    int kelp=4,shoal=3,refill=0,discovered=0;
    Id herd=None;
    int retry=0;
    Id elder=None;
    Key giantForm{};
    float originalSize=1;
};
struct Descendant {
    Id id=None,parent=None;
    Key form{};
    Trait trait=Trait::Endurance;
    int age=0,home=0,mature=0;
};
struct Story {
    Event what=Event::None;
    Id first=None,second=None;
    uint32_t tick=0;
    int amount=0;
};
struct Heritage {
    Id game=None,line=None,claimed=None;
    Key form{};
    V at{};
    Path path=Path::Wait;
    int sea=0,knowledge=0,cooperation=0,members=0,ready=0,lessons=0;
    Trait trait=Trait::Endurance;
    Landmark rivals[Neighbours]{};
    int count=0;
};
struct Flyer {
    Id id=None;
    Key form{};
    V perch{},aim{};
    int ms=0,returning=0;
};
struct State {
    Id game=None,hero=None,origin=None;
    Key form{};
    uint32_t age=0,serial=0;
    int ecology=0,season=0;
    V anchor{},position{},heading{},lastSafe{};
    Medium medium=Medium::Land;
    float growth=1,baseScale=1,stamina=100;
    int flightRest=0,waterTime=0,airTime=0,camera=0;
    Patch patches[Sites]{};
    Line lines[Species]{};
    Group groups[Groups]{};
    Relation links[Relationships]{};
    Landmark villages[Neighbours]{};
    int patchesUsed=0,linesUsed=0,groupsUsed=0,linksUsed=0,villagesUsed=0;
    Companion friends[Buddies]{};
    Home homes[Homes]{};
    int homeCount=0,active=0,build=0;
    Component hand{};
    Harvest picked[32]{};
    Zone reefs[Fields]{};
    int reefCount=0,nurseryWait=0,gatherWait=0,shareWait=0;
    Descendant young[Family]{};
    int children=0,childMs=0,maturity=0;
    Trait inherited=Trait::Endurance,next=Trait::Endurance;
    int insight=0,bonds=0,skills=0,practice[Lessons]{},lessons=0;
    int recovered=0,meals=0,care=0,landings=0,toolUses=0,technique=0;
    Path preference=Path::Wait;
    int lastBrain=-1,stageAwards=0;
    Flyer flyers[4]{};
    Story events[Memory]{};
    int memoryCount=0,cursor=0;
    Heritage legacy{};
    bool aquatic()const{return medium==Medium::Water;}
    bool airborne()const{return medium==Medium::Air || medium==Medium::Landing;}
    bool adult()const{return maturity!=0;}
    bool tools()const{return adult() && insight>=24 && toolUses>=1 && (skills&(1<<int(Skill::Nest)));}
    bool group()const{return adult() && bonds>=20 && bitCount(unsigned(lessons))>=1;}
    void log(Event what,Id first=None,Id second=None,int amount=0){
        events[cursor]={what,first,second,age,amount};
        cursor=(cursor+1)%Memory;
        memoryCount=low(Memory,memoryCount+1);
    }
    const Story* recent(int index=0)const{
        return index>=0 && index<memoryCount?&events[(cursor+Memory-index-1)%Memory]:nullptr;
    }
    Group* groupById(Id id){
        if(id!=None)for(int i=0;i<groupsUsed;++i)if(groups[i].id==id)return groups+i;
        return nullptr;
    }
    Line* species(Id id){
        if(id!=None)for(int i=0;i<linesUsed;++i)if(lines[i].id==id)return lines+i;
        return nullptr;
    }
    Companion* member(Id id){
        if(id!=None)for(auto& f:friends)if(f.id==id)return &f;
        return nullptr;
    }
    bool built(Id id)const{
        for(int k=0;k<homeCount;k++)for(int j=0;j<homes[k].count;j++)if(homes[k].parts[j].id==id)return true;
        return false;
    }
};
struct Session {
    bool english=false,fold=false;
    Page page=Page::Field,back=Page::Field;
    Hint hint=Hint::Ready;
    int timer=8000,number=0,buddy=0,piece=0,story=0;
    bool history=false;
    Id selectedHerd=None,marked=None;
    V destination{},dodgeTo{},face{},cachedEye{};
    Id held=None,attack=None;
    int attackMs=0,dodgeMs=0,recovery=0,gripMs=0;
    int advanceDelay=0,recenter=0;
    int lessonGap=0,practiceTimer=0;
    Id witnesses[LivePack]{};
    int witnessCount=0;
    V strikeFrom{},seaRoute{};
    float priorHunger=-1;
    int assisting=0;
    int seconds=0,wildDelay=0;
    float zoom=1.f,pitch=.3f,orbit=0;
    bool water=false,following=false,requested=false,safeToMove=false;
    void say(Hint h,int n=0,int duration=4100){hint=h;timer=duration;number=n;}
    void tick(int dt){
        for(int* t:{&timer,&recovery,&advanceDelay,&recenter,&wildDelay,&lessonGap,&practiceTimer})*t=remaining(*t,dt);
    }
};
struct World {State s{};Session ui{};};
static_assert(sizeof(int)==4 && sizeof(float)==4 && std::is_trivially_copyable<State>::value,"save format assumes GA x86");
}
