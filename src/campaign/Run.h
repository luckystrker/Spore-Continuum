#pragma once
#include "../shared/Control.h"
#include "../shared/Editors.h"
#include "../shared/Record.h"
#include "../cell/Game.h"
#include "../tribe/Extension.h"
#include "../civilization/Driver.h"
#include "../space/Driver.h"
#include "../story/Threads.h"

namespace continuity {
using namespace history;
constexpr Id SaveId=0xc0727610u;
inline bool cellOn(){static const bool flag=crgame::enabled(L"CONTINUUM_CELL");return flag;}
inline bool citiesOn(){static const bool flag=crgame::enabled(L"CONTINUUM_CIV");return flag;}
inline bool spaceOn(){static const bool flag=crgame::enabled(L"CONTINUUM_SPACE");return flag;}
inline bool storyOn(){static const bool flag=crgame::enabled(L"CONTINUUM_STORY");return flag;}
inline Stage now(){
    switch(Simulator::GetGameModeID()){
    case kGameCell:return Stage::Cell;
    case kGameCreature:return Stage::Creature;
    case kGameTribe:return Stage::Tribe;
    case kGameCiv:return Stage::City;
    case kGameSpace:return Stage::Space;
    default:return Stage::None;
    }
}
inline bool enabled(Stage what){
    switch(what){
    case Stage::Cell:return cellOn();
    case Stage::Creature:return crgame::creatureOn();
    case Stage::Tribe:return crgame::tribeOn();
    case Stage::City:return citiesOn();
    case Stage::Space:return spaceOn();
    default:return false;
    }
}
struct Campaign {
    Book book{};
    plankton::State cell{};
    district::State tribe{};
    nations::State cities{};
    galaxy::State galaxy{};
    narrative::Threads story{};
    bool valid()const{
        return book.valid() && cell.valid() && tribe.valid() && cities.valid() && galaxy.valid() && story.valid();
    }
    template<class Archive>bool transfer(Archive& io){
        return io.template upgrade<Book,SavedV1>(0x43424f4b,2,book,history::convert) &&
            io.section(0x4343454c,1,cell) && io.section(0x43545242,1,tribe) &&
            io.section(0x43434956,1,cities) && galaxy.transfer(io) && io.section(0x43504c54,1,story);
    }
    Passage prior(Stage mode)const{
        Passage out{};
        if(!crgame::enabled(L"CONTINUUM_LEGACY"))return out;
        if(mode==Stage::Creature && cellOn())return cell.exportTo(book.game);
        if(mode==Stage::Tribe && crgame::inheritOn()){
            const auto& from=crgame::earth.s.legacy;
            if(from.ready && from.game==book.game){
                out.who=book.game;out.body=from.form;out.sea=from.sea;out.force=from.members;
                out.ideas=from.knowledge;out.peace=from.cooperation;out.traits=from.lessons;
                out.choice=from.path==creature::Path::Group?Origin::Nurture:
                    from.path==creature::Path::Tools?Origin::Invention:Origin::Neutral;
            }
        }
        if(mode==Stage::City && crgame::tribeOn())return tribe.exportTo(book.game);
        if(mode==Stage::Space && citiesOn())return cities.exportTo(book.game);
        return out;
    }
};
class Suite;
inline Suite* installed=nullptr;
class Suite final:public Simulator::cStrategy {
    Campaign save{};
    Service service;
    sheets::Native board;
    sheets::Markers pins;
    district::Driver tribe;
    nations::Driver cities;
    galaxy::Driver space;
    workshop::Session editor;
    plankton::Workshop parts;
    plankton::Frame water{};
    Nav nav{};
    int stable=0,sceneDelay=0,drawDelay=0,ms=0;
    Stage current=Stage::None;
    bool started=false,locked=false,failed=false,observed=false,entered=false;
    uint32_t lastMessage=0;
    bool special()const{return current==Stage::Creature || current==Stage::Tribe;}
    void hide(){
        keyboard.clear();keyboard.visible=keyboard.canOpen=false;
        board.hide();pins.hide();
    }
    void detach(){
        hide();pins.close();board.close();service.release();
        tribe.leave();cities.leave();space.leave(save.galaxy);
        parts.cancel();nav=Nav{};nav.en=crgame::english();
        stable=sceneDelay=drawDelay=ms=0;
        current=Stage::None;started=false;failed=observed=entered=false;
    }
    void reset(){
        detach();editor.cancel();space.story.reset();
        // Keep large snapshots off the x86 game thread's stack.
        save.~Campaign();::new(static_cast<void*>(&save)) Campaign();
        locked=false;lastMessage=0;
    }
    void open(Stage mode,Id game){
        if(save.book.game!=None && game!=save.book.game)reset();
        current=mode;started=true;nav.en=crgame::english();
        more=false;requested=false;
        auto& b=save.book;
        Key body{};
        if(mode==Stage::Creature)body=crgame::phenotype(GameNounManager.GetAvatar());
        else if(mode==Stage::Cell)body=water.form;
        bool first=b.enter(game,mode,body,save.prior(mode));
        if(body.ok())b.sight(body,mode==Stage::Cell?Type::Cell:Type::Body);
        if(first && b.visits[int(mode)].direct)
            nav.say(L"Новая история. Доступны все пути",L"Direct start. All paths are open");
        galaxy::crossing.enter(save.galaxy,b,body);
        if(mode==Stage::Cell)b.grant(mode,[](const Passage&){return true;});
        if(mode==Stage::Tribe)tribe.enter(save.tribe,b);
        if(mode==Stage::City)cities.enter(save.cities,save.tribe,b,nav);
        if(mode==Stage::Space)space.enter(save.galaxy,save.cities,b,nav);
        nav.fold=true;
        profile::mark("chapter-start");
    }
    void arrival(){
        auto& s=crgame::earth.s;auto& b=save.book;
        if(crgame::blocked || s.game!=b.game || s.hero==None)return;
        b.grant(Stage::Creature,[&](const Passage& p){
            if(p.who==None)return true;
            s.insight=limit(s.insight+p.ideas,0,100);s.bonds=limit(s.bonds+p.peace/2,0,100);
            int organs=p.traits&15;
            s.meals=high(s.meals,bitCount(unsigned(organs)));
            if((p.traits>>4)&15)s.technique=1;
            s.inherited=(organs&plankton::Membrane)?creature::Trait::Endurance:
                p.force>p.peace?creature::Trait::Strength:creature::Trait::Empathy;
            s.next=s.inherited;
            if(p.sea){
                auto* hero=GameNounManager.GetAvatar();
                if(crgame::alive(hero)){
                    crgame::Ocean ocean;crgame::CameraSwitch lens;
                    crgame::Game game(ocean,lens);
                    V point=crgame::v(hero->mPosition);
                    auto wet=creature::shore(point,{1,0,0},game,true,140);
                    if(wet.pos()){
                        auto dry=creature::shore(wet,point-wet,game,false,18);
                        if(dry.pos() && creature::route(point,dry,false,game)){
                            auto target=crgame::vectorOf(dry);
                            hero->WalkTo(Simulator::cCreatureBase::kStandardSpeed,target,(target-hero->mPosition).Normalized(),1.f,3.8f);
                        }
                        crgame::earth.ui.destination=wet;
                    }
                }
            }
            crgame::earth.ui.say(creature::Hint::Legacy,0,5500);
            return true;
        });
        if(s.form.ok() && s.form!=b.family.lines[b.family.current].current)b.sight(s.form,Type::Body);
        for(int i=s.memoryCount-1;i>=0;--i){
            auto* ev=s.recent(i);if(!ev || ev->tick<=lastMessage)continue;
            if(ev->what==creature::Event::Camp || ev->what==creature::Event::Birth || ev->what==creature::Event::Settlement){
                auto kind=ev->what==creature::Event::Birth?Cause::Population:
                    ev->what==creature::Event::Settlement?Cause::Contact:Cause::FirstNest;
                b.record(kind,ev->first,ev->second,ev->amount,Scope::Local,ev->tick);
            }
        }
        lastMessage=s.age;
    }
    bool step(plankton::NativeHost& microscopic,int elapsed,int dt,bool refresh,int action){
        auto& b=save.book;
        Controls motion=keyboard.movement();
        if(current==Stage::Cell){
            save.cell.observe(b,water,dt);
            if(water.form.ok() && water.form!=b.family.lines[b.family.current].current)b.sight(water.form,Type::Cell);
            if(refresh)microscopic.grantParts(save.cell.body);
        }else if(current==Stage::Creature){if(refresh)arrival();}
        else if(current==Stage::Tribe){if(!tribe.frame(save.tribe,b,nav,dt,refresh))return false;}
        else if(current==Stage::City){if(!cities.frame(save.cities,b,nav,motion,dt,refresh))return false;}
        else if(current==Stage::Space){if(!space.frame(save.galaxy,save.story,b,nav,motion,dt,refresh,editor))return false;}
        if(action)dispatch(action,microscopic);
        b.advance(dt,[&](uint32_t second){
            if(current==Stage::Cell)save.cell.pulse(b,water,microscopic);
            if(current==Stage::Tribe)tribe.pulse(save.tribe,b,nav);
            if(current==Stage::City)cities.pulse(save.cities,b,nav);
            if(current==Stage::Space)space.pulse(save.galaxy,save.story,b,nav);
            if(storyOn())narrative::trace(save.story,b,second);
        },[&](uint32_t turn){
            if(current==Stage::Tribe)tribe.round(save.tribe,b,turn);
            if(current==Stage::City)cities.round(save.cities,b,turn);
            if(current==Stage::Space)space.round(save.galaxy,save.story,b,turn);
        });
        if(current==Stage::Space && !galaxy::syncOut(save.galaxy)){
            profile::mark("wallet-sync-deferred");
            return false;
        }
        return true;
    }
    void dispatch(int action,plankton::NativeHost& microscopic){
        auto& b=save.book;
        if(action==Overview)nav.fold=false;
        if(action>=InputBus::SpaceLock && action<=InputBus::SpaceWeapon){
            if(current!=Stage::Space || !space.fleet.pilot.direct || nav.area!=galaxy::Flight || nav.section!=Section::Main)return;
            int orders[]={galaxy::FLock,galaxy::FShield,galaxy::FWeapon};
            action=orders[action-InputBus::SpaceLock];
        }
        if(nav.common(action,b))return;
        if(workshop::pick(b,nav,editor,action))return;
        if(action==Home && special()){more=false;return;}
        if(action==Details && storyOn()){nav.focus(12);return;}
        if(action>=FirstBook){
            int id=action-FirstBook;
            if(current==Stage::Cell && in(id,0,4))nav.focus(0,id);
            if(current==Stage::Tribe && in(id,0,8))nav.focus(0,id);
            if(current==Stage::City && in(id,0,8))nav.focus(0,id);
            if(current==Stage::Space)space.section(save.galaxy,nav,id);
            return;
        }
        if(action<1 || action>=60000 || nav.section!=Section::Main)return;
        b.input(action);
        if(nav.area==12 && storyOn()){narrative::act(save.story,b,nav,action);return;}
        if(current==Stage::Cell){
            plankton::act(save.cell,b,nav,parts,microscopic,action);
            if(action==plankton::Commit)microscopic.grantParts(save.cell.body);
        }
        if(current==Stage::Tribe)tribe.act(save.tribe,b,nav,action);
        if(current==Stage::City)cities.act(save.cities,b,nav,action,editor);
        if(current==Stage::Space)space.act(save.galaxy,save.story,b,nav,action,editor);
    }
    void menu(Sheet& q){
        auto& n=nav;
        if(!q.heading(n.t(L"Разделы",L"Sections"),Return,Return,Help,Fold,n.fold))return;
        if(current==Stage::Cell){
            q.row({{FirstBook,n.t(L"Клетка",L"Cell")},{FirstBook+1,n.t(L"Организм",L"Body")}});
            q.row({{FirstBook+2,n.t(L"Поколение",L"Generation")},{FirstBook+3,n.t(L"Среда",L"Environment")}});
            q.row({{FirstBook+4,n.t(L"Мелководье",L"Shallows")}});
        }
        if(current==Stage::Tribe)tribe.index(q,n);
        if(current==Stage::City)cities.index(q,n);
        if(current==Stage::Space)space.index(q,n);
        if(special())q.row({{Home,n.t(L"Основное управление   F5",L"Main controls   F5")}});
        if(storyOn())q.row({{Details,n.t(L"Следы древних",L"Ancient clues")},{Origins,n.t(L"История вида",L"Ancestry")}});
        else q.row({{Origins,n.t(L"История вида",L"Ancestry")}});
        q.row({{Journal,n.t(L"Журнал",L"Journal")},{Library,n.t(L"Образы",L"Designs")},{Help,n.t(L"Помощь",L"Help")}});
        n.end(q);
    }
    mission::Status compact(){
        if(!nav.fold)return {};
        int k=int(current);bool en=nav.en;
        if(current==Stage::Cell)return mission::overview(k,Fold,en,save.cell.charge,save.cell.burstWait);
        if(current==Stage::Tribe)return mission::overview(k,Fold,en,save.tribe.adults+save.tribe.small);
        if(current==Stage::City){
            auto& c=save.cities;auto* mine=c.side(c.player);
            return mission::overview(k,Fold,en,mine?c.count(c.player):0,mine?mine->wealth:0);
        }
        if(current==Stage::Space){
            auto& s=save.galaxy;auto* currentShip=s.navy.flying();
            if(space.fleet.pilot.direct && currentShip)return space.fleet.brief(s,*currentShip,space.fleet.contact(s),en);
            return mission::overview(k,Fold,en,currentShip?currentShip->health:-1);
        }
        return mission::overview(k,Fold,en);
    }
    bool draw(UTFWin::IWindow* main){
        Sheet q(nav.en);
        if(nav.section==Section::Index)menu(q);
        else if(nav.section!=Section::Main)nav.extra(q,save.book,[&](Id id){return space.knows(save.galaxy,id);});
        else if(nav.area==12 && storyOn())narrative::panel(save.story,save.book,nav,q);
        else if(current==Stage::Cell)plankton::panel(q,nav,parts,save.cell,water);
        else if(current==Stage::Creature){nav.section=Section::Index;menu(q);}
        else if(current==Stage::Tribe)tribe.panel(save.tribe,save.book,nav,q);
        else if(current==Stage::City)cities.panel(save.cities,save.book,nav,q);
        else if(current==Stage::Space)space.panel(save.galaxy,save.story,save.book,nav,q);
        if(!board.open(main,nullptr) || !board.render(q,compact()))return false;
        pins.begin(board);
        if(nav.section==Section::Main && (!nav.fold || (current==Stage::Space && space.fleet.pilot.direct))){
            if(current==Stage::Tribe)tribe.pin(save.tribe,board,pins,nav);
            if(current==Stage::City)cities.pin(save.cities,board,pins,nav);
            if(current==Stage::Space)space.pin(save.galaxy,board,pins,nav);
        }
        return true;
    }
public:
    const char* GetName()const override{return "Continuum.Campaign.v1";}
    void Initialize()override{nav.en=crgame::english();}
    void Dispose()override{installed=nullptr;detach();editor.cancel();space.story.reset();}
    void OnModeEntered(uint32_t from,uint32_t to)override{
        cStrategy::OnModeEntered(from,to);
        if(to==kGGEMode){reset();return;}
        if(from==kGameSpace && to==kScenarioMode && spaceOn())space.scenario(save.galaxy,save.book,true);
        stable=0;
    }
    void OnModeExited(uint32_t from,uint32_t to)override{
        if(from==kScenarioMode && spaceOn())space.scenario(save.galaxy,save.book,false);
        if(from==kEditorMode && editor.on)editor.finish(save.book,save.cell);
        if(from==kGameCreature && to==kGameTribe && crgame::creatureOn())creature::prepareLegacy(crgame::earth.s);
        detach();cStrategy::OnModeExited(from,to);
        if(to==kGGEMode)reset();
    }
    bool WriteToXML(Simulator::XmlSerializer*)override{return true;}
    bool Write(Simulator::ISerializerStream* stream)override{
        if(locked)return false;
        auto* record=stream?static_cast<Simulator::ISerializerWriteStream*>(stream)->GetRecord():nullptr;
        bool synced=!save.galaxy.spaceReady || current!=Stage::Space || !galaxy::stable() || galaxy::syncOut(save.galaxy);
        bool ok=synced && record && record->GetStream() && galaxy::crossing.save(save.galaxy,save.book,[&](){return history::write(record->GetStream(),save);});
        if(!ok)live::controls::notice.report(true);
        profile::mark(ok?"campaign-saved":"campaign-save-error");return ok;
    }
    bool Read(Simulator::ISerializerStream* stream)override{
        detach();editor.cancel();locked=true;
        auto* record=stream?static_cast<Simulator::ISerializerReadStream*>(stream)->GetRecord():nullptr;
        bool ok=record && record->GetStream() && history::read(record->GetStream(),save);
        if(!ok)live::controls::notice.report(false);
        cities.read(ok);
        if(ok){locked=false;lastMessage=crgame::earth.s.age;}
        profile::mark(ok?"campaign-loaded":"campaign-load-error");return ok;
    }
    void appFrame(){
        if(!profile::ready() || locked)return;
        if(spaceOn())galaxy::crossing.frame();
        if(spaceOn() && save.book.mode==Stage::Space && save.galaxy.spaceReady)space.story.appFrame(save.galaxy,save.book,nav);
        if(editor.on || (stage(save.book.mode) && workshop::inEditor()))editor.frame(save.book,save.cell,nav);
    }
    void Update(int elapsed,int gameTime)override{
        if(!profile::ready() || locked)return;
        Stage mode=now();
        if(!enabled(mode) || workshop::inEditor()){if(started)detach();return;}
        auto* clock=Simulator::cGameTimeManager::Get();
        if(!clock || clock->IsPaused() || !live::focused() || gameTime<=0){hide();return;}
        Id game=crgame::campaign();if(game==None){hide();return;}
        if(started && mode!=current)detach();
        elapsed=limit(elapsed,1,500);
        if(stable<1250){stable+=elapsed;return;}
        auto* wm=UTFWin::IWindowManager::Get();auto* main=wm?wm->GetMainWindow():nullptr;
        if(!main){hide();return;}
        service.attach(main);
        if(requested){
            requested=false;
            if(special()){
                more=!more;nav.fold=false;nav.section=current==Stage::Creature?Section::Index:Section::Main;
                keyboard.clear();board.pending=0;
            }else {nav.fold=false;nav.section=nav.section==Section::Index?Section::Main:Section::Index;}
            drawDelay=0;
        }
        int action=board.take();if(!action)action=keyboard.queue;keyboard.queue=0;
        nav.tick(elapsed);sceneDelay-=elapsed;drawDelay-=elapsed;
        bool refresh=sceneDelay<=0 || action!=0 || !started;
        plankton::NativeHost microscopic{};
        if(mode==Stage::Cell){
            plankton::Frame seen{};
            if(!microscopic.observe(seen,refresh)){hide();return;}
            if(!refresh && save.book.sub+gameTime>=1000)microscopic.nearby(seen);
            else if(!refresh){seen.threats=water.threats;memcpy(seen.count,water.count,sizeof(seen.count));}
            water=seen;
        }
        if(!started)open(mode,game);
        if(refresh)sceneDelay=175;
        if(!step(microscopic,elapsed,gameTime,refresh,action)){hide();return;}
        if(!entered){entered=true;practice::launch.observed(Simulator::GetGameModeID());}
        keyboard.mode=mode;keyboard.canOpen=true;
        keyboard.ship(mode==Stage::Space && space.fleet.pilot.direct && nav.area==galaxy::Flight && nav.section==Section::Main);
        if(special() && !more){board.hide();pins.hide();keyboard.visible=false;return;}
        keyboard.visible=true;
        if(failed)return;
        if(action || drawDelay<=0 || !board.active){
            drawDelay=150;
            if(!draw(main)){failed=true;hide();more=false;profile::mark("campaign-ui-error");return;}
        }
        if(!observed && board.painted){observed=true;profile::mark("chapter-drawn");}
    }
};
inline bool install(){
    if(installed)return true;
    auto* program=new(std::nothrow) Suite();
    if(!program)return false;
    cStrategyPtr session=program;
    if(!SimulatorSystem.AddStrategy(session.get(),SaveId))return false;
    installed=program;
    if(App::IMessageManager::Get())App::AddUpdateFunction([](){if(installed)installed->appFrame();});
    profile::mark("campaign-ready");return true;
}
}
