#pragma once
#include "Scene.h"
namespace crgame {
// All side effects pass through this boundary. It is valid for one simulator
// update only and never caches animal or herd pointers across a mode switch.
struct Game final:Host {
    Census live;
    Ocean& ocean;
    CameraSwitch& lensSwitch;
    Game(Ocean& o,CameraSwitch& l):ocean(o),lensSwitch(l){}
    Surface surface(V p)override{return sample(p);}
    bool clear(V a,V b,float radius,Id actor,Id target=None)override{
        if(!a.pos() || !b.pos() || !creature::finite(radius) || radius<0 || !Simulator::cGameViewManager::Get())return false;
        float length=dist(a,b);
        if(length>180)return false;
        // Test the whole sweep against the terrain. A short movement still
        // checks its destination. Never count either participant as a wall.
        int steps=limit(int(length/2.f)+1,1,45);
        for(int i=1;i<=steps;++i){
            V t=a+(b-a)*(float(i)/steps);
            auto at=sample(t);if(!at.valid() || t.len()<at.floor-.16f)return false;
        }
        auto* src=live.get(actor);auto* dst=live.get(target);
        auto blocks=[&](Simulator::cSpatialObject* p){
            if(!p || p==static_cast<Simulator::cSpatialObject*>(src) || p==static_cast<Simulator::cSpatialObject*>(dst) ||
               !p->mbIsTangible || p->mbIsInvalid || p->mbIsGhost || p->mbIsBeingEdited)return false;
            if(auto* a=object_cast<Animal>(p)){
                // Flock mates can pass through the same birth point. Other
                // animals are resolved by the combat and separation rules.
                if(!usable(a) || a->mHerd==GameNounManager.mpAvatarHerd || radius<.5f)return false;
            }
            if(object_cast<Simulator::cNest>(p) || object_cast<Prop>(p))return false;
            return true;
        };
        eastl::vector<cSpatialObjectPtr> hits;
        if(length>.06f){
            GameViewManager.RaycastAll(vectorOf(a),vectorOf(b),hits,true);
            for(auto& q:hits)if(blocks(q.get()))return false;
        }
        if(radius>.32f || length<=.06f){
            hits.clear();
            GameViewManager.IntersectSphere(vectorOf(b),limit(radius,.08f,20.f),hits,true);
            for(auto& q:hits)if(blocks(q.get())){
                // Allow stepping out of overlap if the separation grows.
                auto pos=v(q->mPosition);
                if(length<.25f || !pos.pos() || dist(a,pos)>=dist(b,pos))return false;
            }
        }
        return true;
    }
    bool walk(Id who,V dest)override{
        auto* a=live.get(who);
        if(!a || !dest.pos() || dist(v(a->mPosition),dest)>220 || a->mbIsBeingEdited)return false;
        V dir=tangent(dest.unit(),dest-v(a->mPosition));
        a->WalkTo(Simulator::cCreatureBase::kStandardSpeed,vectorOf(dest),vectorOf(dir),1.2f,3.8f);
        return true;
    }
    bool move(Id who,V dest,V forward,bool freeMotion)override{
        auto* a=live.get(who);
        if(!a || !dest.pos() || !forward.good() || a->mbIsBeingEdited || !Simulator::cPlanetModel::Get())return false;
        V pos=v(a->mPosition);
        auto at=sample(dest);
        if(!at.valid() || dest.len()<at.floor-.16f || dest.len()>high(at.floor,at.sea)+55.f ||
           dist(pos.unit()*dest.len(),dest)>8.f || (!freeMotion && dist(pos,dest)>8.f))return false;
        // Native locomotion stays intact. No unbounded force, no changed
        // collision or planet-correction flags left in an ordinary save.
        if(a->mVelocity.Length()>.1f)a->StopMovement();
        a->SetPosition(vectorOf(dest));
        if(forward.len2()>.01f){
            auto dir=vectorOf(tangent(dest.unit(),forward));
            a->SetOrientation(PlanetModel.GetOrientation(vectorOf(dest),dir));
        }
        return usable(a);
    }
    void release(Id who)override{
        auto* a=live.get(who);if(a && !a->mbIsBeingEdited)a->StopMovement();
    }
    bool dive(bool on)override{if(on)return ocean.enter();ocean.leave();return true;}
    bool camera(const View* view)override{return lensSwitch.show(view);}
    bool scale(Id who,float absolute)override{
        auto* a=live.get(who);
        if(!a || !creature::finite(absolute) || absolute<.002f || absolute>1000.f || a->mbIsBeingEdited)return false;
        float previous=a->mScale;
        a->SetScale(absolute);
        if(fabsf(a->mScale-absolute)>.02f || !creature::finite(a->mScale)){a->SetScale(previous);return false;}
        return true;
    }
    bool spend(Id who,float amount)override{
        // mEnergy belongs to adventurers. Creature stamina is the persistent
        // pool in State and is spent by the calling rule after this guard.
        return live.get(who) && creature::finite(amount) && amount>0 && amount<=100;
    }
    bool feed(Id who,float amount)override{
        auto* a=live.get(who);
        if(!a || !creature::finite(amount) || !creature::finite(a->mHunger) || a->mHunger<0 ||
           a->mHunger>100.01f || a->mHunger+amount<0 || (amount>0 && a->mHunger>=100))return false;
        a->mHunger=limit(a->mHunger+amount,0.f,100.f);
        return true;
    }
    bool share(Id from,Id to,float amount)override{
        auto* a=live.get(from);auto* b=live.get(to);
        if(!a || !b || a==b || !creature::finite(amount) || amount<=0 || !creature::finite(b->mHunger) ||
           b->mHunger<0 || b->mHunger>100.01f || dist(v(a->mPosition),v(b->mPosition))>15.f ||
           !clear(v(a->mPosition),v(b->mPosition),.18f,from,to) || !feed(from,-amount))return false;
        // A well-fed visitor accepts a gift without overflowing the food meter.
        b->mHunger=low(100.f,b->mHunger+amount);
        return true;
    }
    bool harm(Id from,Id to,float damage,V contact)override{
        auto* a=live.get(from);auto* b=live.get(to);
        if(!a || !b || a==b || !contact.pos() || !creature::finite(damage) || damage<=0 ||
           dist(contact,v(b->mPosition))>3.f || a->mbIsBeingEdited || b->mbIsBeingEdited ||
           (a->mHerd && a->mHerd==b->mHerd))return false;
        auto hp=b->mHealthPoints;
        b->TakeDamage(limit(damage,.25f,80.f),a->mPoliticalID,Simulator::kMelee,vectorOf(contact),a);
        return b->mbDead || b->mHealthPoints<hp;
    }
    void windup(Id who,Id target)override{
        auto* a=live.get(who);auto* b=live.get(target);
        if(!a || !b || a->mbIsBeingEdited || !a->mpAnimatedCreature)return;
        int idx=a->mDefaultAttackAbilityIndex;
        if(idx<0 || idx>=20 || idx>=a->GetAbilitiesCount())return;
        auto* ab=a->GetAbility(idx);
        if(!ab || ab->mAnimationIDs.empty())return;
        Id anim=ab->mAnimationIDs.front();
        // Animate without issuing a second ability that also does damage.
        if(anim && anim!=None)a->PlayAnimation(anim);
    }
    bool placeItem(Id item,V dest)override{
        if(item==None || !dest.pos())return false;
        for(auto& ptr:Simulator::GetData<Prop>()){
            auto* p=ptr.get();
            if(!available(p) || p->mID!=item || material(p)==Part::Empty)continue;
            if(dist(v(p->mPosition),dest)>25.f)return false;
            p->SetPosition(vectorOf(dest));return dist(v(p->mPosition),dest)<.55f;
        }
        return false;
    }
    bool nest(V dest)override{
        auto* h=GameNounManager.mpAvatarHerd.get();
        if(!present(h) || !dest.pos() || !live.hero || dist(v(live.hero->mPosition),dest)>12)return false;
        auto at=sample(dest);
        if(!at.valid() || dest.len()<at.floor-.25f)return false;
        auto* n=h->mpNest.get();
        if(!n)n=GameNounManager.CreateNest(vectorOf(dest),h);
        if(!n || n->mbIsDestroyed || (n->mpHerd && n->mpHerd.get()!=h))return false;
        Vec before=n->mPosition;
        n->SetPosition(vectorOf(dest));
        if(dist(v(n->mPosition),dest)>.9f){n->SetPosition(before);return false;}
        h->mInitialPosition=vectorOf(dest);n->mbResetNestEffects=true;
        profile::mark("creature-nest");
        return true;
    }
    Id offspring(Id herd,V point)override{
        auto* h=GameNounManager.mpAvatarHerd.get();
        if(!present(h) || h->mID!=herd || !point.pos() || !live.hero || h->mHerd.size()>=24 ||
           !live.hero->mpSpeciesProfile || dist(v(live.hero->mPosition),point)>14)return None;
        auto* newborn=Animal::Create(vectorOf(point),live.hero->mpSpeciesProfile,0,h,false,false);
        if(!newborn || newborn->mbIsDestroyed || newborn==live.hero.get())return None;
        profile::mark("creature-birth");return newborn->mID;
    }
    bool growUp(Id who)override{
        auto* a=live.get(who);
        if(!a || a->mAge!=0 || a==live.hero.get() || !a->mpSpeciesProfile || a->mbIsBeingEdited)return false;
        a->GrowUp();return true;
    }
    Id establish(V at,Key form,int count,bool marine)override{
        if(!at.pos() || !form.ok() || count<1 || count>5 || !live.hero || !marine || !ocean.terrain ||
           dist(at,v(live.hero->mPosition))>35 || sample(at).depth()<=1.5f)return None;
        Simulator::cSpeciesProfile* use=nullptr;
        for(auto& p:Simulator::GetData<Population>()){
            if(!present(p.get()) || p->mbExtinction || p->mOwnedByAvatar || !p->mpSpeciesProfile ||
               giant(p->mCreaturePersonality))continue;
            if(key(p->mpSpeciesProfile->mCreatureKey)==form){use=p->mpSpeciesProfile;break;}
        }
        if(!use)return None;
        auto* h=GameNounManager.CreateHerd(vectorOf(at),use,count,false,int(Kind::Migrator),false);
        if(!present(h))return None;
        profile::mark("creature-reef");return h->mID;
    }
    bool progress()override{
        if(!validScene() || !live.hero || live.hero->mbIsBeingEdited)return false;
        int level=Brain::Get()->mCurrentBrainLevel;
        if(level<0 || level>3)return false;
        float goal=Brain::GetEvoPointsToNextBrainLevel(level),prior=Brain::GetEvolutionPoints();
        if(!creature::finite(goal) || !creature::finite(prior) || goal<=0 || goal>100000 || prior<0)return false;
        const float amount=goal>prior?goal-prior:goal;
        Brain::AddEvolutionPoints(amount);
        return Brain::Get() && (Brain::Get()->mCurrentBrainLevel>level || Brain::GetEvolutionPoints()>prior);
    }
};
}
