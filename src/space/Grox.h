#pragma once
#include "Laboratory.h"
#include "../story/Threads.h"

namespace galaxy {
inline bool treatyShield(Atlas& a,Id first,Id second){
    auto* pact=a.bond(first,second);
    return pact && (pact->safe() || pact->status==Treaty::Trade || pact->pledge);
}
inline bool consentToWar(State& s,Empire& e){
    auto* gx=s.faction(s.grox);
    if(!gx || !e.alive || !e.known || e.grox || !e.armed || e.armed<2 || e.treasury<300 || e.capital==None ||
       s.front.result!=AccordType::Open || treatyShield(s,e.id,gx->id))return false;
    if(s.rules(e.id))return s.front.decision==1;
    if(!e.automatic)return false;
    auto* old=s.bond(e.id,gx->id);
    return s.atWar(e.id,gx->id) || (old && old->affinity< -15) ||
        (e.doctrine!=Doctrine::Develop && e.armed>=4) || s.ally(s.origin,e.id);
}
inline int quadrant(V at){return int(at.x>=0)+2*int(at.y>=0);}
inline Hub* locate(State& s,World& w){
    auto* sys=s.host(&w);auto& f=s.front;
    if(!sys || !w.known || w.protectedWorld() || sys->protectedSite || s.grox==None || w.owner!=s.grox || !w.usable())return nullptr;
    for(auto& h:f.hubs)if(h.system==w.star)return &h;
    if(f.hubs.full())return nullptr;
    auto* h=f.hubs.add(s.next());if(!h)return nullptr;
    h->world=w.id;h->system=w.star;h->heldBy=w.owner;h->zone=quadrant(sys->pos);
    int assigned=0;for(auto& x:f.hubs)if(x.id!=h->id && x.zone==h->zone)++assigned;
    h->role=assigned%5==1?Facility::HQ:assigned%3==2?Facility::Relay:Facility::Yard;
    return h;
}
inline void recount(State& s,Book& b){
    auto& line=s.front;
    for(auto& w:s.worlds)if(w.owner==s.grox && w.known)locate(s,w);
    for(auto& node:line.hubs){
        auto* sys=s.stars.get(node.system);auto* p=s.worlds.get(node.world);if(!p || !sys)continue;
        bool lost=p->lost || sys->empire!=s.grox || p->habitat>0;
        if(lost!=bool(node.lost)){
            node.lost=lost;node.changed=b.turn;node.recovered=0;node.heldBy=sys->empire;
            node.expires=b.turn+18;
            s.publish(b,Cause::Grox,s.grox,p->id,lost?-1:1,s.next());
        }
    }
}
inline Armada* idleFleet(State& s,Book& b,Empire& e,bool buy){
    for(auto& f:s.navy.fleets)if(f.active && f.owner==e.id && f.living()>1 && !f.manual && !f.called &&
        f.stage==Engagement::Idle && (f.task==Order::Patrol || f.task==Order::Stay))return &f;
    if(!buy || s.rules(e.id))return nullptr;
    return commission(s,b,e,false);
}
inline void stopGroup(State& s,Book& b){
    auto& line=s.front;
    for(auto& who:line.supporters){
        auto* f=s.navy.fleets.get(who.fleet);
        if(f && f->orderId==who.command && f->task==Order::Invasion)standDown(s,b,*f);
        who.command=who.fleet=None;who.joined=0;
    }
    line.active=0;line.warSupport=0;line.next=b.turn+12;line.operation=None;
}
inline bool advanceCoalition(State& s,Book& b,Hub& objective){
    auto& line=s.front;auto* gx=s.faction(s.grox);auto* w=s.worlds.get(objective.world);auto* sys=s.host(w);
    if(!gx || !w || !sys || !gx->known || line.active || line.result!=AccordType::Open || objective.lost ||
        w->owner!=gx->id || sys->protectedSite || sys->lease!=None || w->protectedWorld())return false;
    uint32_t rendezvous=b.turn+2;
    int count=0;
    for(auto& e:s.powers){
        if(count>=5 || !consentToWar(s,e))continue;
        auto* force=idleFleet(s,b,e,true);if(!force)continue;
        // A public declaration of war changes both GA and the campaign. Do
        // not issue one unless this fleet can depart and pay its full fare.
        if(!canDispatch(s,*force,Order::Invasion,*w,nullptr,false,true))continue;
        auto* who=line.supporters.get(e.id);
        if(!who)who=line.supporters.add(e.id);
        if(!who)continue;
        if(!s.atWar(e.id,gx->id) && !agree(s,e,*gx,Treaty::War,Motive::Grox,b))continue;
        if(!dispatch(s,b,*force,Order::Invasion,*w,nullptr,false))continue;
        who->fleet=force->id;who->command=force->orderId;who->joined=1;who->voluntary=s.rules(e.id);
        rendezvous=high(rendezvous,force->due);++count;
    }
    if(!count){line.next=b.turn+6;return false;}
    for(auto& a:line.supporters)if(a.joined)if(auto* f=s.navy.fleets.get(a.fleet))f->due=rendezvous;
    line.operation=s.next();line.active=1;line.when=b.turn;line.arrive=rendezvous;line.withdraw=rendezvous+25;
    line.target=objective.id;line.warSupport=count;
    s.publish(b,Cause::Grox,gx->id,w->id,count,line.operation);return true;
}
inline void manageAdvance(State& s,Book& b){
    auto& line=s.front;int active=0;
    auto* objective=line.hubs.get(line.target);
    bool withdraw=!objective || objective->lost || b.turn>=line.withdraw || line.result!=AccordType::Open;
    for(auto& a:line.supporters)if(a.joined){
        auto* f=s.navy.fleets.get(a.fleet);
        bool theirs=f && f->active && f->owner==a.id && f->orderId==a.command && f->task==Order::Invasion;
        if(!theirs || withdraw || !s.atWar(a.id,s.grox) || (a.voluntary && line.decision!=1) || treatyShield(s,a.id,s.grox)){
            if(theirs)standDown(s,b,*f);
            a.joined=0;a.fleet=a.command=None;
        }else ++active;
    }
    line.warSupport=active;if(!active || withdraw)stopGroup(s,b);
}
inline void perimeter(State& s,Book& b,Empire& x){
    auto& f=s.front;
    if(f.result!=AccordType::Open || !x.alive)return;
    for(auto& h:f.hubs){
        auto* w=s.worlds.get(h.world);if(!w || w->lost || w->protectedWorld())continue;
        int supply=f.power(h.zone);
        if(!h.lost){
            if(b.turn%6==0 && supply && w->owner==x.id){
                cap(x.treasury,12*supply,MaximumBalance);
                if(w->colony.defenders<low(10,supply))++w->colony.defenders;
            }
            continue;
        }
        // Only try to recover a recently captured hub in its original
        // district. An unrelated homeworld is never selected here.
        if(h.recovered || !supply || h.expires<b.turn || h.changed+2>b.turn || w->habitat>0 ||
           w->owner==None || w->owner==x.id || treatyShield(s,w->owner,x.id) || !s.atWar(x.id,w->owner))continue;
        auto* armada=idleFleet(s,b,x,true);if(!armada)continue;
        if(dispatch(s,b,*armada,Order::Invasion,*w,nullptr,false)){
            h.recovered=1;f.defender=armada->id;cap(f.retaliations,1,100000000);break;
        }
    }
}
inline bool settlement(State& s,Book& b,AccordType which,narrative::Threads& clue){
    auto& f=s.front;auto* us=s.sovereign();auto* gx=s.faction(s.grox);
    if(!gx || !gx->known || !us || f.result!=AccordType::Open || which==AccordType::Open || which==AccordType::Removed)return false;
    if(which==AccordType::Surrender && !f.ready())return false;
    if(which==AccordType::Truce && f.trust<35)return false;
    if(which==AccordType::Partners && (f.trust<65 || (!clue.solved && us->esteem<20 && gx->opinion<20)))return false;
    if(!s.bond(us->id,gx->id,true))return false;
    stopGroup(s,b);f.result=which;f.resolved=b.turn;gx->expand=0;
    for(auto& e:s.powers)if(e.alive && !e.grox){
        bool agreement=e.id==us->id && which==AccordType::Partners;
        if(s.atWar(e.id,gx->id) || agreement || &e==us){
            agree(s,e,*gx,agreement?Treaty::Ally:Treaty::None,Motive::Grox,b,true);
            if(auto* d=s.bond(e.id,gx->id)){
                d->pledge=1;d->expires=0;d->tension=0;
            }
        }
        if(&e!=us && e.known && which==AccordType::Partners){
            int response=e.doctrine==Doctrine::Defense?-21:e.doctrine==Doctrine::Develop?5:-9;
            if(s.ally(e.id,us->id))response/=2;
            e.opinion=limit(e.opinion+response,-100,100);
            if(auto* d=s.bond(e.id,us->id,true))d->affinity=limit(d->affinity+response,-100,100);
        }
    }
    for(auto& fleet:s.navy.fleets)if(fleet.active && fleet.task==Order::Invasion &&
        (fleet.victim==gx->id || fleet.owner==gx->id))standDown(s,b,fleet);
    if(which==AccordType::Partners && !count(Badge::ReqGrobAllied))award(Badge::ReqGrobAllied);
    // Surrender leaves every surviving system in place as a disarmed
    // territory. Only GA may award its extermination badge.
    if(which==AccordType::Surrender){
        gx->armed=0;gx->automatic=0;
        for(auto& w:s.worlds)if(w.owner==gx->id && !w.protectedWorld())w.colony.defenders=0;
        for(auto& fleet:s.navy.fleets)if(fleet.active && fleet.owner==gx->id)retire(s,b,fleet);
    }
    b.record(Cause::Resolution,gx->id,us->id,int(which),Scope::Known,s.next());
    s.publish(b,Cause::Grox,gx->id,gx->capital,int(which),s.next());return true;
}
inline bool staffSeen(){
    auto* inv=inventory();if(!inv)return false;
    for(auto& obj:inv->mInventoryItems)if(obj && obj->mItemID.instanceID==id("genesisdevice") && obj->GetType()==Tool::TYPE)return true;
    return false;
}
inline World* findEarth(State& s){
    auto* sol=StarManager.GetSol();
    if(!sol)return nullptr;
    auto* node=chart(s,sol,true,false);if(!node)return nullptr;
    auto& planets=sol->GetPlanetRecords();
    // Sol's third primary orbit, excluding moons. Never generate a replacement.
    for(auto& p:planets)if(p && !p->IsMoon()){
        int rank=0;
        for(auto& inner:planets)if(inner && !inner->IsMoon() && (inner->mKey.internalValue>>24)<(p->mKey.internalValue>>24))++rank;
        if(rank==2)return map(s,*node,p.get(),true,false);
    }
    return nullptr;
}
inline void invitation(State& s,Book& b){
    auto& f=s.front;
    if(f.conclusion || !stable())return;
    if(!f.center){
        if(s.where() && s.where()->core)f.center=1;
        else if(player())for(auto key:player()->mStarsVisited){
            System record{};record.key=key.internalValue;auto* raw=native(&record);
            if(raw && raw->mType==Simulator::StarType::GalacticCore){f.center=1;break;}
        }
    }
    if(!f.present && staffSeen())f.present=1;
    if(!f.transmission && f.present && f.center){
        auto* e=findEarth(s);f.earth=ptrId(e);f.homeStar=e?e->star:None;
        f.archive=(!e || !e->usable());f.transmission=1;f.earthDate=b.turn;
        b.record(Cause::Earth,s.player,f.earth,1,Scope::Private);
    }
    if(f.transmission){
        auto* earth=s.worlds.get(f.earth);
        if(!earth || !earth->usable())f.archive=1;
        else if(!f.visited && s.planet==f.earth && s.context==0){
            f.visited=1;b.record(Cause::Earth,s.player,f.earth,2,Scope::Local);
        }
    }
}
enum PlotAction:int {NJoin=1200,NPass,NMarch,NExit,NPrev,NNext,NTrack,NEvidence,NSignal,NAid,NArmistice,
    NAlliance,NCapitulate,NEarth,NRead,NStory,NNews,NSupport};
inline const wchar_t* disposition(AccordType p,Nav& n){
    const wchar_t* ru[]={L"Открытый конфликт",L"Мирный договор",L"Союз",L"Капитуляция",L"Война окончена"};
    const wchar_t* en[]={L"Unresolved",L"Peace treaty",L"Alliance",L"Surrender",L"War over"};
    return n.en?en[int(p)]:ru[int(p)];
}
inline const wchar_t* objectiveName(Facility f,Nav& n){
    return f==Facility::Yard?n.t(L"Верфь",L"Shipyard"):f==Facility::HQ?n.t(L"Штаб",L"HQ"):n.t(L"Передатчик",L"Relay");
}
struct Grox {
    Id selected=None;
    Hub* cursor(State& s,int delta=0){
        auto& f=s.front;
        auto* h=f.hubs.get(selected);
        if(!delta && h && s.known(h->world))return h;
        h=f.hubs.cycle(selected,delta?delta:1,[&](Hub& x){return s.known(x.world);});
        selected=ptrId(h);return h;
    }
    void observe(State& s,narrative::Threads& clue,Book& b,Nav& n){
        auto& f=s.front;
        if(!f.initial){f.initial=1;f.wonBefore=count(Badge::ReqGrobDefeated);f.allyBefore=count(Badge::ReqGrobAllied);selected=None;}
        if(f.result==AccordType::Open && (count(Badge::ReqGrobDefeated)>0 || count(Badge::ReqGrobAllied)>0)){
            f.result=count(Badge::ReqGrobDefeated)>0?AccordType::Removed:AccordType::Partners;
            f.resolved=b.turn;stopGroup(s,b);
        }
        auto* gx=s.faction(s.grox);
        if(!gx || !gx->known || f.detected)return;
        f.detected=1;f.next=b.turn+12;f.invited=1;
        if(gx->opinion>0)cap(f.trust,low(30,gx->opinion));
        if(auto* us=s.state()){
            if(related(native(us),native(gx),true)){
                f.result=AccordType::Partners;f.resolved=b.turn;
                auto* d=s.bond(us->id,gx->id,true);if(d)d->status=Treaty::Ally;
            }else if(related(native(us),native(gx),false)){
                auto* d=s.bond(us->id,gx->id,true);if(d && !d->safe() && !d->pledge)d->status=Treaty::War;
            }
        }
        s.publish(b,Cause::Grox,gx->id,gx->capital,0,s.next());
    }
    void pulse(State& s,narrative::Threads& clue,Book& b,Nav& n){
        if(!s.front.conclusion && (b.second%5==1 || s.front.transmission))invitation(s,b);
        auto& f=s.front;
        if(f.active)manageAdvance(s,b);
        if(clue.solved && clue.shared && !f.analysis && f.detected){f.analysis=1;cap(f.trust,40);}
    }
    void round(State& s,narrative::Threads& clue,Book& b){
        auto& f=s.front;auto* gx=s.faction(s.grox);
        if(!gx || f.result!=AccordType::Open || !gx->known)return;
        recount(s,b);perimeter(s,b,*gx);
        if(f.active){manageAdvance(s,b);return;}
        if(f.next>b.turn || f.ready() || !f.hubs.size)return;
        auto* next=f.hubs.cycle(f.target,1,[&](Hub& x){return !x.lost && s.known(x.world);});
        if(next)advanceCoalition(s,b,*next);
    }
    void act(State& s,narrative::Threads& clue,Book& b,Helm& helm,Nav& n,int k){
        auto& f=s.front;auto* gx=s.faction(s.grox);auto* t=cursor(s);
        if(k==NStory){n.focus(12,5);return;}
        if(k==NPrev || k==NNext){if(!cursor(s,k==NPrev?-1:1))n.missing();return;}
        if(k==NTrack || k==NEarth){
            auto* p=s.worlds.get(k==NEarth?f.earth:t?t->world:None);if(!p){n.missing();return;}
            helm.look(p);track(s,p,n);return;
        }
        if(k==NRead && f.transmission && (f.archive || f.visited) && !f.conclusion){
            f.conclusion=1;s.xp(0,12);b.record(Cause::Earth,s.player,f.earth,3,Scope::Private);n.ok();return;
        }
        if(!gx || !gx->known || f.result!=AccordType::Open){n.failed();return;}
        switch(k){
        case NJoin:
            if(!s.sovereign() || treatyShield(s,s.origin,gx->id)){n.failed();return;}
            f.decision=1;n.say(L"Войдёт свободный патруль",L"An idle patrol can join");return;
        case NExit:case NPass:
            f.decision=-1;if(f.active)manageAdvance(s,b);
            n.say(L"Коалиция действует самостоятельно",L"The coalition acts on its own");return;
        case NMarch:
            if(t && f.decision==1 && advanceCoalition(s,b,*t))n.ok();else n.failed();return;
        case NEvidence:
            if(!clue.solved || f.analysis){n.missing();return;}
            clue.shared=1;f.analysis=1;cap(f.trust,40);break;
        case NSignal:
            if(f.respected || !s.me() || (s.me()->standing<5 && gx->opinion<5 && s.me()->xp[1]<10)){
                n.say(L"Нужно доверие или 10 опыта дипломата",L"Need trust or 10 diplomacy XP");return;}
            f.respected=1;cap(f.trust,40);break;
        case NAid:
            if(f.paid){n.failed();return;}
            if(!s.post(b,s.player,gx->id,5500,Bill::Relief)){n.funds();return;}
            f.paid=1;cap(f.trust,25);break;
        case NAlliance:case NArmistice:case NCapitulate:
            if(!helm.ask(k,gx->id,n))return;
            if(settlement(s,b,k==NAlliance?AccordType::Partners:k==NArmistice?AccordType::Truce:AccordType::Surrender,clue))n.ok();
            else n.failed();return;
        default:return;
        }
        b.record(Cause::Grox,s.player,gx->id,f.trust,Scope::Private,s.next());s.xp(1,3);n.ok();
    }
    void panel(State& s,narrative::Threads& clue,Book& b,Helm& helm,Nav& n,Sheet& q){
        auto& f=s.front;auto* gx=s.faction(s.grox);auto* t=cursor(s);
        const wchar_t* ru[]={L"Коалиция",L"Узлы обороны",L"Переговоры",L"Приглашение",L"Рубежи"};
        const wchar_t* en[]={L"Coalition",L"Strongholds",L"Negotiations",L"Invitation",L"Borders"};
        if(!n.start(q,n.en?en[limit(n.page,0,4)]:ru[limit(n.page,0,4)],5))return;
        const wchar_t* hint=nullptr;
        if(n.page!=3 && (!gx || !gx->known) && f.result==AccordType::Open){
            q.text(n.t(L"Сначала установи контакт с Гроксами",L"Make first contact with the Grox"),muted);
            q.row({{NStory,n.t(L"Следы древних",L"Ancient clues")}});n.end(q);return;
        }
        bool active=f.result==AccordType::Open;
        if(n.page!=3)q.text(disposition(f.result,n),active?accent:positive);
        switch(n.page){
        case 0:{
            auto* target=f.hubs.get(f.target);auto* w=target?s.worlds.get(target->world):nullptr;
            if(f.active){
                q.format(clearText,n.t(L"Цель  %.16ls    Флотов %d",L"Target  %.16ls    Fleets %d"),title(w,n),f.warSupport);
                q.format(muted,n.t(L"Сбор %u   Отход %u   Сейчас %u",L"Rally %u   Retreat %u   Now %u"),f.arrive,f.withdraw,b.turn);
            }else q.text(n.t(L"Нет совместных операций",L"No joint operation"),muted);
            q.text(n.t(L"В бой идут свободные патрули",L"Only idle patrols can join"));
            q.row({{NJoin,n.t(L"Участвовать",L"Join"),f.decision==1,active && s.sovereign()},
                {NPass,n.t(L"Отказаться",L"Decline"),f.decision<0,active}});
            if(t)q.row({{NMarch,n.t(L"Выдвинуться к выбранному узлу",L"Advance on selected hub"),false,active && !f.active && f.decision==1 && !t->lost}});
            hint=n.t(L"Мирные договоры имеют приоритет",L"Peace treaties take priority");break;
        }
        case 1:
            if(t){
                auto* w=s.worlds.get(t->world);
                q.format(accent,L"%ls   ·   %.16ls    %d",objectiveName(t->role,n),title(w,n),t->zone+1);
                q.format(clearText,n.t(L"Снабжение %d   Контроль %d%%",L"Supply %d    Control %d%%"),f.power(t->zone),f.support());
                q.text(t->lost?n.t(L"Узел утрачен Гроксами",L"Lost by the Grox"):n.t(L"Узел работает",L"Stronghold active"),muted);
                q.row({{NPrev,L"<"},{NTrack,n.t(L"Метка",L"Mark")},{NNext,L">"}});
                q.row({{NCapitulate,n.t(L"Принять капитуляцию",L"Accept surrender"),false,f.ready() && s.sovereign()}});
                hint=n.t(L"Захват узлов ослабляет оборону",L"Seized hubs weaken local forces");
            }else q.text(n.t(L"Разведай системы у центра",L"Scout systems near the core"),muted);
            break;
        case 2:
            q.format(clearText,n.t(L"Доверие %d   Мир 35   Союз 65",L"Trust %d    Peace 35    Pact 65"),f.trust);
            q.row({{NStory,n.t(L"Улики",L"Clues")},{NEvidence,n.t(L"Передать",L"Share"),f.analysis!=0,active && clue.solved && !f.analysis}});
            q.row({{NSignal,n.t(L"Репутация",L"Standing"),f.respected!=0,active && !f.respected},
                {NAid,n.t(L"Помощь § 5500",L"Aid § 5500"),f.paid!=0,active && !f.paid}});
            q.row({{NArmistice,n.t(L"Мир",L"Peace"),false,active && f.trust>=35 && s.sovereign()},
                {NAlliance,n.t(L"Союз",L"Alliance"),false,active && f.trust>=65 && s.sovereign() && (clue.solved || s.sovereign()->esteem>=20 || (gx && gx->opinion>=20))}});
            hint=n.t(L"Союз насторожит соседей",L"An alliance may unsettle neighbours");break;
        case 3:
            if(f.conclusion){
                q.text(n.t(L"В эфире слышен шум прибоя.",L"Surf breaks over the signal."),accent);
                q.text(n.t(L"На записи десятки приветствий.",L"Dozens of greetings follow."));
                q.text(n.t(L"Одно совпадает с голосом из ядра.",L"One matches the voice in the core."));
                q.text(n.t(L"Кто записал их, неизвестно.",L"The sender remains unknown."),muted);
            }else if(f.transmission){
                q.text(n.t(L"В приглашении указана Земля",L"The invitation points to Earth"),accent);
                q.row({{NEarth,n.t(L"Отметить Солнечную систему",L"Mark the Solar System"),false,!f.archive}});
                q.row({{NRead,f.archive?n.t(L"Открыть архивную запись",L"Open archived message"):
                    n.t(L"Прослушать передачу",L"Read transmission"),false,f.visited || f.archive}});
                hint=f.archive?n.t(L"Мир недоступен. Осталась запись",L"Planet lost. Recording preserved"):
                    n.t(L"Спустись на Землю",L"Enter Earth to tune in");
            }else{
                q.text(n.t(L"Доберись до центра галактики",L"Reach the galactic core"),f.center?positive:muted);
                q.text(n.t(L"Получить Посох жизни",L"Receive the Staff of Life"),f.present?positive:muted);
                q.text(n.t(L"Расследование необязательно",L"Investigation is optional"));
            }
            break;
        case 4:
            for(int i=0;i<4;++i)q.format(clearText,n.t(L"Сектор %d   Узлов %d   Снабжение %d",L"Region %d   Hubs %d   Supply %d"),i+1,f.left(i),f.power(i));
            q.format(muted,n.t(L"Ответных вылетов %d",L"Counterattacks %d"),f.retaliations);
            hint=n.t(L"Гроксы возвращают миры T0",L"The Grox reclaim T0 worlds");break;
        }
        n.end(q,hint);
    }
};
}
