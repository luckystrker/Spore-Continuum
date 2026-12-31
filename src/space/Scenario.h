#pragma once
#include "Away.h"
#include <Spore/App/ScenarioMode.h>
#include <Spore/App/IPropManager.h>
#include <Spore/Resource/Database.h>
#include <Spore/Resource/IRecord.h>
#include <Spore/Sporepedia/IShopperListener.h>
#include <Spore/Sporepedia/ShopperRequest.h>

namespace galaxy {
namespace episodes {
using Adventure=Simulator::cScenarioResource;
using Mode=App::cScenarioMode;
using Play=Simulator::ScenarioPlayModeState;
using Goal=Simulator::ScenarioGoalType;
using Cast=Simulator::cScenarioClass;
using Actor=Simulator::cScenarioAsset;
using Sentence=Simulator::cScenarioString;
constexpr Id adventureType=0x366a930d;
constexpr Id privateGroup=0xc0727631u,beaconId=0xc07276a8u,deckId=0xc07276f0u;
constexpr Key beacon{beaconId,adventureType,privateGroup};
constexpr Key deck{deckId,adventureType,privateGroup};
inline void words(Sentence& text,const wchar_t* line){
    text.mNonLocalizedString=reinterpret_cast<const char16_t*>(line);
    text.mLocalizedStringTableID=0;text.mLocalizedStringInstanceID=0;
}
inline void asset(Actor& slot,Key key,Id model){
    slot.mKey=workshop::resource(key);slot.mModelType=model;
    slot.mMachineId=0;slot.mServerId=0;
}
inline bool missing(const Actor& ref,bool required){
    auto key=crgame::key(ref.mKey);
    return key.ok()?!workshop::available(key):required;
}
inline bool valid(Adventure& doc,Nav& n){
    if(doc.mActs.empty() || doc.mActs.size()>8 || doc.mInitialPosseMembers.size()>3 ||
       !in(doc.mNumAllowedPosseMembers,0,3)){
        n.say(L"Некорректная структура миссии",L"Invalid mission structure");return false;
    }
    if(missing(doc.mAvatarAsset,doc.mbAvatarLocked) && doc.mbAvatarLocked){
        n.say(L"Нет обязательного капитана",L"Required captain missing");return false;
    }
    for(auto& c:doc.mInitialPosseMembers)if(missing(c.mAsset,c.mbIsLocked)){
        n.say(L"Нет спутника из сценария",L"Scenario companion missing");return false;
    }
    for(auto& entry:doc.mClasses){
        auto& c=entry.second;
        if(missing(c.mAsset,true) ||
           (c.mGfxOverrideType==Simulator::ScenarioGfxOverrideType::Disguised && missing(c.mGameplayObjectGfxOverrideAsset,true)) ||
           (c.mGfxOverideTypeSecondary==Simulator::ScenarioGfxOverrideType::Disguised && missing(c.mGameplayObjectGfxOverrideAsset_Secondary,true))){
            n.say(L"Не хватает творения для миссии",L"Missing a mission creation");return false;
        }
    }
    for(auto& x:doc.mMarkers)if(x.second.mClassIndex>=0 && doc.mClasses.find(x.second.mClassIndex)==doc.mClasses.end()){
        n.say(L"Нет объекта для точки сценария",L"Missing scenario marker class");return false;
    }
    return true;
}
inline cScenarioResourcePtr read(Key key){
    if(key.type!=adventureType || key.group==privateGroup || !workshop::available(key))return nullptr;
    auto id=workshop::resource(key);
    auto* database=ResourceManager.FindRecord(id);if(!database)return nullptr;
    Resource::IRecord* record=nullptr;
    if(!database->OpenRecord(id,&record) || !record)return nullptr;
    cScenarioResourcePtr data=new Adventure{};
    bool ok=bool(data) && record->GetStream() && data->Read(record->GetStream());
    database->CloseRecord(record);
    if(!ok)return nullptr;
    data->SetResourceKey(id);return data;
}
// Original in-memory acts. Only keys to the player's own culture and the
// installed GA terrain preset are referenced, never exported or modified.
struct Builder {
    Nav& n;
    Adventure& doc;
    int count=3;
    int serial=1024,location=1;
    Math::Vector3 point(float x,float y,float elevation=0){
        V p{x,y,500.f};return crgame::vectorOf(p.unit()*(500.f+elevation));
    }
    void position(int index,float x,float y,float scale=1.f,float z=0.f,float yaw=0.f){
        auto& mark=doc.mMarkers[location++];
        mark.mClassIndex=index;mark.mPosition=point(x,y,z);
        mark.mOrientation=Math::Quaternion(0,0,sinf(yaw*.5f),cosf(yaw*.5f));
        mark.mfScale=scale;mark.mfRelativeScaleToDefault=1.f;mark.mfElevation=z;
        mark.mfGain=1;mark.mfPitch=1;mark.mfTeleportScale=1;
        mark.mActs.resize(count);
    }
    int building(Key key,Id type,const wchar_t* label,bool tough=true){
        auto index=serial++;auto& c=doc.mClasses[index];
        asset(c.mAsset,key,type);
        c.mGfxOverrideType=c.mGfxOverideTypeSecondary=Simulator::ScenarioGfxOverrideType::Normal;
        words(c.mCastName,label);
        c.mActs.resize(count);
        for(auto& act:c.mActs){
            act.mbVisible=true;act.mbInvulnerable=tough;act.mfHealthMultiplier=act.mfSpeedMultiplier=act.mfDamageMultiplier=1.f;
            act.mfRadiusTuning=act.mfDamageTuning=act.mfJumpTuning=1.f;act.mSpawnDelay=0;
            act.mPickupTargetClassIndex=act.mGiveTargetClassIndex=act.mTrackTargetClassIndex=-1;
        }
        doc.mClassIDCounter=serial;return index;
    }
    void goal(int stage,int target,Goal type,const wchar_t* title,const wchar_t* details,int seconds=0,int number=1){
        auto& act=doc.mActs[stage];words(act.mName,title);words(act.mDescription,details);
        act.mbTimeVisible=seconds>0;act.mTimeLimitSecs=seconds?seconds:-1;
        act.mGoals.resize(1);auto& objective=act.mGoals[0];objective.mType=type;
        objective.mTargetClassIndex=target;objective.mTargetClass2Index=-1;
        objective.mRequiredCount=number;objective.mbVisibility=true;objective.mFlags=0;
    }
    bool generate(State& s,bool boarding){
        auto* current=s.me();auto& j=s.journey;
        auto captain=captainAsset(s);
        Key entry=legacyModel(s,kBuildingHouse),generator=legacyModel(s,kBuildingIndustry),antenna=legacyModel(s,kBuildingCityHall);
        if(!current || !workshop::available(captain) || !workshop::available(entry) || !workshop::available(generator) ||
           !workshop::available(antenna)){n.say(L"Нужны капитан и здания культуры",L"Needs captain and culture buildings");return false;}
        PropertyListPtr base;
        if(!App::IPropManager::Get() || !PropManager.GetPropertyList(0xeb9dc013,0x42840100,base) || !base){
            n.say(L"Не найден ландшафт GA",L"GA landscape unavailable");return false;
        }
        doc.mpPropList.SetParent(base.get());
        doc.mType=0x20790816;doc.mVersion=0x11;doc.mMarkerPositioningVersion=1;
        doc.SetResourceKey(workshop::resource(boarding?deck:beacon));
        doc.mfWaterScoreDEPRECATED=.01f;doc.mfAtmosphereScoreDEPRECATED=.55f;doc.mfTemperatureScoreDEPRECATED=.55f;
        doc.mbIsMission=true;doc.field_2C2D=true;doc.mNumAllowedPosseMembers=3;
        doc.mAvatarHealthMultiplier=1.f;doc.mAvatarScale=1.f;
        asset(doc.mAvatarAsset,captain,kAdventurerCreature);
        doc.mbAvatarLocked=true;doc.mAvatarPosition=point(0,-12);
        doc.mAvatarOrientation=Math::Quaternion(0,0,0,1);
        doc.mCameraTarget=doc.mAvatarPosition;doc.mCameraOrientation=doc.mAvatarOrientation;doc.mfCameraDistance=14.f;
        doc.mActs.resize(count);
        for(auto& c:j.team)if(c.onDuty && c.joined && c.fatigue<90 && workshop::available(c.asset) && doc.mInitialPosseMembers.size()<3){
            Simulator::cScenarioPosseMember member{};asset(member.mAsset,c.asset,kCreature);
            member.mbIsLocked=true;doc.mInitialPosseMembers.push_back(member);
        }
        if(boarding){
            auto& target=s.navy.prize;auto* enemy=s.faction(target.enemy);
            Key guard=enemy && workshop::available(enemy->species)?enemy->species:captain;
            int wall=building(entry,kBuildingHouse,n.t(L"Переборка",L"Bulkhead"));
            int gate=building(generator,kBuildingIndustry,n.t(L"Распределитель",L"Junction"));
            int wheel=building(antenna,kBuildingCityHall,n.t(L"Рубка",L"Bridge"));
            int hostile=building(guard,kCreature,n.t(L"Вахта",L"Watch"),false);
            for(auto& act:doc.mClasses[hostile].mActs){act.mTeamBehavior=2;act.mStanceBehavior=2;act.mfAwareness=18.f;}
            for(int i=0;i<9;++i)for(int side:{-1,1})position(wall,side*11.f,i*5.f-15.f,1.35f,0,side*creature::Pi*.5f);
            for(int i=-1;i<=1;++i){position(wall,i*5.f,-19.f,1.25f);position(wall,i*5.f,29.f,1.25f);}
            position(wall,-7.f,2.f,1.f);position(wall,7.f,10.f,1.f);
            position(gate,5,-4,.56f);position(wheel,0,22,.95f);
            int guards=limit(1+target.enemies/3,1,6);
            for(int i=0;i<guards;++i)position(hostile,i%2?3.f:-3.f,4.f+i*2.7f,.9f);
            words(doc.mIntroText,n.t(L"Корабль теряет питание. Пройди от шлюза до мостика, пока перегородки не закрылись.",
                L"Power is failing. Reach the bridge before the bulkheads seal."));
            goal(0,gate,Goal::MoveTo,n.t(L"У шлюза",L"Airlock"),n.t(L"Найди распределитель в правой нише.",L"Find the junction on the right."));
            goal(1,hostile,Goal::Kill,n.t(L"Палуба",L"Deck"),n.t(L"Обезвредь вахту.",L"Defeat the watch."),90+target.crew*3,guards);
            goal(2,wheel,Goal::MoveTo,n.t(L"Мостик",L"Bridge"),n.t(L"Перехвати управление судном.",L"Take the controls."),60);
            words(doc.mWinText,n.t(L"Управление перешло к твоей команде.",L"Your team controls the ship."));
            words(doc.mLoseText,n.t(L"Шлюз закрылся. Отряд отступил.",L"Airlock sealed. The crew withdrew."));
        }else{
            int ruin=building(entry,kBuildingHouse,n.t(L"Лодочная станция",L"Boathouse"));
            int mast=building(antenna,kBuildingCityHall,n.t(L"Маяк",L"Lighthouse"));
            int power=building(generator,kBuildingIndustry,n.t(L"Аккумулятор",L"Battery"));
            position(ruin,-7,4,.85f);position(power,12,16,.68f);position(mast,-11,30,.95f);
            words(doc.mIntroText,n.t(L"Маяк продолжает звать корабли к давно высохшей реке. В лодочном сарае горит свет.",
                L"A beacon calls ships to a dry river. A light is on in the boathouse."));
            goal(0,ruin,Goal::MoveTo,n.t(L"Высохшая река",L"Dry river"),n.t(L"Найди лодочную станцию на левом берегу.",L"Visit the boathouse on the left bank."));
            goal(1,power,Goal::MoveTo,n.t(L"Ток",L"Power"),n.t(L"Проверь аккумулятор на другом берегу.",L"Check the battery across the river."),90);
            goal(2,mast,Goal::MoveTo,n.t(L"Старая частота",L"Old frequency"),n.t(L"Перенастрой маяк до прилёта кораблей.",L"Retune the beacon before the ships arrive."),70);
            words(doc.mWinText,n.t(L"Сигнал принят. Смотритель просит место на твоём корабле.",L"Signal received. The keeper asks for passage."));
            words(doc.mLoseText,n.t(L"Последняя искра погасла. Остаётся вызвать спасателей.",L"The last spark fades. Call for a rescue."));
        }
        return true;
    }
};
struct Shopper final:Sporepedia::IShopperListener {
    Key answer{};
    Id game=None;
    bool accepted=false;
    void OnShopperAccept(const ResourceKey& selection)override{
        answer=crgame::key(selection);accepted=true;
    }
    void show(Book& b,Key selected){
        game=b.game;answer={};accepted=false;
        Sporepedia::ShopperRequest req(this);
        req.gameModeID=kGameSpace;req.maxSelections=1;
        if(selected.type==adventureType && selected.group!=privateGroup)req.currentSelection=workshop::resource(selected);
        Sporepedia::ShopperRequest::Show(req);
    }
};
inline Shopper library;
inline Mode* supported(){
    auto* mgr=App::IGameModeManager::Get();
    auto* mode=Mode::Get();
    return mgr && mode && mgr->GetGameMode(kScenarioMode)==static_cast<App::IGameMode*>(mode)?mode:nullptr;
}
struct Theater {
    cScenarioResourcePtr scene,previous;
    Mode::Mode prior=Mode::Mode::UnkMode;
    Id game=None,mission=None;
    Key reference{};
    bool deferred=false,owns=false,inside=false,campaign=false,restored=false,observed=false;
    bool fromStage=false;
    int resources=0;
    void release(){
        if(owns)if(auto* mode=supported()){
            if(mode->GetData() && mode->GetResource()==scene.get()){
                mode->GetData()->mpResource=previous;
                mode->mMode=prior;
            }
        }
        scene=nullptr;previous=nullptr;owns=false;deferred=false;inside=false;
        campaign=observed=fromStage=restored=false;
        game=mission=None;reference={};
    }
    bool prepare(State& s,Nav& n,Key key){
        if(!key.ok() || key.type!=adventureType){n.say(L"Выбери приключение в Споропедии",L"Pick an adventure in Sporepedia");return false;}
        if(key==deck || key==beacon){
            scene=new Adventure{};
            if(!scene || !Builder{n,*scene}.generate(s,key==deck)){scene=nullptr;return false;}
        }else scene=read(key);
        if(!scene){n.say(L"Файл приключения не найден",L"Adventure file unavailable");return false;}
        if(!valid(*scene,n)){scene=nullptr;return false;}
        if(!scene->mbAvatarLocked){
            auto captain=captainAsset(s);
            if(!workshop::available(captain)){n.say(L"Нужен капитан",L"A captain is required");scene=nullptr;return false;}
            asset(scene->mAvatarAsset,captain,kAdventurerCreature);
        }
        resources=int(scene->mClasses.size());
        return true;
    }
    bool launch(State& s,Book& b,Nav& n,Mission& m){
        auto* mode=supported();auto& j=s.journey;
        if(deferred || inside || m.game!=b.game || m.result!=Verdict::Open || j.visit.landed() ||
           s.navy.loss.pending || (j.scenario!=None && j.scenario!=m.id)){n.busy();return false;}
        if(!mode || !mode->GetData() || !mode->GetPlayMode()){
            n.say(L"Режим GA ещё недоступен",L"GA play mode unavailable");return false;
        }
        if(!prepare(s,n,m.asset))return false;
        game=b.game;mission=m.id;reference=m.asset;
        m.waiting=1;m.objects=resources;
        j.scenario=m.id;j.scenarioKey=m.asset;j.scenarioReturn=0;j.stowed=j.members();
        if(m.format==Format::Boarding){s.navy.prize.playing=1;s.navy.prize.mission=m.id;}
        deferred=true;campaign=true;restored=false;
        return true;
    }
    void abort(State& s,Book& b,Nav& n){
        if(b.game==game){
            auto& j=s.journey;auto* m=j.missions.get(mission);
            if(m){m->waiting=0;m->interrupted=1;}
            if(m && m->format==Format::Boarding)s.navy.prize.playing=0;
            if(j.scenario==mission){j.scenario=None;j.scenarioKey={};j.stowed=0;}
            n.say(L"Переход отменён. Наград нет",L"Transfer cancelled. No rewards");
        }
        release();
    }
    // Called after the simulator update. Never change app mode in the
    // middle of the action or while synchronizing player accounts.
    void update(State& s,Book& b,Nav& n){
        auto* mgr=App::IGameModeManager::Get();if(!mgr)return;
        if(deferred){
            if(game!=b.game || mission!=s.journey.scenario || !scene || mgr->GetActiveModeID()!=kGameSpace ||
                crgame::campaign()!=game || !stable()){abort(s,b,n);return;}
            auto* mode=supported();
            if(!mode || !mode->GetData()){abort(s,b,n);return;}
            prior=mode->mMode;previous=mode->GetData()->mpResource;
            mode->GetData()->mpResource=scene;mode->mMode=Mode::Mode::PlayMode;
            owns=true;deferred=false;
            if(!mgr->SetActiveMode(kScenarioMode)){abort(s,b,n);return;}
        }
        if(mgr->GetActiveModeID()==kScenarioMode && inside)observe(s,b);
        if(mgr->GetActiveModeID()==kGameSpace && owns && !inside)release();
    }
    void enter(State& s,Book& b){
        inside=true;fromStage=true;restored=false;observed=false;
        if(!owns){game=b.game;mission=s.journey.scenario;campaign=true;}
    }
    void observe(State& s,Book& b){
        if(!inside || !fromStage || !campaign || game!=b.game || b.mode!=Stage::Space)return;
        auto* mode=supported();
        if(!mode || mode->mMode!=Mode::Mode::PlayMode || !mode->GetData() || !mode->GetPlayMode() ||
           !mode->GetResource() || !mode->GetData()->mHasLoaded)return;
        auto* play=mode->GetPlayMode();
        auto state=play->mCurrentPlayModeState;
        if(state==Play::EditorStart || !mode->GetData()->mpResource)return;
        auto key=crgame::key(mode->GetResource()->GetResourceKey());
        if(!key.ok() || key.type!=adventureType)return;
        auto& j=s.journey;auto* m=j.missions.get(mission);
        if(m && (m->game!=game || m->asset!=key || m->id!=j.scenario))return;
        if(!m){
            if(owns || !s.here() || j.scenario!=None || !mode->GetResource()->mbIsMission)return;
            for(auto& prev:j.missions)if(prev.format==Format::Adventure && prev.asset==key){m=&prev;break;}
            if(m && (m->game!=game || m->paid || m->result!=Verdict::Open))return;
            if(!m){
                m=j.missions.add(s.next());if(!m)return;
                m->game=b.game;m->world=s.planet;m->sponsor=s.here()->owner;m->source=key.instance;
                m->format=Format::Adventure;m->asset=key;m->started=b.second;
            }
            j.nativeAdventure=j.scenario=mission=m->id;j.scenarioKey=reference=key;j.stowed=j.members();
        }
        if(m->quick || m->paid || m->result!=Verdict::Open || j.scenarioReturn)return;
        if(mode->GetData()->mHadMissingAssets){m->interrupted=1;m->waiting=0;return;}
        if(state!=Play::Active && state!=Play::Completed && state!=Play::Failed)return;
        observed=true;m->opened=1;m->waiting=0;
        if(state==Play::Active){
            if(!restored && m->interrupted && m->stage>0 && owns && m->stage<int(mode->GetResource()->mActs.size())){
                restored=true;m->interrupted=0;
                if(play->mCurrentActIndex<m->stage)play->JumpToAct(m->stage);
            }
            if(in(play->mCurrentActIndex,0,7))m->stage=play->mCurrentActIndex;
            return;
        }
        if(state==Play::Completed){
            m->grade=limit(play->mAdventurePoints,0,100);
            m->choice=limit(play->mSummary.mNumGoalsCompleted,0,24);
            j.scenarioReturn=1;
        }else j.scenarioReturn=2;
    }
    void exit(State& s,Book& b){
        if(inside)observe(s,b);
        auto& j=s.journey;
        if(game==b.game && mission==j.scenario && mission!=None)if(auto* m=j.missions.get(mission)){
            m->waiting=0;
            if(!j.scenarioReturn){
                m->interrupted=1;
                if(m->format==Format::Boarding && observed)j.scenarioReturn=3;
            }
        }
        inside=false;
        // Restore only if GA still references our private resource. No
        // engine-owned asset or editor workspace is edited in place.
        if(!owns)release();
    }
};
}
}
