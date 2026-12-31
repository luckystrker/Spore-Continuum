#pragma once
#include "Politics.h"
#include "../shared/Editors.h"

namespace nations {
inline const wchar_t* pageName(Nav& n,int i){
    const wchar_t* ru[]={L"Города",L"Место города",L"Техника",L"Приказы",L"Пути",L"Договоры",L"Влияние",L"Развитие",L"Выход в Космос"};
    const wchar_t* en[]={L"Cities",L"City sites",L"Vehicles",L"Orders",L"Routes",L"Treaties",L"Influence",L"Development",L"Spaceflight"};
    return n.en?en[i]:ru[i];
}
inline const wchar_t* typeName(Nav& n,Building k){
    const wchar_t* ru[]={L"Жильё",L"Промышленность",L"Досуг",L"Порт"};
    const wchar_t* en[]={L"Housing",L"Industry",L"Leisure",L"Port"};
    return n.en?en[int(k)]:ru[int(k)];
}
inline const wchar_t* era(Nav& n,int i){
    const wchar_t* ru[]={L"Индустрия",L"Электричество",L"Авиация",L"Будущее"};
    const wchar_t* en[]={L"Industry",L"Electricity",L"Aviation",L"Future"};
    return n.en?en[i]:ru[i];
}
inline const wchar_t* road(Nav& n,Road k){
    return k==Road::Land?n.t(L"Суша",L"Land"):k==Road::Water?n.t(L"Море",L"Sea"):n.t(L"Воздух",L"Air");
}
inline const wchar_t* purpose(Nav& n,Purpose k){
    return k==Purpose::Military?n.t(L"Военная",L"Military"):k==Purpose::Cultural?n.t(L"Культурная",L"Cultural"):n.t(L"Торговая",L"Trade");
}
inline const wchar_t* intent(Nav& n,Order k){
    const wchar_t* ru[]={L"Ожидание",L"Марш",L"Атака",L"Охрана",L"Отход",L"Обращение",L"Рейс",L"Блокада"};
    const wchar_t* en[]={L"Idle",L"Moving",L"Attack",L"Guard",L"Return",L"Conversion",L"Freight",L"Blockade"};
    return n.en?en[int(k)]:ru[int(k)];
}
inline const wchar_t* reason(Nav& n,Halt k){
    const wchar_t* ru[]={L"В пути",L"Нет дороги",L"Порт закрыт",L"Санкции",L"Нет техники",L"Нет груза",L"Погрузка"};
    const wchar_t* en[]={L"In transit",L"No path",L"Port closed",L"Embargo",L"No vehicle",L"No cargo",L"Loading"};
    return n.en?en[int(k)]:ru[int(k)];
}
inline const wchar_t* clause(Nav& n,Agreement k){
    const wchar_t* ru[]={L"Открыты",L"Торговля",L"Союз",L"Эмбарго",L"Война",L"Перемирие"};
    const wchar_t* en[]={L"Open",L"Trade",L"Alliance",L"Embargo",L"War",L"Truce"};
    return n.en?en[int(k)]:ru[int(k)];
}
inline const wchar_t* programme(Nav& n,Victory k){
    const wchar_t* ru[]={L"Наука",L"Экономика",L"Коалиция",L"Преобладание"};
    const wchar_t* en[]={L"Science",L"Economy",L"Coalition",L"Dominance"};
    return n.en?en[int(k)]:ru[int(k)];
}
inline const wchar_t* cityName(Nav& n,Town* t){
    auto* c=cityOf(t);
    if(!c || c->mName.empty())return n.t(L"Город",L"City");
    return reinterpret_cast<const wchar_t*>(c->mName.c_str());
}
inline const wchar_t* nationName(Nav& n,Country* f){
    auto* c=owner(f);
    if(!c || c->mName.empty())return n.t(L"Страна",L"Nation");
    return reinterpret_cast<const wchar_t*>(c->mName.c_str());
}
inline int eraCost(int level){return 6+level*5;}
inline bool study(State& s,Country& state,Book& b,Nav& n){
    auto* c=owner(&state);
    int cost=eraCost(state.era);
    if(!c || state.era>=3 || state.insight<cost){n.say(L"Нужны открытия",L"More insights needed");return false;}
    state.insight-=cost;++state.era;
    c->mVehicleTechLevel=high(c->mVehicleTechLevel,low(2,state.era));
    b.record(Cause::Research,state.id,None,state.era,Scope::Local);n.ok();return true;
}
inline Key ship(Book& b,Civ* raw){
    auto* choice=b.archive.find(b.archive.chosen[int(Type::Ship)]);
    if(choice && choice->owned && choice->compatible && workshop::available(choice->asset))return choice->asset;
    return design(b,raw,kVehicleUFO,Type::Ship,false);
}
struct Driver {
    Pilot pilot{};
    Sampling stats{};
    bool restored=false;
    void read(bool ok){restored=ok;}
    int city=0,country=0,unit=0,target=0,line=0,angle=0;
    float radius=65.f;
    V proposed{};
    Building building=Building::Homes;
    Road way=Road::Land;
    Purpose role=Purpose::Military;
    Id proof=None,focus=None;
    int confirm=0,cooldown=0;
    bool open=false,requested=false;
    inline static Id pendingGame=None;
    inline static int transition=0;
    Town* origin(State& s)const{
        auto* t=in(city,0,s.cities-1)?&s.towns[city]:nullptr;
        return t && t->alive && t->owner==s.player?t:nullptr;
    }
    Town* destination(State& s)const{
        auto* t=in(target,0,s.cities-1)?&s.towns[target]:nullptr;
        return t && t->alive?t:nullptr;
    }
    Country* peer(State& s)const{
        auto* p=in(country,0,s.countries-1)?s.nations+country:nullptr;
        return p && p->alive && p->id!=s.player?p:nullptr;
    }
    Vehicle* selected(State& s)const{
        auto* p=in(unit,0,s.vehicles-1)?s.units+unit:nullptr;
        return p && p->active && p->owner==s.player?p:nullptr;
    }
    Line* freight(State& s)const{
        return in(line,0,s.lines-1) && s.routes[line].active?s.routes+line:nullptr;
    }
    void choose(State& s,int which,int step){
        int count=which==0 || which==1?s.cities:which==2?s.countries:which==3?s.vehicles:s.lines;
        int* what=which==0?&city:which==1?&target:which==2?&country:which==3?&unit:&line;
        for(int i=0;i<count;i++){
            *what=wrap(*what,count,step);
            if((which==0 && origin(s)) || (which==1 && destination(s) && (destination(s)!=origin(s) || count==1)) ||
              (which==2 && peer(s)) || (which==3 && selected(s)) || (which==4 && freight(s)))break;
        }
        if(!which)proposed={};
        if(which==1 && destination(s))for(int j=0;j<s.countries;++j)
            if(s.nations[j].id==destination(s)->owner && s.nations[j].id!=s.player)country=j;
        confirm=0;
    }
    void enter(State& s,district::State& prior,Book& b,Nav& n){
        inherit(s,prior,b);open=true;
        stats.compare=restored;
        restored=false;
        if(s.depart && !s.launched){s.depart=0;s.mandate=0;}
        if(!driving())continuity::keyboard.pilot=false;
    }
    void leave(){
        if(!open)return;
        pilot.release();open=false;confirm=cooldown=0;
        stats=Sampling{};proposed={};city=country=unit=target=line=angle=0;
        if(!requested){pendingGame=None;transition=0;}
        requested=false;
    }
    bool frame(State& s,Book& b,Nav& n,Controls controls,int dt,bool refresh){
        if(!own())return false;
        if(stats.running)stats.measure();
        if(refresh){
            if(!observe(s,b))return false;
            if(!origin(s))choose(s,0,1);
            if(!destination(s) || destination(s)==origin(s))choose(s,1,1);
            if(!peer(s))choose(s,2,1);
            if(!selected(s))choose(s,3,1);
            if(!freight(s))choose(s,4,1);
            if(s.body.ok() && s.body!=b.family.lines[b.family.current].current)b.sight(s.body,Type::Body);
            stats.restore(s);
            if(auto* city=origin(s))stats.inspect(s,city->at,*s.side(s.player));
            stats.report(s);
            if(n.area==0 && n.page==1 && origin(s) && !proposed.pos())
                proposed=stepSite(s,origin(s)->at,angle,radius);
        }
        if(transition<0 && pendingGame==b.game){
            requested=false;pendingGame=None;transition=0;s.depart=0;s.mandate=0;
            n.say(L"GA не приняла переход. План сохранён",L"GA declined the transition. Plan kept");
        }
        if(cooldown>0)cooldown=remaining(cooldown,dt);
        if(n.section!=Section::Main || n.area!=0 || n.page!=3)pilot.release(&s);
        pilot.frame(s,b,n,controls,dt);
        return origin(s)!=nullptr;
    }
    void pulse(State& s,Book& b,Nav& n){
        if(!own())return;
        activity(s,b,pilot.id);
        auto* player=s.side(s.player);
        if(player && s.program>0 && s.program<100 && s.qualified(*player,s.path)){
            cap(s.program,3+player->era+low(5,s.allies(s.player)));
            if(s.program==100)n.say(L"Корабль готов к запуску",L"Ready for launch");
        }
        if(s.depart && !s.launched && b.second>s.depart+12){
            transition=-1;pendingGame=b.game;
        }
    }
    void round(State& s,Book& b,uint32_t turn){if(own())cycle(s,b);}
    bool ask(int action,Id id,Nav& n){
        if(confirm==action && proof==id){confirm=0;return true;}
        confirm=action;proof=id;
        n.say(L"Нажми ещё раз для подтверждения",L"Press the same action to confirm");
        return false;
    }
    void launch(State& s,Country& country,Book& b,Nav& n){
        auto* civ=own();auto* first=s.city(country.capital);
        if(!civ || !first || !s.qualified(country,s.path) || s.program<100 || s.launched || requested){n.failed();return;}
        Key design=ship(b,civ);
        if(!design.ok()){n.say(L"Сначала сохрани проект корабля",L"Design a spacecraft first");return;}
        if(!App::IMessageManager::Get() || !App::IGameModeManager::Get() || !GameModeManager.GetGameMode(kGameSpace)){
            n.say(L"GA пока не открыла космический режим",L"Space mode is not registered yet");return;
        }
        if(!ask(Launch,first->id,n))return;
        civ->mCultureSet.SetCreation(kVehicleUFO,workshop::resource(design));
        s.rocketCity=first->id;s.home=first->id;s.craft=design;s.mandate=1;s.depart=high(1u,b.second);
        pendingGame=b.game;requested=true;transition=1;
        b.record(Cause::Resolution,country.id,first->id,int(s.path),Scope::Local);
        // Dispatch after the simulator update. Never impersonate a victory by
        // deleting the other states or changing stellar ownership flags.
        App::ScheduleTask([](){
            if(pendingGame==None || transition!=1 || !profile::ready() || !own() ||
               crgame::campaign()!=pendingGame || !App::IGameModeManager::Get() ||
               !GameModeManager.GetGameMode(kGameSpace)){transition=-1;return;}
            transition=GameModeManager.SetActiveMode(kGameSpace)?2:-1;
        },.2f);
    }
    void act(State& s,Book& b,Nav& n,int k,workshop::Session& editor){
        auto* mine=s.side(s.player);auto* home=origin(s);auto* dst=destination(s);auto* trade=freight(s);
        auto* other=peer(s);auto* vehicle=selected(s);
        if(!mine || !home || !own())return;
        if(k!=confirm)confirm=0;
        if(cooldown && (k==Create || k==Raise || k==BuildCity || k==Rocket || k==Aid || k==Split || k==Join))return;
        switch(k){
        case PreviousCity:case NextCity:choose(s,0,k==PreviousCity?-1:1);return;
        case PreviousSide:case NextSide:choose(s,2,k==PreviousSide?-1:1);return;
        case OlderUnit:case OtherUnit:choose(s,3,k==OlderUnit?-1:1);return;
        case LastDestination:case NextDestination:choose(s,1,k==LastDestination?-1:1);return;
        case EarlierRoute:case LaterRoute:choose(s,4,k==EarlierRoute?-1:1);return;
        case PreviousBuilding:case NextBuilding:building=Building(wrap(int(building),4,k==PreviousBuilding?-1:1));return;
        case NextPlace:angle=wrap(angle,30);proposed=stepSite(s,home->at,angle,radius);return;
        case Mark:if(vehicle && vehicle->road==Road::Land)proposed=district::land(vehicle->at);else n.missing();return;
        case Left:case Right:case Farther:case Nearer:
            if(k==Left || k==Right)angle=wrap(angle,30,k==Left?-1:1);else radius=limit(radius+(k==Farther?8.f:-8.f),50.f,180.f);
            proposed=district::land(home->at+creature::turn(creature::tangent(home->at.unit(),{0,1,0}),home->at.unit(),angle*creature::Pi/15)*radius);
            return;
        case Sample:
            if(!profile::session.practice){n.say(L"Измерения доступны в тестовой копии",L"Measure in a test copy");return;}
            if(stats.running)stats.running=false;
            else{stats=Sampling{};stats.running=true;}return;
        case Dense:{
            if(!stats.envelope(s)){n.say(L"Сохрани и загрузи результат замера",L"Save and reload your survey first");return;}
            if(!permitted(s,*mine,stats.firstSite)){n.failed();return;}
            if(found(s,*mine,b,stats.firstSite,n)){
                stats.sweep=false;stats.firstSite={};s.checkpoint.loaded=0;cooldown=1200;
                n.say(L"Город добавлен. Повтори замер",L"City founded. Measure again");
            }
            return;
        }
        case BuildCity:
            if(stats.limited){n.say(L"Рост остановлен из-за нагрузки",L"System load stopped expansion");return;}
            if(found(s,*mine,b,proposed,n)){proposed={};cooldown=1200;}
            return;
        case Raise:improve(s,*mine,*home,b,building,n);cooldown=600;return;
        case RemovePort:
            if(!home->open){n.failed();return;}
            home->open=0;b.record(Cause::Resolution,s.player,home->id,-1,Scope::Local);return;
        case EditBuilding:
            if(building==Building::Port){n.failed();return;}
            if(!editor.call.ask(Type::Building,design(b,own(),model(building),Type::Building),None,model(building)))n.failed();
            return;
        case ChangeHull:way=Road(wrap(int(way),3));return;
        case ChangeRole:role=Purpose(wrap(int(role),3));return;
        case EditVehicle:
            if(int(way)>mine->era){n.failed();return;}
            if(!editor.call.ask(Type::Vehicle,design(b,own(),model(way,role),Type::Vehicle),None,model(way,role)))n.failed();
            return;
        case Create:if(buildCar(s,*mine,*home,way,role,b,n,unit))cooldown=900;return;
        case Upgrade:if(vehicle)upgrade(*vehicle,*mine,b,n);else n.missing();return;
        case Group:if(vehicle && !assigned(s,vehicle->id))vehicle->group=!vehicle->group;else n.busy();return;
        case AllUnits:case LeaveGroup:
            for(int i=0;i<s.vehicles;i++)if(s.units[i].owner==s.player && !assigned(s,s.units[i].id))s.units[i].group=k==AllUnits;
            return;
        case Go:case CallBack:case Defend:case Fight:case Preach:case Blockade:case Cancel:{
            Order cmd=k==Go?Order::Travel:k==Defend?Order::Guard:k==Fight?Order::Strike:k==Preach?Order::Preach:
                k==CallBack?Order::Return:k==Blockade?Order::Block:Order::Wait;
            int sent=fleetOrder(s,vehicle,dst,cmd,pilot.id);
            if(sent)n.say(L"Приказ принят доступными машинами",L"Eligible vehicles accepted orders");
            else n.say(L"Проверь среду, цель и договор",L"Check terrain, target and treaty");
            return;
        }
        case Drive:pilot.toggle(s,vehicle,n);return;
        case Connect:
            if(!dst){n.missing();return;}
            if(auto* link=connect(s,*home,*dst,way,n))line=int(link-s.routes);
            return;
        case CloseRoute:if(trade)disconnect(s,*trade);else n.missing();return;
        case Alternate:if(trade)trade->backup=!trade->backup;else n.missing();return;
        case Aid:{
            if(!other){n.missing();return;}
            auto* rel=s.pact(s.player,other->id);
            if(!rel || !rel->open() || (rel->paid && rel->paid+3>b.turn)){n.busy();return;}
            if(!wire(*mine,*other,150)){n.funds();return;}
            rel->trust=limit(rel->trust+12,-100,100);rel->paid=high(1u,b.turn);
            b.record(Cause::Rescue,s.player,other->id,150,Scope::Local);n.ok();cooldown=700;return;
        }
        case Trade:case Ally:case Sanctions:case Peace:case War:{
            if(!other){n.missing();return;}
            Agreement kind=k==Trade?Agreement::Trade:k==Ally?Agreement::Ally:k==Sanctions?Agreement::Embargo:k==War?Agreement::War:Agreement::Peace;
            if(kind==Agreement::War && !ask(War,other->id,n))return;
            if(!treaty(s,*mine,*other,kind,b))n.say(L"Проверь доверие и прежний договор",L"Check trust and existing agreement");
            else n.ok();return;
        }
        case Convince:
            if(!dst || !summit(s,*mine,*dst,b))n.failed();else n.ok();return;
        case Festival:
            if(home->ritual>0){n.busy();return;}
            if(!paid(*mine,120,n))return;
            home->ritual=6;cap(home->opinion,-35);home->morale=home->health();
            if(auto* c=cityOf(home))c->mConvertPercent=home->opinion*.01f;
            n.ok();return;
        case Capital:mine->capital=s.home=home->id;b.record(Cause::Resolution,s.player,home->id,1,Scope::Local);n.ok();return;
        case Split:
            if(!ask(k,home->id,n))return;
            if(separate(s,*home,b))n.ok();else n.say(L"Отделить можно нестоличный город",L"Choose a non-capital city");cooldown=1300;return;
        case Join:
            if(!other){n.missing();return;}
            if(!ask(k,other->id,n))return;
            if(unite(s,*mine,*other,b))n.ok();else n.say(L"Нужны союз и доверие 35",L"Alliance and 35 trust needed");cooldown=1300;return;
        case Study:study(s,*mine,b,n);return;
        case PreviousPath:case NextPath:
            if(!s.program)s.path=Victory(wrap(int(s.path),4,k==PreviousPath?-1:1));else n.busy();return;
        case Rocket:
            if(s.program || !s.qualified(*mine,s.path)){n.failed();return;}
            s.program=1;s.rocketCity=mine->capital;cooldown=800;n.ok();return;
        case ChangeCourse:if(!requested && !s.launched){s.program=0;s.rocketCity=None;}return;
        case ApplyModel:if(!editor.call.ask(Type::Ship,ship(b,own()),None,kVehicleUFO))n.failed();return;
        case Launch:launch(s,*mine,b,n);return;
        default:n.failed();return;
        }
    }
    void index(Sheet& q,Nav& n){
        for(int i=0;i<8;i+=2)q.row({{FirstBook+i,pageName(n,i)},{FirstBook+i+1,pageName(n,i+1)}});
        q.row({{FirstBook+8,pageName(n,8)}});
    }
    void pin(State& s,sheets::Native& root,sheets::Markers& pins,Nav& n){
        if(auto* t=origin(s)){
            pins.label(root,t->at,cityName(n,t),positive);
            if(t->open)pins.label(root,t->port,besieged(s,*t)?n.t(L"Блокада",L"Blockade"):n.t(L"Порт",L"Port"),accent);
        }
        if(n.page==1 && proposed.pos())pins.label(root,proposed,n.t(L"Участок",L"Proposed site"));
        if(n.page==4 && freight(s)){
            auto* start=s.city(freight(s)->from);auto* end=s.city(freight(s)->to);
            if(start && start!=origin(s))pins.label(root,start->at,cityName(n,start),positive);
            if(end)pins.label(root,end->at,cityName(n,end),accent);
            if(auto* car=s.unit(freight(s)->carrier))pins.label(root,car->at,reason(n,freight(s)->problem));
        }
        if(n.page==5 && peer(s)){
            if(auto* capital=s.city(peer(s)->capital))pins.label(root,capital->at,nationName(n,peer(s)),accent);
        }
        if(n.page==3 || n.page==2 || n.page==6 || n.page==4){
            auto* to=destination(s);
            if(to && to!=origin(s))pins.label(root,to->at,cityName(n,to),accent);
            if(auto* v=selected(s)){
                pins.label(root,v->at,intent(n,v->order),v->supplied()?positive:accent);
                if(auto* t=s.city(v->base))if(t!=origin(s))pins.label(root,t->at,n.t(L"Снабжение",L"Supply"),positive);
            }
        }
    }
    void panel(State& s,Book& b,Nav& n,Sheet& q){
        if(!n.start(q,pageName(n,limit(n.page,0,8)),9))return;
        auto* mine=s.side(s.player);auto* home=origin(s);auto* dst=destination(s);auto* trade=freight(s);
        auto* other=peer(s);auto* v=selected(s);
        if(!home || !mine){q.text(n.t(L"Ищем столицу",L"Locating capital"));n.end(q);return;}
        auto town=[&](){
            q.format(positive,L"%.22ls    § %d",cityName(n,home),mine->wealth);
            q.row({{PreviousCity,L"<"},{NextCity,L">"},{Capital,n.t(L"Столица",L"Capital"),mine->capital==home->id}});
        };
        auto targetCity=[&](){
            if(dst)q.format(accent,n.t(L"Цель  %.16ls    %.13ls",L"Target  %.16ls    %.13ls"),cityName(n,dst),nationName(n,s.side(dst->owner)));
            else q.text(n.t(L"Требуется другой город",L"Choose another city"),muted);
            q.row({{LastDestination,n.t(L"< Цель",L"< Target")},{NextDestination,n.t(L"Цель >",L"Target >")}});
        };
        auto vehicle=[&](){
            if(v)q.format(positive,L"%u    %ls    %ls    %ls",v->id,road(n,v->road),purpose(n,v->role),intent(n,v->order));
            else q.text(n.t(L"Нет доступной техники",L"No vehicles available"),muted);
            q.row({{OlderUnit,L"<"},{OtherUnit,L">"},{Group,n.t(L"В группу",L"Group"),v && v->group,v && !assigned(s,v->id)}});
        };
        const wchar_t* hint=nullptr;
        switch(n.page){
        case 0:{
            town();
            q.format(clearText,n.t(L"Жильё %d   Заводы %d   Парки %d",L"Homes %d   Factories %d   Parks %d"),home->homes,home->mills,home->theatres);
            q.format(clearText,n.t(L"Доход +%d   Довольство %d%%   Сырьё %d",L"Income +%d   Mood %d%%   Spice %d"),home->revenue(),home->morale,home->spice);
            Town after=*home;
            if(building==Building::Homes)after.homes++;
            if(building==Building::Arts)after.theatres++;
            if(building==Building::Industry)after.mills++;
            if(building==Building::Port)after.open=1;
            after.morale=after.health();
            q.format(accent,n.t(L"%ls   § %d   >   +%d   %d%%",L"%ls   § %d   >   +%d   %d%%"),typeName(n,building),home->price(building),after.revenue(),after.morale);
            q.row({{PreviousBuilding,L"<"},{NextBuilding,L">"},{EditBuilding,n.t(L"Проект",L"Design"),false,building!=Building::Port}});
            q.row({{Raise,n.t(L"Построить",L"Build"),false,building!=Building::Port || (home->coast && !home->open)},
                {RemovePort,n.t(L"Закрыть порт",L"Close port"),false,home->open!=0}});
            hint=home->coast?n.t(L"Побережье даёт выход к морю",L"The coast grants sea access"):n.t(L"Этот город вдали от моря",L"This city is inland");
            break;
        }
        case 1:{
            town();
            bool ready=proposed.pos() && permitted(s,*mine,proposed);
            q.format(ready?positive:accent,n.t(L"%ls    Расстояние %d    § %d",L"%ls    Distance %d    § %d"),
                ready?n.t(L"Доступно",L"Connected"):n.t(L"Нет связи",L"No link"),proposed.pos()?int(dist(home->at,proposed)):0,s.blueprint?900:1200);
            q.row({{Left,L"<"},{Right,L">"},{Nearer,n.t(L"Ближе",L"Nearer")},{Farther,n.t(L"Дальше",L"Farther")}});
            q.row({{NextPlace,n.t(L"Искать",L"Survey")},{Mark,n.t(L"У машины",L"At vehicle")},{BuildCity,n.t(L"Основать",L"Found"),false,ready && !stats.limited}});
            if(profile::session.practice){
                q.format(clearText,n.t(L"Участки %d   Доступ %d   Препятствия %d",L"Sites %d   Reachable %d   Blocked %d"),stats.accepted,stats.reachable,stats.rejected);
                q.format(muted,n.t(L"Кадр до %u мс   %u МБ   Городов %d",L"Peak %u ms   %u MB   Cities %d"),stats.worst,stats.memory,s.count(None));
                q.row({{Sample,stats.running?n.t(L"Стоп",L"Stop"):n.t(L"Замер",L"Survey"),stats.running},
                    {Dense,n.t(L"Добавить город",L"Add a city"),false,stats.envelope(s)}});
                if(s.checkpoint.loaded==1)hint=n.t(L"Сохрани и загрузи для сравнения",L"Save and reload to compare");
                if(s.checkpoint.loaded==2)hint=n.t(L"Владение и маршруты совпадают",L"Ownership and routes match");
                if(s.checkpoint.loaded==3)hint=n.t(L"Рост остановлен. Сравнение не прошло",L"Expansion paused. Comparison failed");
            }
            if(!hint)hint=stats.limited?n.t(L"Высокая нагрузка. Рост остановлен",L"High load. Expansion on hold"):n.t(L"Нужны ровная земля и путь снабжения",L"Requires flat land and a supply line");break;
        }
        case 2:
            town();
            q.row({{ChangeHull,road(n,way)},{ChangeRole,purpose(n,role)}});
            q.format(int(way)<=mine->era?positive:accent,n.t(L"%ls    Цена § %d",L"%ls    Cost § %d"),era(n,mine->era),220+int(way)*130+mine->era*40);
            q.row({{EditVehicle,n.t(L"Проект",L"Design")},{Create,n.t(L"Выпустить",L"Build"),false,int(way)<=mine->era}});
            vehicle();
            q.row({{Upgrade,n.t(L"Модернизация    § 125",L"Upgrade    § 125"),false,v && v->era<mine->era && v->supplied()}});
            hint=v?era(n,v->era):n.t(L"Морю нужен порт",L"Sea units need a port");break;
        case 3:{
            vehicle();
            if(v)q.format(v->supplied()?positive:accent,n.t(L"%ls    Запас %d   Заряды %d",L"%ls    Stock %d   Ammo %d"),
                v->supplied()?n.t(L"Есть снабжение",L"Supplied"):n.t(L"Нет пути к базе",L"Cut off"),v->stock,v->ammo);
            targetCity();
            q.row({{AllUnits,n.t(L"Все",L"All")},{LeaveGroup,n.t(L"Одну",L"Single")},{Go,n.t(L"Марш",L"Move")},{Cancel,n.t(L"Стоп",L"Stop")}});
            q.row({{Defend,n.t(L"Охрана",L"Guard")},{Fight,n.t(L"Атака",L"Attack")},{Preach,n.t(L"Вера",L"Convert")},{Blockade,n.t(L"Блокада",L"Block")}});
            q.row({{CallBack,n.t(L"Отход",L"Retreat")},{Drive,pilot.id==None?n.t(L"За руль",L"Drive"):n.t(L"Выйти",L"Exit"),pilot.id!=None,driving()}});
            hint=pilot.id==None?n.t(L"В бой идут только готовые к атаке",L"Only eligible units engage"):n.t(L"WASD   QE   Пробел — огонь    R — выход",L"WASD   QE   Space to fire    R to exit");break;
        }
        case 4:
            q.format(positive,n.t(L"Откуда    %.23ls   Пряность %d",L"From    %.23ls   Spice %d"),cityName(n,home),home->spice);
            q.row({{PreviousCity,L"<"},{NextCity,L">"},{ChangeHull,road(n,way)}});
            targetCity();
            q.row({{Connect,n.t(L"Открыть новый путь",L"Open trade route"),false,dst && home!=dst}});
            if(trade){
                q.format(accent,L"%.14ls > %.14ls   %ls",cityName(n,s.city(trade->from)),cityName(n,s.city(trade->to)),road(n,trade->road));
                q.format(clearText,n.t(L"%ls    В пути %d   Рейсы %u",L"%ls    Cargo %d   Trips %u"),reason(n,trade->problem),trade->cargo,trade->settled);
                q.row({{EarlierRoute,L"<"},{LaterRoute,L">"},{Alternate,n.t(L"Обход",L"Detour"),trade->backup!=0},{CloseRoute,n.t(L"Снять",L"Close")}});
            }else hint=n.t(L"Нужна свободная торговая машина",L"Assign an available trade vehicle");break;
        case 5:{
            if(!other){q.text(n.t(L"Соседи пока не найдены",L"No neighbours in sight"));break;}
            auto* link=s.pact(s.player,other->id,false);
            q.format(positive,n.t(L"%.20ls    Городов %d",L"%.20ls    Cities %d"),nationName(n,other),s.count(other->id));
            q.format(clearText,n.t(L"%ls    Доверие %+d   Срок %u",L"%ls    Trust %+d    Term %u"),
                clause(n,link?link->status:Agreement::Open),link?link->trust:0,link && link->expires>b.turn?link->expires-b.turn:0);
            q.row({{PreviousSide,L"<"},{NextSide,L">"},{Aid,n.t(L"Дар § 150",L"Aid  § 150")}});
            q.row({{Trade,n.t(L"Торговля",L"Trade")},{Ally,n.t(L"Союз",L"Alliance")},{Join,n.t(L"Слияние",L"Merge")}});
            q.row({{Sanctions,n.t(L"Эмбарго",L"Embargo")},{War,n.t(L"Война",L"War")},{Peace,n.t(L"Мир",L"Peace")}});
            q.format(muted,n.t(L"Стран %d   Союзников %d",L"Nations %d   Allies %d"),s.living(),s.allies(s.player));
            hint=other->ancestor!=None?n.t(L"Общие воспоминания из Племени",L"Shared history from Tribe"):n.t(L"Для союза нужно 15 доверия",L"Alliances require 15 trust");break;
        }
        case 6:
            town();
            q.format(home->opinion>55?accent:clearText,n.t(L"Давление %d%%   Довольство %d%%",L"Pressure %d%%    Mood %d%%"),home->opinion,home->morale);
            q.row({{Festival,n.t(L"Праздник  § 120",L"Festival  § 120"),home->ritual>0},{Split,n.t(L"Отделить",L"Secede"),false,home->id!=mine->capital}});
            targetCity();
            if(dst)q.format(accent,n.t(L"Давление %d%%   Потенциал %+d",L"Pressure %d%%    Influence %+d"),dst->opinion,pressure(s,*dst,*mine));
            q.row({{Convince,n.t(L"Делегация    § 90",L"Delegation    § 90"),false,dst && dst->owner!=mine->id}});
            hint=n.t(L"Досуг укрепляет лояльность",L"Entertainment secures loyalty");break;
        case 7:
            q.format(positive,n.t(L"Эпоха    %ls",L"Era    %ls"),era(n,mine->era));
            q.format(clearText,n.t(L"Открытия %d    Доход +%d",L"Insights %d    Income +%d"),mine->insight,mine->income);
            q.format(clearText,n.t(L"Рейсы %d    Союзы %d    Победы %d",L"Trips %d    Allies %d    Victories %d"),mine->delivered,s.allies(s.player),mine->victories);
            if(mine->era<3){
                q.format(accent,n.t(L"Далее   %ls    Цена %d",L"Next   %ls    Cost %d"),era(n,mine->era+1),eraCost(mine->era));
                q.text(mine->era==0?n.t(L"Откроется морской транспорт",L"Unlock sea vehicles"):
                    mine->era==1?n.t(L"Откроются самолёты",L"Unlock aircraft"):n.t(L"Путь к научному запуску",L"Unlock science launch"));
                q.row({{Study,n.t(L"Перейти в новую эпоху",L"Advance era"),false,mine->insight>=eraCost(mine->era)}});
            }else q.text(n.t(L"Доступны все улучшения техники",L"All vehicle upgrades unlocked"),positive);
            hint=n.t(L"Строй, торгуй или договаривайся",L"Build, trade or negotiate");break;
        case 8:{
            bool ready=s.qualified(*mine,s.path);
            q.format(ready?positive:accent,n.t(L"Путь    %ls",L"Path    %ls"),programme(n,s.path));
            switch(s.path){
            case Victory::Science:q.format(clearText,n.t(L"Будущее    Открытия %d / 8",L"Future    Insights %d / 8"),mine->insight);break;
            case Victory::Commerce:q.format(clearText,n.t(L"Рейсы %d / 8   Деньги %d / 4000",L"Trips %d / 8    Funds %d / 4000"),mine->delivered,mine->wealth);break;
            case Victory::Federation:q.format(clearText,n.t(L"В коалиции %d   Нужно %d",L"Members %d    Required %d"),1+s.allies(s.player),high(2,s.living()/2+1));break;
            case Victory::Control:q.format(clearText,n.t(L"Городов %d   Нужно %d",L"Cities %d    Required %d"),s.count(s.player),high(2,(s.count(None)*2+2)/3));break;
            }
            q.row({{PreviousPath,L"<",false,!s.program},{NextPath,L">",false,!s.program},{Rocket,n.t(L"Начать",L"Begin"),false,ready && !s.program}});
            q.format(ready?positive:accent,n.t(L"Программа %d%%    Стран %d",L"Progress %d%%    Nations %d"),s.program,s.living());
            q.row({{ChangeCourse,n.t(L"Отменить",L"Cancel"),false,s.program>0 && !requested},{ApplyModel,n.t(L"Корабль",L"Spacecraft")}});
            q.row({{Launch,n.t(L"Выйти в Космос",L"Launch into space"),false,s.program==100 && ready && !requested}});
            hint=n.t(L"Остальные страны сохраняют власть",L"Other nations retain their authority");break;
        }
        }
        n.end(q,hint);
    }
};
}
