#pragma once
#include "Infrastructure.h"
namespace galaxy {
enum Colonial:int {
    LastUse=500,NextUse,Matters,Survey,FoundCity,Workshop,Repair,AutoPlan,AutoSell,Manual,ReserveDown,ReserveUp,
    LevyDown,LevyUp,Concede,Block,Secede,Recruit,SendCall,StopCall,SetWatch,Alert,DispatchFleet,AtColony,
    ChangeKind,UndoSite,FindPetition
};
struct ColonyOffice {
    GuardView local{};
    int kind=0,branch=0;
    Id last=None;
    void observe(State& a,Book& b,Nav& n){
        if(!stable())return;
        local.observe(a,b);
        auto* current=a.here();
        if(!current || current->id==last)return;
        last=current->id;
        if(current->colony.petition)n.say(L"Колония просит автономию",L"Colony requests autonomy");
    }
    void round(State& a,Book& b){
        for(auto& w:a.worlds)if(w.owned && !w.lost && w.usable()){
            auto* e=a.faction(w.owner);if(!e || e->grox)continue;
            auto& m=w.colony;
            if(m.escort!=None){
                auto* f=a.navy.fleets.get(m.escort);
                if(!f || f->manual || !f->active || f->to!=w.id || !f->living()){m.escort=m.requests=None;}
                else if(!m.damage && !w.event.live() && b.turn>m.lastRequest+6)freeCall(a,w);
            }
            if(m.emergency && (m.damage>25 || w.event.live()) && m.escort==None && b.turn>=m.lastRequest+3)summon(a,w,b);
            if((w.id+b.turn)%3==0){
                market(a,w,b);output(a,b,*e,w);surplus(a,b,w);politics(a,b,w,*e);
                if(m.autoBuild && !m.handsOff && !m.petition && w.owner==e->id && e->treasury>1100){
                    if(m.damage || m.broken)fix(a,b,w);
                    else if(m.use==Service::Yard && m.defenders<3 && a.planet!=w.id)garrison(a,w,b);
                    else if(m.site && m.facilities>=3*m.settlements && w.id!=a.planet && e->treasury>populationCost(w)+700)
                        expand(a,w,b);
                    else if(!growBuilding(a,b,w))facility(a,b,w,true);
                }
            }
            if(w.id!=a.planet && b.turn%9==0)if(auto* raw=native(a,&w))raw->mNumDefenderUFOs=m.defenders;
            if(w.event.status==Distress::Quiet || (w.event.closed && b.second>w.event.since+400)){
                if(w.known && m.damage>=45 && b.turn%14==0 && !w.event.live() && w.owner==a.origin)
                    alarm(a,w,b,nullptr,limit(40+m.damage/3,0,95));
            }
        }
    }
    void act(State& a,Book& b,Helm& h,Nav& n,int k){
        if(k==FindPetition){
            auto* candidate=a.worlds.cycle(h.world,1,[&](World& w){return w.known && a.rules(w.owner) && w.colony.petition;});
            if(candidate)h.look(candidate);else n.say(L"Нет открытых требований",L"No pending demands");return;
        }
        auto* w=h.target(a);
        if(!w || !a.rules(w->owner) || !w->usable()){n.say(L"Нужно право управлять колонией",L"Requires command of this colony");return;}
        auto& m=w->colony;auto* e=a.sovereign();
        switch(k){
        case LastUse:case NextUse:
            if(m.lastPaid==b.turn){n.busy();break;}
            if(!a.post(b,e->id,None,180,Bill::Construction)){n.funds();break;}
            m.use=Service(wrap(int(m.use),5,k==LastUse?-1:1));m.lastPaid=b.turn;
            b.record(Cause::Industry,e->id,w->id,int(m.use),Scope::Local);break;
        case Survey:if(survey(a,*w,branch++))n.ok();else n.say(L"Ищи равнину на поверхности колонии",L"Find flat land on this colony");break;
        case UndoSite:if(m.site>0){m.position[--m.site]={};m.available=m.site;}break;
        case FoundCity:
            if(a.planet==w->id){n.say(L"Поднимись на орбиту для основания",L"Return to orbit to found a city");break;}
            if(expand(a,*w,b))n.ok();else n.say(L"Проверь место, климат и бюджет",L"Check site, climate and treasury");break;
        case Workshop:if(facility(a,b,*w,false))n.ok();else n.failed();break;
        case Repair:if(fix(a,b,*w))n.ok();else n.failed();break;
        case AutoPlan:
            m.autoBuild=!m.autoBuild;if(m.autoBuild)m.handsOff=0;break;
        case Manual:m.handsOff=!m.handsOff;if(m.handsOff)m.autoBuild=0;break;
        case AutoSell:m.autoSell=!m.autoSell;break;
        case ReserveDown:case ReserveUp:cap(w->store.reserve[kind],k==ReserveDown?-1:1,storage(*w));break;
        case ChangeKind:kind=wrap(kind,Goods);break;
        case LevyDown:case LevyUp:m.dues=limit(m.dues+(k==LevyDown?-2:2),0,30);break;
        case Concede:
            m.autonomous=1;m.petition=0;m.unhappy=0;m.dues=low(9,m.dues);m.deadline=0;cap(m.loyalty,25);
            a.publish(b,Cause::Consent,e->id,w->id,1,a.next());n.ok();break;
        case Block:
            if(!m.petition || m.defenders<2 || !a.post(b,e->id,None,750,Bill::Supply)){n.failed();break;}
            m.petition=0;m.unhappy=4;cap(m.damage,10);cap(m.loyalty,-12);cap(m.defenders,-1,64);
            a.publish(b,Cause::Struggle,e->id,w->id,-12,a.next());n.ok();break;
        case Secede:
            if(h.ask(k,w->id,n)){
                if(secede(a,*w,b,true))n.ok();else n.say(L"Родину и последнюю систему не отделить",L"Home and final system are protected");
            }break;
        case Recruit:if(garrison(a,*w,b))n.ok();else n.say(L"Строй защитников с орбиты",L"Build defenders from orbit");break;
        case SendCall:if(summon(a,*w,b))n.ok();else n.say(L"Нет свободной эскадры",L"No fleet available");break;
        case StopCall:freeCall(a,*w);break;
        case SetWatch:m.emergency=!m.emergency;break;
        case Alert:n.focus(Deck,6);break;
        case DispatchFleet:n.focus(Operations);break;
        default:n.failed();break;
        }
    }
    void panel(State& a,Book& b,Helm& h,Nav& n,Sheet& q){
        const wchar_t* ru[]={L"Назначение",L"Новые города",L"Самоуправление",L"Автономия",L"Оборона"};
        const wchar_t* en[]={L"Specialization",L"New cities",L"Automation",L"Autonomy",L"Defense"};
        if(!n.start(q,n.en?en[limit(n.page,0,4)]:ru[limit(n.page,0,4)],5))return;
        h.pick(a,n,q);
        auto* w=h.target(a);
        if(!w || !a.rules(w->owner) || w->lost){
            q.text(n.t(L"Выбери колонию своей державы",L"Choose a world under your command"));
            q.row({{FindPetition,n.t(L"Требования автономии",L"Autonomy demands")}});
            n.end(q);return;
        }
        auto& m=w->colony;auto& depot=w->store;
        q.format(positive,n.t(L"Казна § %d    Поселений %d / %d",L"Treasury § %d   Cities %d / %d"),a.sovereign()->treasury,m.settlements,citySlots(*w));
        const wchar_t* hint=nullptr;
        switch(n.page){
        case 0:
            q.format(clearText,n.t(L"%ls    Предприятий %d",L"%ls    Facilities %d"),service(m.use,n),m.facilities);
            q.row({{LastUse,n.t(L"< Роль  § 180",L"< Role  § 180")},{NextUse,n.t(L"Роль >  § 180",L"Role >  § 180")}});
            q.format(clearText,n.t(L"Новое предприятие    § %d",L"Next facility    § %d"),newServiceCost(*w));
            q.row({{Workshop,n.t(L"Построить",L"Build")},{Repair,n.t(L"Ремонт",L"Repair"),false,m.damage>0 || m.broken>0}});
            hint=m.use==Service::Mine?n.t(L"Дополнительная пряность",L"Extra spice production"):
                m.use==Service::Science?n.t(L"Лекарства, открытия и помощь",L"Medicine, research and aid"):
                m.use==Service::Yard?n.t(L"Техника и скидка на оборону",L"Equipment and cheaper defense"):
                m.use==Service::Resort?n.t(L"Лояльность, доход и место для города",L"Loyalty, income and an extra city"):
                n.t(L"Базовый доход и пряность",L"Basic income and spice");
            break;
        case 1:
            q.format(clearText,n.t(L"Изучено площадок %d   Цена § %d",L"Surveyed sites %d    Cost § %d"),m.site,populationCost(*w));
            q.text(n.t(L"Осмотри местность с низкой высоты.",L"Survey terrain from low altitude."),muted);
            q.row({{Survey,n.t(L"Изучить",L"Survey"),false,w->id==a.planet},{UndoSite,n.t(L"Убрать метку",L"Undo marker"),false,m.site>0}});
            q.row({{FoundCity,n.t(L"Основать с орбиты",L"Found from orbit"),false,m.site>0 && m.settlements<citySlots(*w)}});
            hint=protectedPlace(*w)?n.t(L"Родные миры защищены",L"Homeworlds are protected"):n.t(L"Подойдёт ровный участок вдали от города",L"Find flat land away from another city");break;
        case 2:
            q.row({{AutoPlan,n.t(L"Развитие",L"Build"),m.autoBuild!=0},{Manual,n.t(L"Вручную",L"Manual"),m.handsOff!=0},
                {AutoSell,n.t(L"Излишки",L"Surplus"),m.autoSell!=0}});
            q.format(clearText,n.t(L"%ls   Склад %d   Резерв %d",L"%ls    Stock %d    Keep %d"),
                goodName(kind,n),depot.stock[kind],depot.reserve[kind]);
            q.row({{ChangeKind,n.t(L"Товар",L"Goods")},{ReserveDown,L"−1"},{ReserveUp,L"+1"}});
            q.format(muted,n.t(L"Ущерб %d%%   Ремонт § %d",L"Damage %d%%    Repair § %d"),m.damage,low(m.damage,20)*5+80);
            q.row({{Repair,n.t(L"Заказать ремонт",L"Order repairs"),false,m.damage>0 || m.broken>0}});
            hint=n.t(L"Автопродажа берёт избыток пряности",L"Auto-sales use only surplus spice");break;
        case 3:{
            q.format(m.petition?accent:positive,n.t(L"Лояльность %d%%   Сбор %d%%",L"Loyalty %d%%    Tax %d%%"),m.loyalty,m.dues);
            if(m.petition)q.format(accent,n.t(L"Требуют автономию   Осталось %u с",L"Autonomy demand    %u s left"),m.deadline>b.turn?(m.deadline-b.turn)*5:0);
            else q.text(m.autonomous?n.t(L"Автономия. Половина взноса",L"Autonomous. Half tax due"):
                n.t(L"Сборы свыше 17% вызывают протест",L"Taxes above 17% provoke unrest"));
            q.row({{LevyDown,L"−2%"},{LevyUp,L"+2%"},{FindPetition,n.t(L"Споры",L"Disputes")}});
            q.row({{Concede,n.t(L"Уступить",L"Concede"),false,!m.autonomous},{Block,n.t(L"Силой 750",L"Force 750"),false,m.petition!=0}});
            q.row({{Secede,n.t(L"Отделить всю систему",L"Release entire system"),false,!protectedPlace(*w)}});
            hint=n.t(L"Все планеты системы получат нового главу",L"All planets change ruler together");break;
        }
        case 4:
            q.format(clearText,n.t(L"Защитники %d   Ущерб %d%%",L"Defenders %d    Damage %d%%"),m.defenders,m.damage);
            q.format(muted,n.t(L"Защитник § %d    Служба %d",L"Defender § %d    Readiness %d"),m.use==Service::Yard?220:350,defenses(*w));
            q.row({{Recruit,n.t(L"Построить",L"Build")},{SetWatch,n.t(L"Автопомощь",L"Auto-help"),m.emergency!=0}});
            q.row({{SendCall,n.t(L"Вызвать флот",L"Call fleet"),false,m.escort==None},{StopCall,n.t(L"Отмена",L"Cancel"),false,m.escort!=None}});
            q.row({{Alert,n.t(L"Бедствия",L"Relief")},{DispatchFleet,n.t(L"Флот",L"Fleet")}});
            hint=m.escort==None?n.t(L"Доступен ближайший свободный флот",L"Calls nearest available fleet"):n.t(L"Помощь уже направлена",L"Help dispatched");break;
        }
        n.end(q,hint);
    }
    void pin(State& a,Helm& h,sheets::Native& root,sheets::Markers& pins,Nav& n){
        if(n.area!=Colonies || n.page!=1)return;
        auto* w=h.target(a);if(!w || w->id!=a.planet)return;
        for(int i=0;i<w->colony.site;++i)pins.label(root,w->colony.position[i],n.t(L"Место города",L"City site"),positive);
    }
};
}
