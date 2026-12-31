#pragma once
#include "NavyData.h"
namespace galaxy {
enum class Phase:int {Preparing,Outbound,Diverting,Home,Blocked,Recall,Retired,Seized};
enum class Obstacle:int {Clear,Closed,Sanctions,Inventory,Missing,Credits,Capacity,Stolen,Outlaw};
struct Run {
    Id id=None,company=None,owner=None,ship=None,captain=None,from=None,to=None,current=None,at=None,escort=None;
    Id load=None,delivered=None,robbed=None;
    Phase phase=Phase::Preparing;
    Obstacle reason=Obstacle::Clear;
    int good=0,size=0,left=0,income=0,cost=0,divert=1,trips=0,recall=0,raids=0,pirate=0,risk=0;
    uint32_t due=0,depart=0,announced=0;
    bool alive()const{return phase!=Phase::Retired;}
    bool carrying()const{return left>0 && load!=None && delivered!=load;}
    bool valid()const{
        return in(int(phase),0,7) && in(int(reason),0,8) && bit(divert) && bit(recall) && bit(pirate) &&
             in(good,0,Goods-1) && in(size,1,200) && in(left,0,size) && balance(income) && balance(cost) &&
             counter(trips) && in(risk,0,100) && (!left || (alive() && carrying()));
    }
};
struct Company {
    Id id=None,owner=None,station=None;
    int revenue=0,expenses=0,sold=0,trips=0,active=1;
    bool valid()const{return owner!=None && balance(revenue) && balance(expenses) && counter(sold) && counter(trips) && bit(active);}
};
struct Ring {
    Id id=None,base=None,employer=None,convoy=None,fleet=None;
    int standing=0,member=0,contracts=0,loss=0;
    uint32_t due=0;
    bool valid()const{return in(standing,-100,100) && bit(member) && counter(contracts) && counter(loss);}
};
struct Customs {
    Id star=None,ship=None,side=None;
    int visit=0,risk=0,inspected=0,charge=0,amount=0,caught=0;
    bool valid()const{return bit(inspected) && bit(caught) && balance(charge) && in(risk,0,100) && counter(amount);}
};
struct Exchange {
    List<Run,64> routes{};
    List<Company,16> companies{};
    List<Ring,3> rings{};
    Customs customs{};
    Id group=None,robbery=None,tip=None;
    int launched=0,units=0,previous=0;
    uint32_t lastBuy=0;
    bool valid()const{return routes.valid() && companies.valid() && rings.valid() && customs.valid() && counter(units) && bit(launched);}
};
}
