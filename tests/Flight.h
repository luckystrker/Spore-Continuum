#pragma once
namespace offline {
namespace helm {
using namespace galaxy;
inline void flight(Inspector& layouts){
    auto d=world();auto& s=d->galaxy;auto& b=d->book;
    auto& v=*s.navy.flying();v=Ship{};v.id=s.navy.active;
    defaults(v,s,{10001,2,1},Hull::Fighter);
    Nav n;Helm h;Fleet fleet;
    EXPECT(v.valid() && v.level(Part::Rocket)==1 && v.shield==30 && v.energy==100);
    EXPECT(!fireReady(v,Part::Ray,2) && !fireReady(v,Part::Barrier,0));
    EXPECT(fireReady(v,Part::Ray,0) && fireReady(v,Part::Rocket,1));
    expend(v,Part::Ray);
    EXPECT(v.energy==96 && v.gunWait==325 && !fireReady(v,Part::Ray,0));
    expend(v,Part::Rocket);
    EXPECT(v.energy==79 && v.rocketWait==2450 && !fireReady(v,Part::Rocket,0));
    recharge(v,324);EXPECT(!fireReady(v,Part::Ray,0));
    recharge(v,1);EXPECT(fireReady(v,Part::Ray,0));
    recharge(v,2124);EXPECT(!fireReady(v,Part::Rocket,0));
    recharge(v,1);EXPECT(fireReady(v,Part::Rocket,0));
    v.evade=400;v.defending=1;int left=v.energy;
    EXPECT(!fireReady(v,Part::Ray,0) && !absorb(v,21) && v.shield==30);
    recharge(v,400);EXPECT(!absorb(v,12) && v.shield==18 && v.health==100);
    fleet.pilot.pulse(s,b);EXPECT(v.energy==left-3);
    EXPECT(absorb(v,28)==10 && !v.shield && v.health==90 && !v.defending);
    s.navy.lastBattle=b.second;fleet.pilot.pulse(s,b);EXPECT(!v.shield);
    b.second+=6;fleet.pilot.pulse(s,b);EXPECT(v.shield>0);
    v.energy=3;EXPECT(!fireReady(v,Part::Ray,0));v.energy=16;EXPECT(!fireReady(v,Part::Rocket,1));
    v.energy=17;EXPECT(fireReady(v,Part::Rocket,1));v.energy=65;
    EXPECT(canYield(true,18,8) && canYield(true,31,20) && !canYield(true,45,24));
    EXPECT(!canYield(false,9,24) && !canYield(true,0,9));
    EXPECT(inWeaponRange(Part::Ray,0,52.f) && !inWeaponRange(Part::Ray,0,53.f));
    EXPECT(inWeaponRange(Part::Rocket,0,80.f) && !inWeaponRange(Part::Rocket,0,87.f));
    EXPECT(inWeaponRange(Part::Ray,1,180.f) && !inWeaponRange(Part::Rocket,1,321.f));
    EXPECT(!inWeaponRange(Part::Rocket,2,10.f) && !inWeaponRange(Part::Rocket,0,NAN));
    EXPECT(!onTarget(Part::Ray,true,{1,0,0},{0,1,0}));
    EXPECT(onTarget(Part::Ray,true,{1,0,0},{3,.1f,.1f}) && onTarget(Part::Rocket,true,{1,0,0},{0,1,0}));
    for(bool en:{false,true})for(int kind=0;kind<6;++kind){
        n.focus(Flight,0);n.en=en;
        Sheet q(en);
        Fleet::Contact live{911,kind==0?95.f:kind==1?70.f:45.f,50,kind!=4,kind!=2};
        v.energy=kind==3?0:62;fleet.pilot.projectile.ttl=kind==5?2000:0;
        layouts.compact(fleet.brief(s,v,live,en));
        fleet.flightDetails(s,b,h,n,q,live);layouts.panel(q,"weapon",0,0,kind);
        EXPECT(q.action(FRay)->enabled==(kind==5));
        EXPECT(q.action(FRocket)->enabled==(kind==1 || kind==2));
        EXPECT(q.action(FShield)->enabled==(kind!=3 && kind!=4));
        EXPECT(q.action(FBoost)->enabled==(kind!=3 && kind!=4));
    }
    EXPECT(d->valid());
}
inline void missiles(){
    auto clear=[](V){return true;};
    int paths=0;
    for(int space:{0,1})for(int step:{8,16,30,50,90,200})for(int a=0;a<24;++a){
        float rad=creature::Pi*float(a)/12;
        V pos={0,0,500},dir=V{cosf(rad),sinf(rad),0}.unit(),target=pos+V{space?250.f:60.f,0,0};
        int ttl=5500;
        auto state=TravelStep::Moving;
        while(state==TravelStep::Moving && ttl){
            state=guide(pos,dir,ttl,space,target,1.f,step,clear);
            EXPECT(pos.good() && fabsf(dir.len()-1)<.0001f && ttl>=0);
        }
        EXPECT(state==TravelStep::Impact && dist(pos,target)<=1.0001f);
        ++paths;
    }
    V pos={0,0,500},dir={-1,0,0};int ttl=5500;
    EXPECT(guide(pos,dir,ttl,0,{1.5f,0,500},1.f,18,clear)==TravelStep::Moving);
    pos={0,0,500};dir={1,0,0};ttl=5500;
    EXPECT(guide(pos,dir,ttl,0,{60,0,500},1.f,140,[](V p){return p.x<4;})==TravelStep::Blocked);
    ttl=5;EXPECT(guide(pos,dir,ttl,1,{300,0,500},1.f,18,clear)==TravelStep::Timeout && !ttl);
    EXPECT(guide(pos,dir,ttl,2,{300,0,500},1.f,18,clear)==TravelStep::Blocked);
    printf("Guided flight: %d trajectories, planet + system, 8..200 ms steps\n",paths);
}
inline void run(Inspector& layouts){puts("Weapons and shields");flight(layouts);missiles();}
}
}
