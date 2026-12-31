#pragma once
#include "Engine.h"
#include "Save.h"
#include <Spore/App/DefaultCamera.h>
#include <Spore/App/ICameraManager.h>
#include <Spore/App/IPropManager.h>
#include <Spore/Simulator/SubSystem/PlanetModel.h>
#include <Spore/Simulator/SubSystem/GameNounManager.h>
#include <Spore/Simulator/cPlayer.h>
#include <Spore/Simulator/cCreatureGameData.h>
#include <Spore/Simulator/cCreatureAbility.h>
#include <Spore/Simulator/cHerd.h>
#include <Spore/Simulator/cNest.h>
#include <Spore/Simulator/cInteractiveOrnament.h>
#include <Spore/Terrain/ITerrain.h>
#include <Spore/Terrain/cTerrainMapSet.h>

namespace crgame {
using namespace creature;
using Animal=Simulator::cCreatureAnimal;
using Population=Simulator::cHerd;
using Prop=Simulator::cInteractiveOrnament;
using Vec=Math::Vector3;
using Kind=Simulator::CreaturePersonality;
using Brain=Simulator::cCreatureGameData;
inline V v(const Vec& p){return {p.x,p.y,p.z};}
inline Vec vectorOf(V p){return {p.x,p.y,p.z};}
inline Key key(const ResourceKey& form){return {form.instanceID,form.typeID,form.groupID};}
inline Key phenotype(Animal* a){
    // Juvenile and adult models belong to the same genetic record.
    if(a && a->mpSpeciesProfile){
        Key k=key(a->mpSpeciesProfile->mCreatureKey);
        if(k.ok())return k;
    }
    return a?key(a->mSpeciesKey):Key{};
}
inline Id campaign(){
    auto* player=Simulator::cGameNounManager::Get()?GameNounManager.GetPlayer():nullptr;
    return player && !player->mbIsDestroyed?player->mUniqueGameID:None;
}
inline bool alive(Animal* a){
    return a && !a->mbIsDestroyed && !a->mbMarkedForDeletion && !a->mbDead && !a->mbHasBeenEaten &&
        a->mID!=None && a->mHealthPoints>0 && v(a->mPosition).pos();
}
inline bool present(Population* h){return h && !h->mbIsDestroyed && h->mID!=None;}
inline bool available(Prop* p){
    return p && !p->mbIsDestroyed && !p->mpWhoIsInteractingWithMe && p->mID!=None &&
           (p->mFlags&Prop::kPickupEnabled) && !p->mbIsBeingEdited;
}
inline bool enabled(const wchar_t* name){
    wchar_t b[4]{};
    return GetEnvironmentVariableW(name,b,4)!=1 || b[0]!=L'0';
}
inline bool creatureOn(){static const bool on=enabled(L"CONTINUUM_CREATURE");return on;}
inline bool tribeOn(){static const bool on=enabled(L"CONTINUUM_TRIBE");return on;}
inline bool inheritOn(){static const bool on=enabled(L"CONTINUUM_LEGACY");return on && creatureOn() && tribeOn();}
inline bool unlockOn(){static const bool on=enabled(L"CONTINUUM_UNLOCK");return on;}
inline bool english(){
    wchar_t tag[4]{};
    return GetEnvironmentVariableW(L"CONTINUUM_LANGUAGE",tag,4)==2 && tag[0]==L'e' && tag[1]==L'n';
}
inline bool validScene(){
    return Simulator::IsCreatureGame() && Simulator::cGameNounManager::Get() &&
        Simulator::cPlanetModel::Get() && PlanetModel.mpTerrain && Brain::Get();
}
inline Surface sample(V p){
    if(!p.pos() || !Simulator::cPlanetModel::Get() || !PlanetModel.mpTerrain)return {};
    auto* map=PlanetModel.mpTerrain->GetTerrainMapSet();
    if(!map || !creature::finite(map->mPlanetRadius) || map->mPlanetRadius<20.f)return {};
    const float r=map->mPlanetRadius;
    float height=PlanetModel.GetHeightAt(vectorOf(p));
    // Some terrain providers return height above the reference sphere.
    // Normalize only if the result is unambiguously a small displacement.
    if(fabsf(height)<.35f*r)height+=r;
    float water=map->GetWaterHeight();
    if(!creature::finite(height) || height<.65f*r || height>1.5f*r ||
       !creature::finite(water) || water<0 || water>1.45f*r)return {};
    return {height,water};
}

// Water rendering and the deep-water drama have different owners in GA.
// Never alter a pre-modded distance or a property on disk. Keep the references
// only while active, restore the previous settings before leaving this world.
struct Ocean {
    static constexpr Id eventID=0xCCA55EC8,category=0x0EBCFBC7,distanceID=0x9388B444;
    static constexpr float beyond=8000.f;
    PropertyListPtr props;
    ITerrainPtr terrain;
    bool previous=false,changed=false;
    float saved=0;
    void leave(){
        if(changed && props){
            App::Property* property=nullptr;float now=0;
            if(props->GetProperty(distanceID,property) && property &&
               App::Property::GetFloat(props.get(),distanceID,now) && now==beyond)
                property->SetValueFloat(saved);
        }
        if(terrain && !previous && terrain->GetAllowUnderwaterObjects())terrain->SetAllowUnderwaterObjects(false);
        props=nullptr;terrain=nullptr;previous=false;changed=false;
    }
    bool enter(){
        if(!validScene())return false;
        if(terrain && terrain.get()==PlanetModel.mpTerrain.get())return true;
        leave();
        if(!App::IPropManager::Get() || !PropManager.GetPropertyList(eventID,category,props) || !props)return false;
        App::Property* property=nullptr;
        if(!props->GetProperty(distanceID,property) || !property ||
           !App::Property::GetFloat(props.get(),distanceID,saved) ||
           (saved!=40.f && !(saved>=4000 && creature::finite(saved)))){leave();return false;}
        if(saved==40.f){
            property->SetValueFloat(beyond);changed=true;
            float now=0;
            if(!App::Property::GetFloat(props.get(),distanceID,now) || now!=beyond){leave();return false;}
        }
        terrain=PlanetModel.mpTerrain;
        previous=terrain->GetAllowUnderwaterObjects();
        if(!previous)terrain->SetAllowUnderwaterObjects(true);
        if(!terrain->GetAllowUnderwaterObjects()){leave();return false;}
        profile::mark("creature-sea");
        return true;
    }
};

struct Lens {
    View next{};
    bool on=false;
    float zoom=1,pitch=.3f,orbit=0;
};
inline Lens lens;
class FollowCamera final:public App::DefaultCamera {
    bool dragging=false;
    float oldX=0,oldY=0;
public:
    bool OnAttach(App::ICameraManager*)override{return true;}
    bool OnDeattach()override{dragging=false;return true;}
    void OnExit()override{dragging=false;}
    bool OnMouseWheel(int delta,float,float,MouseState)override{
        if(!lens.on || !delta)return false;
        lens.zoom=limit(lens.zoom*(delta>0?.88f:1.14f),.58f,2.1f);
        return true;
    }
    bool OnMouseDown(MouseButton button,float x,float y,MouseState)override{
        if(!lens.on || button!=kMouseButtonWheel)return false;
        oldX=x;oldY=y;dragging=true;return true;
    }
    bool OnMouseMove(float x,float y,MouseState)override{
        if(!lens.on || !dragging)return false;
        lens.orbit=fmodf(lens.orbit+(x-oldX)*.009f,2*Pi);
        lens.pitch=limit(lens.pitch+(y-oldY)*.007f,-.5f,1.2f);
        oldX=x;oldY=y;return true;
    }
    bool OnMouseUp(MouseButton button,float,float,MouseState)override{
        if(button!=kMouseButtonWheel)return false;
        bool owned=dragging;dragging=false;return owned;
    }
    void Update(int,App::cViewer* viewer)override{
        if(!viewer || !lens.on)return;
        auto& next=lens.next;
        if(!next.eye.pos() || !next.focus.pos() || (next.focus-next.eye).cross(next.up).len2()<.0001f)return;
        Transform t;
        t.SetOffset(vectorOf(next.eye)).SetRotation(Math::Matrix3::LookAt(vectorOf(next.eye),vectorOf(next.focus),vectorOf(next.up)));
        viewer->SetCameraTransform(t);
    }
};
class CameraSwitch {
    static constexpr Id mode=0xc0727603;
    Id before=None;
    inline static ICameraPtr owned;
    static App::ICameraManager* manager(){
        auto* modes=App::IGameModeManager::Get();
        return modes?modes->GetCameraManager():nullptr;
    }
public:
    bool show(const View* view){
        auto* m=manager();
        if(!view){
            if(m && m->GetActiveCameraID()==mode && before!=None && before!=mode && m->GetCamera(before))
                m->SetActiveCameraByID(before);
            before=None;lens=Lens{};
            return true;
        }
        if(!m || !view->eye.pos() || !view->focus.pos())return false;
        if(!m->GetCamera(mode)){
            if(!owned)owned=new FollowCamera();
            m->PutCamera(mode,owned.get(),u"Continuum Creature");
        }
        if(!owned || m->GetCamera(mode)!=owned.get())return false;
        if(!lens.on){
            before=m->GetActiveCameraID();
            if(before==None || before==mode || !m->GetCamera(before))return false;
            lens.next=*view;lens.on=true;
            if(!m->SetActiveCameraByID(mode)){lens.on=false;return false;}
            profile::mark("creature-camera");
        }
        if(m->GetActiveCameraID()!=mode){lens.on=false;before=None;return false;}
        lens.next=*view;return true;
    }
};
}
