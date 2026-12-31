#pragma once
#include "Atlas.h"
namespace galaxy {
enum class Trip:int {Orbit,Projection,Boots};
enum class Mount:int {None,Rover,Boat};
enum class Role:int {Scientist,Medic,Engineer,Scout,Guard};
enum class Gear:int {Scanner,Diving,Kit,Translator,Armor,Dash};
enum class Place:int {Rock,Ocean,Ruins,Hamlet,Signal,Sanctuary,Specimen,LostParty,Base,Count};
enum class Wonder:int {Common,Reef,Spire,Sunken,Obelisk,Orchard,Refuge};
enum class Purpose:int {Home,Laboratory,Gallery,Preserve};
enum class Format:int {Adventure,Job,Text,Boarding,Special};
enum class Verdict:int {Open,Complete,Failed,Declined,Rescued};
enum class Scene:int {Waiting,Listening,Doors,Flooded,Rescued,Sealed,Lost};
enum class Talent:int {Biology,Language,Combat,Piloting,Engineering,Medicine};
struct Companion {
    Id id=None,source=None,cabin=None,base=None;
    Role role=Role::Scientist;
    Key asset{};
    wchar_t title[28]{};
    int joined=0,onDuty=0,trained=0,fatigue=0;
    bool valid()const{return source!=None && !title[27] && in(int(role),0,4) && bit(joined) && bit(onDuty) && in(fatigue,0,100);}
};
struct Curiosity {
    Id id=None,world=None,source=None;
    V pos{};
    Key model{};
    Place type=Place::Rock;
    Id artifact=None,attachment=None;
    int seen=0,studied=0,story=0,index=0,depth=0,physical=0,ready=0,conversation=0;
    bool valid()const{return world!=None && pos.good() && in(int(type),0,int(Place::Count)-1) && bit(seen) &&
        bit(studied) && bit(ready) && in(story,0,3) && in(index,0,3) && bit(physical);}
};
struct Landscape {
    Id id=None,world=None,seed=0;
    Wonder type=Wonder::Common;
    int mapped=0,landed=0,observed=0,events=0,sites=0,visited=0;
    uint32_t first=0;
    bool valid()const{return world!=None && in(int(type),0,6) && bit(mapped) && bit(landed) && in(sites,0,10);}
};
struct Camp {
    Id id=None,world=None,owner=None,ship=None;
    Key house{};
    V pos{},heading{};
    Purpose use=Purpose::Home;
    int level=1,visits=0,shown=0,stock=0,active=1;
    Id builder=None,building=None,objects[8]{None,None,None,None,None,None,None,None};
    uint32_t supplied=0;
    Id display[8]{};
    Key assets[8]{};
    V offsets[8]{};
    bool valid()const{
        if(world==None || owner==None || !pos.pos() || !heading.good() || !in(int(use),0,3) ||
           !in(level,1,5) || !in(shown,0,8) || !bit(active))return false;
        for(int i=0;i<shown;i++){
            if(!display[i] || display[i]==None || !offsets[i].good())return false;
            for(int j=0;j<i;++j)if(display[i]==display[j])return false;
        }
        return true;
    }
};
struct Mission {
    Id id=None,game=None,world=None,sponsor=None,source=None,target=None,rival=None,member=None;
    Key asset{},reward{};
    Format format=Format::Job;
    Verdict result=Verdict::Open;
    Scene step=Scene::Waiting;
    uint32_t started=0,deadline=0,finished=0;
    int paid=0,interrupted=0,stage=0,choice=0,grade=0,quick=0,waiting=0,opened=0,objects=0;
    bool valid()const{
        return game!=None && world!=None && in(int(format),0,4) && in(int(result),0,4) &&
               in(int(step),0,6) && bit(paid) && bit(interrupted) && bit(quick) && bit(waiting) && bit(opened) && in(stage,0,8);
    }
};
struct Relics {
    Id places[3]{},signals[3]{};
    Key vanished{};
    int learned=0,copied=0,pattern=0,translated=0;
    int found()const{int n=0;for(Id id:places)if(id && id!=None)++n;return n;}
    bool valid()const{return bit(learned) && bit(copied) && in(pattern,0,7) && bit(translated) && (!learned || found()==3);}
};
struct Expedition {
    Id id=None,world=None,pilot=None,ship=None,activeSite=None,transport=None,camp=None;
    V start{},pos{},heading{},shipAt{};
    Id sourceVessel=None,body=None,ghost=None,members[3]{None,None,None},membersId[3]{None,None,None};
    int visible=1;
    Trip mode=Trip::Orbit;
    Mount vehicle=Mount::None;
    Key mount{},captain{};
    int oxygen=100,health=100,vehicleLife=100,down=0,cost=0,recovered=0,flight=0,physical=0;
    int beam=0,jump=0,cooldown=0,previousTravel=0,protocol=0;
    uint32_t started=0,retry=0;
    bool landed()const{return mode!=Trip::Orbit;}
    bool ground()const{return mode==Trip::Boots;}
    bool valid()const{
        if(!in(int(mode),0,2) || !in(int(vehicle),0,2) || !in(oxygen,0,100) || !in(health,0,100) ||
           !in(vehicleLife,0,100) || !balance(cost) || !bit(recovered) || !start.good() || !pos.good() ||
           !heading.good() || !shipAt.good())return false;
        return !landed() || (world!=None && ship!=None && id!=None && start.pos() && pos.pos() && shipAt.pos());
    }
};
struct Journey {
    List<Landscape,512> scans{};
    List<Curiosity,1400> sites{};
    List<Companion,32> team{};
    List<Camp,64> bases{};
    List<Mission,192> missions{};
    Relics relics{};
    Expedition visit{};
    Id job=None,scenario=None,chapter=None,source=None,landing=None,fallback=None,nativeAdventure=None,lastAward=None;
    Key avatar{},chosen{},vehicle[2]{},house{},scenarioKey{};
    int learned=0,equipped=1,gear=1,rank=0,recorded=0,stowed=0,adventure=0,scenarioReturn=0,capacity=3;
    int suit=100,points=0,known=0,rescues=0,firstScore=0,modelError=0;
    int spent=0,authorScore=0,experience=0,contact=0,blueprints=0;
    Id lastVisit=None,specialist=None,report=None;
    Key equipment{};
    bool talent(Talent k)const{return (learned&(1<<int(k)))!=0;}
    bool wears(Gear k)const{return (equipped&(1<<int(k)))!=0;}
    bool help(Role what)const{
        for(auto& c:team)if(c.joined && c.onDuty && c.role==what && c.fatigue<90)return true;
        return false;
    }
    int members()const{int total=0;for(auto& c:team)if(c.joined && c.onDuty)++total;return total;}
    Camp* base(Id world){for(auto& c:bases)if(c.world==world && c.active)return &c;return nullptr;}
    Landscape* survey(Id world){for(auto& t:scans)if(t.world==world)return &t;return nullptr;}
    Curiosity* site(Id world,Place k){
        for(auto& p:sites)if(p.world==world && p.type==k)return &p;return nullptr;
    }
    Mission* mission(Id world,Format format,Id source){
        for(auto& p:missions)if(p.world==world && p.format==format && p.source==source)return &p;
        return nullptr;
    }
    bool valid()const{
        if(!scans.valid() || !sites.valid() || !team.valid() || !bases.valid() || !missions.valid() ||
           !relics.valid() || !visit.valid() || !in(learned,0,63) || !in(gear,1,63) || (equipped&~gear) ||
           !counter(spent) || !in(suit,0,100) || !in(rank,0,100) || !in(capacity,0,3) || members()>capacity || !counter(points))return false;
        for(Id id:{job,scenario,chapter})if(id!=None && !missions.get(id))return false;
        return true;
    }
};
}
