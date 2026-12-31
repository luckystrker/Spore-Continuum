// Spore Continuum, Galactic Adventures x86. Build with the matching Spore ModAPI SDK.
#define NOMINMAX
#include <windows.h>
#include <cwchar>
#include <Spore/BasicIncludes.h>
#include <Spore/App/Canvas.h>
#include <Spore/App/ICheatManager.h>
#include <Spore/App/IGameModeManager.h>
#include <Spore/App/IMessageManager.h>
#include <Spore/App/cViewer.h>
#include <Spore/Simulator/SubSystem/SimulatorSystem.h>
#include <Spore/Simulator/SubSystem/GameTimeManager.h>
#include <Spore/Simulator/SubSystem/GameViewManager.h>
#include <Spore/Simulator/SubSystem/cRelationshipManager.h>

#include <Spore/Simulator/cTribeInputStrategy.h>
#include <Spore/Simulator/cTribeFoodMat.h>
#include <Spore/Simulator/cTribeHut.h>
#include <Spore/UTFWin/Window.h>
#include <Spore/UTFWin/UILayout.h>
#include <Spore/App/Property.h>
#undef near
#undef far
#undef small
#include "Hud.h"
#include "../shared/Mission.h"
#include "Campaign.h"
#include "Pointer.h"
#include "Stock.h"
#ifdef CONTINUUM_OFFLINE
#include "Session.h"
namespace profile {
    inline continuum::Session session{};
    inline bool ready(){return false;}
    inline void mark(const char*){}
}
#else
#include "Profile.h"
#endif
#include <Spore/UTFWin/IButton.h>
#include <Spore/UTFWin/IText.h>
#include "../creature/Game.h"
#include "../shared/Control.h"
#include "../profile/Practice.h"
namespace continuity { bool install(); }
namespace crgame {
    bool install();
    void transfer(village::Village&,const village::Scene&,Simulator::cTribe*);
}

namespace live {
using namespace village;
using SimTribe=Simulator::cTribe;
using Citizen=Simulator::cCreatureCitizen;
using Animal=Simulator::cCreatureAnimal;

using Vec=Math::Vector3;


village::Point point(const Vec& v) {return {v.x,v.y,v.z};}
Vec vectorOf(village::Point v) {return {v.x,v.y,v.z};}

template<class T>
bool alive(T* p){return p && !p->mbIsDestroyed;}
bool able(Citizen* c,SimTribe* t) {
    return alive(c) && c->mpOwnerTribe.get()==t && !c->mbDead && c->mAge==1 &&
        c->mHealthPoints>0.f && c->mID!=Invalid;
}
bool eligible(Animal* wild) {
    if(!alive(wild) || wild->mbDead || wild->mHealthPoints<=0 || wild->mAge!=1 || wild->mID==Invalid)return false;
    using P=Simulator::CreaturePersonality;
    auto safe=[](P type){
        return type!=P::Pet && type!=P::EpicPredator && type!=P::WaterPredator && type!=P::Carcass &&
            type!=P::Scenario && type!=P::Rogue && type!=P::Stalker;
    };
    return safe(P(wild->mPersonality)) && (!wild->mHerd || (!wild->mHerd->mOwnedByAvatar && safe(wild->mHerd->mCreaturePersonality)));
}
bool settled(SimTribe* t) {
    return alive(t) && !t->mbDefeated && t->mpHut && !t->mpHut->mbIsDestroyed && t->mpFoodMat;
}
SimTribe* player() {
    if(!Simulator::IsTribeGame() || !Simulator::cGameNounManager::Get() || Simulator::cTribeInputStrategy::IsInEditor())return nullptr;
    auto* t=GameNounManager.GetPlayerTribe();
    return settled(t)?t:nullptr;
}
Citizen* citizen(SimTribe* t,Id id) {
    if(t)for(auto& it:t->mTribeMembers)if(able(it.get(),t) && it->mID==id)return it.get();
    return nullptr;
}
SimTribe* neighbour(SimTribe* t,Id id) {
    for(auto& it:Simulator::GetData<SimTribe>())if(it.get()!=t && settled(it.get()) && it->mPoliticalID==id)return it.get();
    return nullptr;
}
bool hasFood(Citizen* who) {
    for(auto& b:who->mBundleList)if(alive(b.get()) && b->mType>=0 && b->mType<=4 && b->mAmountInBundle>0)return true;
    return false;
}
bool conflict(SimTribe* t,SimTribe* other) {
    if(!Simulator::cRelationshipManager::Get())return true;
    if(!RelationshipManager.RelationshipExists(t->mPoliticalID,other->mPoliticalID))return false;
    return RelationshipManager.CalculateRelationship(t->mPoliticalID,other->mPoliticalID,true)<-50.f;
}
// A Scene is an ephemeral value copy. No engine object survives into the next frame.
Scene observe(SimTribe* me) {
    Scene w{};
    w.tribe=me->mPoliticalID!=Invalid?me->mPoliticalID:me->mID;
    w.food=me->GetTotalFood();
    if(Simulator::cGameViewManager::Get()){
        auto* hovered=GameViewManager.GetHoveredObject();
        if(alive(hovered))w.aim=hovered->mID;
    }
    w.home=point(me->mpFoodMat->mPosition);
    if(!valid(w.home))w.home=point(me->mPosition);
    for(auto& m:me->mTribeMembers) {
        auto* c=m.get();
        if(!alive(c) || c->mbDead)continue;
        ++w.population;
        if(!able(c,me) || w.count>=MaxPeople)continue;
        auto& dst=w.adults[w.count++];
        dst.id=c->mID;dst.pos=point(c->mPosition);dst.adult=true;
        dst.selected=c->mbIsSelected;
        dst.carryingFood=hasFood(c);
        dst.hungry=(c->mGeneralFlags&Simulator::kCreatureFlagIsHungry)!=0 || (c->mHunger>0.f && c->mHunger<18.f);
        // In the March 2017 Steam build, mMaxHealthPoints on a citizen was 1 at full health.
        const auto baseHp=c->GetBaseMaxHitPoints();
        dst.hurt=c->mHealthPoints<.42f*(baseHp>=20.f && baseHp<=2000.f?baseHp:100.f);
    }
    for(auto& obj:Simulator::GetData<SimTribe>()) {
        auto* other=obj.get();
        if(other==me || !settled(other) || other->mPoliticalID==Invalid || other->mPoliticalID==me->mPoliticalID)continue;
        if(w.partnerCount>=MaxNeighbours)break;
        w.neighbours[w.partnerCount++]={other->mPoliticalID,other->GetTotalFood(),conflict(me,other)};
    }
    // Sort by stable IDs so that an engine iteration order change doesn't silently select another partner.
    for(int i=1;i<w.partnerCount;++i){
        auto n=w.neighbours[i];int j=i;
        for(;j>0 && w.neighbours[j-1].id>n.id;--j)w.neighbours[j]=w.neighbours[j-1];
        w.neighbours[j]=n;
    }
    auto grove=[&w](village::Point pos) {
        if(!valid(pos))return;
        float d=village::distance(pos,w.home);
        if(d<17 || d>85)return;
        for(int i=0;i<w.forestCount;++i)if(village::distance(pos,w.forest[i])<6.f)return;
        if(w.forestCount>=16 && d>=village::distance(w.forest[15],w.home))return;
        int i=smaller(15,w.forestCount);
        for(;i>0 && d<village::distance(w.forest[i-1],w.home);--i)w.forest[i]=w.forest[i-1];
        w.forest[i]=pos;
        if(w.forestCount<16)++w.forestCount;
    };
    for(auto& v:me->mClosestForests)grove(point(v));
    for(auto type:{Simulator::kFruit,Simulator::kFruitGroup}){
        for(const auto& item:Simulator::GetData<Simulator::cGameData>(type)){
            auto* fruit=item.get();if(!alive(fruit) || fruit->mID==Invalid)continue;
            auto* obj=object_cast<Simulator::cSpatialObject>(fruit);
            if(!obj)continue;
            auto spot=point(obj->mPosition);
            if(!valid(spot) || village::distance(spot,w.home)>120.f || w.plantCount>=64)continue;
            w.plants[w.plantCount++]={fruit->mID,spot,0.f};
        }
    }
    // Some generated maps have no awake plant objects near the hut. Fallen branches
    // are collected on a short circuit around the village instead.
    if(!w.forestCount && valid(w.home)) {
        auto base=vectorOf(w.home),up=base.Normalized();
        auto x=up.Cross(fabsf(up.z)<.87f?Vec(0,0,1):Vec(0,1,0)).Normalized();
        auto y=up.Cross(x);
        for(auto dir:{x,y,x*(-1.f),y*(-1.f)})grove(point((base+dir*22.f).Normalized()*base.Length()));
    }
    for(auto& ptr:Simulator::GetData<Animal>()){
        auto* a=ptr.get();
        if(!eligible(a))continue;
        auto pos=point(a->mPosition);
        if(!valid(pos) || village::distance(w.home,pos)>135.f)continue;
        if(w.animalCount<64)w.animals[w.animalCount++]={a->mID,pos,a->mHealthPoints};
    }
    return w;
}

struct Commands:Orders {
    SimTribe* me;
    explicit Commands(SimTribe* player):me(player){}
    bool walk(Id id,village::Point pos) override{
        auto* c=citizen(me,id);
        if(!c || !valid(pos) || village::distance(point(c->mPosition),pos)>170.f)return false;
        Vec dir=vectorOf(pos)-c->mPosition;
        if(dir.Length()<1.5f)return true;
        c->WalkTo(Simulator::cCreatureBase::kStandardSpeed,vectorOf(pos),dir.Normalized(),1.5f,3.5f);
        return true;
    }
    bool home(Id id) override{
        auto* c=citizen(me,id);
        if(!c)return false;
        c->DoAction(Simulator::kCitizenActionReturnToTribe,nullptr);
        return true;
    }
    bool pursue(Id id,Id target,bool hunt) override{
        auto* c=citizen(me,id);
        if(!c || hasFood(c))return false;
        if(hunt){
            for(auto& a:Simulator::GetData<Animal>())if(eligible(a.get()) && a->mID==target){
                c->DoAction(Simulator::kCitizenActionHunt,a.get());return true;
            }
        }else{
            if(target==Invalid)return false;
            for(auto type:{Simulator::kFruit,Simulator::kFruitGroup}){
                for(auto& fruit:Simulator::GetData<Simulator::cGameData>(type))
                    if(alive(fruit.get()) && fruit->mID==target){
                        c->DoAction(Simulator::kCitizenActionGather,fruit.get());return true;
                    }
            }
        }
        return false;
    }
    // The signed food operation has a public symbol in SporeCoop but no SDK
    // declaration. Only use it on the pinned Steam build with matching neighbours.
    using Change=void(__thiscall*)(SimTribe*,int);
    static Change foodOperation(){
        if(GetAddress(Simulator::cTribe,GetToolByType)!=Address(0xC8F870) ||
           GetAddress(Simulator::cTribe,UpdateFoodVisuals)!=Address(0xC94CE0))return nullptr;
        return reinterpret_cast<Change>(Address(0xC8F7F0));
    }
    bool check(StockResult result,int delta){
        if(result==StockResult::CheckFailed){
            ModAPI::Log("Continuum: inventory could not be rolled back");
            profile::mark("stock-error");
        }
        if(result!=StockResult::Applied)return false;
        me->UpdateFoodVisuals(float(delta));
        return true;
    }
    bool changeFood(int delta) override{
        auto op=foodOperation();
        return op && settled(me) && check(adjust(me,delta,op),delta);
    }
    bool exchange(Id otherId,int df) override{
        auto* other=neighbour(me,otherId);
        auto op=foodOperation();
        if(!op || !settled(me) || !other || conflict(me,other) || !df)return false;
        auto* from=df<0?me:other;auto* to=df<0?other:me;
        return check(transfer(from,to,df<0?-df:df,op),df);
    }
    void goodwill(Id id) override {
        if(Simulator::cRelationshipManager::Get() && me->mPoliticalID!=Invalid)
            RelationshipManager.ApplyRelationship(id,me->mPoliticalID,Simulator::kRelationshipEventTribeGift,0.28f);
    }

};
struct Display {
    Village village{};
    Scene scene{};
    Hud hud{};
    wchar_t resident[60]{},other[60]{};
    Action queued=Action::None;
    Id quotedNeighbour=Invalid;
    int quotedFood=0;
    bool enabled=false,painted=false;
    Display(){
        wchar_t language[16]{};
        if(GetEnvironmentVariableW(L"CONTINUUM_LANG",language,16)==5 && !_wcsicmp(language,L"en-us"))
            village.ui.english=true;
    }
    void queue(Action a) {
        if(queued!=Action::None || !enabled)return;
        if(a==Action::Extended){continuity::toggle();return;}
        queued=a;
        if(a==Action::BuyFood || a==Action::SellFood) {
            auto n=village.ui.neighbour;
            quotedNeighbour=n<scene.partnerCount?scene.neighbours[n].id:Invalid;
            quotedFood=n<scene.partnerCount?scene.neighbours[n].food:0;
        }
    }
    void labels(SimTribe* t) {
        bool en=village.ui.english;
        wcscpy_s(resident,en?L"Villager":L"Житель");
        wcscpy_s(other,en?L"Neighbour":L"Соседи");
        if(auto* c=citizen(t,village.ui.choice)){
            // The SDK helper returning fixed_string by value crashes on Steam 3.1.0.29.
            const auto& name=c->mCreatureName;
            if(!name.empty())wcsncpy_s(resident,reinterpret_cast<const wchar_t*>(name.c_str()),_TRUNCATE);
        }
        if(scene.partnerCount && village.ui.neighbour<scene.partnerCount){
            if(auto* partner=neighbour(t,scene.neighbours[village.ui.neighbour].id)){
                if(!partner->mName.empty())wcsncpy_s(other,reinterpret_cast<const wchar_t*>(partner->mName.c_str()),_TRUNCATE);
            }
        }
    }
};
static Display display{};
static bool unlocked=false,installed=false;
static IWindowPtr badge;
static bool menuPainted=false;

#include "Native.h"
#include "../shared/SaveNotice.h"
static controls::Skin menuSkin;
static void removeBadge(){
    if(!badge)return;
    controls::detach(badge);menuSkin.close();
}
static void checkMenu(){
    if(!installed || !profile::ready())return;
    static bool logged=false;
    if(menuPainted && !logged){profile::mark("galaxy-drawn");logged=true;}
    auto* modes=App::IGameModeManager::Get();
    bool inMenu=(modes && modes->GetActiveModeID()==kGGEMode) || Simulator::GetGameModeID()==kGGEMode;
    if(!inMenu){removeBadge();return;}
    auto* mgr=UTFWin::IWindowManager::Get();
    auto* main=mgr?mgr->GetMainWindow():nullptr;
    if(badge && badge->GetParent()!=main)removeBadge();
    static bool badgeError=false;
    if(main && !badge && !badgeError && main->FindWindowByID(0x05B31710)){
        if(menuSkin.open() && menuSkin.add(badge,main,false,0xc0720203,true)){
            badge->SetFlag(UTFWin::kWinFlagAlwaysInFront,true);
            badge->AddWinProc(controls::paintedMenu,UTFWin::kEventFlagPaint);
            const float x=main->GetArea().GetWidth()-294.f;
            badge->SetArea(Math::Rectangle(x,16,x+262,48));
            controls::name(badge.get(),display.village.ui.english?L"Continuum    Private saves":L"Continuum    Отдельный профиль");
            badge->SetVisible(true);main->BringToFront(badge.get());
        }else{
            badgeError=true;menuSkin.close();profile::mark("badge-error");
        }
    }
    if(badge && practice::launch.label){
        static const wchar_t* last=nullptr;
        if(last!=practice::launch.label){
            last=practice::launch.label;controls::name(badge.get(),last);badge->Invalidate();
        }
    }
    if(unlocked || !crgame::unlockOn())return;
    static DWORD lastAttempt=0;static int retries=0;
    DWORD now=GetTickCount();
    if((lastAttempt && now-lastAttempt<1500) || retries>=4)return;
    lastAttempt=now;
    if(App::ICheatManager::Get() && CheatManager.GetCheat("levels")){
        ++retries;
        unlocked=CheatManager.ProcessLine("levels -unlock");
        if(badge)badge->Invalidate();
        profile::mark(unlocked?"stages-unlocked":"stages-pending");
    }
}
// Input stays within the game's UTFWin dispatch. Remember a short tap until the
// next movement step, even if the player already released the key by that time.
struct Steering {
    bool held[8]{},tap[4]{};
    void release(){ *this=Steering{}; }
    void stop(){ for(int i=0;i<4;++i){held[i+4]=false;tap[i]=false;} }
} steering;
static bool tribeKey(UTFWin::IWindow*,const UTFWin::Message& msg) {
    if(!display.enabled)return false;
    bool press=msg.IsType(UTFWin::kMsgKeyDown) || msg.IsType(UTFWin::kMsgKeyDown2);
    if(!press && !msg.IsType(UTFWin::kMsgKeyUp) && !msg.IsType(UTFWin::kMsgKeyUp2))return false;
    int depth=0;
    for(auto* sender=msg.source;sender && depth++<16;sender=sender->GetParent()){
        if(sender->Cast(UTFWin::ITextEdit::TYPE)){steering.release();return false;}
    }
    int key=msg.Key.vkey;
    if(press && (msg.Key.modifiers&7))return false;
    const int keys[]={VK_F6,VK_F7,VK_F8,VK_F9,'W','A','S','D'};
    const Action acts[]={Action::Fold,Action::PickWood,Action::Hunt,Action::Pilot};
    for(int i=0;i<8;++i)if(key==keys[i]){
        if(i>=4 && display.village.ui.pilot==Invalid)return false;
        if(press && !steering.held[i]){
            if(i<4)display.queue(acts[i]);
            else steering.tap[i-4]=true;
        }
        steering.held[i]=press;
        return true;
    }
    return false;
}
bool focused(){
    DWORD id=0;
    auto hwnd=GetForegroundWindow();
    return hwnd && GetWindowThreadProcessId(hwnd,&id)!=0 && id==GetCurrentProcessId();
}
void steer(Commands& game,Id id) {
    auto held=[](int n){return steering.held[n+4] || steering.tap[n];};
    const int dx=int(held(3))-int(held(1)),dy=int(held(0))-int(held(2));
    for(auto& tap:steering.tap)tap=false;
    if(!dx && !dy)return;
    auto* c=citizen(game.me,id);
    auto* viewer=App::GetViewer();
    if(!c || !viewer)return;
    // WASD changes the route, not the current gathering target.
    const Vec pos=c->mPosition;
    if(pos.Length()<1)return;
    const Vec up=pos.Normalized();
    Vec origin,dir;
    auto* win=WindowManager.GetMainWindow();
    if(!win)return;
    float w=win->GetArea().GetWidth(),h=win->GetArea().GetHeight();
    if(!viewer->GetCameraToPoint(w*0.50f,h*0.5f,origin,dir))return;
    Vec right=dir.Cross(up);
    if(right.Length()<.01f){
        if(!viewer->GetCameraToPoint(w*0.50f,h*0.35f,origin,dir))return;
        right=dir.Cross(up);
        if(right.Length()<.01f)return;
    }
    right=right.Normalized();
    Vec step=(right*float(dx)+up.Cross(right)*float(dy)).Normalized();
    auto dest=(pos+step*4.8f).Normalized()*pos.Length();
    c->WalkTo(Simulator::cCreatureBase::kStandardSpeed,dest,step,0.25f,0.9f);
    static bool walked=false;
    if(!walked){profile::mark("manual-step");walked=true;}
}

class TribeStrategy:public Simulator::cStrategy {
    controls::Card card;
    IWindowPtr pointer,waypoint;
    bool uiFailed=false;
    IWindowPtr inputRoot;
    IWinProcPtr inputListener;
    int clock=0,stable=0,moveDelay=0,dataTime=0,pointDelay=0;
    bool locked=false, wasInTribe=false, saveRead=false,reportedPanel=false;
    void hide(){
        steering.release();
        display.enabled=false;display.queued=Action::None;display.village.ui.pilot=Invalid;
        if(card.root)card.root->SetVisible(false);
        if(pointer)pointer->SetVisible(false);
        if(waypoint)waypoint->SetVisible(false);
        stable=clock=moveDelay=dataTime=pointDelay=0;
    }
    void detach(){
        hide();
        if(inputListener && inputRoot)inputRoot->RemoveWinProc(inputListener.get());
        inputListener=nullptr;inputRoot=nullptr;
        controls::detach(pointer);controls::detach(waypoint);
        card.close();
    }
    void locate(SimTribe* me){
        if(!pointer || !card.root || !display.enabled)return;
        if(waypoint)waypoint->SetVisible(false);
        auto* c=citizen(me,display.village.ui.choice);
        auto* main=card.root->GetParent();
        auto* view=App::GetViewer();
        if(!c || !main || !view || (display.village.ui.folded && display.village.ui.pilot==Invalid)){
            pointer->SetVisible(false);return;
        }
        Projection p{};
        p.width=main->GetArea().GetWidth();p.height=main->GetArea().GetHeight();
        Vec src,ray,tmp,right,downRay;
        if(!view->GetCameraToPoint(.5f*p.width,.5f*p.height,src,ray) ||
           !view->GetCameraToPoint(.75f*p.width,.5f*p.height,tmp,right) ||
           !view->GetCameraToPoint(.5f*p.width,.75f*p.height,tmp,downRay)){
            pointer->SetVisible(false);return;
        }
        p.origin=point(src);p.forward=point(ray);p.east=point(right);p.south=point(downRay);
        float x,y;
        Labels occupied;
        const auto& menu=card.root->GetArea();
        occupied.reset(p.width,p.height,{menu.left,menu.top,menu.right,menu.bottom});
        Labels::Box rect;
        auto& m=display.village;auto* actor=m.worker(m.ui.pilot);
        if(waypoint && actor && (actor->wood || m.ui.manualChop)){
            auto target=actor->wood?display.scene.home:m.ui.waypoint;
            if(p.screen(target,x,y) && occupied.place(x,y,100,rect)){
                waypoint->SetArea(Math::Rectangle(rect.left,rect.top,rect.right,rect.bottom));
                controls::name(waypoint.get(),actor->wood?(m.ui.english?L"Stockpile":L"Склад"):(m.ui.english?L"Grove":L"Роща"));
                waypoint->SetShadeColor(Math::Color(gold));
                waypoint->SetVisible(true);waypoint->Invalidate();
            }
        }
        auto pos=c->mPosition;
        if(!valid(point(pos)) || !p.screen(point(pos+pos.Normalized()*2.2f),x,y) || !occupied.place(x,y,180,rect)){
            pointer->SetVisible(false);return;
        }
        pointer->SetArea(Math::Rectangle(rect.left,rect.top,rect.right,rect.bottom));
        wchar_t label[56]{};
        sheets::Sheet::shortName(label,display.resident,172);
        controls::name(pointer.get(),label);
        pointer->SetShadeColor(Math::Color(actor?mint:gold));
        pointer->SetVisible(true);pointer->Invalidate();
    }
    void layout() {
        auto* manager=UTFWin::IWindowManager::Get();
        auto* main=manager?manager->GetMainWindow():nullptr;
        if(!main)return;
        if(uiFailed)return;
        if(card.root && card.root->GetParent()!=main){display.enabled=false;detach();}
        if(!card.root){
            if(!card.open(main) || !card.skin.add(waypoint,main,false,0xc0720204,true) ||
               !card.skin.add(pointer,main,false,0xc0720202,true)){
                uiFailed=true;detach();profile::mark("ui-error");return;
            }
            profile::mark("panel-ready");
            inputRoot=main;
            inputListener=main->AddWinProc(tribeKey,UTFWin::kEventFlagBasicInput | UTFWin::kEventFlagAdvanced,10);
            main->BringToFront(card.root.get());
        }
        auto& area=main->GetArea();
        int left=bigger(4,int(area.GetWidth())-card.width-62);
        int top=area.GetHeight()>675?18:8;
        display.enabled=true;
        card.render(left,top);
        if(card.failed){uiFailed=true;detach();profile::mark("ui-error");}
    }

public:
    const char* GetName()const override{return "Continuum.Tribe.v1";}
    void Initialize()override{
        ModAPI::Log("Continuum: village initialized");
    }
    void Dispose()override{installed=false;controls::notice.close();removeBadge();detach();}
    void OnModeExited(uint32_t from,uint32_t to)override{
        cStrategy::OnModeExited(from,to);
        if(from==kGameTribe || display.enabled)detach();
        if(to==kGGEMode){display=Display{};display.village.ui.english=crgame::english();locked=false;saveRead=false;wasInTribe=false;}
    }
    void OnModeEntered(uint32_t from,uint32_t to)override{
        cStrategy::OnModeEntered(from,to);
        if(to==kGGEMode)checkMenu();
        if(to==kGameTribe){display.painted=false;reportedPanel=false;uiFailed=false;}
    }
    bool Write(Simulator::ISerializerStream* stream)override{
        if(locked)return false;
        auto* record=stream?static_cast<Simulator::ISerializerWriteStream*>(stream)->GetRecord():nullptr;
        bool ok=record && record->GetStream() && storeCampaign(record->GetStream(),display.village.s);
        if(!ok)controls::notice.report(true);
        profile::mark(ok?"saved":"save-error");
        ModAPI::Log("Continuum: village write %d",int(ok));
        return ok;
    }
    bool Read(Simulator::ISerializerStream* stream)override{
        hide();
        locked=true;saveRead=false;
        auto* record=stream?static_cast<Simulator::ISerializerReadStream*>(stream)->GetRecord():nullptr;
        State temp{};
        if(!record || !record->GetStream() || !loadCampaign(record->GetStream(),temp)){
            ModAPI::Log("Continuum: rejected saved state");
            profile::mark("load-error");
            controls::notice.report(false);
            return false;
        }
        profile::mark("loaded");
        display=Display{};display.village.ui.english=crgame::english();
        display.village.s=temp;
        locked=false;saveRead=true;
        ModAPI::Log("Continuum: village loaded");
        return true;
    }
    bool WriteToXML(Simulator::XmlSerializer*)override{return true;}
    void Update(int elapsed,int gameTime)override{
        if(locked || !profile::ready())return;
        if(!crgame::tribeOn() || !Simulator::IsTribeGame()){
            if(wasInTribe){hide();wasInTribe=false;}
            checkMenu();
            return;
        }
        auto* me=player();
        if(!me){if(display.enabled)hide();return;}
        elapsed=clamp(elapsed,0,500);gameTime=clamp(gameTime,0,500);
        auto* tm=Simulator::cGameTimeManager::Get();
        const bool paused=!tm || tm->IsPaused() || gameTime<=0;
        if(paused){
            if(card.root)card.root->SetVisible(false);
            if(pointer)pointer->SetVisible(false);
            if(waypoint)waypoint->SetVisible(false);
            steering.release();
            display.enabled=false;display.queued=Action::None;
            return;
        }
        if(!wasInTribe){
            wasInTribe=true;
            display.village.ui.folded=true;
            profile::mark("tribe-start");
            ModAPI::Log("Continuum: tribe detected. Restored = %d",int(saveRead));
        }
        if(stable<1300){stable+=elapsed;return;}
        bool active=focused();
        if(continuity::more){
            steering.release();display.enabled=false;
            if(card.root)card.root->SetVisible(false);
            if(pointer)pointer->SetVisible(false);
            if(waypoint)waypoint->SetVisible(false);
        }
        if(!active || continuity::more)steering.release();
        else if(display.village.ui.pilot==Invalid)steering.stop();
        clock+=elapsed;dataTime+=gameTime;
        auto& m=display.village;
        if(active && m.ui.pilot!=Invalid){
            moveDelay-=elapsed;
            if(moveDelay<=0){
                Commands game(me);
                steer(game,m.ui.pilot);moveDelay=115;
            }
        }
        pointDelay-=elapsed;
        if(pointDelay<=0){locate(me);pointDelay=45;}
        if(display.queued==Action::None && (display.enabled || continuity::more) && clock<230)return;
        clock=0;
        auto fresh=observe(me);
        if(!valid(fresh.home) || fresh.tribe==Invalid || fresh.population<=0){hide();return;}
        Commands game(me);
        if(display.painted && !reportedPanel){reportedPanel=true;profile::mark("panel-drawn");}

        auto previousWood=m.s.delivered,previousMeals=m.s.meals;
        int previousFeasts=m.s.feasts;
        int previousTrades=m.s.trades;auto previousWorks=m.s.works;
        m.step(fresh,game,dataTime);dataTime=0;
        crgame::transfer(m,fresh,me);
        auto a=display.queued;
        display.queued=Action::None;
        if(active && (a==Action::BuyFood || a==Action::SellFood)){
            auto i=m.ui.neighbour;
            if(i>=fresh.partnerCount || display.quotedNeighbour!=fresh.neighbours[i].id ||
               (a==Action::SellFood && (display.quotedFood<12)!=(fresh.neighbours[i].food<12)) ||
               (a==Action::BuyFood && (display.quotedFood>22)!=(fresh.neighbours[i].food>22))) {
                m.ui.toast.show(Note::NoTrade);a=Action::None;
            }
        }
        if(active && a!=Action::None){
            m.command(a,fresh,game);
            if(a==Action::Pilot && m.ui.pilot!=Invalid)profile::mark("manual");
            if(a==Action::Fold)profile::mark(m.ui.folded?"folded":"unfolded");
            if(a==Action::PickWood && (m.ui.toast.note==Note::Working || m.ui.manualChop))profile::mark("logging-order");
            if(a==Action::Hunt && m.ui.toast.note==Note::Working)profile::mark("hunt-order");
            if(a==Action::Gather && m.ui.toast.note==Note::Working)profile::mark("gather-order");
        }
        if(!previousWood && m.s.delivered>0)profile::mark("wood-at-home");
        if(!previousMeals && m.s.meals>0)profile::mark("food-increase");
        if(previousFeasts<m.s.feasts)profile::mark("feast-done");
        if(previousTrades<m.s.trades)profile::mark("trade-done");
        if(previousWorks!=m.s.works)profile::mark("village-upgrade");
        fresh.food=me->GetTotalFood();
        display.scene=fresh;
        display.labels(me);
        if(!continuity::more)layout();
    }
};

void install(){
    if(!profile::ready())return;
    display.village.ui.english=crgame::english();
    static int tries=0;
    if(installed)return;
    if(!Simulator::cSimulatorSystem::Get()){
        if(App::IMessageManager::Get() && ++tries<12){App::ScheduleTask([](){install();},0.5f);return;}
        profile::mark("no-simulator");return;
    }
    cStrategyPtr strategy=new TribeStrategy();
    installed=SimulatorSystem.AddStrategy(strategy.get(),0xc0727601) && crgame::install() && continuity::install();
    profile::mark(installed?"strategy-ready":"strategy-error");
    if(installed && App::IMessageManager::Get()){
        // Galaxy entry is an app mode and may receive no simulator ticks.
        practice::report();
        App::AddUpdateFunction([](){
            checkMenu();
            auto& dialog=controls::notice;
            if(installed && (dialog.pending || dialog.showing)){
                auto* windows=UTFWin::IWindowManager::Get();
                if(!dialog.step(windows?windows->GetMainWindow():nullptr,crgame::english()))
                    profile::mark("save-notice-unavailable");
            }
            if(profile::session.practice){
                auto* modes=App::IGameModeManager::Get();
                bool galaxy=modes && modes->GetActiveModeID()==kGGEMode;
                practice::launch.frame(galaxy,galaxy && badge && menuPainted);
            }
        });
        checkMenu();
    }
}
}
#include "../shared/Native.h"
#include "../creature/Bridge.h"
#include "../campaign/Run.h"
