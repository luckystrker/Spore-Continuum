#pragma once
#include "Landmarks.h"
namespace galaxy {
inline bool surface(State& s){
    return stable() && s.context==0 && s.here() && s.here()->usable() && Simulator::cPlanetModel::Get() &&
        PlanetModel.mpTerrain && Simulator::GetActivePlanetRecord() && Simulator::GetActivePlanetRecord()->mKey.internalValue==s.here()->key;
}
inline Key fieldModel(State& a,Book& b,Mount kind){
    auto key=a.journey.vehicle[kind==Mount::Boat?1:0];
    if(workshop::available(key))return key;
    auto model=kind==Mount::Boat?kVehicleMilitaryWater:kVehicleMilitaryLand;
    auto* choice=b.archive.find(b.archive.chosen[int(Type::Vehicle)]);
    if(choice && choice->owned && choice->compatible && workshop::available(choice->asset) &&
       choice->editor==Editors::cEditor::GetEditorForAssetType(model))return choice->asset;
    return legacyModel(a,model);
}
inline Key captainAsset(State& s){
    auto* c=s.me();
    if(s.journey.avatar.ok() && profileOf(s.journey.avatar))return s.journey.avatar;
    if(c && c->look.ok() && profileOf(c->look))return c->look;
    auto* p=s.birthplace();if(p && p->species.ok() && profileOf(p->species))return p->species;
    auto* home=s.worlds.get(s.home);return home?home->inhabitants:Key{};
}
inline Id marker(V p,V facing,Key model,float size,Vessel* owner,bool ghost){
    if(!owner || !workshop::available(model) || !p.pos() || !owner->GetModelWorld())return None;
    cOrnamentPtr prop=simulator_new<Ornament>();if(!prop)return None;
    prop->SetGameDataOwner(owner);prop->SetModelWorld(owner->GetModelWorld());
    prop->SetModelKey(workshop::resource(model));prop->SetPosition(crgame::vectorOf(p));
    prop->SetScale(size);prop->mbIsGhost=ghost;prop->mbIsTangible=false;prop->mbInvincible=true;
    if(inSpace() && Simulator::GetCurrentContext()==Context::Planet && Simulator::cPlanetModel::Get())prop->SetOrientation(PlanetModel.GetOrientation(crgame::vectorOf(p),crgame::vectorOf(creature::tangent(p.unit(),facing))));
    prop->SetIsOnView(true);
    if(prop->mID!=None)return prop->mID;
    GameNounManager.DestroyInstance(prop.get());return None;
}
template<class T>T* member(Id key,Id owner){
    if(!Simulator::cGameNounManager::Get() || key==None || owner==None)return nullptr;
    auto* obj=nations::find<T>(key);
    if(!obj || !obj->GetGameDataOwner() || obj->GetGameDataOwner()->mID!=owner)return nullptr;
    return obj;
}
template<class T>void dismiss(Id& key,Id owner){
    if(auto* obj=member<T>(key,owner))GameNounManager.DestroyInstance(obj);
    key=None;
}
inline Person* appear(Key model,V point,Vessel* owner){
    if(!owner || !point.pos() || !owner->GetModelWorld())return nullptr;
    auto* prof=profileOf(model);
    if(!prof || prof->mIsPlant)return nullptr;
    auto* c=Person::Create(crgame::vectorOf(point),prof,1,nullptr,false,false);
    if(!live::alive(c))return nullptr;
    c->SetGameDataOwner(owner);c->SetModelWorld(owner->GetModelWorld());
    c->mbInvincible=false;c->mHunger=100;c->mHungerDelta=0;c->SetIsOnView(true);
    c->SetHealthPoints(high(10.f,c->GetMaxHitPoints()));
    return c;
}
inline V returnPoint(Expedition& visit){
    V at=visit.shipAt;auto h=crgame::sample(at);if(!h.valid())return {};
    return at.unit()*high(at.len(),high(h.sea,h.floor)+6.f);
}
inline int evacuation(State& s){
    int amount=150+35*s.journey.members();if(s.journey.help(Role::Medic))amount/=2;
    return low(amount,s.accounts.personal);
}
struct Field {
    crgame::CameraSwitch lens;
    crgame::Ocean context;
    ITerrainPtr terrain;
    int people=0,refresh=0;
    bool ownsCamera=false,priorWater=false,activated=false,activeControls=false;
    void pause(){
        if(ownsCamera){lens.show(nullptr);ownsCamera=false;}
        if(activeControls){continuity::keyboard.clear();activeControls=false;}
    }
    void dry(){
        if(terrain && !priorWater && terrain->GetAllowUnderwaterObjects())terrain->SetAllowUnderwaterObjects(false);
        terrain=nullptr;
    }
    bool wet(){
        if(!Simulator::cPlanetModel::Get() || !PlanetModel.mpTerrain)return false;
        if(!terrain || terrain.get()!=PlanetModel.mpTerrain.get()){
            dry();terrain=PlanetModel.mpTerrain;priorWater=terrain->GetAllowUnderwaterObjects();
        }
        if(!terrain->GetAllowUnderwaterObjects())terrain->SetAllowUnderwaterObjects(true);
        return terrain->GetAllowUnderwaterObjects();
    }
    void removeVehicle(Expedition& v){dismiss<nations::Car>(v.transport,v.sourceVessel);}
    void clearCrew(Expedition& v){
        for(auto& id:v.members)dismiss<Person>(id,v.sourceVessel);
        for(auto& item:v.membersId)item=None;
        people=0;
    }
    void remove(State& s,bool returning){
        auto& v=s.journey.visit;
        pause();dry();context.leave();
        if(v.sourceVessel!=None && Simulator::cGameNounManager::Get()){
            clearCrew(v);removeVehicle(v);
            dismiss<Person>(v.body,v.sourceVessel);dismiss<Ornament>(v.ghost,v.sourceVessel);
            if(auto* ship=avatar())if(ship->mID==v.sourceVessel){
                ship->mbDesiredVisible=v.visible!=0;
                if(returning && surface(s) && v.world==s.planet){
                    auto back=returnPoint(v);
                    if(back.pos()){
                        ship->mDestination=ship->mNextPosition=crgame::vectorOf(back);
                        ship->mNextVelocity={0,0,0};ship->SetPosition(crgame::vectorOf(back));
                    }
                }
            }
        }
        v.sourceVessel=None;
        activated=false;
    }
    void board(State& s,Book& b,Nav& n,bool defeat=false){
        auto& v=s.journey.visit;if(!v.landed())return;
        if(defeat && !v.recovered && v.ground()){
            v.cost=evacuation(s);
            if(v.cost && !s.post(b,s.player,None,v.cost,Bill::Recovery,v.id))v.cost=0;
            v.recovered=1;s.journey.suit=high(40,s.journey.suit-20);
            b.record(Cause::Loss,s.player,v.world,-v.cost,Scope::Local,v.id);
            n.say(L"Эвакуация. Капитан на корабле",L"Evacuated. Captain aboard");
        }else n.say(L"Отряд вернулся на корабль",L"Expedition returned to ship");
        remove(s,true);
        b.record(Cause::Return,s.player,v.world,v.health,Scope::Private,v.id);
        int cost=v.cost;v=Expedition{};v.cost=cost;
        for(auto& person:s.journey.team)if(person.onDuty)cap(person.fatigue,-15);
    }
    bool vehicle(State& s,Book& b,Mount kind,Nav& n,bool restore=false){
        auto& v=s.journey.visit;auto* ship=avatar();
        if(!v.ground() || !surface(s) || !ship || v.sourceVessel!=ship->mID || v.world!=s.planet)return false;
        if(kind==Mount::None){
            V point=level(v.pos,false);
            if(!point.pos() && s.journey.wears(Gear::Diving))point=level(v.pos,true,.25f);
            if(!point.pos()){
                auto up=v.pos.unit();auto f=creature::tangent(up,v.heading);
                for(int i=0;i<16;++i){
                    point=level(v.pos+creature::turn(f,up,i*creature::Pi/8)*3.f,false);
                    if(point.pos())break;
                }
            }
            if(!point.pos()){n.say(L"Подойди к берегу для выхода",L"Approach the shore to exit");return false;}
            dismiss<nations::Car>(v.transport,v.sourceVessel);
            v.vehicle=Mount::None;v.pos=point;v.mount={};v.vehicleLife=100;
            if(auto* p=member<Person>(v.body,v.sourceVessel)){p->SetIsOnView(true);p->mbInvincible=false;}
            return true;
        }
        if(!restore && v.vehicle!=Mount::None)return false;
        bool sea=kind==Mount::Boat;
        V pos=level(v.pos,sea);
        for(int i=0;i<24 && !pos.pos();++i)pos=level(v.pos+creature::turn(v.heading,v.pos.unit(),i*creature::Pi/12.f)*4.2f,sea);
        if(!pos.pos()){n.say(L"Нужна подходящая поверхность",L"Wrong terrain for this vehicle");return false;}
        auto key=restore?v.mount:fieldModel(s,b,kind);
        if(!workshop::available(key)){n.say(L"Выбери проект техники в редакторе",L"Choose a vehicle design first");return false;}
        auto* raw=member<nations::Car>(v.transport,v.sourceVessel);
        if(!raw){
            raw=simulator_new<nations::Car>();if(!raw)return false;
            raw->SetGameDataOwner(ship);raw->SetModelWorld(ship->GetModelWorld());
            raw->Load(VehicleLocomotion(sea?1:0),VehiclePurpose(0),workshop::resource(key));
            raw->SetPosition(crgame::vectorOf(pos));
            raw->SetOrientation(PlanetModel.GetOrientation(crgame::vectorOf(pos),crgame::vectorOf(v.heading)));
            raw->SetIsOnView(true);
            if(raw->mID==None){GameNounManager.DestroyInstance(raw);return false;}
        }
        v.vehicle=kind;v.transport=raw->mID;v.pos=pos;v.mount=key;
        if(auto* p=member<Person>(v.body,v.sourceVessel)){p->SetIsOnView(false);p->mbInvincible=true;}
        clearCrew(v);return true;
    }
    void crew(State& s){
        auto& j=s.journey;auto& v=j.visit;auto* ship=avatar();
        if(!ship || !v.ground() || v.vehicle!=Mount::None || v.sourceVessel!=ship->mID)return;
        for(int i=0;i<3;i++){
            auto* p=j.team.get(v.membersId[i]);
            if(!p || !p->joined || !p->onDuty){
                dismiss<Person>(v.members[i],v.sourceVessel);v.membersId[i]=None;
            }
        }
        for(auto& c:j.team){
            if(!c.joined || !c.onDuty || c.fatigue>=90)continue;
            int k=-1;
            for(int i=0;i<3;i++)if(v.membersId[i]==c.id){k=i;break;}else if(k<0 && v.membersId[i]==None)k=i;
            if(k<0)break;
            auto* body=member<Person>(v.members[k],v.sourceVessel);
            V pos=v.pos+creature::turn(v.heading,v.pos.unit(),2.1f+.96f*k)*2.5f;
            V terrain=level(pos,false);
            if(!terrain.pos())terrain=level(pos,true,.4f);
            if(!terrain.pos())continue;
            if(!body){
                body=appear(c.asset,terrain,ship);if(!body)continue;
                v.members[k]=body->mID;v.membersId[k]=c.id;
            }
            if(body->mbDead || body->mHealthPoints<=0){
                c.fatigue=100;c.onDuty=0;dismiss<Person>(v.members[k],v.sourceVessel);v.membersId[k]=None;continue;
            }
            float d=dist(terrain,crgame::v(body->mPosition));
            if(d>15 || crgame::sample(pos).wet())body->SetPosition(crgame::vectorOf(terrain));
            else if(d>1.8f)body->WalkTo(Simulator::cCreatureBase::kStandardSpeed,crgame::vectorOf(terrain),crgame::vectorOf(v.heading),.6f,1.3f);
        }
    }
    bool spawn(State& s,Book& b,Nav& n){
        auto& v=s.journey.visit;auto* ship=avatar();
        if(!surface(s) || !ship || v.world!=s.planet || !v.pos.pos() || !v.landed() || v.ship!=s.navy.active)return false;
        if(!v.sourceVessel || v.sourceVessel==None)v.visible=ship->mbDesiredVisible;
        v.sourceVessel=ship->mID;
        if(v.ground()){
            auto* p=member<Person>(v.body,v.sourceVessel);
            if(!p){
                p=appear(v.captain,v.pos,ship);if(!p)return false;
                p->SetHealthPoints(high(1.f,p->GetMaxHitPoints()*v.health*.01f));v.body=p->mID;
            }
            if(v.vehicle!=Mount::None && !vehicle(s,b,v.vehicle,n,true))return false;
            crew(s);
        }else{
            if(!member<Ornament>(v.ghost,v.sourceVessel))v.ghost=marker(v.pos,v.heading,v.captain,1.f,ship,true);
            if(v.ghost==None)return false;
        }
        ship->mbDesiredVisible=false;ship->mDestination=ship->mPosition;ship->mNextVelocity={0,0,0};
        activated=true;return true;
    }
    bool land(State& s,Book& b,Nav& n,Trip type,V point={}){
        auto* w=s.here();auto* ship=avatar();auto* carrier=s.navy.flying();
        auto& j=s.journey;
        if(!w || !ship || !carrier || j.visit.landed() || !surface(s) || (s.navy.inside!=None) ||
           s.navy.loss.pending || !carrier->alive || s.navy.prize.playing || type==Trip::Orbit){n.failed();return false;}
        if(!point.pos()){
            point=foot(crgame::v(ship->mPosition));
            if(!point.pos() && (type==Trip::Projection || j.wears(Gear::Diving)))point=level(crgame::v(ship->mPosition),true,.25f);
        }
        auto h=crgame::sample(point);
        if(!h.valid() || (h.wet() && type==Trip::Boots && !j.wears(Gear::Diving))){
            n.say(L"Найди сушу или возьми скафандр",L"Find dry ground or equip a diving suit");return false;
        }
        auto* l=scan(s,b,*w);if(!l){n.fit();return false;}
        auto key=captainAsset(s);if(!workshop::available(key)){
            n.say(L"Нужен сохранённый облик капитана",L"Save a captain appearance first");return false;
        }
        auto& v=j.visit;v=Expedition{};
        v.id=s.next();v.world=w->id;v.pilot=s.player;v.ship=carrier->id;v.mode=type;
        v.start=v.pos=point;v.shipAt=crgame::v(ship->mPosition);
        v.heading=creature::tangent(point.unit(),crgame::v(ship->mOrientation.ToMatrix()*Math::Vector3(0,1,0)));
        v.captain=key;v.started=b.second;v.health=s.journey.suit;
        if(!spawn(s,b,n)){remove(s,true);v=Expedition{};n.say(L"Не удалось выйти. Корабль доступен",L"Landing unavailable. Ship retained");return false;}
        mapSites(s,b,*w,point);
        l->landed=1;l->visited++;
        auto* t=j.sites.cycle(None,1,[&](Curiosity& t){return t.world==w->id && t.ready;});
        if(t)v.activeSite=t->id;
        n.focus(Surface,1);
        n.say(L"WASD — движение   R — вернуться",L"WASD to move    R to return");return true;
    }
    void route(State& s,Book& b,Nav& n,Controls controls,int dt){
        auto& j=s.journey;auto& walk=j.visit;auto* w=s.here();
        if(!walk.landed() || !w || !surface(s) || walk.world!=w->id || !avatar())return;
        if(controls.alt){board(s,b,n);return;}
        if(n.area!=Surface || n.section!=history::Section::Main){
            pause();return;
        }
        activeControls=continuity::keyboard.pilot=true;
        float delta=limit(dt*.001f,0.f,.09f);
        bool autoGo=walk.flight!=0;
        V up=walk.pos.unit();V forward=creature::tangent(up,walk.heading);
        bool usingVehicle=walk.vehicle!=Mount::None;
        if(fabsf(controls.x)+fabsf(controls.y)+fabsf(controls.z)>0){autoGo=false;walk.flight=0;}
        auto* target=j.sites.get(walk.activeSite);
        if(autoGo && target && target->world==w->id){
            float d=dist(target->pos,walk.pos);
            if(d<3){walk.flight=0;controls.y=0;}
            else{
                forward=creature::tangent(up,target->pos-walk.pos);
                controls.y=1.f;controls.z=limit(target->pos.len()-walk.pos.len(),-1.f,1.f);
            }
        }
        walk.heading=creature::turn(forward,up,-controls.x*delta*(usingVehicle?1.9f:2.65f));
        float rate=usingVehicle?(j.talent(Talent::Piloting)?18.f:14.f):walk.mode==Trip::Projection?11.f:5.7f;
        if(controls.sprint)rate*=j.wears(Gear::Dash)?1.8f:1.32f;
        V next=walk.pos+walk.heading*(rate*controls.y*delta);
        auto h=crgame::sample(next);auto old=crgame::sample(walk.pos);
        if(!h.valid() || !old.valid())return;
        bool permitted=walk.vehicle==Mount::Boat?h.wet():walk.vehicle==Mount::Rover?!h.wet():
            !h.wet() || j.wears(Gear::Diving) || walk.mode==Trip::Projection;
        float depth=old.wet()?high(0.f,old.sea-walk.pos.len()):0;
        if(!usingVehicle && h.wet() && permitted){
            depth=limit(depth-controls.z*delta*6.f,0.f,high(0.f,h.depth()-.7f));
            if(depth>1.1f && !wet())depth=.85f;
        }else depth=0;
        if(!h.wet())dry();
        V out=next.unit()*(h.wet()?h.sea-depth:h.floor+.06f);
        if(fabsf(out.len()-walk.pos.len())>(usingVehicle?1.35f:1.8f) && !h.wet())permitted=false;
        if(!permitted){
            if(walk.flight){walk.flight=0;n.say(L"Нужен другой путь или транспорт",L"Try another path or a vehicle");}
            out=walk.pos;
        }
        auto* captain=member<Person>(walk.body,walk.sourceVessel);
        auto* car=member<nations::Car>(walk.transport,walk.sourceVessel);
        auto* projection=member<Ornament>(walk.ghost,walk.sourceVessel);
        if(walk.ground() && (!captain || captain->mbDead || captain->mHealthPoints<=0 || !walk.health)){
            board(s,b,n,true);return;
        }
        if(!walk.ground() && !projection){board(s,b,n);return;}
        if(usingVehicle && (!car || car->mbDead || car->mHealthPoints<=0)){
            if(!vehicle(s,b,Mount::None,n))board(s,b,n);return;
        }
        if(captain && !usingVehicle){
            crgame::Game env(context,lens);
            if(permitted && controls.y && !env.clear(walk.pos,out,.3f,captain->mID))out=walk.pos;
            int nativeHP=limit(int(captain->mHealthPoints*100/high(1.f,captain->GetMaxHitPoints())),0,100);
            if(nativeHP<walk.health)walk.health=nativeHP;
        }
        walk.pos=out;
        auto at=crgame::vectorOf(out);auto dir=crgame::vectorOf(walk.heading);
        auto facing=PlanetModel.GetOrientation(at,dir);
        if(projection){projection->SetPosition(at);projection->SetOrientation(facing);}
        if(captain){
            if(controls.fire && !h.wet() && !usingVehicle && !walk.jump){captain->DoJump(0);walk.jump=820;}
            walk.jump=remaining(walk.jump,dt);
            if(!walk.jump || usingVehicle || h.wet()){
                captain->SetPosition(at);captain->SetOrientation(facing);
                if(!h.wet() && !usingVehicle && controls.y && permitted && refresh<=0)
                    captain->WalkTo(Simulator::cCreatureBase::kStandardSpeed,crgame::vectorOf(out+walk.heading*(controls.y*2.7f)),dir,.2f,.45f);
                if(!controls.y || usingVehicle)captain->StopMovement();
            }else if(crgame::v(captain->mPosition).pos())walk.pos=crgame::v(captain->mPosition);
        }
        if(car){car->SetPosition(at);car->SetOrientation(facing);car->SetVelocity(dir*(rate*controls.y));}
        auto* ship=avatar();
        ship->mbDesiredVisible=false;ship->mDestination=ship->mNextPosition=crgame::vectorOf(walk.shipAt);
        ship->mNextVelocity=Math::Vector3(0,0,0);
        refresh-=dt;
        if(refresh<=0){
            refresh=200;crew(s);
            for(auto& site:j.sites)if(site.world==walk.world && dist(site.pos,walk.pos)<=reach(j)*2)site.seen=1;
        }
        creature::Actor focus{};focus.id=usingVehicle?walk.transport:walk.ground()?walk.body:walk.ghost;
        focus.pos=walk.pos;focus.radius=usingVehicle?2.1f:1.f;
        crgame::Game env(context,lens);
        auto view=creature::compose(focus,creature::turn(walk.heading,up,crgame::lens.orbit),crgame::lens.zoom,crgame::lens.pitch,nullptr,env);
        if(!lens.show(&view)){board(s,b,n);n.say(L"Камера недоступна",L"Camera unavailable");return;}
        ownsCamera=true;
    }
    void pulse(State& a,Book& b,Nav& n){
        auto& j=a.journey;auto& v=j.visit;
        if(!v.landed()){
            if(b.second%3==0)for(auto& c:j.team)if(c.fatigue>0)cap(c.fatigue,-2);
            return;
        }
        v.cooldown=remaining(v.cooldown,1000);
        if(!v.ground() || !surface(a))return;
        auto here=crgame::sample(v.pos);if(!here.valid())return;
        bool underwater=here.wet() && here.sea>v.pos.len()+1;
        cap(v.oxygen,underwater?j.wears(Gear::Diving)?-2:-7:8);
        if(!v.oxygen)cap(v.health,-6);
        if(a.here()->habitat==0 && !j.wears(Gear::Armor) && v.vehicle==Mount::None && b.second%5==0)cap(v.health,-2);
        if(j.help(Role::Medic) && !underwater && b.second%8==0 && v.health<70)heal(a,4);
        if(!v.health){board(a,b,n,true);return;}
        if(v.oxygen==20)n.say(L"Мало кислорода. E — всплыть",L"Low oxygen. E to surface");
    }
    void heal(State& s,int amount){
        auto& v=s.journey.visit;
        if(!v.ground())return;
        cap(v.health,amount);
        if(auto* p=member<Person>(v.body,v.sourceVessel))p->SetHealthPoints(high(1.f,p->GetMaxHitPoints()*v.health*.01f));
    }
};
}
