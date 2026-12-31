#pragma once
#include "Panel.h"
#include "../shared/Markers.h"
namespace crgame {
inline World earth;
inline bool blocked=false;
inline Heritage* inherited(){
    auto& h=earth.s.legacy;
    return inheritOn() && !blocked && h.ready && h.game==campaign()?&h:nullptr;
}
inline void transfer(village::Village& m,const village::Scene& f,Simulator::cTribe* me){
    auto* h=inherited();if(!me || !h || !f.count || f.tribe==None)return;
    Founders result{};
    if(claim(*h,campaign(),f.tribe,result)){
        m.s.wood=low(village::MaxWood,m.s.wood+result.wood);
        for(int i=0;i<f.count;++i){
            if(auto* p=m.worker(f.adults[i].id)){
                p->logging+=result.logging;p->gathering+=result.foraging;p->hunting+=result.hunting;
            }
        }
        if(result.cooperation)for(int i=0;i<f.partnerCount;++i)
            if(auto* p=m.partner(f.neighbours[i].id))p->deals=high(p->deals,1);
        profile::mark("heritage-claimed");
    }
    if(h->claimed!=f.tribe || !Simulator::cRelationshipManager::Get())return;
    for(int i=0;i<f.partnerCount;++i){
        auto id=f.neighbours[i].id;
        auto* tribe=live::neighbour(me,id);
        if(!tribe || id==None || me->mPoliticalID==None)continue;
        for(auto& c:tribe->mTribeMembers){
            if(!c || c->mbIsDestroyed || c->mbDead)continue;
            // A neighbour must match a real native species. An unrelated tribe
            // on a reused site never receives another lineage's friendship.
            Key k=c->mpSpeciesProfile?key(c->mpSpeciesProfile->mCreatureKey):key(c->mSpeciesKey);
            auto* old=matching(*h,h->game,id,k);
            if(!old)continue;
            if(old->trust>0){
                RelationshipManager.ApplyRelationship(id,me->mPoliticalID,Simulator::kRelationshipEventTribeGift,old->trust*.012f);
                if(auto* p=m.partner(id))p->deals=high(p->deals,old->trust>=35?2:1);
            }
            if(old->trust<0 || old->fear>30)RelationshipManager.ApplyRelationship(id,me->mPoliticalID,
                Simulator::kRelationshipEventTribeAttack,limit((old->fear-old->trust)*.005f,.08f,.75f));
            profile::mark("neighbour-linked");
            break;
        }
    }
}

struct Keys {
    bool key[14]{},tap[10]{};
    void clear(){*this=Keys{};}
    Input read(){
        auto down=[&](int i){return int(key[i+4] || tap[i]);};
        Input value{};
        value.forward=float(down(0)-down(1));
        value.right=float(down(7)-down(6));
        value.yaw=float(down(3)-down(2));
        value.rise=float(high(down(4),down(8))-high(down(5),down(9)));
        for(auto& x:tap)x=false;
        return value;
    }
};
inline Keys keys;
inline sheets::Native* controls=nullptr;
inline bool listen(UTFWin::IWindow*,const UTFWin::Message& msg){
    if(!controls || !controls->active || sheets::Native::visible!=controls)return false;
    bool down=msg.IsType(UTFWin::kMsgKeyDown) || msg.IsType(UTFWin::kMsgKeyDown2);
    bool up=msg.IsType(UTFWin::kMsgKeyUp) || msg.IsType(UTFWin::kMsgKeyUp2);
    if(!up && !down)return false;
    int depth=0;
    for(auto* source=msg.source;source && depth++<16;source=source->GetParent()){
        if(source->Cast(UTFWin::ITextEdit::TYPE)){keys.clear();return false;}
    }
    const int codes[]={VK_F6,VK_F7,VK_F8,VK_F9,'W','S','A','D','E','Q',VK_LEFT,VK_RIGHT,VK_SPACE,VK_DOWN};
    constexpr Action hot[]={Action::Fold,Action::Strike,Action::Dodge,Action::Grab};
    for(int i=0;i<int(_countof(codes));i++){
        if(msg.Key.vkey!=codes[i])continue;
        if(down && msg.Key.modifiers&7)return false;
        bool steer=earth.s.medium!=Medium::Land;
        // Track the direction of a land dodge without consuming GA's movement keys.
        if(!steer && i>=4){
            keys.key[i]=down;
            if(up)keys.tap[i-4]=false;
            return false;
        }
        if(down && !keys.key[i]){
            if(i<4){if(!controls->pending)controls->pending=int(hot[i]);}
            else keys.tap[i-4]=true;
        }
        keys.key[i]=down;return true;
    }
    return false;
}
inline void caption(wchar_t (&dst)[24],const char16_t* name,Id id,bool numbered){
    wchar_t safe[18]{};int n=0;
    if(name)for(;name[n] && n<16;n++){
        wchar_t c=wchar_t(name[n]);
        safe[n]=c<32 || c==L'<' || c==L'>'?L' ':c;
    }
    if(n && safe[n-1]>=0xd800 && safe[n-1]<=0xdbff)safe[n-1]=0;
    if(!safe[0])swprintf_s(dst,L"%ls %04X",earth.ui.english?L"Kind":L"Вид",id&0xffffu);
    else if(numbered)swprintf_s(dst,L"%.12ls %03X",safe,id&0xfffu);
    else wcscpy_s(dst,safe);
}
inline Names namesFor(Game& game,const Frame& f){
    Names out{};
    auto label=[&](wchar_t (&dst)[24],Id id,bool showId){
        auto* a=game.live.get(id);
        if(!a)return;
        auto* text=a->mCreatureName.c_str();
        if((!text || !*text) && a->mpSpeciesProfile)text=a->mpSpeciesProfile->mCreatureName.c_str();
        caption(dst,text,id,showId);
    };
    if(auto* a=target(earth,f,false,95))label(out.target,a->id,false);
    if(auto* c=current(earth,f))label(out.buddy,c->id,true);
    if(auto* g=earth.s.groupById(earth.ui.selectedHerd)){
        auto* a=representative(f,g->id);if(a)label(out.group,a->id,false);
    }
    return out;
}

class Strategy final:public Simulator::cStrategy {
    Ocean ocean;
    CameraSwitch follow;
    sheets::Native hud;
    sheets::Markers markers;
    Frame observation{};
    bool inWorld=false,uiFailed=false,reported=false;
    int wait=0,sceneMs=0,paintMs=0,markMs=0;
    void quiet(){
        keys.clear();hud.hide();markers.hide();controls=nullptr;
    }
    void suspend(bool land){
        quiet();
        Game game(ocean,follow);
        releaseAll(earth,game,land);
        ocean.leave();
        if(lens.on)follow.show(nullptr);
        markers.close();hud.close();
        wait=sceneMs=paintMs=markMs=0;inWorld=false;
    }
    void clearState(){
        reset(earth);earth.ui.english=english();
        blocked=false;uiFailed=reported=false;
    }
    void pins(){
        auto& f=observation;auto& u=earth.ui;auto& s=earth.s;
        markers.begin(hud);
        wchar_t buf[64]{};
        if(auto* a=f.unit(u.marked)){
            swprintf_s(buf,u.english?L"Target   %d m":L"Цель   %d м",int(dist(a->pos,f.hero.pos)));
            markers.label(hud,a->pos+a->pos.unit()*(a->radius*1.6f),buf);
        }
        V point=u.seaRoute.pos()?u.seaRoute:u.destination;
        if(point.pos()){
            swprintf_s(buf,u.english?L"Waypoint   %d m":L"Метка   %d м",int(dist(point,f.hero.pos)));
            markers.label(hud,point+point.unit()*2.f,buf,sheets::positive);
        }
        if(u.fold)return;
        if(u.page==Page::Home && s.homeCount){
            auto& h=s.homes[s.build];
            markers.label(hud,h.at+h.at.unit()*1.25f,u.english?L"Nest":L"Гнездо");
            for(int j=0;j<h.count;++j){
                auto& c=h.parts[j];
                if(dist(f.hero.pos,h.at)<16)markers.label(hud,h.at+c.offset,piece(c.part,u.english),
                    j==u.piece?sheets::accent:sheets::muted);
            }
        }
        if(auto* c=current(earth,f);c && u.page==Page::Pack){
            auto* a=f.unit(c->id);
            if(a)markers.label(hud,a->pos+a->pos.unit()*(1.9f*a->radius),orderName(c->command,u.english),sheets::positive);
        }
        if(s.aquatic())for(int j=0;j<s.reefCount;++j){
            auto& r=s.reefs[j];if(dist(r.at,f.hero.pos)>65)continue;
            swprintf_s(buf,u.english?L"Reef   %d":L"Риф   %d",r.kelp+r.shoal);
            markers.label(hud,r.at,buf,sheets::positive);
        }
        if(u.page==Page::Species)for(int j=0;j<s.villagesUsed;++j){
            auto& camp=s.villages[j];
            if(dist(f.hero.pos,camp.at)<145)markers.label(hud,camp.at+camp.at.unit()*3,u.english?L"Settlement":L"Поселение");
        }
    }
    bool presentPanel(Game& game){
        auto* manager=UTFWin::IWindowManager::Get();auto* main=manager?manager->GetMainWindow():nullptr;
        if(!main || uiFailed)return false;
        if(hud.root && hud.root->GetParent()!=main)markers.close();
        if(!hud.open(main,listen)){uiFailed=true;return false;}
        sheets::Sheet contents(earth.ui.english);
        panel(contents,earth,observation,namesFor(game,observation));
        controls=&hud;
        if(!hud.render(contents,creature::summary(earth))){uiFailed=true;return false;}
        return true;
    }
public:
    const char* GetName()const override{return "Continuum.Creature.v1";}
    void Initialize()override{clearState();}
    void Dispose()override{suspend(false);}
    void OnModeExited(uint32_t from,uint32_t to)override{
        if(from==kGameCreature || inWorld){
            if(!blocked && creatureOn())prepareLegacy(earth.s);
            suspend(to==kGameTribe);
        }
        cStrategy::OnModeExited(from,to);
        if(to==kGGEMode)clearState();
    }
    void OnModeEntered(uint32_t from,uint32_t to)override{
        cStrategy::OnModeEntered(from,to);
        if(to==kGameCreature){wait=0;uiFailed=false;reported=false;}
    }
    bool WriteToXML(Simulator::XmlSerializer*)override{return true;}
    bool Write(Simulator::ISerializerStream* stream)override{
        if(blocked)return false;
        auto* record=stream?static_cast<Simulator::ISerializerWriteStream*>(stream)->GetRecord():nullptr;
        if(inWorld && creatureOn())prepareLegacy(earth.s);
        bool success=record && record->GetStream() && storeCampaign(record->GetStream(),earth.s);
        if(!success)live::controls::notice.report(true);
        profile::mark(success?"creature-saved":"creature-save-error");
        return success;
    }
    bool Read(Simulator::ISerializerStream* stream)override{
        suspend(false);blocked=true;
        auto* record=stream?static_cast<Simulator::ISerializerReadStream*>(stream)->GetRecord():nullptr;
        if(!record || !record->GetStream() || !loadCampaign(record->GetStream(),earth.s)){
            live::controls::notice.report(false);
            profile::mark("creature-load-error");return false;
        }
        earth.ui=Session{};earth.ui.english=english();blocked=false;
        profile::mark("creature-loaded");return true;
    }
    void Update(int elapsed,int gameTime)override{
        if(blocked || !creatureOn() || !profile::ready())return;
        if(!validScene()){if(inWorld)suspend(false);return;}
        auto* tm=Simulator::cGameTimeManager::Get();
        if(!tm || tm->IsPaused() || gameTime<=0 || !live::focused()){
            quiet();return;
        }
        elapsed=limit(elapsed,1,MaxStep);gameTime=limit(gameTime,1,MaxStep);
        if(wait<850){wait+=elapsed;return;}
        Game game(ocean,follow);
        sceneMs-=elapsed;paintMs-=elapsed;markMs-=elapsed;
        int which=hud.take();
        bool full=!inWorld || sceneMs<=0 || which;
        if(!game.live.gather(observation,earth,full)){
            if(inWorld)suspend(false);
            return;
        }
        if(!inWorld){inWorld=true;earth.ui.fold=true;profile::mark("creature-start");}
        if(full)sceneMs=180;
        earth.ui.zoom=lens.zoom;earth.ui.pitch=lens.pitch;earth.ui.orbit=lens.orbit;
        Action use=which>0 && which<int(Action::Count)?Action(which):Action::None;
        if(use==Action::More){continuity::toggle();use=Action::None;}
        if(continuity::more)quiet();
        tick(earth,observation,game,gameTime,keys.read(),use,full);
        if(continuity::more)return;
        if(!hud.active || which || paintMs<=0){
            paintMs=135;
            if(!presentPanel(game)){
                quiet();
                if(uiFailed){profile::mark("creature-ui-error");suspend(false);}
                return;
            }
        }
        if(!reported && hud.painted){profile::mark("creature-panel");reported=true;}
        if(which || markMs<=0){pins();markMs=65;}
    }
};
inline bool install(){
    cStrategyPtr strategy=new Strategy();
    bool ok=SimulatorSystem.AddStrategy(strategy.get(),CampaignId);
    profile::mark(ok?"creature-ready":"creature-error");return ok;
}
}
