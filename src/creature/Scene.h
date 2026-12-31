#pragma once
#include "Environment.h"
namespace crgame {
inline bool giant(Kind kind){return kind==Kind::EpicPredator || kind==Kind::WaterPredator;}
inline bool usable(Animal* a){
    return alive(a) && Kind(a->mPersonality)!=Kind::Carcass && Kind(a->mPersonality)!=Kind::Scenario;
}
inline bool wings(const Simulator::cSpeciesProfile* p){
    return p && (p->mGlideLevel>0 || p->mCreatureAbilityFlapping>.001f || p->mCreatureAbilityGliding>.001f);
}
inline float measured(float n,float fallback,float lower,float upper){
    return creature::finite(n) && n>=lower && n<=upper?n:fallback;
}
inline Actor describe(Animal* a){
    Actor b{};
    if(!usable(a))return b;
    auto* p=a->mpSpeciesProfile;
    auto* h=a->mHerd.get();
    b.alive=true;b.id=a->mID;b.species=phenotype(a);
    b.health=a->mHealthPoints;b.hunger=measured(a->mHunger,0,0,100);
    b.energy=measured(a->mEnergy,0,0,10000);
    b.pos=v(a->mPosition);b.velocity=v(a->mVelocity);
    const Vec forward=a->mOrientation.ToMatrix()*Vec(0,1,0);
    b.forward=tangent(b.pos.unit(),v(forward));
    b.age=int(a->mAge>=1);
    b.scale=measured(a->mScale,1,.002f,1000);
    b.radius=measured(a->mFootprintRadius,measured(a->mBoundingRadius*.68f,1.f,.08f,20.f),.1f,20.f);
    b.giant=giant(Kind(a->mPersonality));
    b.predator=Kind(a->mPersonality)==Kind::Stalker || Kind(a->mPersonality)==Kind::Guard;
    if(p){
        b.wings=wings(p);b.hands=p->mNumGraspers>0;
        b.eatsPlants=p->mMouthHerbivorous>0 || p->mMouthCarnivorous<=0;
        b.eatsMeat=p->mMouthCarnivorous>0 || p->mMouthHerbivorous<=0;
        b.predator=b.predator || (!b.eatsPlants && b.eatsMeat);
        b.attack=limit(measured(p->mAttackSum,0,0,100)*.3f+2.5f+float(limit(p->mBiteLevel,0,5)),1.f,22.f);
        b.mass=limit(measured(p->mCreatureMass,1,.01f,100000)*b.scale*b.scale*b.scale,.08f,1.e6f);
    }
    if(present(h)){
        b.herd=h->mID;b.owned=h->mOwnedByAvatar || h==GameNounManager.mpAvatarHerd.get();
        b.giant=b.giant || giant(h->mCreaturePersonality);b.friendOfPlayer=h->mbBestFriends;
    }
    return b;
}
inline Herd describe(Population* h){
    Herd b{};if(!present(h))return b;
    b.id=h->mID;b.extinct=h->mbExtinction;b.owned=h->mOwnedByAvatar || h==GameNounManager.mpAvatarHerd.get();
    b.friendOfPlayer=h->mbBestFriends;b.giant=giant(h->mCreaturePersonality);
    b.generation=limit(h->mGeneration,0,1000000);b.target=limit(h->mTargetHerdSize,0,256);
    b.position=v(h->mInitialPosition);
    if(h->mpNest && !h->mpNest->mbIsDestroyed && v(h->mpNest->mPosition).pos())b.position=v(h->mpNest->mPosition);
    b.territory=measured(h->mTerritoryRadius,22,4,150);
    auto* p=h->mpSpeciesProfile;
    if(p){
        b.species=key(p->mCreatureKey);b.toolUser=p->mNumGraspers>0;
        b.carnivore=p->mMouthCarnivorous>0 && !p->mMouthHerbivorous;
        b.canFly=wings(p);
    }
    if(!b.species.ok())b.species=key(h->mOwnerSpeciesKey);
    for(auto& q:h->mHerd){
        auto* a=q.get();if(!usable(a))continue;
        if(!b.species.ok())b.species=phenotype(a);
        if(!b.position.pos())b.position=v(a->mPosition);
        ++b.count;
        if(a->mGeneralFlags&Simulator::kCreatureFlagIsHungry)b.hungry=true;
    }
    b.active=!b.extinct && (h->mbEnabled || b.count>0);
    for(auto& p:h->mFeedingGrounds)if(v(p).pos() && b.feedCount<4)b.feeding[b.feedCount++]=v(p);
    return b;
}
inline Part material(Prop* p){
    if(!available(p))return Part::Empty;
    using Type=Simulator::InteractableObjectType;
    switch(Type(p->mType)){
    case Type::Stick:return Part::Branch;
    case Type::Bone:return Part::Bone;
    case Type::Rock:return Part::Stone;
    default:return Part::Empty;
    }
}
inline void finds(Frame& f){
    f.itemCount=0;
    auto offer=[&](Id id,V at,Part kind,bool loose){
        if(!at.pos() || kind==Part::Empty || id==None)return;
        float gap=dist(at,f.hero.pos);
        if(gap>65 || (f.itemCount>=Gatherables && gap>=dist(f.objects[Gatherables-1].pos,f.hero.pos)))return;
        int n=low(f.itemCount,Gatherables-1);
        while(n && gap<dist(f.objects[n-1].pos,f.hero.pos)){f.objects[n]=f.objects[n-1];--n;}
        f.objects[n]={id,at,kind,loose};
        if(f.itemCount<Gatherables)++f.itemCount;
    };
    for(auto& it:Simulator::GetData<Prop>())if(available(it.get()))offer(it->mID,v(it->mPosition),material(it.get()),true);
    for(auto category:{Simulator::kRock,Simulator::kGamePlant,Simulator::kFruit}){
        for(auto& it:Simulator::GetData<Simulator::cGameData>(category)){
            if(!it || it->mbIsDestroyed)continue;
            auto* p=object_cast<Simulator::cSpatialObject>(it.get());
            if(p && !p->mbIsInvalid)offer(it->mID,v(p->mPosition),category==Simulator::kRock?Part::Stone:Part::Branch,false);
        }
    }
}
inline void aim(Frame& f){
    f.look=f.hero.forward;f.aim={};
    auto* vwr=App::GetViewer();
    auto* manager=UTFWin::IWindowManager::Get();
    auto* main=manager?manager->GetMainWindow():nullptr;
    if(!vwr || !main)return;
    Vec eye,ray;
    auto& area=main->GetArea();
    if(vwr->GetCameraToPoint(area.GetWidth()*.5f,area.GetHeight()*.50f,eye,ray))f.look=tangent(f.hero.pos.unit(),v(ray));
    if(!vwr->GetCameraToMouse(eye,ray) || !v(eye).pos())return;
    V pos=v(eye),dir=v(ray).unit();
    if(dir.len2()<.5f)return;
    // Intersection with the local horizon. The scout checks the actual
    // terrain and shore again before accepting the destination.
    V up=f.hero.pos.unit();
    float divisor=dir.dot(up);if(fabsf(divisor)<.015f)return;
    float t=(f.hero.pos-pos).dot(up)/divisor;
    if(t>0 && t<220)f.aim=pos+dir*t;
}
struct Census {
    // Engine references are local to the Update callback. Species, commands
    // and saved streams contain keys only. Keep participants alive in case a
    // damage callback despawns one while this frame is still being processed.
    cCreatureAnimalPtr hero;
    cCreatureAnimalPtr units[Actors];
    int count=0;
    Animal* get(Id id)const{
        if(id==None)return nullptr;
        if(hero && hero->mID==id && usable(hero.get()))return hero.get();
        for(int i=0;i<count;++i)if(units[i] && units[i]->mID==id && usable(units[i].get()))return units[i].get();
        return nullptr;
    }
    Id resolve(Simulator::cCombatant* p)const{
        if(!p)return None;
        if(hero && static_cast<Simulator::cCombatant*>(hero.get())==p)return hero->mID;
        for(int i=0;i<count;++i)if(units[i] && static_cast<Simulator::cCombatant*>(units[i].get())==p)return units[i]->mID;
        return None;
    }
    bool gather(Frame& f,const World& w,bool full){
        if(!validScene())return false;
        hero=GameNounManager.GetAvatar();
        f.game=campaign();
        if(f.game==None || !usable(hero.get()) || hero->mbIsBeingEdited)return false;
        f.hero=describe(hero.get());f.hero.owned=true;
        if(!f.hero.species.ok())return false;
        if(f.hero.id==w.s.hero && w.s.growth>=3.0f)f.hero.giant=true;
        f.brain=Brain::Get()->mCurrentBrainLevel;
        f.canAdvance=f.brain>=4;
        f.target=None;
        auto* hovered=Simulator::cGameViewManager::Get()?GameViewManager.GetHoveredObject():nullptr;
        float rank[Actors]{};
        auto offer=[&](Animal* a,float priority){
            if(!usable(a) || a==hero.get() || !phenotype(a).ok())return;
            if(hovered==static_cast<Simulator::cGameData*>(a)){f.target=a->mID;priority=-400;}
            if(w.ui.held==a->mID || w.ui.attack==a->mID || w.ui.marked==a->mID || a->mHerd==GameNounManager.mpAvatarHerd)
                priority=low(priority,-220.f);
            if(static_cast<Simulator::cCombatant*>(a)==hero->mpCombatantTarget)priority=-300;
            float score=priority+low(500.f,dist(v(a->mPosition),f.hero.pos));
            if(count==Actors && score>=rank[count-1])return;
            for(int i=0;i<count;++i)if(units[i].get()==a)return;
            int n=low(Actors-1,count);
            while(n && score<rank[n-1]){rank[n]=rank[n-1];units[n]=units[n-1];--n;}
            units[n]=a;rank[n]=score;if(this->count < creature::Actors)++this->count;
        };
        f.packCount=0;
        for(auto& member:GameNounManager.mPosseMembers){
            auto* a=member.get();if(!usable(a) || a==hero.get() || f.inPack(a->mID) || f.packCount==LivePack)continue;
            f.pack[f.packCount++]=a->mID;offer(a,-1000);
        }
        for(auto& it:Simulator::GetData<Animal>())offer(it.get(),0);
        if(f.target==None)f.target=resolve(hero->mpCombatantTarget);
        f.hero.attacker=resolve(hero->mpLastAttacker.get());
        f.count=count;
        for(int i=0;i<count;++i){
            auto* a=units[i].get();
            f.local[i]=describe(a);
            f.local[i].attacker=resolve(a->mpLastAttacker.get());
        }
        auto* home=GameNounManager.mpAvatarHerd.get();
        if(!present(home))home=hero->mHerd.get();
        f.home={};
        if(present(home)){
            if(home->mpNest && !home->mpNest->mbIsDestroyed)f.home=v(home->mpNest->mPosition);
            if(!f.home.pos())f.home=v(home->mInitialPosition);
            f.hero.herd=home->mID;
        }
        if(full){
            f.herdCount=0;
            auto remember=[&](Population* h){
                if(!present(h) || f.herd(h->mID))return;
                Herd next=describe(h);
                if(!next.extinct && (!next.position.pos() || !next.species.ok()))return;
                if(f.herdCount<Groups){f.herds[f.herdCount++]=next;return;}
                if(!next.active && !next.extinct)return;
                float far=next.extinct?-1.f:dist(next.position,f.hero.pos);
                int best=-1;
                for(int i=0;i<Groups;++i){
                    auto& other=f.herds[i];if(other.owned || other.extinct)continue;
                    float gap=dist(other.position,f.hero.pos);
                    if(gap>far){far=gap;best=i;}
                }
                if(best!=-1)f.herds[best]=next;
            };
            remember(home);
            for(auto& it:Simulator::GetData<Population>())remember(it.get());
            finds(f);aim(f);
        }
        return true;
    }
};
}
