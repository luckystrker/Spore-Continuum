#pragma once
#include "Flotilla.h"

namespace galaxy {
inline bool postAccess(State& s,Station& t){return t.alive && (t.owner==s.player || s.rules(t.owner) || s.ally(commandSide(s),t.owner));}
inline bool postOwned(State& s,Station& t){return t.alive && (t.owner==s.player || s.rules(t.owner));}
inline Key dockDesign(State& s,Book& b){
    auto key=availableDesign(b,Type::Station);if(!key.ok())key=availableDesign(b,Type::Building);
    return key.ok()?key:legacyModel(s,kBuildingCityHall);
}
inline const wchar_t* serviceAt(Nav& n,int i){
    const wchar_t* ru[]={L"Склад",L"Верфь",L"Лаборатория",L"Шлюз"};
    const wchar_t* en[]={L"Storage",L"Yard",L"Laboratory",L"Airlock"};
    return n.en?en[limit(i,0,3)]:ru[limit(i,0,3)];
}
inline V serviceOffset(const Station& t,int index){
    float angle=(t.layout%6)*.52359878f+index*creature::Pi*.5f;
    return {cosf(angle)*8.f,sinf(angle)*8.f,1.f+(index==2?1.f:0.f)};
}
inline void disconnect(State& s,Station& t){
    if(auto* co=s.exchange.companies.get(t.company))if(co->station==t.id)co->station=None;
    t.company=None;
    for(auto& ring:s.exchange.rings)if(ring.fleet==t.id)ring.fleet=None;
}
inline void postRound(State& s,Book& b){
    for(auto& t:s.navy.stations)if(t.alive && t.lastPaid+12<=b.turn){
        auto* sys=s.stars.get(t.system);
        if(!sys || !sys->known)continue;
        if(t.owner==s.player && t.company!=None && !s.exchange.companies.get(t.company))disconnect(s,t);
        auto* nation=s.faction(t.owner);
        if(nation && nation->id!=t.owner){t.owner=nation->id;disconnect(s,t);}
        if(nation && s.atWar(t.owner,sys->empire) && sys->empire!=None && sys->empire!=t.owner){
            int threat=0;
            for(auto& f:s.navy.fleets)if(f.active && f.at==sys->id && f.owner==sys->empire)threat+=f.living();
            if(threat>t.guard)cap(t.health,-8*(threat-t.guard));
            if(!t.health && s.faction(sys->empire)){
                disconnect(s,t);t.owner=sys->empire;t.health=38;t.guard=2;
                s.publish(b,Cause::Conquest,t.owner,t.anchor,1,s.next());
            }
        }
        t.lastPaid=b.turn;
    }
    // A foreign yard is a genuine asset of its builder with a treasury
    // cost. Do not silently create a player station on another empire's star.
    if(b.turn%12 || s.navy.stations.size>=40)return;
    for(auto& e:s.powers)if(e.alive && e.known && !s.rules(e.id) && e.automatic && e.treasury>10500){
        auto* w=s.worlds.get(e.capital);
        if(!w || w->owner!=e.id || !w->known || s.navy.post(w->star) || !workshop::available(e.craft))continue;
        auto* t=s.navy.stations.add(s.next());if(!t)return;
        if(!s.post(b,e.id,None,3100,Bill::Construction,t->id)){s.navy.stations.undo(t);return;}
        t->system=w->star;t->owner=e.id;t->anchor=w->id;t->design=e.craft;t->guard=3;t->yard=1;t->level=2;
        t->pos={92.f,30.f+float(b.roll(30)),19.f};t->layout=int(b.roll(6));t->lastPaid=b.turn;
        s.publish(b,Cause::Structure,e.id,w->id,t->level,t->id);return;
    }
}
struct DockScene {
    crgame::CameraSwitch lens;
    Id shown=None;
    int delay=0,goods=0;
    bool camera=false;
    void pause(){
        if(camera){lens.show(nullptr);camera=false;continuity::keyboard.clear();}
    }
    void remove(Station& t){
        dismiss<Ornament>(t.marker,t.constructor);dismiss<Ornament>(t.guest,t.constructor);
        for(auto& id:t.parts)dismiss<Ornament>(id,t.constructor);
        t.constructor=None;
    }
    void leave(State& s){
        pause();
        if(auto* t=s.navy.stations.get(shown))remove(*t);
        shown=None;delay=0;
    }
    void out(State& s,Nav& n){
        if(auto* t=s.navy.stations.get(s.navy.inside)){
            dismiss<Ornament>(t->guest,t->constructor);
            if(avatar() && t->system==s.system && s.context==1 && t->entry.pos()){
                auto back=flightPoint(s,t->entry);
                if(back.pos())flyTo(*avatar(),back,(t->pos-back).unit(),0);
            }
            t->visit=None;t->user={};
        }
        pause();s.navy.inside=None;s.navy.insidePlace=0;
        n.say(L"Капитан на корабле",L"Captain aboard");
    }
    bool project(State& s,Station& t,bool visitor){
        auto* obj=avatar();
        if(!obj || !stable() || !t.alive || s.context!=1 || s.system!=t.system || !t.pos.pos())return false;
        if(t.constructor!=None && t.constructor!=obj->mID)remove(t);
        t.constructor=obj->mID;shown=t.id;
        if(!member<Ornament>(t.marker,t.constructor))t.marker=marker(t.pos,{0,1,0},t.design,1.42f,obj,false);
        if(t.marker==None)return false;
        for(int i=0;i<4;i++){
            if(!visitor && t.level<3)break;
            if((i==1 && !t.yard) || (i==2 && !t.lab))continue;
            if(member<Ornament>(t.parts[i],t.constructor))continue;
            Key design=legacyModel(s,i==1?kBuildingIndustry:i==2?kBuildingEntertainment:kBuildingHouse);
            if(!design.ok())design=t.design;
            auto delta=serviceOffset(t,i);
            t.parts[i]=marker(t.pos+delta,delta,design,.5f,obj,false);
        }
        if(visitor && !member<Ornament>(t.guest,t.constructor)){
            t.guest=marker(t.pos+t.user,{0,1,0},captainAsset(s),.88f,obj,false);
            if(t.guest==None)return false;
        }
        return true;
    }
    void create(State& s,Book& b,Nav& n){
        if(!moveAllowed(s) || s.context!=1 || s.navy.post(s.system) || !s.where() || s.where()->protectedSite){n.failed();return;}
        auto* empire=s.faction(s.where()->empire);
        if(empire && !friendly(s,empire->id)){n.say(L"Нужно согласие владельца системы",L"An alliance with the owner is required");return;}
        auto* world=episodeWorld(s);if(!world){n.missing();return;}
        auto model=dockDesign(s,b);
        if(!workshop::available(model)){n.say(L"Сначала создай проект станции",L"Create a station design first");return;}
        if(s.accounts.personal<3700){n.funds();return;}
        auto* t=s.navy.stations.add(s.next());if(!t){n.fit();return;}
        t->owner=s.player;t->system=s.system;t->anchor=world->id;t->design=model;t->layout=0;
        t->pos=flightPoint(s,position(avatar())+V{24,15,4},14);
        if(!project(s,*t,false) || !s.post(b,s.player,None,3700,Bill::Construction,t->id)){
            remove(*t);s.navy.stations.undo(t);shown=None;n.failed();return;
        }
        s.publish(b,Cause::Structure,s.player,world->id,1,t->id);n.ok();
    }
    void renovate(State& s,Book& b,Station& t,Nav& n,bool rebuild){
        if(!postOwned(s,t) || s.system!=t.system || s.context!=1 || lockedShip(s)){n.failed();return;}
        auto key=rebuild?dockDesign(s,b):t.design;
        if(!workshop::available(key) || (!rebuild && t.level==5)){n.failed();return;}
        int cost=rebuild?350:1100*t.level;
        if(s.accounts.personal<cost){n.funds();return;}
        Key old=t.design;int previous=t.layout;
        if(rebuild){
            remove(t);t.design=key;t.layout=wrap(t.layout,6);
            if(!project(s,t,false)){remove(t);t.design=old;t.layout=previous;project(s,t,false);n.failed();return;}
        }
        if(!s.post(b,s.player,None,cost,Bill::Construction)){
            if(rebuild){remove(t);t.design=old;t.layout=previous;project(s,t,false);}
            n.funds();return;
        }
        if(!rebuild){++t.level;t.yard=t.level>=2;t.lab=t.level>=3;t.guard=low(t.guard+2,20);t.health=100;}
        b.record(Cause::Structure,s.player,t.id,t.level,Scope::Local);n.ok();
    }
    void capture(State& s,Book& b,Station& t,Nav& n){
        auto* v=s.navy.flying();auto* e=s.faction(t.owner);
        if(!v || !e || lockedShip(s) || !s.atWar(e->id,commandSide(s)) || t.system!=s.system || s.context!=1 ||
            !avatar() || dist(t.pos,position(avatar()))>70 || v->energy<28 || !v->level(Part::Ray)){
            n.say(L"Нужны война, близость и заряд",L"Need war, proximity and energy");return;
        }
        v->energy-=28;
        int strength=boardingStrength(s)+wingSize(s.navy)*2;
        cap(t.health,-high(6,7*strength-4*t.guard));
        if(t.health>0){
            cap(v->health,-high(1,t.guard*3-v->level(Part::Barrier)*3));
            if(!v->health)lost(s,b,*v);else n.say(L"Гарнизон держится",L"The garrison holds");
            return;
        }
        disconnect(s,t);t.owner=s.player;t.health=40;t.guard=1;
        s.publish(b,Cause::Conquest,s.player,t.anchor,t.level,s.next(),None,e->id);
        improve(s,*e,-14);s.xp(2,14);n.say(L"Службы станции под твоим контролем",L"Station services transferred");
    }
    void enter(State& s,Book& b,Station& t,Nav& n){
        if(lockedShip(s) || !avatar() || !postAccess(s,t) || s.system!=t.system || s.context!=1 ||
           dist(t.pos,position(avatar()))>64){n.say(L"Подлети к дружественной станции",L"Approach a friendly station");return;}
        t.entry=position(avatar());t.user=serviceOffset(t,3);
        if(!project(s,t,true)){t.user={};n.failed();return;}
        s.navy.inside=t.id;t.visit=s.next();++t.visits;
        n.focus(Operations,4);b.record(Cause::Expedition,s.player,t.id,t.visits,Scope::Private,t.visit);
    }
    void storage(State& s,Station& t,bool deposit,Nav& n){
        auto* v=s.navy.flying();
        if(!v || !postOwned(s,t) || s.navy.inside!=t.id || s.navy.insidePlace!=0){n.failed();return;}
        int space=deposit?high(0,t.level*90-t.stores.used()):v->room();
        auto& left=(deposit?v->hold:t.stores).goods[goods];
        auto& right=(deposit?t.stores:v->hold).goods[goods];
        if(!left.move(right,low(10,low(space,left.quantity))))n.fit();else n.ok();
    }
    void frame(State& s,Book& b,Nav& n,Controls motion,int dt){
        auto* t=s.navy.post(s.system);
        bool in=s.navy.inside!=None;
        if(in && (!t || !postAccess(s,*t) || !avatar() || !s.navy.flying() || t->id!=s.navy.inside || s.context!=1)){
            out(s,n);in=false;
        }
        if(!t || t->id!=shown || s.context!=1)leave(s);
        if(!t || !avatar() || s.context!=1)return;
        delay=remaining(delay,dt);
        if(!delay){delay=1400;if(!project(s,*t,in) && in){out(s,n);return;}}
        if(!in)return;
        if(n.section!=history::Section::Main || n.area!=Operations || n.page!=4){pause();return;}
        auto* actor=member<Ornament>(t->guest,t->constructor);
        if(!actor || motion.alt){out(s,n);return;}
        V shift{motion.x,motion.y,0};V offset=t->user;
        if(shift.len2()>.01f)offset=offset+shift.unit()*float(low(90,dt))*.008f;
        V flat{offset.x,offset.y,0};
        if(flat.len()>10.f)flat=flat.unit()*10.f;
        s.navy.insidePlace=-1;
        float best=3.1f;
        for(int i=0;i<4;++i){
            if((i==1 && !t->yard) || (i==2 && !t->lab))continue;
            V zone=serviceOffset(*t,i);float distance=dist(flat,V{zone.x,zone.y,0});
            if(distance<best){best=distance;s.navy.insidePlace=i;}
        }
        t->user=flat+V{0,0,2.1f};auto here=t->user+t->pos;
        actor->SetPosition(crgame::vectorOf(here));
        if(shift.len2()>.01f)actor->SetOrientation(actor->GetOrientationYawTowards(crgame::vectorOf(here+shift)));
        avatar()->mDestination=avatar()->mNextPosition=crgame::vectorOf(t->entry);
        avatar()->mNextVelocity={0,0,0};
        creature::View view{here+V{0,-6,9},here,{0,0,1},10.f};
        if(!lens.show(&view)){out(s,n);return;}
        camera=continuity::keyboard.pilot=true;
    }
    void pin(State& s,sheets::Native& root,sheets::Markers& pins,Nav& n){
        auto* t=s.navy.post(s.system);if(!t || s.context!=1 || shown!=t->id)return;
        pins.label(root,t->pos,postAccess(s,*t)?n.t(L"Станция",L"Station"):n.t(L"Чужая станция",L"Foreign station"),postAccess(s,*t)?positive:accent);
        if(s.navy.inside==t->id)for(int i=0;i<4;++i)if((i!=1 || t->yard) && (i!=2 || t->lab))
            pins.label(root,t->pos+serviceOffset(*t,i),serviceAt(n,i),i==s.navy.insidePlace?positive:clearText);
    }
};
}
