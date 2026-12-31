#pragma once
#include "Cell.h"
#include <Spore/Cell.h>
#include <Spore/Simulator/Cell/cCellGame.h>
#include <Spore/Simulator/Cell/CellFunctions.h>
#include <Spore/Simulator/Cell/cCellSerialiazibleData.h>
#include <Spore/Simulator/SubSystem/SpacePlayerData.h>
#include <Spore/Simulator/cPlanetRecord.h>

namespace plankton {
namespace ga=Simulator::Cell;
using Microbe=ga::cCellObjectData;
using Definition=ga::cCellCellResource;
struct NativeHost final:Host {
    ga::cCellGame* pool=nullptr;
    Microbe* me=nullptr;
    int sampleId[4]{-1,-1,-1,-1};
    int neighbourCount=0,warning=0;
    float size=1;
    static int score(float x,int fallback){
        if(!creature::finite(x) || x<0 || x>100)return fallback;
        return limit(int(x>1.f?x:x*100),0,100);
    }
    template<class T>static const T* definition(const ga::cCellDataReference<T>* ref){
        if(!ref || !ref->mpResource || !ref->mpResource->mpData || ref->mpResource->mDataSize<int(sizeof(T)) ||
           ref->mpResource->mDataSerializer!=ref->mpSerializer)return nullptr;
        return static_cast<const T*>(ref->mpResource->mpData);
    }
    static int variation(Microbe* a){
        auto* p=definition(a->mCellResource);
        if(!p)return -1;
        using Style=Definition::cAIData::Type;
        if(p->ai.type==Style::Player || p->ai.type==Style::Parts || p->ai.type==Style::None)return -1;
        if(p->ai.type==Style::Chomp || p->ai.type==Style::Mosquito || p->ai.type==Style::Parasite)return Chaser;
        if(p->hp>=4 || p->ai.type==Style::Waterballoon)return Shell;
        return p->ai.flocking || p->hp<=1?Small:Solitary;
    }
    void nearby(Frame& out){
        if(!pool || !me || !pool->mpCellQuery)return;
        int found[128]{};
        int count=ga::FindCellsInRadius(pool->mpCellQuery,me->GetPosition(),limit(32*size,15.f,200.f),found,128);
        for(int i=0;i<limit(count,0,128);++i){
            auto* p=pool->mCells.GetIfNotDeleted(found[i]);
            if(!p || p==me || !p->IsCreature() || p->mHealthPoints<=0 || p->mScale!=me->mScale)continue;
            int k=variation(p);if(!in(k,0,3))continue;
            ++out.count[k];++neighbourCount;
            if(k==Chaser)++out.threats;
            if(sampleId[k]<0)sampleId[k]=found[i];
        }
    }
    bool observe(Frame& out,bool scene){
        if(Simulator::GetGameModeID()!=kGameCell || !(pool=ga::cCellGame::Get()) ||
           !pool->mpSerializableData || pool->mAvatarCellIndex<0)return false;
        me=pool->mCells.GetIfNotDeleted(pool->mAvatarCellIndex);
        if(!me || me->mHealthPoints<=0 || !me->IsPlayer())return false;
        auto& current=*pool->mpSerializableData;
        out.pos=crgame::v(me->GetPosition());if(!out.pos.good())return false;
        out.form=crgame::key(current.mPlayerCreatureKey);
        if(!out.form.ok())out.form=crgame::key(me->mModelKey);
        out.scale=int(me->mScale);
        out.world=pool->mpCurrentWorld?pool->mpCurrentWorld->mInstanceID:0;
        size=out.radius=crgame::measured(me->mTargetSize,1.f,.04f,35.f);
        out.food=limit(current.mFoodProgression,0,10000000);
        out.plants=limit(current.mPlantFoodProgression,0,10000000);
        out.kills=limit(current.mKillCount,0,10000000);out.deaths=limit(current.mDeathCount,0,10000000);
        out.hp=limit(me->mHealthPoints,0,1000000);out.alive=true;
        for(int i=2;i<=10;i++)if(current.mUnlockedParts[i]>0)out.unlocked|=1<<i;
        auto* world=definition(pool->mpCurrentWorld);
        if(world && world->advect && world->numAdvect>1 && world->numAdvect<=64){
            int largest=-1;
            for(int i=0;i<world->numAdvect;++i)largest=high(largest,int(world->advect[i].playerSize));
            out.finalSize=largest>=5 && out.scale>=largest;
        }
        if(!scene)return true;
        // The planet may not be instantiated as a 3D terrain during Cell.
        // Fall back to the current world resource, not a random new biome.
        Id seed=mix(out.world,crgame::campaign());
        out.heat=37+int(seed%40);out.water=20+int((seed>>8)%70);out.light=31+int((seed>>16)%42);
        if(Simulator::SpacePlayerData::Get()){
            auto* home=Simulator::GetPlayerHomePlanet();
            if(home && !home->IsDestroyed()){
                out.heat=score(home->mTemperatureScore,out.heat);
                out.water=score(home->mWaterScore,out.water);
                out.light=100-score(home->mAtmosphereScore,100-out.light);
            }
        }
        nearby(out);return true;
    }
    bool grow(int points,bool plant)override{
        if(!pool || !me || !pool->mpSerializableData || points!=1 || me->mHealthPoints<=0)return false;
        auto before=pool->mpSerializableData->mFoodProgression;
        ga::IncreasePlayerFood(points,plant?char(1):char(0));
        return ga::cCellGame::Get()==pool && pool->mpSerializableData && pool->mpSerializableData->mFoodProgression>before;
    }
    bool neighbour(Variant type)override{
        if(!pool || !me || !pool->mpCellQuery || neighbourCount>24)return false;
        int index=int(type);
        for(int n=0;n<4 && sampleId[index]<0;++n)index=wrap(index,4);
        if(sampleId[index]<0)return false;
        auto* sample=pool->mCells.GetIfNotDeleted(sampleId[index]);
        if(!sample || sample->mScale!=me->mScale || sample->mHealthPoints<=0 ||
           !sample->mCellResource || !definition(sample->mCellResource))return false;
        auto at=me->GetPosition();
        float k=float((sampleId[index]&31)+1)*.618f;
        at.x+=cosf(k)*size*14.f;at.y+=sinf(k)*size*14.f;
        float actual=crgame::measured(sample->mTargetSize,size,.05f,45.f);
        auto id=ga::CreateCellObject(pool->mpCellQuery,at,sample->mRelativeElevation,
            sample->mCellResource,sample->mScale,1.f,actual,true);
        return id>=0 && pool->mCells.GetIfNotDeleted(id)!=nullptr;
    }
    bool dash(float distance,int protection)override{
        if(!pool || !me || !creature::finite(distance))return false;
        V pos=crgame::v(me->GetPosition());
        V aim=crgame::v(me->mTargetPosition)-pos;aim.z=0;
        if(aim.len2()<.01f || !aim.good())return false;
        auto goal=pos+aim.unit()*(distance*size);
        if(!goal.good())return false;
        // GA steers and resolves contacts on the original cell body.
        me->mTargetPosition=crgame::vectorOf(goal);
        if(protection){
            auto j=sampleId[Chaser];auto* enemy=j>=0?pool->mCells.GetIfNotDeleted(j):nullptr;
            if(enemy && enemy!=me && dist(crgame::v(enemy->GetPosition()),pos)<size*6){
                enemy->mFleeCellIndex=pool->mAvatarCellIndex;enemy->mFleeCellTime=1.5f;
            }
        }
        return true;
    }
    void sense(int active)override{warning=active;}
    int grantParts(const BodyPlan& plan){
        if(!pool || !pool->mpSerializableData || !plan.valid())return 0;
        auto& unlock=pool->mpSerializableData->mUnlockedParts;
        // Only use a known unlock representation. Unknown custom editor
        // layouts keep the logical functions without changing their palette.
        int seen=0;
        for(int i=2;i<=10;++i){
            if(unlock[i]!=0 && unlock[i]!=1)return 0;
            seen+=unlock[i];
        }
        if(!seen)return 0;
        int changed=0;
        for(int j:plan.parts)if(j>=0){
            int slot=options[j].slot;
            if(!unlock[slot]){unlock[slot]=1;++changed;}
        }
        return changed;
    }
};
}
