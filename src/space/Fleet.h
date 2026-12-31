#pragma once
#include "Docks.h"
namespace galaxy {
enum NavalCommand:int {
    FPrev=800,FNext,FSelect,FRecall,FRepair,FPolicy,FHullBack,FHullNext,FPartBack,FPartNext,FFit,FStrip,
    FBuy,FSell,FDesign,FApply,FPilot,FLock,FFree,FShield,FBoost,FRay,FRocket,FWeapon,FJob,FSend,
    FClaim,FBoat,FBase,FStore,FUnload,FLaunch,FReturn,FLocate,FFly,FOrder,FReject,FJoin,FAlly,
    FWingBefore,FWingAfter,FWingGo,FWingMode,FDismiss,FCommission,FArmyBefore,FArmyAfter,FTask,
    FDispatch,FWithdraw,FTrial,FManual,FKeep,FRecycle,FPortBuild,FPortEdit,FPortRename,FPortLevel,FPortVisit,
    FPortAttack,FPortLeave,FCounter,FGoods,FDeposit,FCollect,FLab,FDock,FCaptain,FFleet,FCargo,FPark,
    FRendezvous,FDropCargo,FDeliver,FLeaveStorage,FPortAim,FPlan,FProgram,FCrew,FBuyLab,FRadar
};
inline int boardingChance(Prize& p){return limit(54+(p.crew-p.enemies)*8+(20-p.health)/2,8,96);}
inline bool decidePrize(State& s,Book& b,Nav& n,bool take,Id& selected){
    auto& p=s.navy.prize;auto* v=s.navy.flying();
    if(!v || p.handled || p.playing || !p.offer || p.result!=Outcome::Won || p.at!=s.system || p.ship!=v->id){n.failed();return false;}
    if(take){
        auto* captured=s.navy.issue(s.next());if(!captured){n.fit();return false;}
        defaults(*captured,s,p.design,Hull::Fighter,p.health);
        captured->prize=1;captured->damaged=100-p.health;captured->shield=0;
        if(p.equipment)captured->hold.goods[Equipment].add(p.equipment,0,p.world,p.enemy);
        p.sourceShip=selected=captured->id;
    }else{
        int price=440+9*p.health;
        if(p.equipment>v->room() || !s.post(b,None,s.player,price,Bill::Salvage,p.id)){n.fit();return false;}
        if(p.equipment)v->hold.goods[Equipment].add(p.equipment,0,p.world,p.enemy);
    }
    p.handled=1;p.offer=0;p.result=Outcome::Resolved;
    b.record(Cause::Salvage,s.player,p.id,take?1:-1,Scope::Private,p.sourceShip);
    n.say(take?L"Приз добавлен в ангар":L"Обломки сданы",take?L"Prize in hangar":L"Wreck salvaged");return true;
}
inline void makeCarrier(State& s,Ship* v,Nav& n){
    if(!v || v->hull!=Hull::Carrier || !v->alive || v->owner!=s.player || lockedShip(s) ||
        (s.navy.aboard!=None && s.navy.aboard!=v->id)){n.failed();return;}
    s.navy.base=v->id;n.ok();
}
inline void homeward(State& s,Helm& h,Nav& n){
    auto* carrier=s.navy.ships.get(s.navy.aboard);
    if(!carrier || !carrier->alive)carrier=s.navy.carrier();
    Id dest=carrier?carrier->at:s.navy.returnPort;
    if(dest==None)dest=nearestPort(s,s.system);
    auto* w=s.worlds.cycle(None,1,[&](World& w){return w.star==dest && w.known && w.usable();});
    if(!w){n.missing();return;}
    h.look(w);track(s,w,n);n.say(carrier?L"Отмечено текущее место носителя":L"Отмечен запасной порт",
        carrier?L"Marked current carrier location":L"Marked fallback port");
}
struct Fleet {
    Hangar hangar;HelmView pilot;Flotilla local;DockScene dock;
    Id memberId=None,selectedFleet=None;
    Hull hull=Hull::Merchant;Part part=Part::Cargo;
    Formation formation=Formation::Follow;
    int order=0;
    VoyageType duty=VoyageType::Survey;
    bool asked=false;
    void leave(State& s){
        local.clear(s);dock.leave(s);pilot.clear();hangar.detach();asked=false;
    }
    void pause(){pilot.clear();dock.pause();}
    void cycleShip(State& s,int step){
        hangar.current=ptrId(s.navy.ships.cycle(hangar.current,step,[&](Ship& v){return v.alive && !v.sold && v.owner==s.player;}));
    }
    void cycleWing(State& s,int step){
        memberId=ptrId(s.navy.formation.cycle(memberId,step,[](Wing& v){return v.active!=0;}));
    }
    void cycleFleet(State& s,int step){
        selectedFleet=ptrId(s.navy.fleets.cycle(selectedFleet,step,[&](Armada& f){return f.active && s.rules(f.owner);}));
        s.navy.selectedArmada=selectedFleet;
    }
    Order plan()const{
        Order options[]={Order::Patrol,Order::Guard,Order::Escort,Order::Invasion};
        return options[limit(order,0,3)];
    }
    Ship* chosen(State& s){
        auto* v=s.navy.ships.get(hangar.current);
        if(!v || !v->alive || v->owner!=s.player){cycleShip(s,1);v=s.navy.ships.get(hangar.current);}
        return v;
    }
    Wing* escort(State& s){
        auto* w=s.navy.formation.get(memberId);
        if(!w || !w->active){cycleWing(s,1);w=s.navy.formation.get(memberId);}
        return w;
    }
    Armada* army(State& s){
        auto* f=s.navy.fleets.get(selectedFleet);
        if(!f || !f->active || !s.rules(f->owner)){cycleFleet(s,1);f=s.navy.fleets.get(selectedFleet);}
        return f;
    }
    void enter(State& s,Book& b,Nav& n){
        hangar.enter(s,b,n);cycleWing(s,1);selectedFleet=s.navy.selectedArmada;
        army(s);
        if(s.navy.inside!=None && !s.navy.loss.pending)n.focus(Operations,4);
    }
    void frame(State& s,Book& b,Helm& h,Nav& n,Controls controls,int dt,bool refresh){
        hangar.monitor(s,b,n);
        if(s.navy.loss.pending && s.journey.visit.landed()){
            // Landing owns removal of its actors on the very next tick.
            pilot.clear();return;
        }
        pilot.frame(s,b,n,controls,dt);
        if(!s.journey.visit.landed())dock.frame(s,b,n,controls,dt);
        local.update(s,b,n,pilot,dt);hangar.flush(s);
        if(s.navy.prize.offer && !s.navy.prize.handled && !asked){
            asked=true;
            if(n.area==Flight && n.section==history::Section::Main){
                pilot.release();n.focus(Operations,2);n.say(L"Судно готово сдаться",L"Ship offers surrender");
            }
        }
        if(!s.navy.prize.offer)asked=false;
    }
    void pulse(State& s,Book& b,Nav& n){
        pilot.pulse(s,b);hangar.flush(s);
        for(auto& c:s.navy.ships)if(c.alive && c.id!=s.navy.active){
            recharge(c,1000);cap(c.energy,3,c.maxEnergy());
            if(c.idle() || c.carrier!=None)cap(c.shield,2,c.shields());
            if(c.carrier!=None)if(auto* base=s.navy.ships.get(c.carrier))c.at=base->at;
        }
    }
    void round(State& s,Book& b){
        local.record(s,b);
        for(auto& c:s.navy.ships)pilotRound(s,b,c);
        if(b.turn%6==0 && s.navy.fleets.size<60)for(auto& e:s.powers)
            if(e.alive && e.known && e.automatic && e.treasury>5200 && commission(s,b,e,false))break;
        for(auto& f:s.navy.fleets)operations(s,b,f);
        postRound(s,b);
    }
    void act(State& s,Book& b,Helm& h,Nav& n,int k,workshop::Session& editor){
        auto& a=s.navy;auto* current=a.flying();auto* v=chosen(s);auto* t=a.post(s.system);
        auto* shipyard=a.carrier();auto* wing=escort(s);auto* f=army(s);auto* target=h.target(s);
        auto& prize=a.prize;
        if(k!=FPilot && k!=FBoost && k!=FRay && k!=FRocket && k!=FShield && k!=FLock && k!=FFree && k!=FWeapon)pilot.release();
        switch(k){
        case FPrev:case FNext:cycleShip(s,k==FPrev?-1:1);break;
        case FSelect:if(v)hangar.activate(s,*v,b,n);else n.missing();break;
        case FRepair:if(v)hangar.repair(s,b,*v,n);else n.missing();break;
        case FPolicy:if(v)hangar.insure(s,b,*v,n);else n.missing();break;
        case FHullBack:case FHullNext:hull=Hull(wrap(int(hull),5,k==FHullBack?-1:1));break;
        case FPartBack:case FPartNext:part=Part(wrap(int(part),Modules,k==FPartBack?-1:1));break;
        case FFit:case FStrip:if(v)equip(s,b,*v,part,k==FFit,n);else n.missing();break;
        case FBuy:buyShip(s,b,hull,n,hangar.current);break;
        case FSell:if(v)sell(s,b,*v,h,n,k);else n.missing();break;
        case FDesign:
            if(lockedShip(s) || !editor.call.ask(Type::Ship,v?v->design:shipDesign(s,b),None,kVehicleUFO))n.failed();
            break;
        case FApply:{
            auto choice=availableDesign(b,Type::Ship);
            if(!v || !choice.ok() || v->at!=s.system || !refit(s) || (current!=v && !v->idle())){n.failed();return;}
            auto prev=v->design;v->design=choice;
            if(v==current && !changeAppearance(s,*v)){v->design=prev;n.failed();return;}
            n.ok();break;
        }
        case FPilot:pilot.toggle(s,n);if(pilot.direct)n.fold=true;break;
        case FLock:pilot.acquire(s,n);break;
        case FFree:pilot.lock.clear();break;
        case FShield:pilot.shield(s,n);break;
        case FBoost:pilot.dodge(s,n);break;
        case FRay:case FRocket:pilot.shoot(s,b,n,k==FRay?Part::Ray:Part::Rocket);break;
        case FWeapon:if(current && current->level(Part::Ray) && current->level(Part::Rocket))pilot.weapon=pilot.weapon==Part::Ray?Part::Rocket:Part::Ray;break;
        case FJob:duty=duty==VoyageType::Survey?VoyageType::Roam:VoyageType::Survey;break;
        case FSend:sendPilot(s,b,v,h.hire(s),target,duty,n);break;
        case FRecall:if(v && recallPilot(s,b,*v))n.ok();else n.failed();break;
        case FClaim:case FBoat:hangar.rescue(s,b,v,k==FBoat,n);break;
        case FBase:makeCarrier(s,v,n);break;
        case FStore:
            if(!lockedShip(s) && v && shipyard && v!=current && shipyard->at==s.system && shipyard->assignment==None &&
               dockCarrier(s,*v,*shipyard))n.ok();else n.failed();break;
        case FUnload:
            if(!lockedShip(s) && v && shipyard && v->carrier==shipyard->id && v->at==s.system){
                v->carrier=None;v->duty=VoyageType::Free;n.ok();
            }else n.failed();break;
        case FLaunch:
            if(shipyard && v && current==shipyard && v->carrier==shipyard->id)
                hangar.activate(s,*v,b,n,false,true);else n.failed();break;
        case FReturn:{
            auto* destination=a.ships.get(a.aboard);
            if(!destination || !destination->alive || destination->at!=s.system){homeward(s,h,n);break;}
            if(!destination->idle()){n.say(L"Дождись завершения рейса",L"Wait for the carrier to return");break;}
            hangar.activate(s,*destination,b,n);break;
        }
        case FLocate:homeward(s,h,n);break;
        case FJoin:case FAlly:{
            if(k==FJoin && !v){n.missing();return;}
            auto* item=joinWing(s,b,k==FJoin?v:nullptr,k==FAlly?h.peer(s):nullptr,n);
            if(item)memberId=item->id;break;
        }
        case FWingBefore:case FWingAfter:cycleWing(s,k==FWingBefore?-1:1);break;
        case FWingMode:formation=Formation(wrap(int(formation),5));break;
        case FWingGo:if(wing)instruct(s,*wing,formation,v,n);else n.missing();break;
        case FDismiss:if(wing){disband(s,b,*wing);n.ok();}else n.missing();break;
        case FCommission:
            if(s.sovereign()){
                auto* assigned=commission(s,b,*s.sovereign(),true);
                if(assigned){selectedFleet=assigned->id;n.ok();}else n.say(L"Проверь казну, столицу и лимит",L"Check treasury, capital and limit");
            }else n.say(L"Нужны полномочия правителя",L"Requires ruler authority");
            break;
        case FArmyBefore:case FArmyAfter:cycleFleet(s,k==FArmyBefore?-1:1);break;
        case FTask:order=wrap(order,4);break;
        case FDispatch:{
            auto* run=v?s.exchange.routes.get(v->assignment):nullptr;
            if(f && target && dispatch(s,b,*f,plan(),*target,run,true))n.say(L"Приказ передан",L"Order sent");else n.failed();
            break;
        }
        case FWithdraw:if(f && s.rules(f->owner)){standDown(s,b,*f);n.ok();}else n.missing();break;
        case FTrial:
            if(validPrize(s) && !prize.playing && !s.journey.missions.get(s.journey.scenario)){
                boardResult(s,b,prize.id,prize.roll<boardingChance(prize)?Outcome::Won:Outcome::Lost);
                n.say(prize.result==Outcome::Won?L"Отряд взял корабль":L"Отряд отступил",prize.result==Outcome::Won?L"Ship secured":L"Crew forced back");
            }else n.failed();break;
        case FManual:if(validPrize(s))n.focus(Adventures,3);else n.failed();break;
        case FKeep:case FRecycle:decidePrize(s,b,n,k==FKeep,hangar.current);break;
        case FReject:
            if(validPrize(s) && !prize.playing && s.journey.scenario==None)boardResult(s,b,prize.id,Outcome::Retreated);
            else n.failed();break;
        case FPortBuild:dock.create(s,b,n);break;
        case FPortEdit:if(lockedShip(s) || !editor.call.ask(Type::Station,dockDesign(s,b),None,kBuildingHouse))n.failed();break;
        case FPortRename:case FPortLevel:if(t)dock.renovate(s,b,*t,n,k==FPortRename);else n.missing();break;
        case FPortAim:
            if(t && stable() && avatar() && s.context==1 && t->pos.pos()){
                auto p=flightPoint(s,t->pos+V{12,0,0});if(p.pos())avatar()->mDestination=crgame::vectorOf(p);
            }else n.failed();break;
        case FPortVisit:if(t)dock.enter(s,b,*t,n);else n.missing();break;
        case FPortAttack:if(t && h.ask(k,t->id,n))dock.capture(s,b,*t,n);break;
        case FPortLeave:if(t && a.inside==t->id)dock.out(s,n);n.focus(Operations,3);break;
        case FGoods:dock.goods=wrap(dock.goods,Goods);break;
        case FDeposit:case FCollect:if(t)dock.storage(s,*t,k==FDeposit,n);else n.missing();break;
        case FCounter:if(a.inside!=None && t && postAccess(s,*t))a.insidePlace=wrap(a.insidePlace,4);break;
        case FPark:
            if(t && a.inside==t->id && postAccess(s,*t) && t->yard && a.insidePlace==1 && current){
                int cost=repairCost(*current);if(!cost){n.ok();break;}
                if(!s.post(b,s.player,t->owner==s.player?None:t->owner,cost,Bill::Repair)){n.funds();break;}
                current->health=100;current->damaged=0;n.ok();
            }else n.failed();break;
        case FLab:n.focus(Life);break;
        case FOrder:n.focus(Flight,3);break;
        case FFleet:n.focus(Operations);break;
        case FFly:n.focus(Flight);break;
        case FCrew:n.focus(Surface,4);break;
        case FCargo:n.focus(Markets,1);break;
        case FCaptain:n.focus(Deck,7);break;
        case FDock:n.focus(Operations,a.inside==None?3:4);break;
        case FPlan:n.focus(Flight,1);break;
        }
        hangar.flush(s);
    }
    void vesselBar(State& s,Nav& n,Sheet& q,Ship* v){
        if(!v){q.text(n.t(L"Нет доступных кораблей",L"No ships available"),muted);return;}
        q.format(v->id==s.navy.active?positive:accent,L"%ls %04X    %ls",hullName(v->hull,n),v->id&65535u,
            v->id==s.navy.active?n.t(L"Активен",L"Active"):assignmentName(v->duty,n));
        q.row({{FPrev,n.t(L"< Судно",L"< Ship")},{FNext,n.t(L"Судно >",L"Ship >")}});
    }
    struct Contact {Id id=None;float distance=0;int hull=0;bool allowed=false,aligned=true;};
    Contact contact(State& s){
        Contact live{};
        if(s.navy.flying()){
            live.allowed=moveAllowed(s);
            if(auto* enemy=pilot.target(s))if(auto* p=avatar()){
                live.id=enemy->mID;live.distance=dist(position(p),position(enemy));
                live.hull=percent(enemy->mHealthPoints,enemy->mMaxHealthPoints);
                live.aligned=onTarget(Part::Ray,pilot.direct,pilot.heading,position(enemy)-position(p));
            }
        }
        return live;
    }
    mission::Status brief(State& s,Ship& v,const Contact& data,bool en){
        mission::Flight summary;
        summary.rocket=v.level(Part::Rocket) && (!v.level(Part::Ray) || pilot.weapon==Part::Rocket);
        summary.armed=v.level(Part::Ray) || v.level(Part::Rocket);
        summary.energy=v.energy;summary.shield=v.defending?v.shield:-1;
        summary.cooldown=summary.rocket?v.rocketWait:v.gunWait;
        if(data.id!=None){
            summary.target=data.hull;summary.aligned=data.aligned;
            summary.inRange=inWeaponRange(summary.rocket?Part::Rocket:Part::Ray,s.context,data.distance);
        }
        return summary.card(history::Fold,en);
    }
    void flightPanel(State& s,Book& b,Helm& h,Nav& n,Sheet& q){
        flightDetails(s,b,h,n,q,!n.page && !n.fold?contact(s):Contact{});
    }
    void flightDetails(State& s,Book& b,Helm& h,Nav& n,Sheet& q,const Contact& data){
        auto& a=s.navy;auto* v=chosen(s);auto* current=a.flying();auto* base=a.carrier();
        const wchar_t* ru[]={L"Полёт",L"Ангар",L"Оснащение",L"Поручение",L"Спасение",L"Мобильная база"};
        const wchar_t* en[]={L"Flight",L"Hangar",L"Equipment",L"Assignment",L"Rescue",L"Carrier"};
        if(!n.start(q,n.en?en[limit(n.page,0,5)]:ru[limit(n.page,0,5)],6))return;
        const wchar_t* hint=nullptr;
        switch(n.page){
        case 0:{
            if(!current){q.text(n.t(L"Выбери резерв в разделе спасения",L"Choose a reserve under Rescue"));break;}
            bool hostile=data.id!=None,allowed=data.allowed;
            q.format(current->health>35?positive:accent,n.t(L"Корпус %d   Щит %d   Заряд %d",L"Hull %d   Shield %d   Energy %d"),
                     current->health,current->shield,current->energy);
            if(hostile)q.format(accent,n.t(L"Цель %04X    %.0f м    Корпус %d",L"Target %04X    %.0f m    Hull %d"),
                data.id&65535u,data.distance,data.hull);
            else q.text(s.context==2?n.t(L"На карте доступны приказы флоту",L"Give orders on the galaxy map"):
                n.t(L"Захват только вражеских судов",L"Only hostile ships can be locked"),muted);
            q.row({{FPilot,pilot.direct?n.t(L"Выйти  R",L"Release  R"):n.t(L"За штурвал",L"Pilot"),pilot.direct,allowed || pilot.direct},
                   {FLock,hostile?n.t(L"Другая цель",L"Cycle target"):n.t(L"Цель",L"Lock"),false,allowed},
                   {FFree,n.t(L"Сброс",L"Clear"),false,hostile}});
            bool ray=allowed && hostile && data.aligned && inWeaponRange(Part::Ray,s.context,data.distance);
            bool rocket=allowed && hostile && inWeaponRange(Part::Rocket,s.context,data.distance);
            bool switchable=current->level(Part::Ray) && current->level(Part::Rocket);
            bool useMissiles=current->level(Part::Rocket) && (!current->level(Part::Ray) || pilot.weapon==Part::Rocket);
            q.row({{FRay,n.t(L"Луч",L"Beam"),false,ray && fireReady(*current,Part::Ray,s.context)},
                {FRocket,n.t(L"Ракета",L"Missile"),false,rocket && !pilot.projectile.ttl && fireReady(*current,Part::Rocket,s.context)},
                {FShield,n.t(L"Щит",L"Shield"),current->defending!=0,allowed && (current->defending || (current->shield>0 && current->energy>=6))},
                {FBoost,n.t(L"Рывок",L"Evade"),false,allowed && current->level(Part::Drive) && current->energy>=16 && !current->boostWait}});
            if(current->gunWait || current->rocketWait || current->boostWait){
                q.format(muted,n.t(L"Луч %.1f   Ракета %.1f   Рывок %.1f с",L"Beam %.1f   Missile %.1f   Evade %.1f s"),
                    current->gunWait*.001f,current->rocketWait*.001f,current->boostWait*.001f);
            }else if(!data.aligned && hostile)q.text(n.t(L"Для выстрела лучом повернись к цели",L"Face your target to fire the beam"),accent);
            else if(hostile && !ray && !rocket)q.text(n.t(L"Цель вне дальности оружия",L"Target out of weapon range"),accent);
            else q.text(n.t(L"Энергия   луч 4   ракета 17   рывок 16",L"Energy   beam 4   missile 17   evade 16"),muted);
            if(pilot.direct){
                const wchar_t* primary=useMissiles?n.t(L"Пробел   ·   Ракета",L"Space   ·   Missile"):
                    current->level(Part::Ray)?n.t(L"Пробел   ·   Луч",L"Space   ·   Beam"):n.t(L"Нет оружия",L"No weapon");
                if(switchable)q.row({{FWeapon,useMissiles?n.t(L"Пробел    Ракета      F9    Выбрать луч",L"Space    Missile      F9    Select beam"):
                    n.t(L"Пробел    Луч      F9    Выбрать ракету",L"Space    Beam      F9    Select missile")}});
                else q.text(primary,positive);
                q.row({{FPlan,n.t(L"Ангар",L"Hangar")},{FFleet,n.t(L"Флот",L"Fleet")}});
            }else q.row({{FPlan,n.t(L"Ангар",L"Hangar")},{FFleet,n.t(L"Флот",L"Fleet")}});
            hint=pilot.direct?n.t(L"Цель F7   Щит F8   Оружие F9",L"Target F7   Shield F8   Weapon F9"):
                n.t(L"Управляй кораблём в системе и у планеты",L"Pilot in a system or above a planet");
            break;
        }
        case 1:{
            vesselBar(s,n,q,v);bool can=refit(s);
            if(v)q.format(clearText,n.t(L"Корпус %d   Груз %d / %d   § %d",L"Hull %d   Cargo %d / %d   § %d"),
                v->health,v->hold.used(),v->capacity(),s.accounts.personal);
            q.row({{FSelect,n.t(L"Сесть",L"Switch"),false,v && v->idle() && v->at==s.system && can},
                   {FDesign,n.t(L"Редактор",L"Edit"),false,!lockedShip(s)},{FApply,n.t(L"Облик",L"Apply"),false,can && v}});
            q.format(accent,n.t(L"Купить    %ls    § %d",L"Buy    %ls    § %d"),hullName(hull,n),price(hull));
            q.row({{FHullBack,L"<"},{FBuy,n.t(L"Купить",L"Buy"),false,can},{FHullNext,L">"},{FSell,n.t(L"Продать",L"Sell"),false,v && can && availableHull(s,*v)}});
            if(v)q.format(muted,n.t(L"Продажа § %d    Ремонт § %d",L"Sale § %d    Repair § %d"),marketValue(*v),
                s.journey.help(Role::Engineer)?repairCost(*v)*3/4:repairCost(*v));
            q.row({{FRepair,n.t(L"Ремонт",L"Repair"),false,v && can && repairCost(*v)>0},{FOrder,n.t(L"Поручить",L"Delegate")},{FCargo,n.t(L"Груз",L"Cargo")}});
            if(!can)hint=n.t(L"Нужна стоянка у верфи",L"Dock at a shipyard first");break;
        }
        case 2:{
            vesselBar(s,n,q,v);if(!v)break;
            q.format(clearText,n.t(L"Занято %d / %d    На складе %d",L"Slots %d / %d    Stored %d"),v->load(),slots(v->hull),a.loose[int(part)]);
            q.format(accent,n.t(L"%ls    Ур. %d    Мест %d",L"%ls    Lv. %d    Slots %d"),partName(part,n),v->level(part),tierSpace(part));
            q.row({{FPartBack,n.t(L"< Модуль",L"< Module")},{FPartNext,n.t(L"Модуль >",L"Module >")}});
            q.format(positive,n.t(L"Установка § %d    Баланс § %d",L"Fit § %d    Balance § %d"),
                a.loose[int(part)]?0:tierCost(part),s.accounts.personal);
            bool can=refit(s) && v->at==s.system && (v->idle() || v==current);
            q.row({{FFit,n.t(L"Установить",L"Fit"),false,can && v->accepts(part)},{FStrip,n.t(L"Снять",L"Remove"),false,can && v->level(part)>0}});
            hint=!can?n.t(L"Нужны верфь и свободный корабль",L"Need an idle vessel and a yard"):
                !v->accepts(part)?n.t(L"Проверь место, класс и уровень",L"Check space, hull class and level"):
                n.t(L"Снятые модули остаются у тебя",L"Removed modules stay in storage");
            break;
        }
        case 3:{
            vesselBar(s,n,q,v);auto* p=h.hire(s);
            h.pick(s,n,q);
            if(p)q.format(muted,n.t(L"Рулевой %04X    %ls",L"Pilot %04X    %ls"),p->id&65535u,p->hire?n.t(L"На службе",L"Hired"):n.t(L"Нужно нанять",L"Hire first"));
            q.row({{BackPilot,L"<"},{FCaptain,n.t(L"Капитаны",L"Captains")},{ForwardPilot,L">"}});
            q.row({{FJob,assignmentName(duty,n)},{FSend,n.t(L"Послать",L"Assign"),false,v && v->idle() && p && p->hire},
                   {FRecall,n.t(L"Отзыв",L"Recall"),false,v && v->assignment!=None}});
            auto* dst=h.target(s);
            if(v && dst)q.format(muted,n.t(L"Услуги § %d   Срок от %d с",L"Fee § %d    At least %d s"),100+travelTime(s,v->at,dst->star)*8,travelTime(s,v->at,dst->star)*5);
            break;
        }
        case 4:{
            auto& claim=a.loss;vesselBar(s,n,q,v);
            if(claim.event!=None){
                q.format(accent,n.t(L"Потерян %04X    Груз %d",L"Lost %04X   Cargo %d"),claim.ship&65535u,claim.units);
                q.format(muted,n.t(L"Порт %.12ls    Выплата § %d",L"Port %.12ls    Payout § %d"),title(s.stars.get(claim.port),n),claim.amount);
            }
            if(claim.pending){
                q.row({{FClaim,n.t(L"В резерв",L"Take reserve"),false,v!=nullptr},{FBoat,n.t(L"Челнок § 0",L"Shuttle § 0")}});
                hint=n.t(L"Челнок можно вернуть без выручки",L"Loan shuttle has no resale value");
            }else if(v){
                q.format(clearText,n.t(L"Полис § %d   Покрытие § %d",L"Policy § %d   Cover § %d"),v->insured?v->premium:premium(*v),int(v->value*.65f));
                q.row({{FPolicy,v->insured?n.t(L"Застрахован",L"Insured"):n.t(L"Оформить полис",L"Buy insurance"),v->insured!=0,!v->insured && !v->loan && refit(s)}});
            }
            break;
        }
        case 5:{
            vesselBar(s,n,q,v);
            if(base){
                q.format(positive,n.t(L"Носитель %04X   %.16ls",L"Carrier %04X   %.16ls"),base->id&65535u,title(s.stars.get(base->at),n));
                q.format(muted,n.t(L"Ангар %d / %d    Лаборатория %d",L"Bay %d / %d   Lab %d"),a.occupied(base->id),base->level(Part::Hangar)*3,base->level(Part::Lab));
                bool stored=v && v->carrier==base->id;
                q.row({{stored?FUnload:FStore,stored?n.t(L"Выгрузить",L"Unload"):n.t(L"В ангар",L"Store"),false,v && v!=base},
                       {FLaunch,n.t(L"Вылет",L"Launch"),false,stored && base==current},
                       {FReturn,n.t(L"Назад",L"Return"),false,a.aboard!=None}});
                q.row({{FLocate,n.t(L"Найти",L"Track")},{FLab,n.t(L"Наука",L"Lab")},{FCrew,n.t(L"Команда",L"Crew")}});
            }else q.row({{FLocate,n.t(L"Запасной порт",L"Fallback port")}});
            q.row({{FBase,n.t(L"Назначить носитель",L"Select carrier"),false,v && v->hull==Hull::Carrier}});
            break;
        }
        }
        n.end(q,hint);
    }
    void panel(State& s,Book& b,Helm& h,Nav& n,Sheet& q){
        if(n.area==Flight){flightPanel(s,b,h,n,q);return;}
        const wchar_t* ru[]={L"Эскадра",L"Флоты",L"Захват",L"Станция",L"На станции",L"Союзники"};
        const wchar_t* en[]={L"Wing",L"Fleets",L"Prize",L"Station",L"On station",L"Allies"};
        if(!n.start(q,n.en?en[limit(n.page,0,5)]:ru[limit(n.page,0,5)],6))return;
        auto& a=s.navy;auto* v=chosen(s);auto* current=a.flying();auto* t=a.post(s.system);
        const wchar_t* hint=nullptr;
        switch(n.page){
        case 0:{
            auto* w=escort(s);
            q.format(accent,n.t(L"В строю %d / 5",L"In formation %d / 5"),wingSize(a));
            if(w){
                q.format(clearText,L"%04X    %ls    %d%%",w->id&65535u,formationName(w->formation,n),w->health);
                q.row({{FWingBefore,L"<"},{FDismiss,n.t(L"Отозвать",L"Dismiss")},{FWingAfter,L">"}});
                q.row({{FWingMode,formationName(formation,n)},{FWingGo,n.t(L"Приказать",L"Order")}});
            }
            vesselBar(s,n,q,v);
            q.row({{FJoin,n.t(L"В строй",L"Enlist"),false,v && v->idle()},{FFly,n.t(L"К полёту",L"Flight")}});
            hint=n.t(L"Для защиты выбери судно внизу",L"Choose the ship to protect below");break;
        }
        case 1:{
            auto* f=army(s);auto* e=s.sovereign();
            if(e)q.format(positive,n.t(L"Казна § %d    Новый флот § 2250",L"Treasury § %d   Fleet § 2250"),e->treasury);
            else q.text(n.t(L"Приказы доступны правителю",L"Orders require ruler authority"),muted);
            if(f){
                q.format(accent,L"%04X    %ls    %d / %d",f->id&65535u,fleetStatus(f->stage,n),f->living(),f->size);
                q.format(clearText,L"%ls   %.15ls",fleetTask(f->task,n),title(s.worlds.get(f->to),n));
            }
            q.row({{FArmyBefore,L"<"},{FCommission,n.t(L"Создать",L"Create"),false,e && e->treasury>=2250},{FArmyAfter,L">"}});
            h.pick(s,n,q);
            q.row({{FTask,fleetTask(plan(),n)},{FDispatch,n.t(L"Приказ",L"Send"),false,f!=nullptr},{FWithdraw,n.t(L"Отзыв",L"Recall"),false,f!=nullptr}});
            if(plan()==Order::Escort)hint=n.t(L"В ангаре выбери судно на маршруте",L"Select a freighter in the hangar");
            else if(plan()==Order::Invasion)hint=n.t(L"Вторжение возможно в войне",L"An invasion requires war");
            break;
        }
        case 2:{
            auto& p=a.prize;
            if(!p.offer || p.handled){
                q.text(p.result==Outcome::Resolved?n.t(L"Приз уже получен",L"Prize settled"):p.result==Outcome::Lost?
                    n.t(L"Штурм не удался",L"Boarding failed"):p.result==Outcome::Retreated?n.t(L"Отряд отозван",L"Team recalled"):
                    n.t(L"Нет сдавшихся кораблей",L"No surrenders"),muted);
                q.row({{FFly,n.t(L"К полёту",L"Go to flight")}});break;
            }
            q.format(accent,n.t(L"%.16ls    Корпус %d",L"%.16ls    Hull %d"),title(s.faction(p.enemy),n),p.health);
            if(p.result==Outcome::Waiting){
                q.format(clearText,n.t(L"Отряд %d    Защита %d",L"Crew %d    Defenders %d"),p.crew,p.enemies);
                q.format(positive,n.t(L"Шанс штурма %d%%",L"Boarding odds %d%%"),boardingChance(p));
                q.row({{FManual,n.t(L"Лично в GA",L"Play in GA")},{FTrial,n.t(L"Автоматически",L"Auto"),false,!p.playing && s.journey.scenario==None}});
                q.row({{FReject,n.t(L"Отпустить",L"Release"),false,!p.playing && s.journey.scenario==None}});
                hint=n.t(L"Оба варианта используют этот отряд",L"Both modes use this crew");
            }else{
                q.format(positive,n.t(L"Запчастей %d   Разбор § %d",L"Parts %d   Salvage § %d"),p.equipment,440+p.health*9);
                q.row({{FKeep,n.t(L"В ангар",L"Keep ship")},{FRecycle,n.t(L"Разобрать",L"Salvage")}});
            }
            break;
        }
        case 3:{
            if(!t){
                h.funds(s,n,q);
                q.row({{FPortEdit,n.t(L"Редактор",L"Design")},{FPortBuild,n.t(L"Строить § 3700",L"Build § 3700"),false,s.context==1}});
                hint=n.t(L"Выбери место в системе",L"Choose a location in a solar system");break;
            }
            q.format(accent,n.t(L"Уровень %d    Прочность %d",L"Level %d    Integrity %d"),t->level,t->health);
            q.format(clearText,n.t(L"Владелец   %.21ls",L"Owner   %.21ls"),t->owner==s.player?n.t(L"Капитан",L"Captain"):title(s.faction(t->owner),n));
            q.row({{FPortAim,n.t(L"Сблизиться",L"Approach")},{a.inside==t->id?FDock:FPortVisit,n.t(L"Посетить",L"Visit"),false,postAccess(s,*t)}});
            if(postOwned(s,*t)){
                if(t->level<5)q.format(muted,n.t(L"Улучшение § %d   Проект § 350",L"Upgrade § %d   Refit § 350"),t->level*1100);
                q.row({{FPortLevel,n.t(L"Улучшить",L"Upgrade"),false,t->level<5},
                    {FPortEdit,n.t(L"Проект",L"Design")},{FPortRename,n.t(L"Изменить",L"Refit")}});
            }else if(!postAccess(s,*t)){
                q.format(muted,n.t(L"Охрана %d    Затраты 28 энергии",L"Guards %d    Cost 28 energy"),t->guard);
                q.row({{FPortAttack,n.t(L"Атаковать станцию",L"Attack station"),false,s.atWar(commandSide(s),t->owner)}});
            }
            break;
        }
        case 4:{
            if(!t || t->id!=a.inside || !current){
                q.row({{FDock,n.t(L"К станции",L"Find station")}});break;
            }
            int section=a.insidePlace;
            q.text(section<0?n.t(L"Переход между отсеками",L"Between sections"):serviceAt(n,section),accent);
            if(section==0){
                q.row({{FGoods,goodName(dock.goods,n)}});
                q.format(clearText,n.t(L"На борту %d    На складе %d",L"Aboard %d    Storage %d"),
                    current->hold.goods[dock.goods].quantity,t->stores.goods[dock.goods].quantity);
                q.row({{FDeposit,n.t(L"Оставить 10",L"Store 10"),false,postOwned(s,*t)},{FCollect,n.t(L"Забрать 10",L"Take 10"),false,postOwned(s,*t)}});
            }
            if(section==1){
                q.format(muted,n.t(L"Ремонт § %d",L"Repairs § %d"),repairCost(*current));
                q.row({{FPark,n.t(L"Починить судно",L"Repair ship"),false,t->yard!=0}});
            }
            if(section==2)q.row({{FLab,n.t(L"К исследованиям",L"Research"),false,t->lab!=0}});
            q.row({{FPortLeave,n.t(L"На корабль",L"Board ship")}});
            hint=n.t(L"WASD между отсеками   R к кораблю",L"WASD to move   R to ship");break;
        }
        case 5:{
            h.nation(s,n,q);
            auto* e=h.peer(s);
            q.format(muted,n.t(L"Мест в строю %d",L"Free wing slots %d"),high(0,5-wingSize(a)));
            q.row({{FAlly,n.t(L"Запросить союзный корабль",L"Request an allied ship"),false,e && s.ally(commandSide(s),e->id)}});
            q.row({{FFleet,n.t(L"К эскадре",L"Wing")}});
            break;
        }
        }
        n.end(q,hint);
    }
    void pin(State& s,sheets::Native& root,sheets::Markers& pins,Nav& n){
        if(n.area!=Flight && n.area!=Operations)return;
        if(auto* obj=pilot.target(s)){
            wchar_t caption[52]{};
            swprintf_s(caption,n.t(L"Цель  %d%%",L"Lock  %d%%"),percent(obj->mHealthPoints,obj->mMaxHealthPoints));
            pins.label(root,position(obj),caption,accent);
        }
        if(pilot.projectile.ttl)pins.label(root,pilot.projectile.at,n.t(L"Ракета",L"Missile"),positive);
        dock.pin(s,root,pins,n);
        if(n.area==Operations && n.page==1 && s.context==2)if(auto* f=army(s))
            if(auto* sys=s.stars.get(f->at))pins.label(root,sys->pos,fleetStatus(f->stage,n),positive);
    }
};
}
