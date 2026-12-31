#pragma once
#include "Fleet.h"
#include <Spore/Simulator/SubSystem/ToolManager.h>
#include <Spore/Simulator/cSpaceToolData.h>
namespace galaxy {
enum LabButton:int {
    LGroup=1000,LPrevious,LNext,LUse,LStar,LFavorite,LUpgrade,LClimate,LEnterLife,LActive,LKind,LCool,LHeat,
    LLessAir,LMoreAir,LPay,LGoal,LHold,LWatch,LSelect,LReduce,LIncrease,LSculpt,LApply,LUndo,LStencil,
    LPaste,LZone,LScale,LLook,LSurvey,LPrevKind,LNextKind,LDuplicate,LPlant,LSize,LAnimal,LCopy,
    LEat,LEnvironment,LReconstruct,LRelease,LKeep,LForget,LReserve,LPlaceWeb,LMonolith,LSeed,
    LColonies,LPreviousLocal,LNextLocal,LCousin,LConsent,LDeny,LTransfer,LRecycle,LStart,LAbort,LToSample,
    LToProject,LHerd,LEdit,LMove,LPickClimate,LPrevTool,LNextTool,LNew,LRestore,LRebuild,LFromShelf,LDismiss
};
inline const wchar_t* habitatName(Niche k,Nav& n){
    const wchar_t* ru[]={L"Равнины",L"Рифы",L"Пустыня",L"Тундра",L"Гроксы"};
    const wchar_t* en[]={L"Plains",L"Reefs",L"Desert",L"Tundra",L"Grox"};
    return n.en?en[int(k)]:ru[int(k)];
}
inline bool protectedLife(const World& w){return w.protectedWorld() || !w.known;}
inline bool foreign(State& s,World& w){return w.owner!=None && w.owner!=ptrId(s.state());}
inline bool presentWorld(State& s,World& w){
    return s.here()==&w && s.context==int(Context::Planet) && stable() && native(s,&w) &&
        native(s,&w)==Simulator::GetActivePlanetRecord();
}
inline bool mutableWorld(State& s,World& w){
    auto* g=s.host(&w);
    if(!g || !stable() || protectedLife(w) || g->protectedSite || (g->lease!=None && !s.rules(g->lease)))return false;
    auto* planet=native(s,&w);auto* star=native(g);
    if(!planet || !star || protectedStar(star) || planet->mbHomeWorld || planet->IsDestroyed() ||
        StarManager.mAdventureIDs.find(planet->mKey)!=StarManager.mAdventureIDs.end())return false;
    if(star->mEmpireID!=None){
        auto* empire=s.power(star->mEmpireID);
        if(!empire || !empire->alive || !empire->known || empire->id!=g->empire)return false;
        if(!s.rules(empire->id) && w.owner==None && s.state()!=empire)return false;
    }
    return true;
}
inline void witness(State& s,World& w,Book& b,int severity,Id act){
    if(!foreign(s,w) || s.life.lastOp==act || act==None)return;
    auto* owner=s.faction(w.owner);if(!owner)return;
    s.life.lastOp=act;
    int actual=limit(severity,1,25);
    owner->opinion=limit(owner->opinion-actual,-100,100);
    if(auto* d=s.bond(owner->id,ptrId(s.state()),true)){
        d->affinity=limit(d->affinity-actual,-100,100);cap(d->tension,actual);
        d->reason=Motive::Insult;
    }
    s.publish(b,Cause::Interference,owner->id,w.id,-actual,act,None,s.player);
}
struct Consent {
    Id world=None,owner=None;
    int action=0,cost=0,until=0;
    void reset(){*this=Consent{};}
    bool allow(State& s,World* p,Book& b,Nav& n,int k,int damage,bool nearby=true){
        if(!p || !mutableWorld(s,*p)){
            reset();n.say(L"Мир защищён или занят сценарием",L"Protected world or adventure");return false;
        }
        if(nearby && !presentWorld(s,*p)){
            reset();n.say(L"Спустись на выбранную планету",L"Enter the selected planet");return false;
        }
        if(!foreign(s,*p))return true;
        if(world==p->id && owner==p->owner && action==k && cost==damage && until>int(b.second)){reset();return true;}
        world=p->id;owner=p->owner;action=k;cost=damage;until=int(b.second)+9;
        n.say(L"Чужой мир. Повтори или отмени",L"Foreign world. Repeat or cancel");
        return false;
    }
    void explain(State& s,World* p,Book& b,Nav& n,Sheet& q){
        if(p && world==p->id && owner==p->owner && until>int(b.second)){
            q.format(accent,n.t(L"%.16ls    Отношение −%d",L"%.16ls    Opinion −%d"),title(s.faction(owner),n),cost);
            q.row({{LDeny,n.t(L"Отменить вмешательство",L"Cancel intervention")}});
        }
    }
};
using Tool=Simulator::cSpaceToolData;
inline int shelf(Tool& tool){
    auto panel=tool.GetPanelID().instanceID;
    if(!panel || panel==None || tool.mContext==id("passive") || !tool.GetDescription() ||
       !*tool.GetDescription() || !tool.mItemCount || tool.IsCargoType())return -1;
    if(panel==id("AtmosphericAbilityPanel") || panel==id("AtmosphericConsumablePanel") ||
        tool.mHitGroundAtmosphereVelocity || tool.mHitGroundTemperatureVelocity ||
        tool.mHitWaterAtmosphereVelocity || tool.mHitWaterTemperatureVelocity)return 0;
    if(panel==id("SculptingPanel") || panel==id("ColorPanel"))return 1;
    if(panel==id("BioPanel") || panel==id("BioToolPanel") || panel==id("CreaturePanel") ||
        tool.mFlags&(Tool::kFlagPicksFlora|Tool::kFlagDestroysFloraAndFauna) ||
        tool.mItemID.instanceID==id("monolith") || tool.mItemID.instanceID==id("genesisdevice") ||
        tool.mItemID.instanceID==id("wildlifesanctuary") || tool.mItemID.instanceID==id("scan"))return 2;
    return 3;
}
inline bool equalTask(Tool& x,Tool& y){
    if(x.mUpgradeFile!=y.mItemID || x.mContext!=y.mContext || x.mStrategy!=y.mStrategy ||
       x.mType!=y.mType || x.mTargetFlags!=y.mTargetFlags || x.mFlags!=y.mFlags || x.mPlacedModelKey!=y.mPlacedModelKey ||
       x.mWeaponSubType!=y.mWeaponSubType || x.mHitGroundEffectID!=y.mHitGroundEffectID ||
       x.mHitWaterEffectID!=y.mHitWaterEffectID || x.mHitCombatantEffectID!=y.mHitCombatantEffectID ||
       x.mAtmosphereColorIndex!=y.mAtmosphereColorIndex || x.mTerrainColorIndex!=y.mTerrainColorIndex ||
       x.mWaterColorIndex!=y.mWaterColorIndex || x.mMinRange<y.mMinRange || x.mMaxRange>y.mMaxRange ||
       x.mUseCost<y.mUseCost || x.mEnergyCost<y.mEnergyCost || x.mMaxDamage>y.mMaxDamage ||
       x.mAmmoUsedPerShot<y.mAmmoUsedPerShot || x.mRechargeRate<y.mRechargeRate)return false;
    return x.mHitGroundTemperatureVelocity==y.mHitGroundTemperatureVelocity && x.mHitGroundAtmosphereVelocity==y.mHitGroundAtmosphereVelocity &&
        x.mHitGroundWaterVelocity==y.mHitGroundWaterVelocity && x.mHitWaterTemperatureVelocity==y.mHitWaterTemperatureVelocity &&
        x.mHitWaterAtmosphereVelocity==y.mHitWaterAtmosphereVelocity && x.mHitWaterWaterVelocity==y.mHitWaterWaterVelocity;
}
inline bool climateBeam(){
    auto* inv=inventory();
    return inv && inv->mpActiveTool && inv->mpActiveTool->mbIsInUse && shelf(*inv->mpActiveTool)==0;
}
struct Toolbox {
    int group=0,index=0,num=0;
    Key selected{};
    Tool* tool(State& s,int delta=0,bool favorite=false,bool upgrade=false){
        auto* inv=inventory();num=0;
        if(!inv)return nullptr;
        Tool* all[384]{};
        for(auto& obj:inv->mInventoryItems){
            if(!obj || obj->GetType()!=Tool::TYPE)continue;
            auto* t=static_cast<Tool*>(obj.get());
            if(shelf(*t)!=group || num>=384)continue;
            if(crgame::key(t->mItemID)==selected)index=num;
            all[num++]=t;
        }
        if(!num){selected={};return nullptr;}
        index=wrap(limit(index,0,num-1),num,delta);
        if(favorite || upgrade){
            int i=0;
            for(;i<num;++i)if((favorite && crgame::key(all[i]->mItemID)==s.life.star[group]) ||
                (upgrade && equalTask(*all[index],*all[i])))break;
            if(i==num)return nullptr;
            index=i;
        }
        selected=crgame::key(all[index]->mItemID);
        return all[index];
    }
    Tool* sculpt(State& s){
        auto* t=group==1?tool(s):nullptr;
        if(!t || t->GetPanelID().instanceID!=id("SculptingPanel") || !t->mHitGroundEffectID ||
           t->mHitGroundEffectID==None)return nullptr;
        return t;
    }
    void choose(State& s,Nav& n,int k){
        if(k==LGroup){group=wrap(group,4);index=0;selected={};return;}
        auto* t=tool(s,k==LNext?1:k==LPrevious?-1:0,k==LFavorite,k==LUpgrade);
        if(!t){n.say(L"Нет доступного инструмента",L"No matching tool in inventory");return;}
        if(k==LStar){s.life.star[group]=s.life.star[group]==selected?Key{}:selected;return;}
        if(k!=LUse)return;
        auto* ship=avatar();auto* inv=inventory();
        if(!inv || !ship || !Simulator::cToolManager::Get() || s.journey.visit.landed() || inv->mpActiveCargoItem){n.busy();return;}
        if(inv->mpActiveTool && inv->mpActiveTool->mbIsInUse){
            if(inv->mpActiveTool.get()!=t || !ToolManager.DeactivateTool(t))n.busy();else n.ok();return;
        }
        if(t->mContext==id("planet") && s.context!=int(Context::Planet)){n.say(L"Нужна поверхность планеты",L"Enter a planet");return;}
        if((t->mContext==id("space") && !s.context) || !t->IsAvailableInCurrentPlanet()){
            n.say(L"Здесь нельзя применить инструмент",L"Tool unavailable here");return;
        }
        if((t->mFlags&Tool::kFlagUsesAmmo) && t->mCurrentAmmoCount<high(1,t->mAmmoUsedPerShot)){
            n.say(L"Закончились заряды",L"Out of ammunition");return;
        }
        if(t->mEnergyCost>ship->mEnergy || t->mUseCost>s.accounts.personal){n.say(L"Не хватает энергии или средств",L"Low energy or funds");return;}
        if(t->mFlags&Tool::kFlagUseOnActivate){
            n.say(L"Одноразовый. Примени в панели GA",L"Single use. Activate in GA");return;
        }
        if(!ToolManager.ActivateTool(t)){n.say(L"Проверь цель и перезарядку",L"Check aim and cooldown");return;}
        n.ok();
    }
    void draw(State& s,Nav& n,Sheet& q){
        auto* t=tool(s);
        const wchar_t* ru[]={L"Климат",L"Рельеф и цвет",L"Жизнь",L"Прочее"};
        const wchar_t* en[]={L"Climate",L"Terrain and color",L"Life",L"Other"};
        q.row({{LGroup,n.en?en[group]:ru[group]},{LFavorite,n.t(L"Избранное",L"Favorite")}});
        if(t){
            q.format(accent,L"%d/%d    %.25ls",index+1,num,reinterpret_cast<const wchar_t*>(t->GetDescription()));
            q.format(clearText,n.t(L"Заряды %d   Энергия %.0f   § %d",L"Ammo %d   Energy %.0f   § %d"),
                high(0,t->mCurrentAmmoCount),t->mEnergyCost,t->mUseCost);
            q.format(muted,n.t(L"Дальность %.1f–%.1f   Пауза %.1f с",L"Range %.1f–%.1f   Delay %.1f s"),
                t->GetMinRange(),t->GetMaxRange(),t->mRechargeRate);
        }else q.text(n.t(L"Здесь появятся купленные приборы",L"Purchased tools appear here"),muted);
        q.row({{LPrevious,L"<",false,t!=nullptr},{LUse,n.t(L"Вкл./выкл.",L"Toggle"),t && t->mbIsInUse,t!=nullptr},{LNext,L">",false,t!=nullptr}});
        q.row({{LStar,n.t(L"Закрепить",L"Pin"),t && selected==s.life.star[group],t!=nullptr},
            {LUpgrade,n.t(L"Аналог",L"Upgrade"),false,t && t->mUpgradeFile.instanceID && t->mUpgradeFile.instanceID!=None}});
        q.row({{LClimate,n.t(L"Климат",L"Climate")},{LEdit,n.t(L"Рельеф",L"Sculpt")},{LEnterLife,n.t(L"Виды",L"Species")}});
    }
};
}
