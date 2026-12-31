#pragma once
#include "Piracy.h"
namespace galaxy {
inline const wchar_t* phase(Phase v,Nav& n){
    const wchar_t* ru[]={L"Погрузка",L"В пути",L"Обход",L"Обратно",L"Ожидание",L"Отзыв",L"Снят",L"Ограблен"};
    const wchar_t* en[]={L"Loading",L"In transit",L"Detour",L"Returning",L"Waiting",L"Recalled",L"Retired",L"Robbed"};
    return n.en?en[int(v)]:ru[int(v)];
}
inline const wchar_t* obstacle(Obstacle v,Nav& n){
    const wchar_t* ru[]={L"Путь открыт",L"Порт закрыт",L"Санкции",L"Нет запасов",L"Нет судна",L"Нет средств",L"Склад полон",L"Налёт",L"Запрет"};
    const wchar_t* en[]={L"Clear",L"Port shut",L"Embargo",L"No stock",L"No ship",L"No funds",L"No room",L"Raid",L"Banned"};
    return n.en?en[int(v)]:ru[int(v)];
}
inline const wchar_t* marketReason(World& w,int g,Nav& n){
    auto& d=w.store;
    if(g==Medicine && d.shortage>5)return n.t(L"Нужны лекарства",L"Medical emergency");
    if(g>=Medicine && d.war>5)return n.t(L"Военный спрос",L"War demand");
    if(d.stock[g]+4<d.demand[g])return n.t(L"Дефицит",L"Shortage");
    if(d.stock[g]>d.demand[g]+4)return n.t(L"Избыток",L"Surplus");
    if(g==w.spice)return n.t(L"Местная пряность",L"Local spice");
    return n.t(L"Обычный спрос",L"Normal demand");
}
enum SalesKey:int {
    LastGood=300,NextGood,AltMarket,Buy,Sell,Number,Everything,One,Less,More,Apply,Forget,ConfirmBuy,
    WriteGA,ReadGA,FromPort,ToPort,LastCarrier,NextCarrier,LastRun,NextRun,BeginRoute,Detour,Recall,Register,
    GrantStation,RevokeStation,MarketView,RecordView,BackPrey,NextPrey,Rob,Fire,BackRing,NextRing,
    Join,Abandon,TakeJob,Hideout,AttackRun,EmptyHold,Protection,ViewJob,MoveStation,TransferHold,CheckPrices,
    Digit=360
};
struct TradeOffice {
    Quote preview{};
    Id from=None,to=None,ship=None,line=None,prey=None,shipment=None,organization=None;
    int good=0,size=1,previous=0;
    bool black=false,pending=false,all=false,replace=false;
    void enter(State& a,Book& b,Nav& n){
        *this=TradeOffice{};
        for(auto& w:a.worlds)if(w.known && w.owned)market(a,w,b);
        observe(a,b,n);
    }
    void chooseCarrier(State& s,int direction){
        ship=ptrId(s.navy.ships.cycle(ship,direction,[&](Ship& c){return c.owner==s.player && c.idle() && c.id!=s.navy.active && !c.hold.used();}));
    }
    void chooseRoute(State& s,int direction){
        line=ptrId(s.exchange.routes.cycle(line,direction,[&](Run& r){return r.owner==s.player && r.alive();}));
    }
    void choosePrey(State& s,int direction){
        auto* r=s.exchange.routes.cycle(prey,direction,[&](Run& r){return pirateWork(s,r);});
        prey=ptrId(r);shipment=r?r->load:None;
    }
    void chooseRing(State& s,int direction){organization=ptrId(s.exchange.rings.cycle(organization,direction,[](Ring&){return true;}));}
    void observe(State& a,Book& b,Nav& n){
        if(auto* w=a.here())market(a,*w,b);
        if(auto* place=a.where())for(auto& w:a.worlds)if(w.known && w.star==place->id && w.owned){
            market(a,w,b);if(w.store.on)remember(w,b);
        }
        auto* v=a.navy.ships.get(ship);
        if(!v || !v->idle() || v->id==a.navy.active)chooseCarrier(a,1);
        auto* l=a.exchange.routes.get(line);if(!l || !l->alive())chooseRoute(a,1);
        if(!a.exchange.rings.get(organization))chooseRing(a,1);
        if(prey==None)choosePrey(a,1);
        border(a,b,n);
    }
    void pulse(State& a,Book& b,Nav& n){
        auto* vessel=a.navy.flying();
        if(pending && (!vessel || preview.ship!=vessel->id || !a.docked(a.worlds.get(preview.world))))pending=false;
    }
    void round(State& a,Book& b){
        for(auto& w:a.worlds)if(w.owned)pricing(a,w,b);
        underworld(a,b);competitor(a,b);raids(a,b);
        for(auto& r:a.exchange.routes)schedules(a,r,b);
    }
    int requested()const{return all?10000:size;}
    void number(Nav& n){replace=true;all=false;previous=n.page;n.focus(Markets,2);pending=false;}
    bool offer(State& a,Book& b,World* w,Ship* v,bool sale,Nav& n){
        if(!a.docked(w) || !v || v->owner!=a.player || v->assignment!=None){
            n.say(L"Прибудь на орбиту выбранного мира",L"Travel to the selected world");return false;
        }
        preview=quote(a,b,*w,*v,good,requested(),sale,black,a.player);
        pending=preview.size>0;
        if(!pending)n.say(L"Проверь груз, средства и запреты",L"Check cargo, credit and restrictions");
        return pending;
    }
    void act(State& a,Book& b,Helm& h,Nav& n,int k){
        auto* w=h.target(a);auto* v=a.navy.flying();auto* pilot=h.hire(a);auto* idle=a.navy.ships.get(ship);
        auto* co=personal(a);auto* c=a.me();auto* route=a.exchange.routes.get(line);auto* r=a.exchange.routes.get(prey);
        auto* ring=a.exchange.rings.get(organization);auto* post=a.navy.post(a.system);
        if(k!=ConfirmBuy)pending=false;
        if(k>=Digit && k<Digit+10 && n.page==2){
            size=low(9999,(replace?0:size*10)+k-Digit);all=replace=false;return;
        }
        switch(k){
        case LastGood:case NextGood:good=wrap(good,Goods,k==LastGood?-1:1);break;
        case AltMarket:black=!black;break;
        case Buy:case Sell:offer(a,b,w,v,k==Sell,n);break;
        case Number:number(n);break;
        case Everything:all=true;break;
        case One:size=1;all=false;break;
        case Less:case More:size=limit(size+(k==Less?-1:1),1,9999);all=false;break;
        case Forget:if(n.page==2){size/=10;all=false;}break;
        case Apply:if(size||all)n.focus(Markets,previous);else n.failed();break;
        case ConfirmBuy:{
            if(!pending || !v || !w || preview.world!=w->id || !a.docked(w) || preview.ship!=v->id || !a.me()){n.missing();break;}
            auto fresh=quote(a,b,*w,*v,good,requested(),preview.sale!=0,black,a.player);
            if(!preview.same(fresh)){preview=fresh;pending=fresh.size>0;n.say(L"Цена или объём изменились",L"Quantity or price changed");break;}
            pending=false;
            if(exchange(a,b,*w,*v,fresh,a.next())){
                if(fresh.illegal)if(auto* q=guild(a))q->standing=limit(q->standing+1,-100,100);
                n.ok();
            }else n.failed();
            break;
        }
        case WriteGA:case ReadGA:
            if(!v || !pack(a,*v,good,requested(),k==ReadGA,b))n.say(L"Проверь свободные места в трюмах",L"Check both cargo holds");else n.ok();break;
        case FromPort:case ToPort:
            if(!w || !w->known || !w->store.on || !w->usable()){n.missing();break;}
            if(k==FromPort)from=w->id;else to=w->id;break;
        case LastCarrier:case NextCarrier:chooseCarrier(a,k==LastCarrier?-1:1);break;
        case LastRun:case NextRun:chooseRoute(a,k==LastRun?-1:1);break;
        case BeginRoute:{
            auto* start=a.worlds.get(from);auto* dst=a.worlds.get(to);
            if(!co || !start || !dst || !pilot || !idle || !pilot->hire){n.say(L"Нужны компания, судно и наёмник",L"Need a company, ship and hired pilot");break;}
            auto* result=freight(a,*co,*start,*dst,*idle,*pilot,good,low(idle->room(),requested()),b);
            if(result){line=result->id;n.focus(Markets,4);n.ok();}
            else n.say(L"Сверь стоянку, пункты и запреты",L"Check berth, ports and restrictions");break;
        }
        case Detour:if(route && route->owner==c->id)route->divert=!route->divert;else n.missing();break;
        case Recall:if(route && route->owner==c->id)recall(a,*route,b);else n.missing();break;
        case Register:if(!formCompany(a,b,a.player))n.failed();else n.ok();break;
        case GrantStation:
            if(!co || !post || post->owner!=a.player || !post->market){n.missing();break;}
            if(auto* prev=a.navy.stations.get(co->station))if(prev->company==co->id)prev->company=None;
            post->company=co->id;co->station=post->id;n.ok();break;
        case RevokeStation:
            if(!co){n.missing();break;}
            if(auto* prev=a.navy.stations.get(co->station))if(prev->company==co->id)prev->company=None;
            co->station=None;n.ok();break;
        case RecordView:n.focus(Markets,1);break;
        case MarketView:n.focus(Markets,0);break;
        case BackPrey:case NextPrey:choosePrey(a,k==BackPrey?-1:1);break;
        case Fire:case Rob:
            if(!r || r->load!=shipment){n.say(L"Партия уже сменилась",L"Shipment has changed");break;}
            if(h.ask(k,shipment,n) && !rob(a,b,*r,requested(),k==Fire,false,&n))n.say(L"Нужен контакт на маршруте",L"Intercept the convoy on its route");
            break;
        case BackRing:case NextRing:chooseRing(a,k==BackRing?-1:1);break;
        case Join:
            if(!ring || guild(a) || c->duty!=Duty::Free || ring->standing<10 || !ring->contracts){n.failed();break;}
            ring->member=1;a.exchange.group=ring->id;n.ok();break;
        case Abandon:
            if(ring && ring->member){
                ring->member=0;a.exchange.group=None;ring->convoy=None;ring->due=0;
                n.say(L"Вышел из сети. Розыск сохраняется",L"Left the ring. Bounties remain");
            }else n.failed();break;
        case TakeJob:
            if(ring){
                auto* task=criminal(a,b,*ring,r && r->load==shipment?r:nullptr);
                if(task){h.job=task->id;good=task->good;n.focus(Deck,3);break;}
            }
            n.say(L"Сначала заверши заказ или службу",L"Finish a job or resign from service");break;
        case Hideout:if(ring && sponsorBase(a,b,*ring))n.ok();else n.failed();break;
        case AttackRun:{
            auto* station=ring?a.navy.stations.get(ring->fleet):nullptr;
            if(!station || !station->alive || station->owner!=a.player || station->guard<1 || !ring->member ||
               !r || !pirateWork(a,*r) || r->load!=shipment || ring->convoy!=None){n.missing();break;}
            a.exchange.robbery=shipment;ring->convoy=r->id;ring->due=b.turn+1;n.ok();break;
        }
        case EmptyHold:
            if(post && post->owner==a.player && v && post->stores.goods[good].move(v->hold.goods[good],
                low(v->room(),low(post->stores.goods[good].quantity,requested()))))n.ok();else n.fit();
            break;
        case ViewJob:n.focus(Deck,3);break;
        default:n.failed();break;
        }
    }
    void panel(State& a,Book& b,Helm& h,Nav& n,Sheet& q){
        const wchar_t* ru[]={L"Местный рынок",L"Цены и порты",L"Количество",L"Новый путь",L"Доставка",L"Компания",L"Перехват",L"Подполье",L"Перегрузка"};
        const wchar_t* en[]={L"Local market",L"Price records",L"Quantity",L"New route",L"Shipments",L"Company",L"Interception",L"Underworld",L"Transfer"};
        if(!n.start(q,n.en?en[limit(n.page,0,8)]:ru[limit(n.page,0,8)],9))return;
        auto* w=h.target(a);auto* v=a.navy.flying();auto* pilot=h.hire(a);auto* idle=a.navy.ships.get(ship);
        auto* co=personal(a);auto* c=a.me();auto* route=a.exchange.routes.get(line);auto* r=a.exchange.routes.get(prey);
        auto* ring=a.exchange.rings.get(organization);auto* post=a.navy.post(a.system);
        const wchar_t* hint=nullptr;
        wchar_t amount[18]{};
        if(all)wcsncpy_s(amount,n.t(L"Всё",L"All"),_TRUNCATE);else swprintf_s(amount,L"× %d",size);
        auto product=[&](){
            q.row({{LastGood,L"<"},{NextGood,goodName(good,n)},{Number,amount},{Everything,n.t(L"Всё",L"All"),all}});
        };
        auto& current=a.exchange.customs;
        int units=v?v->hold.goods[good].quantity:0;
        switch(n.page){
        case 0:{
            h.pick(a,n,q);
            q.format(positive,n.t(L"Счёт § %d    Товар %d    Места %d",L"Funds § %d   Units %d   Free %d"),a.accounts.personal,units,v?v->room():0);
            product();
            if(!w || !a.docked(w) || !w->store.on || !v){
                q.text(n.t(L"Для сделки войди в систему порта",L"Enter this system to trade"),muted);
                q.row({{RecordView,n.t(L"Известные цены",L"Price history")},{SetCourse,n.t(L"На карте",L"Mark")}});
                break;
            }
            int rate=localCost(*w,good,w->store.stock[good],true);
            int bid=localCost(*w,good,w->store.stock[good]+1,false);
            q.format(accent,n.t(L"Покупка %d   Продажа %d    Есть %d",L"Buy %d   Sell %d   In stock %d"),fee(rate,black,false),fee(bid,black,true),w->store.stock[good]);
            if(pending && preview.world==w->id && preview.good==good){
                q.format(clearText,n.t(L"%ls %d ед.    Итого § %d",L"%ls %d units    Total § %d"),
                    preview.sale?n.t(L"Продать",L"Sell"):n.t(L"Купить",L"Buy"),preview.size,preview.total);
                if(preview.sale)q.format(clearText,n.t(L"Прибыль § %+lld",L"Profit § %+lld"),static_cast<long long>(preview.total-preview.basis));
                q.row({{ConfirmBuy,n.t(L"Подтвердить",L"Confirm")},{Forget,n.t(L"Отмена",L"Cancel")}});
            }else{
                bool banned=contraband(a,*w,good,v->hold.goods[good].empire);
                q.text(banned?n.t(L"Запрет. Нужен теневой покупатель",L"Banned. Use the black market"):marketReason(*w,good,n),banned?accent:muted);
                q.row({{Buy,n.t(L"Купить",L"Buy")},{Sell,n.t(L"Продать",L"Sell")},{AltMarket,n.t(L"Теневой",L"Black mkt"),black}});
                hint=black?n.t(L"Комиссия 18% за покупку, 16% за сбыт",L"Fees 18% to buy, 16% to sell"):n.t(L"Сначала увидишь расчёт всей партии",L"See the total before paying");
            }
            break;
        }
        case 1:{
            h.pick(a,n,q);product();
            if(!w || !w->store.date){
                q.text(n.t(L"Ещё нет котировки. Посети порт",L"No quote yet. Visit this port"),muted);
            }else{
                q.format(accent,n.t(L"Покупка § %d    Продажа § %d",L"Buy § %d    Sell § %d"),w->store.quoted[good],w->store.spread[good]);
                q.format(muted,n.t(L"Сводка на %u с   Давность %u с",L"Quote at %u s    Age %u s"),
                    w->store.date,b.second>w->store.date?b.second-w->store.date:0);
                if(units)q.format(clearText,n.t(L"Себестоимость единицы § %lld",L"Cost per unit § %lld"),
                    static_cast<long long>(v->hold.goods[good].basis/units));
                if(contraband(a,*w,good,v?v->hold.goods[good].empire:None))
                    q.format(accent,n.t(L"Запрещено    Досмотр %d%%",L"Banned    Inspection %d%%"),inspection(a,*w));
                else q.text(n.t(L"Разрешено",L"Legal cargo"),positive);
            }
            q.row({{SetCourse,n.t(L"Отметить",L"Mark")},{MarketView,n.t(L"Рынок",L"Market")}});
            if(current.inspected && current.caught)q.format(muted,n.t(L"Последний штраф § %d",L"Last fine § %d"),current.charge);
            break;
        }
        case 2:
            q.format(accent,L"%ls    %ls",goodName(good,n),amount);
            for(int j=0;j<3;j++){
                const wchar_t* numbers[]={L"1",L"2",L"3",L"4",L"5",L"6",L"7",L"8",L"9"};
                int first=j*3;q.row({{Digit+first+1,numbers[first]},{Digit+first+2,numbers[first+1]},{Digit+first+3,numbers[first+2]}});
            }
            q.row({{Forget,n.t(L"Стереть",L"Erase")},{Digit,L"0"},{Everything,n.t(L"Всё",L"All"),all}});
            q.row({{Less,L"−1"},{More,L"+1"},{Apply,n.t(L"Готово",L"Done")}});
            hint=n.t(L"Если места меньше, увидишь итог",L"Preview reflects available capacity");break;
        case 3:{
            h.pick(a,n,q);product();
            auto* start=a.worlds.get(from);auto* dest=a.worlds.get(to);
            q.format(positive,L"%.14ls   >   %.14ls",start?title(start,n):L"—",dest?title(dest,n):L"—");
            q.row({{FromPort,n.t(L"Отсюда",L"From here")},{ToPort,n.t(L"Сюда",L"To here")}});
            q.format(clearText,n.t(L"Судно %u   Рулевой %u   Трюм %d",L"Ship %u   Pilot %u   Hold %d"),idle?idle->id&65535u:0,pilot?pilot->id&65535u:0,idle?idle->room():0);
            q.row({{NextCarrier,n.t(L"Судно",L"Ship")},{ForwardPilot,n.t(L"Рулевой",L"Pilot")},{BeginRoute,n.t(L"Запуск",L"Start")}});
            hint=!co?n.t(L"Зарегистрируй компанию",L"Register your company first"):!pilot || !pilot->hire?
                n.t(L"Найми капитана в разделе соперников",L"Hire a captain under Rivals"):n.t(L"Судно и пилот должны быть рядом",L"Pilot and ship must share a berth");break;
        }
        case 4:
            if(!route || !route->alive()){q.text(n.t(L"Активных рейсов нет",L"No active routes"));break;}
            q.format(positive,L"%.14ls > %.14ls",title(a.worlds.get(route->from),n),title(a.worlds.get(route->current),n));
            q.format(clearText,L"%ls    %ls",phase(route->phase,n),obstacle(route->reason,n));
            q.format(clearText,n.t(L"%ls   В пути %d / %d   Рейсов %d",L"%ls   Carrying %d / %d   Trips %d"),goodName(route->good,n),route->left,route->size,route->trips);
            q.format(accent,n.t(L"Выручка %d    Затраты %d",L"Revenue %d    Costs %d"),route->income,route->cost);
            q.row({{LastRun,L"<"},{NextRun,L">"},{Detour,n.t(L"Обход",L"Detour"),route->divert!=0}});
            q.row({{Recall,n.t(L"Отозвать с грузом",L"Recall with cargo"),false,!route->recall}});
            hint=n.t(L"Доход приходит после разгрузки",L"Paid at delivery");break;
        case 5:
            h.funds(a,n,q);
            if(!co){
                q.text(n.t(L"У компании нет отдельного счёта.",L"Your company uses personal funds."));
                q.row({{Register,n.t(L"Зарегистрировать компанию",L"Register a company")}});break;
            }
            q.format(clearText,n.t(L"Заказы %d   Доля рынка %d%%",L"Trips %d   Market share %d%%"),co->trips,
                int(low(int64_t(100),int64_t(co->sold)*100/high(a.exchange.units,1))));
            q.format(clearText,n.t(L"Оборот § %d   Расход § %d",L"Sales § %d   Costs § %d"),co->revenue,co->expenses);
            if(auto* station=a.navy.stations.get(co->station))if(stationRights(a,*co,station->system))
                q.format(positive,n.t(L"Терминал   %.20ls",L"Terminal   %.20ls"),title(a.stars.get(station->system),n));
            q.row({{GrantStation,n.t(L"Назначить станцию",L"Assign station"),false,post && post->owner==c->id},{RevokeStation,n.t(L"Снять",L"Unassign")}});
            hint=n.t(L"Терминал снижает цену перевозки",L"A terminal reduces transport fees");break;
        case 6:
            q.row({{BackPrey,n.t(L"< Конвой",L"< Convoy")},{NextPrey,n.t(L"Конвой >",L"Convoy >")}});
            if(!r || r->load!=shipment || !pirateWork(a,*r)){
                q.text(n.t(L"Выбери другую партию",L"Select a new shipment"));break;
            }
            q.format(clearText,L"%.14ls > %.14ls",title(a.worlds.get(r->from),n),title(a.worlds.get(r->current),n));
            q.format(accent,n.t(L"%ls   Осталось %d    Изъять %d",L"%ls   Remaining %d   Take %d"),
                goodName(r->good,n),r->left,low(requested(),r->left));
            if(v)q.format(clearText,n.t(L"Срыв атаки %d%%   Места %d",L"Attack failure %d%%    Space %d"),risk(a,*r,*v),v->room());
            q.row({{Number,amount},{Rob,n.t(L"Сдача",L"Demand")},{Fire,n.t(L"Атака",L"Attack")}});
            q.row({{AttackRun,n.t(L"Послать эскадру сети",L"Send ring squadron"),false,ring && ring->member}});
            hint=n.t(L"Даже попытка повышает розыск",L"A failed attempt still raises bounty");break;
        case 7:
            q.row({{BackRing,n.t(L"< Сеть",L"< Ring")},{NextRing,n.t(L"Сеть >",L"Ring >")}});
            if(!ring){q.text(n.t(L"Ищи связи во внешних колониях",L"Find contacts beyond home"));break;}
            q.format(positive,n.t(L"Сеть %u   База %.20ls",L"Ring %u   Base %.20ls"),ring->id&65535u,title(a.worlds.get(ring->base),n));
            q.format(clearText,n.t(L"Доверие %+d   Работ %d   Потери %d",L"Trust %+d    Jobs %d    Losses %d"),ring->standing,ring->contracts,ring->loss);
            q.row({{TakeJob,n.t(L"Взять заказ",L"Accept job")},{ViewJob,n.t(L"Мой заказ",L"My job")}});
            q.row({{Join,n.t(L"Вступить",L"Join"),ring->member!=0},{Abandon,n.t(L"Выйти",L"Leave"),false,ring->member!=0}});
            q.row({{Hideout,n.t(L"База  § 4200",L"Base § 4200")},{EmptyHold,n.t(L"Взять добычу",L"Take loot")}});
            hint=n.t(L"Нужны независимость, заказ и доверие 10",L"Free captain, one job, 10 trust");break;
        case 8:
            product();
            q.format(positive,n.t(L"На судне %d   Свободно %d",L"Ship %d    Free space %d"),units,v?v->room():0);
            if(good<Spices){
                q.format(clearText,n.t(L"В штатном трюме %d",L"GA cargo hold %d"),quantity(good));
                q.row({{ReadGA,n.t(L"На судно",L"Load ship")},{WriteGA,n.t(L"В трюм GA",L"To GA cargo")}});
                hint=n.t(L"На судне груз хранится с корпусом",L"Stored goods stay with their ship");
            }else q.text(n.t(L"Этот товар хранится на судне",L"These goods only use ship storage"),muted);
            if(post && post->owner==a.player){
                q.format(accent,n.t(L"На станции %d",L"On station %d"),post->stores.goods[good].quantity);
                q.row({{EmptyHold,n.t(L"Получить со станции",L"Collect from station")}});
            }
            break;
        }
        n.end(q,hint);
    }
};
}
