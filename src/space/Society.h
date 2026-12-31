#pragma once
#include "Contracts.h"
namespace galaxy {
inline bool deliver(State&,Book&,Contract&,Officer&,Nav&);
inline const wchar_t* goodName(int,Nav&);
enum CouncilKey:int {
    PreviousJob=200,NextJob,AskMore,AcceptOffer,CarryOut,QuitJob,MarkWork,LastNews,NextNews,Link,Read,ShowOffer,
    PreviousAlarm,NextAlarm,Dispatch,HereAndNow,HandleInPerson,Respond,SelfService,ServiceOffice,
    Appoint,Discharge,Follow,PreviousDoctrine,NextDoctrine,AllowExpansion,Automatic,PlanGuard,PlanBuild,PlanSettle,CancelPlan,
    Gift,Peace,DeclareWar,Embargo,Ally,TradePact,Renounce,Union,Found,Notify,NewNeighbor,NewsFilter,LastAid,ReadAll,
    Cease,Policy,ChooseNation,AllNations,LastNotice,Creation,ShiftTarget,SendOfficer
};
inline const wchar_t* policyName(Doctrine value,Nav& n){
    return value==Doctrine::Defense?n.t(L"Оборона",L"Defense"):value==Doctrine::Expand?
        n.t(L"Экспансия",L"Expansion"):n.t(L"Развитие",L"Development");
}
inline const wchar_t* taskName(Order which,Nav& n){
    const wchar_t* ru[]={L"Ожидание",L"Оборона",L"Строительство",L"Колонизация",L"Ремонт",L"Помощь",L"Охрана",L"Вторжение",L"Патруль",L"Разведка"};
    const wchar_t* en[]={L"Idle",L"Defense",L"Construction",L"Settlement",L"Repair",L"Relief",L"Escort",L"Invasion",L"Patrol",L"Scouting"};
    return n.en?en[int(which)]:ru[int(which)];
}
inline const wchar_t* jobName(Job value,Nav& n){
    const wchar_t* ru[]={L"Доставка лекарств",L"Съёмка орбиты",L"Усиление обороны",L"Боевой рейд",L"Поиск обломков",L"Контрабанда",L"Пиратский рейд",L"Помощь колонии"};
    const wchar_t* en[]={L"Deliver medicine",L"Orbital survey",L"Reinforce defense",L"Battle raid",L"Recover wreckage",L"Smuggling",L"Raid a convoy",L"Colony relief"};
    return n.en?en[int(value)]:ru[int(value)];
}
inline const wchar_t* subject(Cause c,Nav& n){
    switch(c){
    case Cause::Contact:return n.t(L"Ищут капитана",L"Captain wanted");
    case Cause::Struggle:return n.t(L"Началась война",L"War declared");
    case Cause::Contract:return n.t(L"Договор закрыт",L"Contract closed");
    case Cause::Emergency:return n.t(L"Биологическая угроза",L"Biosphere alert");
    case Cause::Rescue:return n.t(L"Кризис предотвращён",L"Crisis averted");
    default:return explain(c,n.en);
    }
}
inline void settleRescue(Atlas& a,Book& b,World& w){
    auto* c=a.me();auto* j=c?a.jobs.get(c->job):nullptr;
    if(j && j->kind==Job::Humanitarian && j->at==w.id && w.event.contributed && j->claimed*5<=w.event.due)
        finish(a,b,*j,Result::Done,c->id);
}
struct Society {
    RivalScene visitors;
    Id alarmId=None,reading=None;
    int filter=0;
    void enter(State& a,Book& b,Nav& n){
        if(a.crew.size==1 && a.where()){
            if(auto* e=a.birthplace()){
                independent(a,*e,a.where()->id,b);independent(a,*e,a.where()->id,b);
            }
        }
        observeAlarms(a,b,n);
    }
    void leave(){visitors.leave();alarmId=reading=None;filter=0;}
    void observe(State& a,Book& b,Nav& n){
        visitors.update(a,b);
        if(!a.worlds.get(alarmId) || !a.worlds.get(alarmId)->event.live())
            alarmId=ptrId(a.worlds.cycle(None,1,[](World& w){return w.known && w.event.live();}));
    }
    void pulse(State& a,Book& b,Nav& n){
        emergencyStep(a,b,n);
        auto* captain=a.me();auto* current=captain?a.jobs.get(captain->job):nullptr;
        if(current && current->kind==Job::Humanitarian)if(auto* w=a.worlds.get(current->at))settleRescue(a,b,*w);
    }
    void round(State& a,Book& b){
        for(auto& d:a.pairs)if(d.expires && b.turn>=d.expires){
            d.status=Treaty::None;d.signedAt=b.turn;d.expires=0;
        }
        for(auto& x:a.powers){
            if(!x.alive)continue;
            policyStep(a,x,b);
            if(a.powers.size>1 && (x.id+b.turn)%4==0){
                auto* y=a.powers.cycle(x.id,1,[](const Empire& e){return e.alive && !e.grox;});
                if(b.turn%2==0)y=&a.powers[b.roll(a.powers.size)];
                if(y)diplomacy(a,x,*y,b);
            }
            if(x.id==a.origin || !x.automatic || x.grox || x.controlled)continue;
            if(x.debt>x.treasury+5000 && x.armed<3 && a.holding(x.id)>1)cap(x.collapse,1);
            else cap(x.collapse,-1);
            if(x.collapse>=20){
                for(auto& w:a.worlds)if(w.owner==x.id && !w.home && w.colony.loyalty<35){
                    if(secede(a,w,b,false)){x.collapse=0;break;}
                }
            }
        }
        contractStep(a,b);rivals(a,b);
    }
    bool visible(Atlas& a,News& item){
        if(filter==1 && item.read)return false;
        if(filter==2 && (item.job==None || !a.jobs.get(item.job) || !a.jobs.get(item.job)->active()))return false;
        if(filter==3){
            auto* p=a.worlds.get(item.where);
            if(!p || (p->owner!=ptrId(a.state()) && p->star!=a.system))return false;
        }
        return true;
    }
    News* selected(Atlas& a,int dir=0){
        int i=0;
        for(;i<a.published;++i)if(a.story(i)->id==reading)break;
        if(i==a.published)i=0;
        for(int j=0;j<a.published;j++){
            if(dir || j)i=wrap(i,a.published,dir<0?-1:1);
            auto* item=a.story(i);if(!item || !visible(a,*item))continue;
            reading=item->id;return item;
        }
        return nullptr;
    }
    void act(State& a,Book& b,Helm& h,Nav& n,int k){
        auto* x=a.sovereign();auto* other=h.peer(a);auto* world=h.target(a);auto* me=a.me();
        auto* j=h.order(a);auto* alarm=a.worlds.get(alarmId);auto* who=h.hire(a);
        switch(k){
        case PreviousJob:case NextJob:h.cycleJob(a,k==PreviousJob?-1:1);break;
        case AskMore:
            if(j && negotiate(a,*j,*me))n.ok();else n.say(L"Заказчик оставил прежнюю цену",L"Client kept the original price");break;
        case AcceptOffer:
            if(!j || !accept(a,b,*j,*me)){n.say(L"Уже занят или заказ недоступен",L"Already busy or unavailable");break;}
            a.tracking=j->id;track(a,a.worlds.get(j->at),n);break;
        case MarkWork:if(j)track(a,a.worlds.get(j->at),n);else n.missing();break;
        case CarryOut:
            if(!j || j->runner!=me->id || !j->active()){n.failed();break;}
            if(!possible(a,*j)){finish(a,b,*j,Result::Recalled);n.say(L"Цель отпала. Штрафа нет",L"Recalled without penalty");break;}
            if(j->kind==Job::Delivery || j->kind==Job::Smuggle){deliver(a,b,*j,*me,n);break;}
            if(j->kind==Job::Raid){n.focus(Markets,6);break;}
            if(j->kind==Job::Humanitarian){alarmId=j->at;n.focus(Deck,6);break;}
            if(!arrive(a,b,*j,*me))n.say(L"Проверь орбиту и вооружение",L"Check your orbit and armament");else n.ok();break;
        case QuitJob:
            if(!j || j->runner!=me->id || j->result!=Result::Taken){n.missing();break;}
            if(!possible(a,*j)){finish(a,b,*j,Result::Recalled);n.say(L"Отменено без штрафа",L"Cancelled without penalty");break;}
            if(h.ask(k,j->id,n) && finish(a,b,*j,Result::Deserted))n.say(L"Заказ отменён. Отношение −6",L"Cancelled. Reputation −6");break;
        case LastNews:case NextNews:selected(a,k==LastNews?1:-1);break;
        case ReadAll:for(int i=0;i<a.published;i++)a.story(i)->read=1;break;
        case NewsFilter:filter=wrap(filter,4);reading=None;break;
        case Link:case Read:case ShowOffer:{
            auto* item=selected(a);if(!item){n.missing();break;}
            item->read=1;
            if(k==Link){
                auto* dest=a.worlds.get(item->where);
                if(track(a,dest,n)){h.look(dest);n.focus(Deck,1);}
            }else if(k==ShowOffer){
                auto* open=a.jobs.get(item->job);
                if(open && Helm::offer(a,*open)){h.job=open->id;n.focus(Deck,3);}
                else n.say(L"Предложение уже закрыто",L"Offer already closed");
            }
            break;
        }
        case PreviousAlarm:case NextAlarm:
            alarmId=ptrId(a.worlds.cycle(alarmId,k==PreviousAlarm?-1:1,[](World& w){return w.known && w.event.live();}));break;
        case Dispatch:
            if(!alarm || !alarm->event.live()){n.missing();break;}
            if(relief(a,*alarm,b,true)){settleRescue(a,b,*alarm);n.ok();}
            else n.say(L"Прими задание GA и проверь деньги",L"Accept the GA mission and check funds");
            break;
        case HandleInPerson:
            if(alarm && alarm->event.live()){
                if(alarm->id==a.planet && alarm->event.mission==None && relief(a,*alarm,b,true,true)){
                    settleRescue(a,b,*alarm);n.ok();
                }else{alarm->event.manual=1;track(a,alarm,n);}
            }else n.missing();break;
        case Respond:
            if(!alarm || !alarm->event.live()){n.missing();break;}
            alarm->event.manual=0;alarm->colony.emergency=1;n.ok();break;
        case SelfService:if(world && a.rules(world->owner))world->colony.emergency=!world->colony.emergency;else n.failed();break;
        case Appoint:
            if(!who || who->hire || !who->alive || who->job!=None || who->assignment!=None || who->star!=a.system){n.busy();break;}
            if(!a.post(b,a.player,who->id,550,Bill::Career)){n.funds();break;}
            who->hire=1;who->serves=me->serves;who->duty=Duty::Hired;n.ok();break;
        case Discharge:
            if(!who || !who->hire || who->assignment!=None || who->pilot){n.busy();break;}
            who->hire=0;who->serves=None;who->duty=Duty::Free;n.ok();break;
        case PreviousDoctrine:case NextDoctrine:
            if(x)x->doctrine=Doctrine(wrap(int(x->doctrine),3,k==PreviousDoctrine?-1:1));else n.failed();break;
        case AllowExpansion:
            if(!x){n.failed();break;}
            x->expand=!x->expand;
            if(!x->expand && !x->plan.manual && x->plan.kind==Order::Settle)cancel(a,*x);
            break;
        case Automatic:
            if(x){x->automatic=!x->automatic;if(!x->automatic && !x->plan.manual)cancel(a,*x);}else n.failed();break;
        case CancelPlan:if(x)cancel(a,*x);else n.failed();break;
        case PlanGuard:case PlanBuild:case PlanSettle:
            if(!x || !world || !queue(a,*x,*world,k==PlanGuard?Order::Guard:k==PlanBuild?Order::Build:Order::Settle,
                k==PlanGuard?300:k==PlanBuild?350:2100,b,true))n.say(L"Проверь владение и казну",L"Check ownership and treasury");
            else n.say(L"Ручная цель закреплена",L"Manual order reserved");
            break;
        case Gift:{
            if(!other || other->grox){n.failed();break;}
            if(!a.post(b,a.player,other->id,500,Bill::Levy)){n.funds();break;}
            improve(a,*other,9);a.xp(1,1);n.ok();break;
        }
        case Peace:case DeclareWar:case Embargo:case Ally:case TradePact:case Renounce:{
            if(!other || !x || other->grox){n.failed();break;}
            Treaty kind=k==Peace?Treaty::Ceasefire:k==DeclareWar?Treaty::War:k==Embargo?Treaty::Embargo:
                k==Ally?Treaty::Ally:k==TradePact?Treaty::Trade:Treaty::None;
            if(k==DeclareWar && !h.ask(k,other->id,n))break;
            if(!agree(a,*x,*other,kind,k==DeclareWar?Motive::Invasion:k==TradePact?Motive::Trade:Motive::Peaceful,b)){
                n.say(L"Мешают отношения или прежний договор",L"Check relations and prior agreement");break;
            }
            a.xp(1,k==DeclareWar?0:3);n.ok();break;
        }
        case Union:
            if(!x || !other){n.failed();break;}
            if(h.ask(k,other->id,n)){
                if(unite(a,*x,*other,b))n.ok();
                else n.say(L"Нужны мир, союз и доверие 40",L"Requires peace, alliance and 40 trust");
            }break;
        case Found:if(!world)n.missing();else if(h.ask(k,world->id,n))foundRealm(a,*world,b,n);break;
        case ChooseNation:if(other){h.look(a.worlds.get(other->capital));track(a,h.target(a),n);}else n.missing();break;
        case ShowAlerts:n.focus(Deck,6);break;
        case ServiceOffice:n.focus(Deck,0);break;
        default:n.failed();break;
        }
    }
    void deck(State& a,Book& b,Helm& h,Nav& n,Sheet& q){
        auto* c=a.me();const wchar_t* hint=nullptr;
        switch(n.page){
        case 3:{
            auto* j=h.order(a);
            q.format(positive,n.t(L"Репутация %+d   Выполнено %d",L"Standing %+d   Completed %d"),c->standing,c->contracts);
            if(!j){q.text(n.t(L"Открытых предложений нет",L"No offers available"),muted);break;}
            auto* client=a.faction(j->sponsor);auto* dst=a.worlds.get(j->at);
            bool mine=j->runner==a.player && j->result==Result::Taken;
            q.format(accent,L"%ls   ·   § %d",jobName(j->kind,n),j->reward);
            q.format(clearText,L"%.14ls   >   %.14ls",title(client,n),title(dst,n));
            q.format(clearText,n.t(L"Осталось %u с   Статус   %ls",L"Time left %u s    %ls"),
                j->due>b.turn?(j->due-b.turn)*5:0,mine?n.t(L"Принят",L"Active"):n.t(L"Свободен",L"Open"));
            q.row({{PreviousJob,L"<"},{NextJob,L">"},{MarkWork,n.t(L"На карте",L"Mark")}});
            if(!mine)q.row({{AskMore,n.t(L"Торговаться",L"Negotiate"),false,!j->negotiated},{AcceptOffer,n.t(L"Принять",L"Accept"),false,c->job==None}});
            else q.row({{CarryOut,n.t(L"Выполнить",L"Complete")},{QuitJob,n.t(L"Отказ   −6",L"Abandon   −6")}});
            if(j->kind==Job::Delivery || j->kind==Job::Smuggle)q.format(muted,n.t(L"Доставить %d   ·   %ls",L"Deliver %d   ·   %ls"),j->quantity,goodName(j->good,n));
            else hint=j->kind==Job::War || j->kind==Job::Defense?n.t(L"Прибудь с вооружением к цели",L"Arrive with an armed ship"):
                n.t(L"Лети в систему, затем выполни заказ",L"Fly to target, then complete the job");break;
        }
        case 5:{
            auto* item=selected(a);
            const wchar_t* ru[]={L"Все",L"Новые",L"Заказы",L"Местные"};
            const wchar_t* en[]={L"All",L"Unread",L"Jobs",L"Local"};
            q.row({{LastNews,L"<"},{NextNews,L">"},{NewsFilter,n.en?en[filter]:ru[filter],filter!=0}});
            if(!item){q.text(n.t(L"В этой ленте пока тихо",L"No news here yet"),muted);break;}
            q.format(item->read?clearText:accent,n.t(L"%ls    %u с назад",L"%ls    %u s ago"),subject(item->cause,n),b.second-item->date);
            auto* w=a.worlds.get(item->where);auto* p=a.powers.get(item->actor);
            auto* aside=a.powers.get(item->subject);auto* job=a.jobs.get(item->job);
            if(p)q.format(clearText,L"%.16ls   %.15ls",title(p,n),aside?title(aside,n):L"");
            if(w)q.format(clearText,L"%.16ls   ·   %.14ls",systemName(a,w,n),title(w,n));
            if(item->cause==Cause::Accord && in(item->amount,0,5))q.text(relationName(Treaty(item->amount),n),positive);
            else if(job)q.format(muted,L"%ls   § %d",jobName(job->kind,n),job->reward);
            q.row({{Read,n.t(L"Прочесть",L"Read")},{Link,n.t(L"К месту",L"Locate"),false,w && !w->lost && w->known},
                {ShowOffer,n.t(L"Заказ",L"Job"),false,job && Helm::offer(a,*job)}});
            q.row({{ReadAll,n.t(L"Всё прочитано",L"Mark all read")},{ShowAlerts,n.t(L"Спасатели",L"Relief")}});
            if(item->job!=None && (!job || !job->active()))hint=n.t(L"Событие в архиве",L"Archived event");break;
        }
        case 6:{
            auto* w=a.worlds.get(alarmId);
            h.funds(a,n,q);
            if(w && w->event.live()){
                auto& e=w->event;
                q.format(accent,n.t(L"%.16ls   Угроза %d   Защита %d",L"%.16ls   Risk %d   Response %d"),title(w,n),e.risk,defenses(*w));
                q.format(muted,n.t(L"%ls    До потерь %u с",L"%ls    Damage in %u s"),
                    e.manual?n.t(L"Вручную",L"Personal"):e.status==Distress::Local?n.t(L"На месте",L"Local"):n.t(L"Нужна помощь",L"Distress"),
                    e.due>b.second?e.due-b.second:0);
                q.row({{PreviousAlarm,L"<"},{NextAlarm,L">"},{Respond,n.t(L"Местным",L"Local")}});
                q.format(clearText,n.t(L"Удалённая помощь    § %d",L"Remote response    § %d"),reliefCost(*w));
                q.row({{Dispatch,n.t(L"Оплатить",L"Send aid")},{HandleInPerson,n.t(L"Лично",L"In person"),e.manual!=0}});
                hint=n.t(L"Фоновое решение не даёт знака",L"No medal for unattended relief");
            }else{
                q.text(n.t(L"Нет открытых бедствий",L"No open emergencies"),positive);
                h.pick(a,n,q);
                if(auto* t=h.target(a)){
                    q.format(clearText,n.t(L"Местная защита %d / 100",L"Local response %d / 100"),defenses(*t));
                    q.row({{SelfService,n.t(L"Местная служба",L"Local response"),t->colony.emergency!=0,a.rules(t->owner)}});
                }
                hint=n.t(L"Лекарства и наука усиливают защиту",L"Medicine and research improve aid");
            }
            break;
        }
        case 7:{
            auto* who=h.hire(a);h.funds(a,n,q);
            if(!who){q.text(n.t(L"В системе пока нет капитанов",L"No other captains in this system"));break;}
            q.format(accent,n.t(L"Капитан %u   Ранг %d   Силы %d",L"Captain %u   Rank %d   Arms %d"),who->id&65535u,who->skill,who->armed);
            q.format(clearText,L"%.16ls    § %d",title(a.stars.get(who->star),n),who->wealth);
            if(auto* job=a.jobs.get(who->job))q.text(jobName(job->kind,n));
            else q.text(who->hire?n.t(L"На службе",L"In service"):n.t(L"Свободен",L"Available"),positive);
            q.row({{BackPilot,L"<"},{ForwardPilot,L">"}});
            q.row({{Appoint,n.t(L"Нанять   § 550",L"Hire   § 550"),false,!who->hire && who->job==None},
                {Discharge,n.t(L"Уволить",L"Dismiss"),false,who->hire && who->assignment==None}});
            hint=n.t(L"Наём доступен в одной системе",L"Hire in the same system");break;
        }
        }
        n.end(q,hint);
    }
    void panel(State& a,Book& b,Helm& h,Nav& n,Sheet& q){
        const wchar_t* ru[]={L"Политика",L"Дипломатия",L"Границы",L"Новая держава"};
        const wchar_t* en[]={L"Policy",L"Diplomacy",L"Borders",L"Found empire"};
        if(!n.start(q,n.en?en[limit(n.page,0,3)]:ru[limit(n.page,0,3)],4))return;
        auto* x=a.sovereign();auto* p=h.peer(a);auto* w=h.target(a);
        const wchar_t* hint=nullptr;
        switch(n.page){
        case 0:
            if(!x){
                q.text(n.t(L"Управление передано совету",L"Council in charge"),accent);
                if(auto* root=a.birthplace())q.text(policyName(root->doctrine,n));
                q.row({{ServiceOffice,n.t(L"Вернуться к управлению",L"Resume command")}});break;
            }
            q.format(positive,L"%.16ls     § %d",title(x,n),x->treasury);
            q.row({{PreviousDoctrine,L"<"},{NextDoctrine,L">"},{Automatic,policyName(x->doctrine,n),x->automatic!=0}});
            h.pick(a,n,q);
            q.row({{PlanGuard,n.t(L"Щит 300",L"Guard 300")},{PlanBuild,n.t(L"Рост 350",L"Grow 350")},{PlanSettle,n.t(L"Мир 2100",L"Settle 2100")}});
            q.format(accent,L"%ls   %ls   %.13ls",x->plan.manual?n.t(L"Вручную",L"Manual"):n.t(L"Совет",L"Council"),
                taskName(x->plan.kind,n),x->plan.to==None?L"":title(a.worlds.get(x->plan.to),n));
            q.row({{AllowExpansion,n.t(L"Автоколонии",L"Auto-expand"),x->expand!=0},{CancelPlan,n.t(L"Отменить",L"Cancel"),false,x->plan.kind!=Order::Stay}});
            hint=x->automatic?n.t(L"Совет следует выбранной политике",L"Council follows current policy"):n.t(L"Автоматические решения отключены",L"Automatic policy off");
            break;
        case 1:{
            h.nation(a,n,q);
            if(!p)break;
            auto* d=x?a.bond(x->id,p->id):nullptr;
            q.format(positive,n.t(L"%ls   Доверие %+d",L"%ls    Trust %+d"),relationName(d?d->status:Treaty::None,n),d?d->affinity:0);
            q.format(muted,n.t(L"Причина    %ls",L"Reason    %ls"),causeName(d?d->reason:Motive::Peaceful,n));
            q.row({{Gift,n.t(L"Дар 500",L"Gift 500")},{TradePact,n.t(L"Торговля",L"Trade")},{Ally,n.t(L"Союз",L"Alliance")}});
            q.row({{DeclareWar,n.t(L"Война",L"War")},{Peace,n.t(L"Мир",L"Peace")},{Embargo,n.t(L"Эмбарго",L"Embargo")}});
            q.row({{Renounce,n.t(L"Разорвать",L"Renounce")},{Union,n.t(L"Объединиться",L"Unite")}});
            hint=p->grox?n.t(L"Открой раздел Гроксов",L"Open Grox diplomacy"):
                x?n.t(L"Союз от 18 доверия, слияние от 40",L"Alliance at 18 trust, union at 40"):n.t(L"Для договоров нужно право командовать",L"Only rulers may sign treaties");break;
        }
        case 2:{
            h.nation(a,n,q);if(!p)break;
            int known=0;for(auto& it:a.stars)if(it.known && it.empire==p->id)known++;
            q.format(clearText,n.t(L"Известно систем %d   Розыск %d",L"Known systems %d   Wanted %d"),known,p->wanted);
            q.format(clearText,n.t(L"Политика    %ls",L"Policy    %ls"),policyName(p->doctrine,n));
            if(auto* home=a.worlds.get(p->capital))if(home->known){
                q.format(positive,n.t(L"Столица   %.19ls",L"Capital    %.19ls"),title(home,n));
                q.row({{ChooseNation,n.t(L"Отметить столицу",L"Mark capital")}});
            }
            if(auto* owner=a.powers.get(p->origin))q.format(muted,n.t(L"Происхождение   %.20ls",L"Origin   %.20ls"),title(owner,n));
            break;
        }
        case 3:{
            h.funds(a,n,q);h.pick(a,n,q);
            q.text(n.t(L"Независимый капитан   ·   § 8 000",L"Independent captain   ·   § 8,000"));
            q.text(n.t(L"Вся сумма станет казной.",L"The full payment forms the treasury."));
            bool ready=w && a.local(w) && a.context==1 && a.me()->duty==Duty::Free && w->habitat>0 && freeSite(a,*w);
            q.text(ready?n.t(L"Есть свободный мир",L"Unclaimed world available"):
                n.t(L"Нужна свободная система с T1+",L"Find an unclaimed system with T1+"),ready?positive:accent);
            q.row({{ServiceOffice,n.t(L"Служба",L"Service")},{Found,n.t(L"Основать",L"Found empire"),false,ready}});
            hint=n.t(L"Выбери мир с орбиты, вне поселения",L"Choose the world in system view");break;
        }
        }
        n.end(q,hint);
    }
};
}
