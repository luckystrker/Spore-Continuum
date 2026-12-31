#pragma once
#include "World.h"
namespace nations {
inline bool driving(){static const bool on=crgame::enabled(L"CONTINUUM_PILOT");return on;}
inline bool engaged(Accord* d){return d && d->status==Agreement::War;}
inline bool besieged(State& s,Town& town){
    for(int i=0;i<s.vehicles;i++){
        auto& v=s.units[i];
        if(!v.active || v.order!=Order::Block || v.owner==town.owner || v.target!=town.id || !v.stock)continue;
        if(!engaged(s.pact(v.owner,town.owner,false)))continue;
        if(dist(v.at,town.port.pos()?town.port:town.at)<21.f)return true;
    }
    return false;
}
inline Town* supply(State& s,Vehicle& unit){
    Town* best=nullptr;float closest=1100.f;
    for(int j=0;j<s.cities;j++){
        auto& town=s.towns[j];
        if(!town.alive)continue;
        auto* rel=s.pact(unit.owner,town.owner,false);
        if(town.owner!=unit.owner && (!rel || rel->status!=Agreement::Ally))continue;
        if(unit.road==Road::Water && (!town.open || besieged(s,town)))continue;
        V end=point(town,unit.road),via{};
        float d=dist(unit.at,end);
        if(!end.pos() || d>=closest || d>115.f+unit.era*25.f)continue;
        if(!track(unit.at,end,unit.road,via))continue;
        best=&town;closest=d;
    }
    return best;
}
inline bool move(Car* car,Vehicle& unit,V destination){
    if(!car || !destination.pos())return false;
    V first{};if(!track(unit.at,destination,unit.road,first))return false;
    float speed=car->GetStandardSpeed();
    if(creature::finite(speed) && speed>.01f && speed<300.f)
        car->SetDesiredSpeed(speed*(unit.stock?1.f+.08f*unit.era:.63f),0);
    car->MoveTo(crgame::vectorOf(first),2.f,4.2f,false);
    unit.dest=destination;unit.waiting=3;
    return true;
}
inline void halt(Vehicle& unit){
    if(auto* c=vehicleOf(&unit))c->StopMovement();
    unit.order=Order::Wait;unit.target=None;unit.waiting=0;unit.dest={};
}
inline bool assigned(State& s,Id carrier){
    for(int i=0;i<s.lines;i++)if(s.routes[i].active && s.routes[i].carrier==carrier)return true;
    return false;
}
inline bool order(State& s,Vehicle& v,Town* dest,Order kind){
    if(!v.active || assigned(s,v.id))return false;
    auto* car=vehicleOf(&v);if(!car)return false;
    if(kind==Order::Wait){halt(v);return true;}
    if(kind==Order::Return){
        dest=supply(s,v);
        if(!dest)dest=s.city(v.home);
        if(!dest || dest->owner!=v.owner){
            auto* state=s.side(v.owner);if(state)dest=s.city(state->capital);
        }
    }
    if(!dest || !dest->alive)return false;
    auto* agreement=s.pact(dest->owner,v.owner,false);
    if((kind==Order::Block || kind==Order::Strike) && (!engaged(agreement) || v.role!=Purpose::Military))return false;
    if(kind==Order::Preach && (v.role!=Purpose::Cultural || dest->owner==v.owner || (agreement && !agreement->open())))return false;
    if(kind==Order::Guard && dest->owner!=v.owner && (!agreement || agreement->status!=Agreement::Ally))return false;
    if(kind==Order::Block && !dest->open)return false;
    V target=point(*dest,v.road);
    if(kind==Order::Block && v.road!=Road::Water){
        if(v.road==Road::Air)validSurface(dest->port,Road::Air,target);
        else target=district::offset(dest->at,dest->port-dest->at,9.f);
    }
    if(!target.pos() || !move(car,v,target))return false;
    v.target=dest->id;v.order=kind;return true;
}
inline int fleetOrder(State& s,Vehicle* lead,Town* target,Order kind,Id pilot){
    int done=0;
    for(int i=0;i<s.vehicles;++i){
        auto& v=s.units[i];
        if(!v.active || v.owner!=s.player || v.id==pilot || !(v.group || &v==lead))continue;
        if(order(s,v,target,kind))++done;
    }
    return done;
}
inline void provision(State& s,Vehicle& u,Car* car){
    Town* near=supply(s,u);
    u.base=near?near->id:None;
    if(near){
        cap(u.stock,15+2*near->mills);
        if(u.ammo<3+u.era)++u.ammo;
        if(dist(u.at,point(*near,u.road))<28.f && car->mMaxHealthPoints>1 && car->mHealthPoints<car->mMaxHealthPoints){
            car->SetHealthPoints(low(car->mMaxHealthPoints,car->mHealthPoints+2.f+near->mills));
        }
    }else if(u.order!=Order::Wait)cap(u.stock,-8);
}
inline bool hit(State& s,Vehicle& u,Car* car,Id target,Book& b){
    if(!u.ammo || !u.stock || u.role!=Purpose::Military)return false;
    Vehicle* closest=nullptr;
    float range=23.f+u.era*2.f;
    for(int i=0;i<s.vehicles;i++){
        auto& other=s.units[i];
        if(!other.active || u.owner==other.owner || (target!=None && other.owner!=target) ||
           !engaged(s.pact(other.owner,u.owner,false)))continue;
        float d=dist(other.at,u.at);
        if(d>range || !vehicleOf(&other))continue;
        range=d;closest=&other;
    }
    if(!closest)return false;
    auto* victim=vehicleOf(closest);
    auto damage=limit(5.f+car->mPowerStat*10+u.era*2,2.f,24.f);
    victim->TakeDamage(damage,car->mPoliticalID,Simulator::kMelee,victim->mPosition,car);
    u.ammo--;cap(u.stock,-4);
    if(victim->mbDead || victim->mHealthPoints<=0){
        closest->active=0;b.record(Cause::Loss,u.id,closest->id,int(damage),Scope::Local);
    }
    return true;
}
inline bool buildCar(State& s,Country& state,Town& source,Road way,Purpose why,Book& b,Nav& n,int& selected){
    auto* ownerCiv=owner(&state);auto* dock=cityOf(&source);
    if(!ownerCiv || !dock || source.owner!=state.id){n.missing();return false;}
    if((way==Road::Water && (!source.open || besieged(s,source))) || int(way)>state.era){
        n.say(L"Проверь эпоху и порт",L"Check era and port access");return false;
    }
    if(s.vehicles>=Units){
        bool room=false;for(auto& it:s.units)if(!it.active)room=true;
        if(!room){n.fit();return false;}
    }
    auto key=design(b,ownerCiv,model(way,why),Type::Vehicle);
    if(!key.ok()){n.say(L"Сначала сохрани проект техники",L"Save a matching vehicle design");return false;}
    int cost=220+int(way)*130+state.era*40;
    int before=money(ownerCiv);
    if(!paid(state,cost,n))return false;
    auto* c=dock->SpawnVehicle(VehiclePurpose(why),VehicleLocomotion(way),workshop::resource(key),false);
    auto* v=c?bind(s,state,c,b):nullptr;
    if(!v){
        if(c && !c->mbIsDestroyed){erase(ownerCiv->mVehicles,c);GameNounManager.DestroyInstance(c);}
        change(state,before-money(ownerCiv));n.failed();return false;
    }
    if(!contains(ownerCiv->mVehicles,c))ownerCiv->mVehicles.push_back(c);
    if(money(ownerCiv)!=before-cost && !change(state,before-cost-money(ownerCiv)))profile::mark("treasury-error");
    v->home=source.id;v->model=key;v->custom=1;selected=int(v-s.units);
    b.record(Cause::Industry,source.id,v->id,-cost,Scope::Local);cap(state.insight,1,50000);n.ok();return true;
}
inline void upgrade(Vehicle& unit,Country& country,Book& b,Nav& n){
    auto* car=vehicleOf(&unit);
    if(!car || unit.owner!=country.id || !unit.supplied() || unit.era>=country.era){n.failed();return;}
    if(!paid(country,125,n))return;
    ++unit.era;unit.ammo=3+unit.era;
    car->mDefenseStat=limit(car->mDefenseStat+.035f,0.f,1.f);
    car->mPowerStat=limit(car->mPowerStat+.025f,0.f,1.f);
    b.record(Cause::Research,country.id,unit.id,unit.era,Scope::Local);n.ok();
}
struct Pilot {
    Id id=None;
    V direction{};
    float throttle=0,altitude=18;
    int cooldown=0,orderTimer=0;
    crgame::CameraSwitch lens;
    void release(State* s=nullptr){
        if(id==None)return;
        if(s){
            if(auto* v=s->unit(id))if(auto* car=vehicleOf(v))car->StopMovement();
        }
        id=None;throttle=0;orderTimer=cooldown=0;altitude=18;
        lens.show(nullptr);continuity::keyboard.clear();
    }
    void toggle(State& s,Vehicle* v,Nav& n){
        if(id!=None){release(&s);n.ok();return;}
        if(!driving() || !v || !v->active || v->owner!=s.player || assigned(s,v->id)){n.failed();return;}
        auto* car=vehicleOf(v);if(!car){n.missing();return;}
        id=v->id;halt(*v);
        direction=creature::tangent(v->at.unit(),crgame::v(car->mOrientation.ToMatrix()*Vec(0,1,0)));
        continuity::keyboard.pilot=true;
        n.say(L"WASD   Ход и поворот    R   Выйти",L"WASD   Drive and turn    R   Exit");
    }
    void frame(State& s,Book& b,Nav& n,Controls move,int dt){
        if(id==None)return;
        auto* unit=s.unit(id);auto* car=vehicleOf(unit);
        if(!car || move.alt || unit->owner!=s.player || !driving()){release(&s);return;}
        continuity::keyboard.pilot=true;
        V at=crgame::v(car->mPosition),up=at.unit();float sec=limit(float(dt)*.001f,0.f,.1f);
        direction=creature::turn(creature::tangent(up,direction),up,-move.x*sec*(unit->road==Road::Water?.94f:1.55f));
        float max=unit->stock?(move.sprint?1.38f:1.f):.55f;
        throttle=limit(throttle+limit(move.y*max-throttle,-sec*2.9f,sec*1.6f),-.65f,1.4f);
        if(unit->road==Road::Air)altitude=limit(altitude+move.z*sec*14,8.f,45.f);
        cooldown=remaining(cooldown,dt);orderTimer=remaining(orderTimer,dt);
        if(!orderTimer){
            orderTimer=90;
            V next{};
            if(fabsf(throttle)>.06f && validSurface(at+direction*(throttle*13.5f),unit->road,next)){
                if(unit->road==Road::Air)next=next.unit()*(next.len()+altitude-18.f);
                car->SetDesiredSpeed(high(.8f,car->GetStandardSpeed()*fabsf(throttle)),0);
                car->MoveTo(crgame::vectorOf(next),.3f,1.4f,false);
            }else{car->StopMovement();throttle=0;}
        }
        unit->at=at;
        if(!cooldown && move.fire && hit(s,*unit,car,None,b))cooldown=630;
        creature::Actor focus{};focus.id=id;focus.pos=at;focus.radius=1.8f;
        crgame::Ocean ocean;crgame::Game env(ocean,lens);
        auto view=creature::compose(focus,creature::turn(direction,up,crgame::lens.orbit),crgame::lens.zoom*1.3f,crgame::lens.pitch,nullptr,env);
        if(!lens.show(&view)){release(&s);n.say(L"Камера недоступна",L"Camera unavailable");}
    }
};
}
