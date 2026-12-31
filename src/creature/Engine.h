#pragma once
#include "Legacy.h"
#include "Fauna.h"

namespace creature {
// Entry for new game, normal reload, respawn, evolution and editor return.
inline void reset(World& w){
    const bool en=w.ui.english;
    w.s=State{};w.ui=Session{};w.ui.english=en;
}
inline bool bind(World& w,const Frame& f,Host& host){
    auto& a=f.hero;
    if(f.game==None || !a.live() || !a.species.ok() || a.scale<=.001f || a.scale>1000.f || !finite(a.scale))
        return false;
    if(w.s.game!=None && w.s.game!=f.game){releaseAll(w,host,true);reset(w);}
    auto& s=w.s;
    bool initial=s.game==None;
    bool born=s.hero!=a.id;
    bool changed=a.species!=s.form;
    if(!initial && (born || changed))releaseAll(w,host,true);
    if(initial){
        s.game=f.game;s.anchor=f.home.pos()?f.home:a.pos;s.lastSafe={};
        s.origin=resolveSpecies(s,a.species);
    }else if(changed){
        auto old=s.origin;
        Id branch=newLine(s,a.species,old,int(s.next)+1);
        if(branch==None)return false;
        s.origin=branch;
        // Transfer social memory once on evolution. Never conflate relations
        // between two unrelated species or create a reverse relation by accident.
        int count=s.linksUsed;
        for(int i=0;i<count && s.linksUsed<Relationships;++i){
            auto link=s.links[i];
            if(link.subject!=old && link.observer!=old)continue;
            if(link.subject==old)link.subject=branch;
            if(link.observer==old)link.observer=branch;
            s.links[s.linksUsed++]=link;
        }
        s.log(Event::Branch,branch,old);
    }
    if(initial || changed || born){
        s.hero=a.id;s.form=a.species;s.childMs=0;s.maturity=int(a.age>0);
        if(!initial){
            s.inherited=s.next;
            for(int i=0;i<s.children;i++)if(s.young[i].id==a.id)s.inherited=s.young[i].trait;
            w.ui.marked=None;
        }
        s.baseScale=a.scale;s.growth=1;w.ui.priorHunger=-1;
        s.stamina=100;s.hand={};
    }else if(s.growth!=1 && !w.ui.safeToMove && fabsf(a.scale-s.baseScale*s.growth)>.025f &&
             fabsf(a.scale-s.baseScale)<.025f)host.scale(a.id,s.baseScale*s.growth);
    if(f.home.pos() && (!s.homeCount || !s.homes[0].complete()))s.anchor=f.home;
    if(!s.adult() && a.age>0){s.maturity=1;w.ui.say(Hint::Adult);}
    return s.origin!=None;
}
inline void joinGuests(World& w,Frame& f){
    for(auto& c:w.s.friends){
        if(!c.guest || c.id==None || f.inPack(c.id))continue;
        auto* a=f.unit(c.id);
        if(a && a->live() && a->species==c.form && f.packCount<LivePack && w.s.aquatic())
            f.pack[f.packCount++]=c.id;
    }
}
inline void page(World& w,int step){
    auto& u=w.ui;
    int id=int(u.page==Page::Help?u.back:u.page);
    u.page=Page((id+int(Page::Help)+step)%int(Page::Help));
    u.history=false;u.fold=false;u.timer=0;
}
inline void command(World& w,const Frame& f,Host& host,Action action,Input input={}){
    auto& s=w.s;auto& u=w.ui;
    if(action==Action::None || !f.hero.live() || f.game!=s.game || f.hero.id!=s.hero)return;
    switch(action){
    case Action::Fold:u.fold=!u.fold;break;
    case Action::Language:u.english=!u.english;break;
    case Action::PrevPage:page(w,-1);break;
    case Action::NextPage:page(w,1);break;
    case Action::Help:
        if(u.page==Page::Help)u.page=u.back;
        else {u.back=u.page;u.page=Page::Help;}
        u.fold=false;u.timer=0;break;
    case Action::Look:u.page=Page::Field;u.history=false;u.fold=false;u.timer=0;break;
    case Action::Camera:s.camera=!s.camera;u.say(s.camera?Hint::Ready:Hint::Normal);break;
    case Action::Survey:survey(w,f,host);break;
    case Action::Swim:if(s.aquatic() || u.requested)requestLand(w,f,host);else startSwim(w,f,host);break;
    case Action::Fly:takeOff(w,f,host);break;
    case Action::Land:requestLand(w,f,host);break;
    case Action::Eat:eatSea(w,f,host);break;
    case Action::Share:share(w,f,host);break;
    case Action::Grow:case Action::Reduce:changeSize(w,f,host,action==Action::Grow);break;
    case Action::Mark:case Action::NextTarget:selectTarget(w,f,action==Action::NextTarget);break;
    case Action::Strike:attack(w,f,host);break;
    case Action::Dodge:dodge(w,f,host,input);break;
    case Action::Grab:case Action::Throw:grasp(w,f,host,action==Action::Throw);break;
    case Action::PrevBuddy:case Action::NextBuddy:
        if(f.packCount)u.buddy=(u.buddy+(action==Action::NextBuddy?1:-1)+f.packCount)%f.packCount;
        else u.say(Hint::NeedPack);break;
    case Action::Scout:order(w,f,host,Work::Scout);break;
    case Action::Guard:order(w,f,host,Work::Guard);break;
    case Action::Hunt:order(w,f,host,Work::Hunt);break;
    case Action::Recall:order(w,f,host,Work::Follow);break;
    case Action::Teach:teach(w,f);break;
    case Action::Pick:pick(w,f,host);break;
    case Action::Drop:drop(w,f,host);break;
    case Action::SwitchHome:switchHome(w,f,host);break;
    case Action::Route:
        if(s.homeCount)u.destination=s.homes[s.build].at;
        else u.destination=s.anchor;
        u.say(Hint::Scan,int(dist(f.hero.pos,u.destination)));break;
    case Action::ClearRoute:u.destination={};u.marked=None;u.say(Hint::Released);break;
    case Action::Place:case Action::MovePiece:place(w,f,host,action==Action::MovePiece);break;
    case Action::NextPiece:
        if(s.homeCount && s.homes[s.build].count){
            u.piece=(u.piece+1)%s.homes[s.build].count;u.say(Hint::Placed,u.piece+1);
        }else u.say(Hint::NeedItem);break;
    case Action::MakeHome:case Action::Colony:chooseHome(w,f,host,action==Action::Colony);break;
    case Action::Child:child(w,f,host);break;
    case Action::Inherit:s.next=Trait((int(s.next)+1)%3);u.timer=0;break;
    case Action::Tool:useTool(w,f,host);break;
    case Action::PrevHerd:case Action::NextHerd:{
        int direction=action==Action::NextHerd?1:-1;
        if(!u.history)cycleHerd(w,direction);
        else if(s.memoryCount)u.story=(u.story+s.memoryCount+direction)%s.memoryCount;
        break;
    }
    case Action::Stories:u.history=!u.history;u.story=0;u.timer=0;break;
    case Action::Visit:{
        auto* h=s.groupById(u.selectedHerd);
        if(h && !h->extinct){
            auto* a=representative(f,h->id);u.marked=a?a->id:None;
            u.destination=h->center;u.say(Hint::Scan,int(dist(f.hero.pos,h->center)));
        }else u.say(Hint::NoTarget);
        break;
    }
    case Action::ChooseTools:choosePath(w,Path::Tools);break;
    case Action::ChooseGroup:choosePath(w,Path::Group);break;
    case Action::Defer:choosePath(w,Path::Wait);break;
    case Action::Advance:advance(w,f,host);break;
    default:break;
    }
}
inline void tick(World& w,Frame& f,Host& host,int dt,Input input={},Action action=Action::None,bool full=true){
    if(dt<=0)return;
    dt=low(dt,MaxStep);
    if(!bind(w,f,host)){releaseAll(w,host,true);return;}
    auto& s=w.s;auto& u=w.ui;
    s.age+=uint32_t(dt);u.tick(dt);
    joinGuests(w,f);flagResidents(s,f);
    u.witnessCount=0;
    for(int k=0;k<f.packCount;k++){
        auto* a=f.unit(f.pack[k]);if(a && a->live() && dist(f.hero.pos,a->pos)<=16 &&
            host.clear(f.hero.pos,a->pos,.18f,f.hero.id,a->id))u.witnesses[u.witnessCount++]=a->id;
    }
    if(full){
        discover(w,f,host);packSync(w,f,host);
        if(u.marked!=None && (!f.unit(u.marked) || !f.unit(u.marked)->live()))u.marked=None;
        // Vanilla meals count, but an unchanged meter or damage never does.
        if(u.priorHunger>0 && f.hero.hunger-u.priorHunger>=4 && f.hero.hunger<=102 && !s.gatherWait && !s.aquatic()){
            s.meals=low(100000,s.meals+1);learned(w,Skill::Collect);
        }
        u.priorHunger=f.hero.hunger;
    }

    command(w,f,host,action,input);
    if(!u.dodgeMs)motion(w,f,host,input,dt);
    combat(w,f,host,dt);updateGrip(w,f,host,dt);
    reefStep(w,f,host,dt);wildlife(w,f,host,dt);
    homeStep(w,f,host,dt);packStep(w,f,host,dt);
    ecology(w,f,host,dt);
    u.seconds+=dt;
    if(full && u.seconds>=600){borders(w,f,host,u.seconds);u.seconds=0;}
    follow(w,f,host,dt);
}
}
