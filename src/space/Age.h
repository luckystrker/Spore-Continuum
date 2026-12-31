#pragma once
#include "Atlas.h"
namespace galaxy {
enum class Facility:int {Yard,HQ,Relay};
enum class AccordType:int {Open,Truce,Partners,Surrender,Removed};
enum class Danger:int {Blockade,Blight,Offensive};
enum class TreatyLaw:int {Passage,Sanction,Defense,Union};
enum class Pathway:int {Original,Symbiosis,Synthetic};
enum class Finale:int {None,Keeper,Unifier,Envoy,Explorer};
struct Hub {
    Id id=None,system=None,world=None,heldBy=None;
    Facility role=Facility::Yard;
    int zone=0,lost=0,recovered=0,pressure=0;
    uint32_t changed=0,expires=0;
    bool valid()const{return system!=None && world!=None && in(int(role),0,2) && in(zone,0,3) && bit(lost) &&
        bit(recovered) && in(pressure,0,100);}
};
struct Participant {
    Id id=None,fleet=None,command=None;
    int joined=0,voluntary=0;
    bool valid()const{return bit(joined) && bit(voluntary);}
};
struct CampaignLine {
    List<Hub,32> hubs{};
    List<Participant,MaxPowers> supporters{};
    Id target=None,operation=None,seat=None,earth=None,homeStar=None,offer=None,defender=None;
    AccordType result=AccordType::Open;
    int decision=0,invited=0,active=0,initial=0,trust=0,analysis=0,respected=0,refused=0;
    int center=0,present=0,visited=0,transmission=0,archive=0,conclusion=0,detected=0;
    int wonBefore=0,allyBefore=0,warSupport=0,perimeter=0,retaliations=0,paid=0;
    uint32_t when=0,arrive=0,withdraw=0,next=0,resolved=0,earthDate=0;
    int left(int region,int role=-1)const{
        int total=0;for(auto& x:hubs)if(!x.lost && (region<0 || region==x.zone) && (role<0 || int(x.role)==role))++total;
        return total;
    }
    int power(int region)const{return left(region,0)*2+left(region,1)*3+left(region,2);}
    int support()const{
        int original=0,current=0;for(auto& x:hubs){
            int weight=x.role==Facility::HQ?4:x.role==Facility::Yard?3:1;
            original+=weight;if(!x.lost)current+=weight;
        }
        return !original?100:current*100/original;
    }
    bool ready()const{return result==AccordType::Open && hubs.size>=3 && support()<=40 && left(-1,1)<2;}
    bool valid()const{
        return hubs.valid() && supporters.valid() && in(int(result),0,4) && in(decision,-1,1) && bit(invited) &&
            bit(active) && bit(initial) && in(trust,0,100) && bit(analysis) && bit(respected) && bit(refused) && bit(center) &&
            bit(present) && bit(visited) && bit(transmission) && bit(archive) && bit(conclusion) && bit(detected) &&
            bit(perimeter) && bit(paid) && (!active || (operation!=None && hubs.get(target)));
    }
};
struct Calamity {
    Id id=None,world=None,offender=None,victim=None,unit=None,order=None;
    Danger type=Danger::Blockade;
    uint32_t start=0,end=0,again=0;
    Treaty prior=Treaty::None;
    int temporary=0;
    int allowed=0,ongoing=0,history=0,risk=0,challenge=0,contributed=0;
    bool valid()const{return bit(temporary) && in(int(prior),0,5) && bit(allowed) && bit(ongoing) && bit(contributed) && in(int(type),0,2) &&
        in(risk,0,100) && counter(history) && (!ongoing || (world!=None && id!=None));}
};
struct Gate {
    Id id=None,creator=None,system=None,anchor=None,peer=None,owner=None,body=None,custodian=None;
    uint32_t since=0,due=0;
    Key design{};
    V pos{};
    int step=0,running=0,spent=0;
    bool valid()const{return system!=None && owner!=None && creator!=None && anchor!=None && pos.good() &&
        peer!=id && in(step,0,3) && bit(running) && balance(spent);}
};
struct Habitat {
    Id id=None,system=None,world=None,key=None;
    uint32_t since=0;
    Id originals[32]{};
    int before=0,verified=0,blocked=0,visits=0;
    bool valid()const{return in(before,1,31) && key!=None && world!=None && system!=None && bit(blocked) && bit(verified) && counter(visits);}
};
struct Membership {
    Id id=None,capital=None;
    Key people{};
    int active=1,treaty=0,vote=0,eligible=0,founder=0;
    uint32_t since=0,until=0,proposed=0;
    bool valid()const{return bit(active) && bit(treaty) && in(vote,-1,1) && bit(eligible) && bit(founder) &&
        (!treaty || active) && (!eligible || active);}
};
struct Assembly {
    List<Membership,MaxPowers> members{};
    Id initiator=None,target=None,ban=None,leader=None,last=None;
    TreatyLaw law=TreatyLaw::Passage;
    uint32_t until=0,opened=0,ballot=0;
    int defense=0,commerce=0,united=0,pending=0,total=0,result=0,yes=0,no=0;
    bool includes(Id id)const{auto* x=members.get(id);return x && x->active;}
    int size(bool unionOnly=false)const{
        int count=0;for(auto& x:members)if(x.active && (!unionOnly || x.treaty))++count;return count;
    }
    bool valid()const{return members.valid() && in(int(law),0,3) && bit(defense) && bit(commerce) && bit(united) &&
        bit(pending) && in(total,0,MaxPowers) && in(result,-1,1) && in(yes,0,total) && in(no,0,total-yes) &&
        (!pending || (total>=2 && ballot));}
};
struct Age {
    List<Gate,60> gates{};
    List<Habitat,64> artificial{};
    Calamity waves[3]{};
    Assembly house{};
    Id node=None,from=None,destination=None,arriving=None,account=None,owner=None,finalGame=None;
    uint32_t when=0,focusAt=0,achieved=0,after=0,notified=0;
    Pathway path=Pathway::Original;
    Finale ending=Finale::None;
    int combined=0,delay=0,ready=0,contact=0,success=0,ended=0,declined=0;
    int savedLives=0,through=0,construction=0,studies=0,jumps=0;
    Key original{},newForm{};
    Gate* gate(Id system){for(auto& g:gates)if(g.system==system)return &g;return nullptr;}
    Habitat* built(Id system){for(auto& g:artificial)if(g.system==system)return &g;return nullptr;}
    bool valid()const{
        if(!gates.valid() || !artificial.valid() || !house.valid() || !in(int(path),0,2) || !in(int(ending),0,4) ||
           !bit(combined) || !in(delay,0,2) || !bit(ready) || !bit(ended) || !bit(declined) || !counter(jumps) ||
           !counter(savedLives) || (!ended && ending!=Finale::None) || (ended && finalGame==None))return false;
        for(auto& d:waves)if(!d.valid())return false;
        for(auto& g:gates)if(g.peer!=None && (!gates.get(g.peer) || gates.get(g.peer)->peer!=g.id))return false;
        return true;
    }
};
}
