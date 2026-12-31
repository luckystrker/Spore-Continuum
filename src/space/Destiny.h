#pragma once
#include "Works.h"

namespace galaxy {
inline const wchar_t* pathName(Pathway k,Nav& n){
    const wchar_t* ru[]={L"Свой путь",L"Симбиоз",L"Синтез"};
    const wchar_t* en[]={L"Unchanged",L"Symbiosis",L"Synthesis"};
    return n.en?en[int(k)]:ru[int(k)];
}
inline const wchar_t* endingName(Finale k,Nav& n){
    const wchar_t* ru[]={L"Открытая история",L"Хранители",L"Общее небо",L"Тишина у ядра",L"Дальние берега"};
    const wchar_t* en[]={L"Open story",L"Keepers",L"Shared sky",L"Quiet at the core",L"Distant shores"};
    return n.en?en[int(k)]:ru[int(k)];
}
inline int preserves(State& s){int n=0;for(auto& it:s.life.parks)if(it.active)++n;return n;}
inline bool eligible(State& s,Finale ending){
    switch(ending){
    case Finale::Keeper:return preserves(s)>=2 && s.life.catalog.size>=6;
    case Finale::Unifier:return s.age.house.united && s.age.house.size(true)>=3;
    case Finale::Envoy:return s.front.result==AccordType::Truce || s.front.result==AccordType::Partners || s.front.result==AccordType::Surrender;
    case Finale::Explorer:return s.front.conclusion && s.age.jumps;
    default:return false;
    }
}
inline const wchar_t* endingTest(Finale k,Nav& n){
    switch(k){
    case Finale::Keeper:return n.t(L"Два заповедника и шесть видов",L"Two reserves and six species");
    case Finale::Unifier:return n.t(L"Три участника общего союза",L"Three members of the union");
    case Finale::Envoy:return n.t(L"Разреши конфликт с Гроксами",L"Resolve the Grox conflict");
    case Finale::Explorer:return n.t(L"Передача с Земли и рейс через врата",L"Earth message and a gate trip");
    default:return n.t(L"Свободная игра",L"Free play");
    }
}
inline bool ending(State& s,Book& b,Finale which){
    auto& a=s.age;
    if(!eligible(s,which) || a.ended || b.game==None || s.passport!=b.game || !s.me())return false;
    a.ending=which;a.ended=1;a.achieved=b.turn;a.finalGame=b.game;a.declined=0;
    b.record(Cause::Ending,s.player,b.game,int(which),Scope::Private,s.next());return true;
}
inline bool ascend(State& s,Book& b,Pathway next,Key body){
    auto& a=s.age;auto* e=s.sovereign();
    if(!e || e->id!=a.owner || !s.me() || a.path==next || s.passport!=b.game)return false;
    if(next!=Pathway::Original){
        if(!body.ok() || (next==Pathway::Symbiosis && s.life.catalog.size<3) ||
           (next==Pathway::Synthetic && !a.construction && !s.navy.post(s.system)))return false;
        if(!s.post(b,e->id,None,9000,Bill::Industry))return false;
    }
    a.path=next;a.newForm=next==Pathway::Original?Key{}:body;
    // The change belongs to current institutions. Saved ancestors, design
    // keys of the original biological line, office IDs and votes stay intact.
    e->species=next==Pathway::Original?a.original:body;
    a.after=b.turn+6;
    b.record(Cause::Origin,e->id,body.instance,int(next),Scope::Private,s.next());
    return true;
}
inline void adaptation(State& s,Book& b){
    auto& a=s.age;auto* nation=s.sovereign();
    if(a.path==Pathway::Original || !nation || nation->id!=a.owner || b.turn<a.after)return;
    a.after=b.turn+6;
    if(a.path==Pathway::Symbiosis){
        for(auto& h:s.life.herds)if(h.planted && h.count && !h.extinct){
            auto* p=s.worlds.get(h.world);
            if(!p || p->protectedWorld() || (p->owner!=nation->id && !s.life.park(p->id)))continue;
            cap(h.fitness,6);cap(h.count,1,2000);
            if(p->owner==nation->id && p->event.live())cap(p->event.risk,-5);
        }
    }else{
        auto* v=s.navy.flying();
        if(v && v->owner==s.player){cap(v->health,3,100);cap(v->energy,8,v->maxEnergy());}
        for(auto& ship:s.navy.ships)if(ship.alive && ship.owner==s.player && ship.id!=s.navy.active && ship.idle())cap(ship.health,4,100);
    }
}
enum AgeAction:int {ZScenario=1350,ZPermit,ZTogether,ZMoment,ZClear,ZInvest,ZFollow,ZFund,ZChoose,ZPair,ZSwitch,ZJump,ZForge,ZCreate,
    ZInvite,ZLeave,ZRemove,ZProposal,ZVote,ZAccept,ZReject,ZNextMember,ZNextLaw,ZPick,ZAdapt,ZRestore,ZEnding,ZSeal,
    ZContinue,ZChild,ZResign,ZLink,ZCouncil,ZHome,ZFound,ZDeclaration,ZAgree,ZAfter,ZRetire};
struct Destiny {
    GateNetwork network;
    State* current=nullptr;
    int wave=0;
    TreatyLaw law=TreatyLaw::Passage;
    Pathway path=Pathway::Symbiosis;
    Finale finale=Finale::Keeper;
    Id member=None,lastPlanet=None;
    void leave(){if(current)network.detach(*current);current=nullptr;lastPlanet=member=None;}
    void observe(State& s,Book& b,Nav& n){
        if(!current){
            current=&s;lastPlanet=None;
            prepareAge(s,b);
            for(auto& h:s.age.artificial)recheckWorld(s,h);
        }
        if(s.planet!=lastPlanet){
            lastPlanet=s.planet;
            if(auto* h=s.age.built(s.system))if(h->world==s.planet)recheckWorld(s,*h);
        }
        network.update(s,b,n);
    }
    void round(State& s,Book& b){govern(s,b);riskTurn(s,b);adaptation(s,b);}
    void act(State& s,narrative::Threads& clue,Book& b,Helm& helm,Nav& n,int k){
        auto& a=s.age;auto& d=a.waves[wave];auto& u=a.house;
        auto* e=s.sovereign();auto* peer=helm.peer(s);auto* p=helm.target(s);
        auto* g=p?a.gate(p->star):nullptr;
        switch(k){
        case ZScenario:wave=wrap(wave,3);return;
        case ZPermit:
            d.allowed=!d.allowed;if(!d.allowed)resolveDanger(s,b,d,false,true);else d.again=b.turn+1;return;
        case ZTogether:
            a.combined=!a.combined;
            if(!a.combined){
                bool keep=false;for(auto& x:a.waves)if(x.ongoing){if(keep)resolveDanger(s,b,x,false,true);keep=true;}
            }
            return;
        case ZMoment:a.delay=wrap(a.delay,3);a.when=b.turn;return;
        case ZClear:
            for(auto& x:a.waves){x.allowed=0;resolveDanger(s,b,x,false,true);}n.ok();return;
        case ZInvest:reinforce(s,b,d,n);return;
        case ZFollow:
            if(d.ongoing){auto* w=s.worlds.get(d.world);helm.look(w);track(s,w,n);}else n.missing();return;
        case ZFund:
            if(!p || !e){n.missing();return;}
            if(e->treasury<funding(g?g->step:0)){n.funds();return;}
            if(!constructGate(s,b,*p))n.say(L"Нужна своя колония и готовый этап",L"Need your colony and a ready phase");
            else n.ok();return;
        case ZChoose:
            if(!g || !e || e->id!=g->owner || !gateLive(s,*g)){n.missing();return;}
            a.node=g->id;n.say(L"Выбери другую систему для пары",L"Choose another system to pair");return;
        case ZPair:if(connectGate(s,a.gates.get(a.node),g))n.ok();else n.failed();return;
        case ZSwitch:
            if(!g || g->step<3 || !s.rules(g->owner)){n.failed();return;}
            if(g->running)suspendGate(s,*g);
            else if(permits(s,*g))g->running=1;else n.failed();
            return;
        case ZJump:
            if(g && queueJump(s,*g,b))n.say(L"Проверяю выход",L"Checking the exit");
            else n.say(L"На карте подлети к своим вратам",L"Approach your gate in galaxy view");
            return;
        case ZForge:
            if(!p || !profile::session.practice){n.failed();return;}
            if(!helm.ask(k,p->id,n))return;
            if(!habitatProject(s,b,*p)){n.say(L"Нет безопасной свободной орбиты",L"No safe orbit available");return;}
            if(auto* h=a.built(p->star))helm.look(s.worlds.get(h->world));
            n.ok();return;
        case ZLink:
            if(p)if(auto* body=a.built(p->star))if(!body->blocked){
                helm.look(s.worlds.get(body->world));track(s,helm.target(s),n);return;
            }
            n.missing();return;
        case ZFound:
            if(e && enrollMember(s,b,*e,u.size()==0))n.ok();else n.failed();return;
        case ZInvite:
            if(e && peer && u.includes(e->id) && enrollMember(s,b,*peer,false))n.ok();
            else n.say(L"Нужен мир и доверие от 18 или союз",L"Need peace and trust 18 or alliance");return;
        case ZLeave:
            if(e && helm.ask(k,e->id,n)){if(leaveHouse(s,b,e->id))n.ok();else n.failed();}return;
        case ZRemove:
            if(peer && helm.ask(k,peer->id,n)){if(leaveHouse(s,b,peer->id,true))n.ok();else n.failed();}return;
        case ZNextLaw:if(!u.pending)law=TreatyLaw(wrap(int(law),4));return;
        case ZProposal:case ZDeclaration:
            if(e && openPoll(s,b,e->id,k==ZDeclaration?TreatyLaw::Union:law,ptrId(peer))){
                n.focus(Future,4);n.say(L"Голосование открыто",L"Voting open");}else n.failed();return;
        case ZAccept:case ZReject:
            if(e && vote(s,e->id,k==ZAccept)){countPoll(s,b);n.ok();}else n.failed();return;
        case ZNextMember:
            member=ptrId(u.members.cycle(member,1,[](Membership& m){return m.active!=0;}));return;
        case ZResign:if(e && charterExit(s,b,e->id))n.ok();else n.failed();return;
        case ZCouncil:n.focus(Future,4);return;
        case ZPick:path=path==Pathway::Symbiosis?Pathway::Synthetic:Pathway::Symbiosis;return;
        case ZAdapt:case ZRestore:{
            if(!e || !helm.ask(k,e->id,n))return;
            Key model=availableDesign(b,Type::Species);
            if(!model.ok())model=availableDesign(b,Type::Body);
            if(!model.ok())model=a.original;
            if(ascend(s,b,k==ZRestore?Pathway::Original:path,model))n.ok();else n.failed();return;
        }
        case ZEnding:finale=Finale(1+wrap(int(finale)-1,4));return;
        case ZSeal:if(!helm.ask(k,Id(finale),n))return;if(ending(s,b,finale))n.ok();else n.failed();return;
        case ZContinue:a.declined=1;n.focus(Deck);return;
        case ZChild:n.focus(Life,7);return;
        case ZHome:helm.look(s.worlds.get(s.home));n.focus(Deck,4);return;
        }
    }
    void panel(State& s,narrative::Threads& clue,Book& b,Helm& helm,Nav& n,Sheet& q){
        auto& a=s.age;auto& d=a.waves[wave];auto& u=a.house;
        auto* e=s.sovereign();auto* peer=helm.peer(s);auto* p=helm.target(s);
        auto* g=p?a.gate(p->star):nullptr;
        bool inside=e && u.includes(e->id);
        const wchar_t* ru[]={L"Угрозы",L"Звёздные врата",L"Новая орбита",L"Федерация",L"Законы",L"Вознесение",L"Итог истории",L"Общее небо"};
        const wchar_t* en[]={L"Threats",L"Stargates",L"New orbit",L"Federation",L"Laws",L"Ascension",L"Story ending",L"Shared sky"};
        if(!n.start(q,n.en?en[limit(n.page,0,7)]:ru[limit(n.page,0,7)],8))return;
        const wchar_t* hint=nullptr;
        switch(n.page){
        case 0:{
            const wchar_t* wait[]={n.t(L"Сразу",L"Now"),n.t(L"Через 30",L"After 30"),n.t(L"Через 120",L"After 120")};
            q.row({{ZScenario,dangerName(wave,n)},{ZPermit,d.allowed?n.t(L"Разрешено",L"Allowed"):n.t(L"Выключено",L"Off"),d.allowed!=0}});
            q.row({{ZMoment,wait[a.delay]},{ZTogether,a.combined?n.t(L"Совместно",L"Together"):n.t(L"По одной",L"One at a time"),a.combined!=0}});
            q.format(muted,n.t(L"Завершено %d   Моя помощь %d",L"Resolved %d   Assisted %d"),a.success,a.savedLives);
            if(d.ongoing){
                q.format(accent,n.t(L"%.16ls    Опасность %d%%",L"%.16ls    Danger %d%%"),title(s.worlds.get(d.world),n),d.risk);
                q.row({{ZFollow,n.t(L"Метка",L"Mark")},{ZInvest,n.t(L"Помочь § 950",L"Aid § 950"),d.contributed!=0,!d.contributed}});
            }else q.text(d.allowed?n.t(L"Ждём подходящих условий",L"Waiting for suitable conditions"):n.t(L"Этот сценарий не начнётся",L"This event cannot start"),muted);
            q.row({{ZClear,n.t(L"Отключить все угрозы",L"Disable every threat")}});
            hint=n.t(L"Обычные войны продолжаются",L"Regular wars continue");break;
        }
        case 1:{
            helm.pick(s,n,q);
            auto* target=g?a.gates.get(g->peer):nullptr;
            if(g)q.format(accent,L"%d / 3    %ls    %.16ls",g->step,g->running?n.t(L"Вкл.",L"On"):n.t(L"Выкл.",L"Off"),
                target?title(s.stars.get(target->system),n):L"—");
            else q.text(n.t(L"Строительство у своей колонии",L"Build at your colony"));
            q.format(muted,n.t(L"Казна § %d    Взнос § %d",L"Treasury § %d    Cost § %d"),e?e->treasury:0,funding(g?g->step:0));
            q.row({{ZFund,n.t(L"Взнос",L"Fund"),false,p && s.rules(p->owner) && (!g || (g->step<3 && b.turn>=g->due))},
                {ZChoose,n.t(L"Вход",L"Entry"),g && g->id==a.node,g && gateLive(s,*g)},
                {ZPair,n.t(L"Выход",L"Exit"),false,g && a.node!=None && g->id!=a.node && gateLive(s,*g)}});
            q.row({{ZSwitch,n.t(L"Вкл./выкл.",L"Toggle"),g && g->running,g && g->step==3},
                {ZJump,n.t(L"Переход",L"Jump"),false,g && target && pairedGates(s,*g,*target)}});
            if(g && g->step<3 && g->due>b.turn)q.format(muted,n.t(L"До следующего взноса %u ход.",L"Next phase in %u turns"),g->due-b.turn);
            hint=n.t(L"Переход с карты у входных врат",L"Jump from a gate in galaxy view");break;
        }
        case 2:{
            helm.pick(s,n,q);
            auto* newWorld=p?a.built(p->star):nullptr;
            if(newWorld){
                q.format(accent,n.t(L"Орбита %d   Ключ %08X",L"Orbit %d   ID %08X"),newWorld->before+1,newWorld->key);
                q.text(newWorld->blocked?n.t(L"Индексы разошлись. Стоп",L"Index mismatch. Stopped"):n.t(L"Старые ключи совпали",L"Original IDs match"));
                q.row({{ZLink,n.t(L"Показать мир",L"Mark planet"),false,!newWorld->blocked}});
            }else{
                q.text(n.t(L"Новая планета T0 у своей колонии",L"New T0 planet at a colony"));
                q.text(n.t(L"Покинь систему. Открой карту",L"Leave the system for galaxy view"),muted);
                q.row({{ZForge,n.t(L"Создать за § 42 000",L"Create for § 42,000"),false,profile::session.practice &&
                    p && s.rules(p->owner) && e && e->treasury>=42000 && s.context==2 && s.system!=p->star}});
            }
            hint=n.t(L"Только в тестовой копии",L"Test profile only");break;
        }
        case 3:
            helm.nation(s,n,q);
            q.format(accent,n.t(L"Участников %d    Глава %.14ls",L"Members %d    Chair %.14ls"),u.size(),u.leader==None?L"—":title(s.faction(u.leader),n));
            q.row({{ZFound,u.size()?n.t(L"Войти",L"Join"):n.t(L"Создать",L"Found"),inside,e && !inside},
                {ZInvite,n.t(L"Позвать",L"Invite"),false,inside && peer && !u.includes(peer->id)},
                {ZRemove,n.t(L"Исключить",L"Expel"),false,inside && e->id==u.leader && peer && u.includes(peer->id)}});
            q.row({{ZLeave,n.t(L"Выйти",L"Leave"),false,inside},{ZCouncil,n.t(L"Законы",L"Laws")}});
            hint=n.t(L"Государства сохраняют столицы",L"Members keep their capitals");break;
        case 4:{
            auto pick=u.pending?u.law:law;
            if(pick==TreatyLaw::Sanction && !u.pending)helm.nation(s,n,q);
            q.text(proposal(u,pick,u.pending?u.target:ptrId(peer),n),accent);
            if(pick==TreatyLaw::Passage)q.text(n.t(L"Торговля между участниками",L"Trade within the federation"));
            if(pick==TreatyLaw::Union)q.text(n.t(L"Взаимопомощь и обмен знаниями",L"Mutual aid and shared research"));
            if(pick==TreatyLaw::Defense)q.text(n.t(L"§ 140 на помощь воюющим соседям",L"§ 140 to partners at war"));
            if(pick==TreatyLaw::Sanction)q.format(muted,n.t(L"Закрытие рынков    %.15ls",L"Trade restrictions    %.15ls"),
                title(u.pending?s.faction(u.target):peer,n));
            if(u.pending){
                q.format(clearText,n.t(L"За %d    Против %d    Всего %d",L"Yes %d    No %d    Total %d"),u.yes,u.no,u.total);
                auto* m=e?u.members.get(e->id):nullptr;
                bool can=m && m->eligible && !m->vote;
                q.row({{ZAccept,n.t(L"За",L"Yes"),m && m->vote==1,can},{ZReject,n.t(L"Против",L"No"),m && m->vote==-1,can}});
                q.format(muted,n.t(L"До закрытия %u ход.",L"Closes in %u turns"),u.until>b.turn?u.until-b.turn:0);
            }else{
                q.row({{ZNextLaw,n.t(L"Другой закон",L"Next law")},{ZProposal,n.t(L"Предложить",L"Propose"),false,inside && u.size()>1}});
                if(u.result)q.text(u.result>0?n.t(L"Последнее решение принято",L"Last motion passed"):
                    n.t(L"Последнее решение отклонено",L"Last motion rejected"),muted);
            }
            hint=n.t(L"Один голос от каждой державы",L"One vote per empire");break;
        }
        case 5:
            q.format(accent,n.t(L"Сейчас    %ls",L"Current    %ls"),pathName(a.path,n));
            q.row({{ZPick,pathName(path,n)}});
            if(path==Pathway::Symbiosis){
                q.text(n.t(L"Поселённые виды быстрее растут",L"Released populations grow faster"));
                q.text(n.t(L"В архиве нужны три вида",L"Requires three catalogued species"),muted);
            }else{
                q.text(n.t(L"Саморемонт корабля и резерва",L"Self-repair for ship and reserves"));
                q.text(n.t(L"Нужна станция или готовые врата",L"Requires a station or built gate"),muted);
            }
            q.row({{ZAdapt,n.t(L"Сменить § 9000",L"Change § 9000"),false,e && a.path!=path},
                {ZRestore,n.t(L"Вернуться",L"Revert"),false,e && a.path!=Pathway::Original}});
            hint=n.t(L"Возврат бесплатный. Договоры в силе",L"Free reversal. Treaties remain");break;
        case 6:{
            auto what=a.ended?a.ending:finale;
            if(!a.ended){
                q.row({{ZEnding,endingName(what,n)}});
                q.text(endingTest(what,n),eligible(s,what)?positive:muted);
                q.row({{ZSeal,n.t(L"Закрепить итог",L"Record ending"),false,eligible(s,what)}});
            }else{
                q.text(endingName(what,n),accent);
                q.format(clearText,n.t(L"Твой вид    Ход %u    Миров %d",L"Your species    Turn %u    Worlds %d"),a.achieved,s.holding(s.origin));
                q.format(clearText,n.t(L"Союзников %d    Видов %d",L"Union %d    Species %d"),u.size(true),s.life.catalog.size);
                q.text(disposition(s.front.result,n),muted);
            }
            q.row({{ZContinue,n.t(L"Играть дальше",L"Keep playing")},{ZChild,n.t(L"За другой вид",L"New species")}});
            hint=n.t(L"Галактика останется доступна",L"The galaxy stays open");break;
        }
        case 7:{
            auto* m=u.members.get(member);
            if(!m || !m->active)m=u.members.cycle(None,1,[](Membership& x){return x.active!=0;});
            member=ptrId(m);
            q.format(accent,n.t(L"В союзе %d    В федерации %d",L"In union %d   Federation %d"),u.size(true),u.size());
            if(m){
                q.format(clearText,L"%.14ls    ·    %.14ls",title(s.faction(m->id),n),title(s.worlds.get(m->capital),n));
                q.text(m->treaty?n.t(L"Общий союз",L"Union member"):n.t(L"Самостоятельная держава",L"Independent empire"),muted);
                q.row({{ZNextMember,n.t(L"Другая держава",L"Next empire")}});
            }
            q.row({{ZDeclaration,n.t(L"Предложить союз",L"Propose union"),false,inside && !u.pending && u.size()>1},
                {ZResign,n.t(L"Выйти",L"Withdraw"),false,inside && u.members.get(e->id)->treaty!=0}});
            q.row({{ZCouncil,n.t(L"Голосование",L"Vote")},{ZHome,n.t(L"Мой мир",L"Homeworld")}});
            hint=n.t(L"Решение касается голосовавших за",L"Only yes voters join");break;
        }
        }
        n.end(q,hint);
    }
};
}
