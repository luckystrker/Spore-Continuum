#pragma once
#include "Hangar.h"
#include <Spore/Swarm/IEffectsManager.h>
#include <Spore/Simulator/cSpaceToolData.h>
namespace galaxy {
struct Limits {
    float lock,beam,missile,motion,step,leash;
    static Limits at(int mode){
        return mode==0?Limits{92,52,84,28,8,115}:mode==1?Limits{370,186,320,74,21,490}:Limits{};
    }
};
// One rule is shared by the HUD and the actual shot. Planet and system
// coordinates have different scales. A galaxy-map contact cannot be fired at.
inline bool inWeaponRange(Part part,int context,float d){
    if(!in(context,0,1) || !creature::finite(d) || d<0)return false;
    auto r=Limits::at(context);
    return part==Part::Ray?d<=r.beam:part==Part::Rocket && d<=r.missile;
}
inline bool onTarget(Part part,bool direct,V heading,V line){
    return part==Part::Rocket || (part==Part::Ray && (!direct || heading.unit().dot(line.unit())>=.91f));
}
inline bool canYield(bool allow,int hull,int damage){
    return allow && damage>0 && hull>0 && (hull<=18 || (damage>=hull-12 && hull<38));
}
inline V steerRocket(V from,V wanted,int ms){
    from=from.unit();wanted=wanted.unit();
    if(from.len2()<.9f)return wanted;
    if(wanted.len2()<.9f)return from;
    float arc=acosf(limit(from.dot(wanted),-1.f,1.f));
    float rate=limit(ms,0,18)*.011f;
    if(arc<=rate)return wanted;
    V axis=from.cross(wanted);
    if(axis.len2()<.000001f)axis=creature::tangent(from,V{0,0,1});
    return creature::turn(from,axis.unit(),rate).unit();
}
enum class TravelStep {Moving,Impact,Blocked,Timeout};
template<class Clear>inline TravelStep guide(V& at,V& heading,int& ttl,int context,V spot,float radius,int dt,Clear clear){
    if(!in(context,0,1) || !spot.good() || !at.good() || !creature::finite(radius) || radius<0)return TravelStep::Blocked;
    const float speed=context==0?54.f:155.f;
    for(int elapsed=0;elapsed<dt && ttl>0;){
        int slice=low(low(18,dt-elapsed),ttl);elapsed+=slice;ttl-=slice;
        const float reach=high(1.f,radius*.72f),step=speed*slice*.001f;
        V offset=spot-at;
        if(offset.len2()<=reach*reach)return TravelStep::Impact;
        heading=steerRocket(heading,offset,slice);
        V next=at+heading*step;
        // Test the swept segment. A missile travelling away from a nearby
        // target must not hit just because this frame is long enough.
        V closest=at+heading*limit(offset.dot(heading),0.f,step);
        bool impact=(spot-closest).len2()<=reach*reach;
        if(!next.good() || (context==0 && !clear(impact?closest:next)))return TravelStep::Blocked;
        at=impact?closest:next;
        if(impact)return TravelStep::Impact;
    }
    return ttl>0?TravelStep::Moving:TravelStep::Timeout;
}
inline Id commandSide(State& s){auto* issuer=s.state();return issuer?issuer->id:s.origin;}
inline bool friendly(State& s,Id nation){
    auto* p=s.faction(nation);
    if(!p)return false;
    Id side=commandSide(s);
    return p->id==side || p->id==s.origin || s.ally(side,p->id) || s.ally(s.origin,p->id);
}
inline bool missionOwned(Vessel* obj){
    return obj && obj->mOwnerMission>0 && Id(obj->mOwnerMission)!=None;
}
inline bool isHostile(State& s,Vessel* obj){
    if(!obj || !live::alive(obj) || obj==avatar() || !obj->mbDesiredVisible || obj->mbIsInvalid ||
       obj->mHealthPoints<=0 || obj->mbInvincible || !obj->IsOnView() || missionOwned(obj) || !avatar())return false;
    if(obj->mPoliticalID==avatar()->mPoliticalID)return false;
    for(auto& ally:s.navy.formation)if(ally.active && obj->mID==ally.noun)return false;
    auto* p=s.power(obj->mPoliticalID);
    if(p && friendly(s,p->id))return false;
    if(obj->mUFOType==int(Simulator::UfoType::AmbushPirate))return true;
    if(!p || !p->alive || !p->known)return false;
    return s.atWar(commandSide(s),p->id) || s.atWar(s.origin,p->id) ||
        (obj->mpTarget && obj->mpTarget.get()==static_cast<Simulator::cCombatant*>(avatar()));
}
inline V position(Vessel* obj){return obj?crgame::v(obj->mPosition):V{};}
inline void unlinkVessel(Vessel* obj){
    if(!obj || !inSpace() || obj==avatar())return;
    cGameDataUFOPtr keep=obj;
    nations::erase(Space::Get()->mNPC_UFOs,obj);
    if(!obj->mbIsDestroyed)GameNounManager.DestroyInstance(obj);
}
inline bool reservePrize(State& s,Book& b,Vessel* obj,int percentage){
    auto& a=s.navy;auto& p=a.prize;
    auto* imperial=s.power(obj->mPoliticalID);auto* world=episodeWorld(s);
    if(!imperial || !world || !isHostile(s,obj) || !a.flying() || percentage>18 || percentage<=0 ||
       (p.offer && !p.handled) || obj->mUFOType==int(Simulator::UfoType::UberTurret) ||
       obj->mUFOType==int(Simulator::UfoType::SecurityDrone) || missionOwned(obj) || !s.where())return false;
    auto design=crgame::key(obj->GetModelKey());if(!workshop::available(design))design=imperial->craft;
    if(!workshop::available(design))return false;
    p=Prize{};p.id=s.next();p.key=obj->mID;p.enemy=imperial->id;p.at=s.system;p.ship=a.active;p.design=design;
    p.world=world->id;p.health=percentage;p.offer=1;p.crew=boardingStrength(s);
    p.enemies=limit(2+int(b.roll(5))+int(imperial->grox)*2,2,12);p.roll=int(b.roll(100));
    p.equipment=int(b.roll(3));
    for(auto& f:a.fleets)for(int i=0;i<f.size;++i)if(f.active && f.units[i]==p.key && f.owner==p.enemy){
        p.sourceFleet=f.id;p.sourceUnit=f.identity[i];f.health[i]=0;f.units[i]=None;
    }
    // A ship surrendered to custody is no longer an AI combatant. Its unique
    // Prize is the only object that can be sold, salvaged or boarded.
    unlinkVessel(obj);
    b.record(Cause::Boarding,s.player,imperial->id,p.enemies,Scope::Local,p.id);
    return true;
}
inline bool inflict(State& s,Book& b,Vessel& source,Vessel& target,int damage,bool mayCapture,Nav& n){
    if(!isHostile(s,&target) || damage<=0 || target.mMaxHealthPoints<=0 || !source.mPoliticalID)return false;
    float amount=high(.25f,float(damage)*target.mMaxHealthPoints*.01f);
    int before=percent(target.mHealthPoints,target.mMaxHealthPoints);
    bool couldYield=canYield(mayCapture,before,damage);
    if(couldYield && reservePrize(s,b,&target,limit(before-damage,6,18))){
        n.say(L"Судно сдалось. Открой «Флот»",L"Ship surrendered. Open Fleet");return true;
    }
    Id owner=target.mPoliticalID;Id id=target.mID;
    cGameDataUFOPtr keep=&target;
    target.TakeDamage(amount,source.mPoliticalID,0,target.mPosition,&source);
    s.navy.lastBattle=b.second;
    if(!live::alive(keep.get()) || keep->mHealthPoints<=0){
        if(auto* nation=s.power(owner))if(nation->known)improve(s,*nation,-1);
        ++s.navy.missionKills;s.xp(2,7);
        b.record(Cause::Struggle,s.player,s.system,damage,Scope::Local,id);
    }else if(percent(keep->mHealthPoints,keep->mMaxHealthPoints)<before)++s.navy.hits;
    return true;
}
struct Track {
    cGameDataUFOPtr object;
    Id noun=None,world=None,star=None,political=None;
    Key craft{};int context=-1;
    void clear(){object=nullptr;noun=world=star=political=None;craft={};context=-1;}
    void select(State& s,Vessel* target){
        clear();if(!target)return;
        noun=target->mID;world=s.planet;star=s.system;context=s.context;political=target->mPoliticalID;
        craft=crgame::key(target->GetModelKey());object=target;
    }
    Vessel* get(State& s,float maxDistance){
        if(!stable() || !in(s.context,0,1) || !object || context!=s.context || star!=s.system ||
           (context==0 && world!=s.planet) || !avatar() || !isHostile(s,object.get()))return nullptr;
        auto* current=nations::find<Vessel>(noun);
        if(current!=object.get() || current->mPoliticalID!=political || crgame::key(current->GetModelKey())!=craft ||
           !nations::contains(Space::Get()->mNPC_UFOs,current) ||
           dist(position(avatar()),position(current))>maxDistance)return nullptr;
        return current;
    }
};
struct Trail {
    IVisualEffectPtr fx;
    int ttl=0;
    void stop(){if(fx)fx->Stop(1);fx=nullptr;ttl=0;}
    void start(Id effect,V at,V end,int duration){
        stop();
        if(!effect || effect==None || !Swarm::IEffectsManager::Get() || !at.good() || !end.good() ||
           !EffectsManager.CreateVisualEffect(effect,0,fx) || !fx)return;
        Math::Vector3 point=crgame::vectorOf(end);Transform placement;
        placement.SetOffset(crgame::vectorOf(at));
        fx->SetRigidTransform(placement);fx->SetVectorParams(Swarm::kParamTargetPoint,&point,1);
        fx->Start();ttl=duration;
    }
    void tick(int dt){
        if(!fx)return;
        ttl=remaining(ttl,dt);if(!ttl)stop();
    }
    void move(V at,V end){
        if(!fx)return;Transform placement;placement.SetOffset(crgame::vectorOf(at));fx->SetRigidTransform(placement);
        auto aim=crgame::vectorOf(end);fx->SetVectorParams(Swarm::kParamTargetPoint,&aim,1);
    }
};
inline Id visual(Part weapon,bool hit){
    auto* inv=inventory();if(!inv)return None;
    for(auto& entry:inv->mInventoryItems){
        if(!entry || entry->GetType()!=Simulator::cSpaceToolData::TYPE)continue;
        auto* tool=static_cast<Simulator::cSpaceToolData*>(entry.get());
        if(!tool->IsTargetAir() || tool->mMaxDamage<=0)continue;
        Id effect=hit?tool->mHitCombatantEffectID:weapon==Part::Rocket?tool->mProjectileEffectID:tool->mBeamEffectID;
        if(effect && effect!=None)return effect;
    }
    return None;
}
struct Missile {
    Track pursuit;V at{},heading{};int damage=0,ttl=0;Id sender=None;
    Trail trail;
    void stop(){pursuit.clear();damage=ttl=0;sender=None;trail.stop();}
    bool launch(State& s,Vessel* enemy,int points,V aim){
        if(ttl || !avatar() || !isHostile(s,enemy))return false;
        pursuit.select(s,enemy);sender=s.navy.active;at=position(avatar());heading=aim.unit();damage=points;ttl=5500;
        trail.start(visual(Part::Rocket,false),at,position(enemy),ttl);return true;
    }
    void tick(State& s,Book& b,Nav& n,int dt,Trail& blast){
        if(!ttl)return;
        auto range=Limits::at(s.context);
        auto* enemy=pursuit.get(s,range.leash);
        if(sender!=s.navy.active || !enemy || !avatar()){stop();return;}
        V spot=position(enemy);
        auto result=guide(at,heading,ttl,s.context,spot,enemy->mBoundingRadius,dt,[](V p){
            auto surface=crgame::sample(p);return surface.valid() && p.len()>=high(surface.floor,surface.sea);
        });
        if(result==TravelStep::Impact){
            blast.start(visual(Part::Rocket,true),spot,spot,380);
            inflict(s,b,*avatar(),*enemy,damage,false,n);
        }
        if(result!=TravelStep::Moving){stop();return;}
        trail.tick(dt);trail.move(at,spot);
    }
};
inline void recharge(Ship& v,int dt){
    v.gunWait=remaining(v.gunWait,dt);v.rocketWait=remaining(v.rocketWait,dt);
    v.evade=remaining(v.evade,dt);v.boostWait=remaining(v.boostWait,dt);
    v.defenseTime=remaining(v.defenseTime,dt);
}
inline bool fireReady(const Ship& v,Part part,int context){
    if((part!=Part::Ray && part!=Part::Rocket) || !v.alive || !v.level(part) || !in(context,0,1) || v.evade>0)return false;
    return part==Part::Rocket?(!v.rocketWait && v.energy>=17):part==Part::Ray && !v.gunWait && v.energy>=4;
}
inline void expend(Ship& v,Part part){
    if(part==Part::Rocket){v.rocketWait=2450;v.energy-=17;}
    else{v.gunWait=325;v.energy-=4;}
}
inline bool moveAllowed(State& s){
    if(!stable() || !avatar() || !in(s.context,0,1) || !s.navy.flying() || s.journey.visit.landed() ||
        s.journey.scenario!=None || s.navy.loss.pending || s.navy.inside!=None || s.navy.prize.playing ||
        s.navy.prize.offer && !s.navy.prize.handled || !avatar()->mbDesiredVisible)return false;
    if(auto* inv=inventory())if(inv->mpActiveCargoItem || inv->mpActiveTool && inv->mpActiveTool->mbIsInUse)return false;
    return true;
}
inline V flightPoint(State& s,V at,float floorHeight=4.f){
    if(!at.good())return {};
    if(s.context==0){
        auto h=crgame::sample(at);if(!h.valid())return {};
        float base=high(h.floor,h.sea);
        return at.unit()*limit(at.len(),base+floorHeight,base+88.f);
    }
    if(s.context==1){
        // Keep clear of the star and the solid radii of planets. The
        // normal camera is required to cross a scale boundary.
        for(auto& obj:Simulator::GetData<Simulator::cPlanet>())if(live::alive(obj.get()) && obj->mbInView){
            V center=crgame::v(obj->mPosition);float radius=high(2.f,obj->mBoundingRadius)+floorHeight;
            float d=dist(at,center);if(d<radius)at=center+(d>.01f?(at-center).unit():V{0,0,1})*radius;
        }
        if(at.len()<18.f)at=(at.len()>.01f?at.unit():V{0,1,0})*18.f;
        if(!at.good())return {};
        return at;
    }
    return {};
}
inline void flyTo(Vessel& obj,V pos,V direction,float speed){
    if(!pos.good() || !direction.good())return;
    auto destination=crgame::vectorOf(pos),d=crgame::vectorOf(direction.unit());
    if(direction.len2()>.01f){
        auto orientation=obj.GetOrientationYawTowards(destination+d*5.f);
        obj.mNextOrientation=orientation;obj.SetOrientation(orientation);
    }
    obj.mDestination=obj.mNextPosition=destination;
    obj.mNextVelocity=d*speed;obj.SetVelocity(obj.mNextVelocity);
    obj.SetPosition(destination);
}
struct HelmView {
    bool direct=false,owns=false,moving=false;
    V heading{},priorDestination{},priorVelocity{},last{};
    Id vessel=None,origin=None;int context=-1;
    crgame::CameraSwitch lens;
    Track lock;
    Missile projectile;
    Trail beam,impact;
    Part weapon=Part::Ray;
    float speed=0;
    void release(){
        if(owns)lens.show(nullptr);
        if(moving)continuity::keyboard.clear();
        owns=moving=false;
        if(direct && stable() && avatar() && avatar()->mID==vessel){
            auto* p=avatar();p->mDestination=priorDestination.good()?crgame::vectorOf(priorDestination):p->mPosition;
            p->mNextVelocity=crgame::vectorOf(priorVelocity.good()?priorVelocity:V{});
            p->SetVelocity(p->mNextVelocity);
        }
        direct=false;vessel=None;speed=0;
    }
    void clear(){release();lock.clear();projectile.stop();beam.stop();impact.stop();context=-1;origin=None;}
    void toggle(State& s,Nav& n){
        if(direct){release();n.say(L"Управление Spore",L"Standard controls");return;}
        if(!moveAllowed(s)){n.say(L"Нужна планета или система",L"Enter a planet or solar system");return;}
        auto* p=avatar();
        direct=true;vessel=p->mID;origin=s.system;context=s.context;
        priorDestination=crgame::v(p->mDestination);priorVelocity=crgame::v(p->mNextVelocity);
        last=position(p);
        V up=context==0?last.unit():V{0,0,1};
        heading=creature::tangent(up,crgame::v(p->GetDirection()));
        continuity::keyboard.clear();
        n.say(L"WASD   Q/E высота   R выход",L"WASD   Q/E altitude   R exit");
    }
    Vessel* target(State& s){return lock.get(s,Limits::at(s.context).lock);}
    void acquire(State& s,Nav& n){
        if(!moveAllowed(s)){n.failed();return;}
        auto* hovered=Simulator::cGameViewManager::Get()?GameViewManager.GetHoveredObject():nullptr;
        Vessel* choice=nullptr;float closest=Limits::at(s.context).lock;
        auto* old=target(s);
        for(auto& p:Space::Get()->mNPC_UFOs){
            auto* enemy=p.get();if(!isHostile(s,enemy))continue;
            float d=dist(position(avatar()),position(enemy));
            if(d>Limits::at(s.context).lock)continue;
            if(hovered==static_cast<Simulator::cGameData*>(enemy)){choice=enemy;break;}
            if(enemy!=old && d<closest){closest=d;choice=enemy;}
        }
        if(!choice)choice=old;
        lock.select(s,choice);
        if(!choice)n.say(L"Нет видимых противников рядом",L"No hostile ships within range");
        else n.say(L"Цель захвачена",L"Target locked");
    }
    void shoot(State& s,Book& b,Nav& n,Part part,bool continuous=false){
        auto* v=s.navy.flying();auto* p=avatar();auto* enemy=target(s);
        if(!v || !p || !moveAllowed(s) || !fireReady(*v,part,s.context)){
            if(!continuous)n.say(L"Проверь модули, заряд и паузу",L"Check module, energy and recharge");return;
        }
        if(!enemy){if(!continuous)n.say(L"Сначала захвати цель",L"Lock a target first");return;}
        auto point=position(enemy),start=position(p);
        V direction=(point-start).unit();
        if(!inWeaponRange(part,s.context,dist(point,start))){
            if(!continuous)n.say(L"Цель вне дальности оружия",L"Target out of weapon range");return;
        }
        int damage=v->damage(part);
        if(part==Part::Ray){
            if(!onTarget(part,direct,heading,direction)){
                if(!continuous)n.say(L"Развернись к цели",L"Face your target");return;
            }
            if(s.context==0){
                for(int i=1;i<8;i++){
                    auto x=start+(point-start)*(i*.125f);
                    auto floor=crgame::sample(x);
                    if(!floor.valid() || x.len()<floor.floor){if(!continuous)n.say(L"Мешает рельеф",L"Terrain blocks the beam");return;}
                }
            }
            if(!inflict(s,b,*p,*enemy,damage,true,n))return;
            beam.start(visual(part,false),start,point,210);impact.start(visual(part,true),point,point,230);
        }else if(!projectile.launch(s,enemy,damage,direct?heading:direction))return;
        expend(*v,part);s.navy.lastBattle=b.second;
    }
    void dodge(State& s,Nav& n,float side=1){
        auto* v=s.navy.flying();auto* p=avatar();
        if(!v || !p || !moveAllowed(s) || v->boostWait || v->energy<16 || !v->level(Part::Drive)){
            n.say(L"Нужен двигатель и 16 энергии",L"Requires a drive and 16 energy");return;
        }
        V pos=position(p),up=s.context==0?pos.unit():V{0,0,1};
        V forward=creature::tangent(up,direct?heading:crgame::v(p->GetDirection()));
        V delta=forward.cross(up)*((side<0?-1.f:1.f)*Limits::at(s.context).step);
        V dest=flightPoint(s,pos+delta);
        if(!dest.pos() || dist(dest,pos)>delta.len()*1.7f){n.failed();return;}
        flyTo(*p,dest,forward,0);
        v->energy-=16;v->evade=400;v->boostWait=limit(4300-v->level(Part::Drive)*500,1700,4300);
    }
    void shield(State& s,Nav& n){
        auto* v=s.navy.flying();
        if(!v || !v->level(Part::Barrier) || !moveAllowed(s)){n.failed();return;}
        if(v->defending){v->defending=0;return;}
        if(v->shield<1 || v->energy<6){n.say(L"Дождись заряда щита",L"Wait for shield charge");return;}
        v->defending=1;v->defenseTime=1000;v->energy-=4;
    }
    void frame(State& s,Book& b,Nav& n,Controls controls,int dt){
        auto* v=s.navy.flying();
        if(v)recharge(*v,dt);
        if(!v || !avatar() || context!=s.context || origin!=s.system || !in(s.context,0,1)){
            clear();context=s.context;origin=s.system;
        }
        if(!v || !avatar())return;
        beam.tick(dt);impact.tick(dt);
        if(lock.noun!=None && !target(s)){
            lock.clear();if(n.area==Flight && !s.navy.prize.offer)n.say(L"Контакт потерян",L"Target lost");
        }
        projectile.tick(s,b,n,dt,impact);
        if(!direct)return;
        if(n.area!=Flight || n.section!=history::Section::Main || controls.alt || !moveAllowed(s) || avatar()->mID!=vessel){
            release();return;
        }
        continuity::keyboard.pilot=moving=true;
        auto* p=avatar();
        auto range=Limits::at(s.context);auto pos=position(p);
        V up=s.context==0?pos.unit():V{0,0,1};
        float delta=limit(dt*.001f,0.f,.09f);
        float rate=(s.context==0?2.45f:1.75f)*delta;
        heading=creature::turn(creature::tangent(up,heading),up,-controls.x*rate);
        if(controls.sprint && !v->boostWait && v->energy>=16 && v->level(Part::Drive)){
            dodge(s,n,controls.x);pos=position(p);
        }
        if(!v->level(weapon))weapon=v->level(Part::Ray)?Part::Ray:Part::Rocket;
        if(controls.fire)shoot(s,b,n,weapon,true);
        float max=range.motion*(1.f+.15f*v->level(Part::Drive))*(v->hull==Hull::Carrier?.66f:v->hull==Hull::Fighter?1.18f:1.f);
        speed+=limit(controls.y*max-speed,-max*delta*3.2f,max*delta*3.2f);
        V next=flightPoint(s,pos+heading*(speed*delta)+up*(controls.z*delta*max*.68f));
        if(!next.pos() || dist(next,pos)>range.step*2.5f){release();return;}
        flyTo(*p,next,heading,speed);
        last=next;
        creature::View view{};
        float distance=(s.context==0?9.f:20.f)*crgame::lens.zoom;
        view.up=up;view.distance=distance;view.focus=next+heading*(distance*.38f);
        view.eye=next-creature::turn(heading,up,crgame::lens.orbit)*distance+up*(distance*(.22f+crgame::lens.pitch));
        if(s.context==0)view.eye=flightPoint(s,view.eye,1.8f);
        if(!lens.show(&view)){release();n.say(L"Оставлена обычная камера",L"Standard camera retained");return;}
        owns=true;
    }
    void pulse(State& s,Book& b){
        auto* v=s.navy.flying();if(!v)return;
        bool combat=s.navy.lastBattle && b.second<s.navy.lastBattle+5;
        if(v->defending){
            if(v->energy<3 || !v->shield)v->defending=0;
            else v->energy-=3;
        }else{
            int energy=3+int(v->level(Part::Drive)>1);
            cap(v->energy,energy,v->maxEnergy());
            if(!combat && v->shield<v->shields() && v->energy>=10){
                cap(v->shield,3+v->level(Part::Barrier),v->shields());v->energy-=2;
            }
        }
        if(s.navy.prize.offer && !s.navy.prize.handled && s.navy.prize.at!=s.system){
            auto& p=s.navy.prize;p.offer=0;p.playing=0;p.handled=1;p.result=Outcome::Retreated;
            b.record(Cause::Boarding,s.player,p.enemy,int(p.result),Scope::Private,p.id);
        }
    }
};
}
