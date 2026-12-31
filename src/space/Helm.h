#pragma once
#include "Chart.h"

namespace galaxy {
enum Area:int {Deck,Council,Markets,Colonies,Surface,Adventures,Flight,Operations,Climate,Life,Conflict,Future};
enum CommonCommand:int {
    BackWorld=58000,ForwardWorld,CurrentWorld,PointHere,BackNation,ForwardNation,BackPilot,ForwardPilot,
    FindNext,SetCourse,DropCourse,HomeBase,Destination,NextFilter,BackFilter,Recenter,FlipGlobe,GoToWorld,
    GoalAtHome=58100
};
inline const wchar_t* areaTitle(Nav& n,int i){
    const wchar_t* ru[]={L"Капитан",L"Державы",L"Торговля",L"Колонии",L"Высадка",L"Приключения",
        L"Корабль",L"Флот",L"Планеты",L"Жизнь",L"Гроксы",L"Галактика"};
    const wchar_t* en[]={L"Captain",L"Empires",L"Commerce",L"Colonies",L"Landing",L"Adventures",
        L"Ship",L"Fleet",L"Planets",L"Life",L"Grox",L"Galaxy"};
    return n.en?en[i]:ru[i];
}
inline const wchar_t* systemName(Atlas& a,const World* w,Nav& n){return title(a.host(w),n);}
inline const wchar_t* filterName(int filter,Nav& n){
    const wchar_t* ru[]={L"Все",L"Свои",L"Свободные",L"Помощь",L"Рынки",L"Здесь"};
    const wchar_t* en[]={L"All",L"Ours",L"Free",L"Distress",L"Markets",L"Here"};
    return n.en?en[filter]:ru[filter];
}
inline bool track(Atlas& a,World* p,Nav& n){
    if(!p || !p->known || p->lost || !native(a.host(p))){n.say(L"Цель осталась в архиве",L"Destination archived");return false;}
    a.objective=p->id;
    n.say(L"Цель отмечена на карте галактики",L"Target marked on the galaxy map");
    return true;
}
struct Helm {
    Id world=None,neighbor=None,pilot=None,job=None,proof=None;
    Id planetSeen=None;
    int confirm=0,ttl=0,filter=0,region=0;
    bool pinned=false;
    void reset(){*this=Helm{};}
    Empire* peer(Atlas& a){return a.faction(neighbor);}
    World* target(Atlas& a){return a.worlds.get(world);}
    Officer* hire(Atlas& a){return a.crew.get(pilot);}
    Contract* order(Atlas& a){return a.jobs.get(job);}
    static bool offer(Atlas& a,Contract& j){
        return j.active() && a.known(j.id) && (j.result==Result::Open || j.runner==a.player);
    }
    void look(World* t){if(t && t->known){world=t->id;pinned=true;}}
    void sync(Atlas& a,int dt){
        ttl=remaining(ttl,dt);if(!ttl)confirm=0;
        if(!a.spaceReady)return;
        if(!target(a) || (!pinned && planetSeen!=a.planet))world=a.planet==None?a.home:a.planet;
        planetSeen=a.planet;
        if(!peer(a) || !peer(a)->known || peer(a)==a.state()){
            neighbor=ptrId(a.powers.cycle(neighbor,1,[&](Empire& p){return p.alive && p.known && a.state()!=&p;}));
        }
        if(!hire(a) || !hire(a)->alive)cyclePilot(a,1);
        auto* current=order(a);
        if(!current || !offer(a,*current)){
            if(a.me() && a.me()->job!=None)job=a.me()->job;
            else cycleJob(a,1);
        }
        if(a.objective!=None && (!a.worlds.get(a.objective) || a.worlds.get(a.objective)->lost))a.objective=None;
    }
    bool ask(int k,Id ref,Nav& n){
        if(confirm==k && proof==ref && ttl>0){confirm=0;ttl=0;return true;}
        confirm=k;proof=ref;ttl=4400;n.say(L"Повтори для подтверждения",L"Press the same action to confirm");
        return false;
    }
    void clear(int action){if(confirm!=action){confirm=0;ttl=0;}}
    bool matches(Atlas& a,const World& w){
        if(!w.known || w.lost)return false;
        switch(filter){
        case 1:return a.state() && w.owner==a.state()->id;
        case 2:return !w.protectedWorld() && w.owner==None && !w.wildlife && w.tech<2 && !a.host(&w)->protectedSite;
        case 3:return w.event.live();
        case 4:return w.store.on!=0;
        case 5:return w.star==a.system;
        default:return true;
        }
    }
    void cycleJob(Atlas& a,int dir){job=ptrId(a.jobs.cycle(job,dir,[&](Contract& j){return offer(a,j);}));}
    void cyclePilot(Atlas& a,int dir){
        pilot=ptrId(a.crew.cycle(pilot,dir,[&](Officer& c){return c.alive && c.id!=a.player && (c.hire || a.known(c.id));}));
    }
    void cycleWorld(Atlas& a,int dir,Nav& n){
        auto* p=a.worlds.cycle(world,dir,[&](World& w){return matches(a,w);});
        if(!p){n.say(L"Подходящих известных миров нет",L"No known worlds match");return;}
        look(p);
    }
    bool act(Atlas& a,Nav& n,int k){
        clear(k);
        switch(k){
        case BackWorld:case ForwardWorld:cycleWorld(a,k==BackWorld?-1:1,n);break;
        case CurrentWorld:
            if(a.here()){world=a.planet;pinned=false;filter=0;}
            else if(auto* w=a.worlds.cycle(None,1,[&](World& w){return w.star==a.system && w.known && !w.lost;}))look(w);
            else n.missing();
            break;
        case PointHere:case SetCourse:track(a,target(a),n);break;
        case DropCourse:a.objective=None;a.tracking=None;break;
        case HomeBase:look(a.worlds.get(a.home));break;
        case Destination:
            if(auto* w=a.worlds.get(a.objective))look(w);else n.missing();break;
        case NextFilter:case BackFilter:
            filter=wrap(filter,6,k==NextFilter?1:-1);cycleWorld(a,1,n);break;
        case BackNation:case ForwardNation:
            neighbor=ptrId(a.powers.cycle(neighbor,k==BackNation?-1:1,[&](Empire& p){return p.alive && p.known && a.state()!=&p;}));
            if(!peer(a))n.missing();break;
        case BackPilot:case ForwardPilot:cyclePilot(a,k==BackPilot?-1:1);break;
        case GoToWorld:n.focus(Deck,1);break;
        case GoalAtHome:look(a.worlds.get(a.home));track(a,target(a),n);break;
        default:return false;
        }
        return true;
    }
    void pick(Atlas& a,Nav& n,Sheet& q,bool command=false){
        auto* t=target(a);
        q.format(t && a.local(t)?positive:accent,L"%.14ls   ·   %.14ls   T%d",systemName(a,t,n),title(t,n),t?t->habitat:0);
        q.row({{BackWorld,L"<"},{ForwardWorld,L">"},{NextFilter,filterName(filter,n),filter!=0},
            {command?SetCourse:CurrentWorld,command?n.t(L"Метка",L"Mark"):n.t(L"Здесь",L"Here")}});
    }
    void nation(Atlas& a,Nav& n,Sheet& q){
        auto* p=peer(a);
        if(p)q.format(accent,n.t(L"%.20ls    Отношение %+d",L"%.20ls    Opinion %+d"),title(p,n),p->opinion);
        else q.text(n.t(L"Нужен контакт с другой державой",L"Make first contact with an empire"),muted);
        q.row({{BackNation,n.t(L"< Сосед",L"< Empire")},{ForwardNation,n.t(L"Сосед >",L"Empire >")}});
    }
    void funds(Atlas& a,Nav& n,Sheet& q){
        if(auto* p=a.sovereign())q.format(positive,n.t(L"Личные § %d    Казна § %d",L"Personal § %d    Treasury § %d"),a.accounts.personal,p->treasury);
        else q.format(positive,n.t(L"Личные средства   § %d",L"Personal funds    § %d"),a.accounts.personal);
    }
    void pin(Atlas& a,sheets::Native& root,sheets::Markers& pins,Nav& n){
        auto* w=a.worlds.get(a.objective);if(!w || !w->known || w->lost)return;
        auto* node=a.host(w);if(!node || !node->known)return;
        if(a.context==int(Context::Galaxy))pins.label(root,node->pos,title(node,n),positive);
        if(a.context==int(Context::SolarSystem) && node->id==a.system){
            for(auto& obj:Simulator::GetData<Simulator::cPlanet>()){
                auto* p=obj.get();if(!live::alive(p) || !p->mpPlanetRecord || p->mpPlanetRecord->mKey.internalValue!=w->key)continue;
                pins.label(root,crgame::v(p->mPosition),title(w,n),positive);break;
            }
        }
    }
};
}
