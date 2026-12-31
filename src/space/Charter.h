#pragma once
#include "Helm.h"
namespace galaxy {
inline const wchar_t* duty(Duty value,Nav& n){
    const wchar_t* ru[]={L"Глава державы",L"Служба",L"Независимый",L"Наёмник"};
    const wchar_t* en[]={L"Ruler",L"Officer",L"Independent",L"Mercenary"};
    return n.en?en[int(value)]:ru[int(value)];
}
inline const wchar_t* relationName(Treaty t,Nav& n){
    const wchar_t* ru[]={L"Нейтралитет",L"Торговля",L"Союз",L"Перемирие",L"Война",L"Эмбарго"};
    const wchar_t* en[]={L"Neutral",L"Trade",L"Alliance",L"Truce",L"War",L"Embargo"};
    return n.en?en[int(t)]:ru[int(t)];
}
inline const wchar_t* causeName(Motive m,Nav& n){
    const wchar_t* ru[]={L"Переговоры",L"Спорная граница",L"Разные цели",L"Поддержка союзника",L"Обмен",L"Оскорбление",L"Потери",L"Отношение к Гроксам",L"Закон",L"Пиратство",L"Вторжение",L"Спасение",L"Отделение",L"Долг"};
    const wchar_t* en[]={L"Negotiation",L"Border dispute",L"Diverging goals",L"Backing an ally",L"Trade",L"Insult",L"Losses",L"Grox policy",L"Law",L"Piracy",L"Invasion",L"Rescue",L"Secession",L"Debt"};
    return n.en?en[int(m)]:ru[int(m)];
}
inline void improve(Atlas& a,Empire& e,int amount){
    e.opinion=limit(e.opinion+amount,-100,100);
    auto* us=a.state();if(!us || us==&e)return;
    auto* d=a.bond(us->id,e.id,true);if(d)d->affinity=limit(d->affinity+amount,-100,100);
}
inline bool changeRole(Atlas& a,Book& b,Empire* group,Duty next,Nav& n,bool granted=false){
    auto* officer=a.me();auto* prior=a.state();
    if(!officer || !officer->alive || !avatar() || !crown() ||
       crown()->GetEmpireID()!=a.accounts.purse || a.passport!=player()->mUniqueGameID){n.failed();return false;}
    if(officer->job!=None){n.say(L"Сначала сдай или отмени заказ",L"Finish or cancel the current contract");return false;}
    if(next==Duty::Free)group=nullptr;
    if(next==officer->duty && prior==group)return false;
    if(!granted){
        if(a.context==2 || a.context<0 || !a.where()){
            n.say(L"Сначала войди в мирную систему",L"Enter a peaceful system first");return false;
        }
        auto* port=a.faction(a.where()->empire);
        if(port && (port->wanted>30 || (prior && a.atWar(port->id,prior->id)))){
            n.say(L"Здесь нельзя сменить службу",L"Cannot resign in hostile space");return false;
        }
    }
    if(next!=Duty::Free){
        if(!group || !group->alive || !group->known || group->wanted>20 || group->opinion<-10 ||
           (prior && a.atWar(prior->id,group->id))){n.failed();return false;}
        if(next==Duty::Ruler && !granted && (!group->controlled || (group->authority!=None && group->authority!=a.player))){
            n.say(L"Нет права на возвращение к власти",L"No claim to this command");return false;
        }
    }
    Id old=officer->serves;
    if(prior && prior->authority==a.player){
        prior->authority=None;
        // Already approved orders stay with their fleet until resolved.
        prior->automatic=1;
    }
    officer->duty=next;officer->serves=ptrId(group);
    if(next==Duty::Ruler){group->authority=a.player;group->controlled=1;}
    b.record(Cause::Accord,officer->id,officer->serves,int(next),Scope::Private,old);
    n.ok();return true;
}
inline const wchar_t* expense(Bill kind,Nav& n){
    const wchar_t* ru[]={L"Торговля",L"Строительство",L"Помощь",L"Заказ",L"Служба",L"Взнос",L"Возврат",
        L"Корабль",L"Пиратство",L"Производство",L"Снабжение",L"Находка",L"Экспедиция",L"Климат",L"Лаборатория",
        L"Совет",L"Наследие",L"Страховка",L"Ремонт",L"Спасение",L"Пошлина"};
    const wchar_t* en[]={L"Trade",L"Construction",L"Relief",L"Contract",L"Service",L"Contribution",L"Reversal",
        L"Ship",L"Piracy",L"Production",L"Supplies",L"Salvage",L"Expedition",L"Climate",L"Laboratory",L"Council",
        L"Legacy",L"Insurance",L"Repair",L"Rescue",L"Toll"};
    return n.en?en[int(kind)]:ru[int(kind)];
}
enum CharterKey:int {
    Resign=100,OfficerService,Mercenary,Resume,BackOrigin,NextOrigin,Give,BackBill,ForwardBill,
    FleetOffice,NavHome,ShowPolitics,ShowMarket,ShowAlerts,Reform,Resettle,OtherState,LastState
};
struct Charter {
    nations::State* previous=nullptr;
    int premise=0,local=0,bill=0;
    void enter(nations::State& old){previous=&old;premise=local=bill=0;}
    bool begin(Atlas& a,Book& b){
        if(!stable())return false;
        if(!previous)return a.spaceReady && syncIn(a);
        if(!establish(a,*previous,b))return false;
        previous=nullptr;return syncIn(a);
    }
    Empire* returnTo(Atlas& a){
        auto* p=a.powers.get(a.origin);if(!p)return nullptr;
        auto* owned=a.powers.cycle(p->id,1,[&](Empire& x){return x.alive && x.controlled && x.id!=p->id;});
        return premise && owned?owned:a.faction(a.origin);
    }
    Account* recent(Atlas& a,int pos){
        auto& f=a.accounts;auto* self=a.sovereign();
        for(int i=0;i<f.count;++i){
            auto& op=f.last[(f.cursor+127-i)%128];
            if(op.from!=a.player && op.to!=a.player && (!self || (op.from!=self->id && op.to!=self->id)))continue;
            if(pos--==0)return &op;
        }
        return nullptr;
    }
    void act(Atlas& a,Book& b,Helm& h,Nav& n,int k){
        switch(k){
        case Resign:changeRole(a,b,nullptr,Duty::Free,n);break;
        case OfficerService:changeRole(a,b,h.peer(a),Duty::Officer,n);break;
        case Mercenary:changeRole(a,b,h.peer(a),Duty::Hired,n);break;
        case Resume:changeRole(a,b,returnTo(a),Duty::Ruler,n);break;
        case BackOrigin:case NextOrigin:premise=!premise;break;
        case LastState:case OtherState:local=wrap(local,a.globe.size,k==LastState?-1:1);break;
        case Give:
            if(!a.sovereign()){n.failed();return;}
            if(!a.post(b,a.player,a.sovereign()->id,1000,Bill::Levy)){n.funds();return;}
            n.ok();bill=0;break;
        case BackBill:bill=high(0,bill-1);break;
        case ForwardBill:if(recent(a,bill+1))++bill;break;
        case FleetOffice:n.focus(Operations);break;
        case NavHome:n.focus(Deck,4);break;
        case ShowPolitics:n.focus(Council);break;
        case ShowMarket:n.focus(Markets);break;
        case ShowAlerts:n.focus(Deck,6);break;
        default:n.failed();break;
        }
    }
    void panel(Atlas& a,Book& b,Helm& h,Nav& n,Sheet& q){
        auto* c=a.me();auto* own=a.state();auto* root=a.powers.get(c->birth);
        auto* home=a.worlds.get(a.home);
        const wchar_t* hint=nullptr;
        switch(n.page){
        case 0:{
            q.format(positive,n.t(L"%ls   ·   Ранг %d",L"%ls   ·   Rank %d"),duty(c->duty,n),c->skill);
            q.format(clearText,n.t(L"Происхождение   %.21ls",L"Birthplace   %.21ls"),title(root,n));
            if(own)q.format(clearText,n.t(L"Служба   %.23ls",L"Service   %.23ls"),title(own,n));
            h.funds(a,n,q);
            h.nation(a,n,q);
            q.row({{OfficerService,n.t(L"Служить",L"Serve")},{Mercenary,n.t(L"Наём",L"Hire out")},{Resign,n.t(L"Выйти",L"Resign"),false,c->duty!=Duty::Free}});
            q.row({{BackOrigin,L"<"},{Resume,n.t(L"Возглавить",L"Lead")},{NextOrigin,L">"}});
            if(auto* p=returnTo(a))q.format(muted,n.t(L"Право на власть   %.19ls",L"Claim   %.19ls"),title(p,n));
            break;
        }
        case 1:{
            h.pick(a,n,q);
            auto* p=h.target(a);auto* g=a.host(p);
            if(p && g && g->known){
                if(p->owner!=None)q.format(clearText,n.t(L"Владелец   %.23ls",L"Ruler   %.23ls"),title(a.faction(p->owner),n));
                else q.text(p->protectedWorld()?n.t(L"Охраняемый мир",L"Protected world"):n.t(L"Нет космического владельца",L"No spacefaring owner"));
                q.format(clearText,n.t(L"До звезды %.1f    Орбита %u",L"Distance %.1f    Orbit %u"),distance(a,a.system,g->id),(p->key>>24)+1);
                q.format(muted,L"X %.1f     Y %.1f     Z %.1f",g->pos.x,g->pos.y,g->pos.z);
            }
            q.row({{SetCourse,n.t(L"Отметить",L"Mark")},{Destination,n.t(L"К метке",L"Target")},{DropCourse,n.t(L"Снять",L"Clear")}});
            q.row({{HomeBase,n.t(L"Домой",L"Home")},{NavHome,n.t(L"Страны",L"Nations")},{ShowMarket,n.t(L"Рынок",L"Market")}});
            if(a.objective!=None)q.format(positive,n.t(L"Путь к   %.14ls   ·   %.14ls",L"Route   %.14ls   ·   %.14ls"),systemName(a,a.worlds.get(a.objective),n),title(a.worlds.get(a.objective),n));
            hint=n.t(L"Лети по карте штатным управлением",L"Use the galaxy map to fly there");break;
        }
        case 2:{
            h.funds(a,n,q);
            if(!recent(a,bill))bill=0;
            if(auto* op=recent(a,bill)){
                bool personal=op->from==a.player || op->to==a.player;
                bool out=personal?op->from==a.player:op->from==a.sovereign()->id;
                q.format(accent,n.t(L"%ls   ·   %ls",L"%ls   ·   %ls"),personal?n.t(L"Личный счёт",L"Personal"):n.t(L"Казна",L"Treasury"),expense(op->reason,n));
                q.format(clearText,n.t(L"Сумма %+d   ·   %u с назад",L"Amount %+d   ·   %u s ago"),out?-op->amount:op->amount,b.second-op->when);
                q.row({{ForwardBill,n.t(L"Раньше",L"Older")},{BackBill,n.t(L"Позже",L"Newer")}});
            }else q.text(n.t(L"Операций пока нет",L"No transactions yet"),muted);
            q.row({{Give,n.t(L"Внести в казну   § 1 000",L"Contribute to treasury   § 1,000"),false,a.sovereign()!=nullptr}});
            hint=n.t(L"В магазинах GA платит капитан",L"GA stores charge the captain");break;
        }
        case 4:{
            q.format(positive,L"%.18ls   ·   %.15ls",title(home,n),title(root,n));
            if(!a.globe.size){
                q.text(n.t(L"Начало прямо в Космосе",L"Direct space start"));
                q.text(n.t(L"Нет записей о ранних государствах",L"No prior nation records"),muted);
            }else{
                auto& before=a.globe[local];
                q.format(accent,L"%d / %d    %.21ls",local+1,a.globe.size,before.title[0]?before.title:n.t(L"Страна",L"Nation"));
                q.format(clearText,n.t(L"Городов %d   Столица № %u",L"Cities %d   Capital no. %u"),before.cities,before.capital);
                q.format(clearText,n.t(L"Казна при запуске § %d",L"Treasury at launch § %d"),before.wealth);
                q.text(before.representative?n.t(L"Представляет планету",L"Represents this world"):nations::clause(n,nations::Agreement(before.stance)));
                q.row({{LastState,n.t(L"< Страна",L"< Nation")},{OtherState,n.t(L"Страна >",L"Nation >")}});
            }
            q.row({{GoalAtHome,n.t(L"Отметить родной мир",L"Mark homeworld")}});
            hint=n.t(L"Состав стран в день запуска",L"Nations on launch day");break;
        }
        default:break;
        }
        n.end(q,hint);
    }
};
}
