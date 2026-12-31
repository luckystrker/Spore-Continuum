#pragma once
#include "Missions.h"
namespace galaxy {
enum StoryAction:int {
    VAuthored=700,VPick,VUser,VReplay,VAbort,VAccept,VRefuse,VReach,VExtract,VBandage,VInspect,VListen,
    VChoiceA,VChoiceB,VChoiceC,VQuit,VBoard,VResult,VPast,VNext,VMark,VOffer,VStart,VLook,VParty,VCall
};
inline const wchar_t* formatTitle(Nav& n,Format value){
    const wchar_t* ru[]={L"Приключение GA",L"Место аварии",L"Голоса за шлюзом",L"Абордаж",L"Событие"};
    const wchar_t* en[]={L"GA adventure",L"Crash site",L"Airlock voices",L"Boarding",L"Event"};
    return n.en?en[int(value)]:ru[int(value)];
}
inline const wchar_t* verdictTitle(Nav& n,Verdict value){
    const wchar_t* ru[]={L"В процессе",L"Успех",L"Потеря",L"Отказ",L"Спасены другими"};
    const wchar_t* en[]={L"Ongoing",L"Success",L"Failed",L"Declined",L"Rescued by others"};
    return n.en?en[int(value)]:ru[int(value)];
}
struct Voyage {
    episodes::Theater player;
    Id offer=None,story=None,report=None;
    void reset(){player.release();offer=story=report=None;episodes::library.game=None;episodes::library.accepted=false;}
    void scenario(State& s,Book& b,bool enter){
        if(enter)player.enter(s,b);
        else player.exit(s,b);
    }
    void appFrame(State& s,Book& b,Nav& n){player.update(s,b,n);}
    void returnFromGA(State& s,Book& b,Nav& n){
        auto& j=s.journey;
        auto* m=j.missions.get(j.scenario);
        if(!m || m->game!=b.game || m->paid || player.inside || player.deferred)return;
        if(j.scenarioReturn){
            Verdict result=j.scenarioReturn==1?Verdict::Complete:j.scenarioReturn==2?Verdict::Failed:Verdict::Declined;
            if(applyMission(s,b,*m,result)){
                report=m->id;
                if(m->format==Format::Boarding)n.focus(Operations,2);
                else n.focus(Adventures,4);
                n.say(result==Verdict::Complete?L"Отряд вернулся с наградой":L"Отряд вернулся на борт",
                    result==Verdict::Complete?L"Crew returned with a reward":L"Crew back aboard");
            }
        }else if(!m->waiting || !player.owns){
            m->interrupted=1;m->waiting=0;
            if(m->format==Format::Boarding)s.navy.prize.playing=0;
            j.stowed=0;
        }
    }
    void resume(State& s,Book& b,Nav& n){
        auto& j=s.journey;
        offer=j.job;story=j.chapter;report=j.report;
        if(player.game!=None && player.game!=b.game)player.release();
        returnFromGA(s,b,n);
    }
    void observe(State& s,Book& b,Nav& n){
        auto& j=s.journey;
        if(j.scenario!=None && j.scenarioReturn)returnFromGA(s,b,n);
        auto& picker=episodes::library;
        if(picker.accepted){
            picker.accepted=false;
            if(picker.game==b.game && picker.answer.ok()){
                if(picker.answer.type==episodes::adventureType && workshop::available(picker.answer)){
                    j.chosen=picker.answer;n.focus(Adventures,0);
                    n.say(L"Приключение выбрано",L"Adventure selected");
                }else n.say(L"Нужно выбрать приключение",L"Choose an adventure");
            }
        }
        auto* w=s.here();
        if(!surface(s) || !w || !avatar())return;
        if(auto* t=j.site(w->id,Place::LostParty))if(t->ready && !t->studied){
            if(t->attachment!=avatar()->mID){dismiss<Ornament>(t->artifact,t->attachment);t->attachment=avatar()->mID;}
            auto pt=level(t->pos,false);
            if(!pt.pos()){t->ready=0;return;}
            if(!member<Ornament>(t->artifact,t->attachment)){
                t->artifact=marker(pt,creature::tangent(pt.unit(),{1,.4f,0}),t->model,.8f,avatar(),false);
                if(t->artifact==None)t->ready=0;
            }
        }
        if(j.job==None && (w->event.live() || j.site(w->id,Place::Signal))){
            if(auto* m=offerRescue(s,b,*w))if(m->result==Verdict::Open)offer=m->id;
        }
        if(j.job!=None)offer=j.job;
    }
    void round(State& s,Book& b){rescueRound(s,b);}
    void adventure(State& s,Book& b,Nav& n,Key key,bool boarding){
        auto& j=s.journey;auto* w=episodeWorld(s);
        if(!w || j.visit.landed() || s.navy.inside!=None || j.scenario!=None){n.busy();return;}
        if(!key.ok() || key.type!=episodes::adventureType){n.missing();return;}
        if(boarding && !validPrize(s)){n.missing();return;}
        auto* m=newMission(s,b,*w,boarding?Format::Boarding:Format::Adventure,boarding?s.navy.prize.id:key.instance,key);
        if(!m){n.fit();return;}
        if(m->paid || m->result!=Verdict::Open){
            report=m->id;n.focus(Adventures,4);n.say(L"Этот итог уже записан",L"Outcome already recorded");return;
        }
        if(!player.launch(s,b,n,*m) && !m->opened && !m->interrupted && !m->waiting)j.missions.undo(m);
    }
    void solveJob(State& s,Book& b,Mission* m,Nav& n,bool aid){
        auto& j=s.journey;auto& walk=j.visit;
        if(!m || m->id!=j.job || !recoveryTarget(s,*m) || m->result!=Verdict::Open || m->game!=b.game){n.missing();return;}
        auto* t=j.sites.get(m->target);
        if(!walk.ground() || walk.world!=t->world || s.planet!=t->world || !surface(s) ||
           !member<Ornament>(t->artifact,t->attachment) || dist(t->pos,walk.pos)>reach(j)){
            n.say(L"Подойди к месту аварии лично",L"Approach the crash site in person");return;
        }
        if(aid && !j.talent(Talent::Medicine) && !j.help(Role::Medic) && !j.wears(Gear::Kit)){n.failed();return;}
        m->choice=aid?2:1;
        if(applyMission(s,b,*m,Verdict::Complete)){
            report=m->id;n.focus(Adventures,4);n.say(L"Пострадавшие на борту",L"Survivors aboard");
        }
    }
    void act(State& s,Book& b,Helm& h,Nav& n,int k,workshop::Session& editor){
        auto& j=s.journey;auto* w=episodeWorld(s);
        auto* m=j.missions.get(j.job==None?offer:j.job);
        auto* text=j.missions.get(j.chapter);
        auto* ga=j.missions.get(j.scenario);
        auto* old=j.missions.get(report);
        switch(k){
        case VAuthored:adventure(s,b,n,episodes::beacon,false);break;
        case VPick:if(!j.visit.landed() && j.scenario==None)episodes::library.show(b,j.chosen);else n.busy();break;
        case VUser:adventure(s,b,n,j.chosen,false);break;
        case VBoard:adventure(s,b,n,episodes::deck,true);break;
        case VReplay:
            if(!ga || !ga->interrupted || ga->quick){n.missing();return;}
            if(!s.local(s.worlds.get(ga->world))){track(s,s.worlds.get(ga->world),n);break;}
            if(ga->format==Format::Boarding && !validPrize(s)){n.failed();return;}
            player.launch(s,b,n,*ga);break;
        case VAbort:
            if(ga && ga->interrupted && !player.inside && !player.deferred){
                if(applyMission(s,b,*ga,Verdict::Declined))report=ga->id;
            }
            break;
        case VOffer:
            if(!w || !surface(s)){n.say(L"Снизься к исследованной планете",L"Descend to a surveyed planet");return;}
            if(auto* p=offerRescue(s,b,*w))offer=p->id;
            else n.say(L"Изучи сигнал на поверхности",L"Examine a surface signal");
            break;
        case VAccept:
            if(!m || m->paid || !recoveryTarget(s,*m) || j.job!=None || m->deadline<=b.second){n.missing();return;}
            if(auto* rival=s.crew.get(m->rival))if(rival->assignment==m->id)rival->assignment=None;
            m->rival=None;m->opened=1;j.job=m->id;
            h.look(s.worlds.get(m->world));track(s,h.target(s),n);break;
        case VRefuse:
            if(m && !m->paid && applyMission(s,b,*m,Verdict::Declined))report=m->id;break;
        case VReach:
            if(!m || m->paid || !recoveryTarget(s,*m)){n.missing();return;}
            if(m->world!=s.planet){track(s,s.worlds.get(m->world),n);return;}
            if(!j.visit.ground()){n.focus(Surface);return;}
            j.visit.activeSite=m->target;j.visit.flight=1;n.focus(Surface,1);break;
        case VExtract:case VBandage:solveJob(s,b,m,n,k==VBandage);break;
        case VListen:{
            auto* p=w?j.site(w->id,Place::Signal):nullptr;
            if(!p || !p->studied || !w || j.chapter!=None){n.say(L"Сначала изучи передатчик",L"Examine a transmitter first");return;}
            auto* found=newMission(s,b,*w,Format::Text,p->id);if(!found){n.fit();return;}
            if(found->paid){report=found->id;n.focus(Adventures,4);return;}
            story=j.chapter=found->id;found->opened=1;break;
        }
        case VChoiceA:case VChoiceB:case VChoiceC:case VQuit:
            if(text){
                decide(s,b,*text,k-VChoiceA,n);
                if(text->paid){report=text->id;n.focus(Adventures,4);}
            }else n.missing();
            break;
        case VResult:n.focus(Adventures,4);break;
        case VPast:case VNext:report=ptrId(j.missions.cycle(report,k==VPast?-1:1,[](Mission& x){return x.paid!=0;}));break;
        case VMark:if(old)track(s,s.worlds.get(old->world),n);break;
        case VLook:n.focus(Surface,j.visit.landed()?1:0);break;
        case VParty:n.focus(Surface,4);break;
        case VCall:if(text)track(s,s.worlds.get(text->world),n);break;
        case VStart:n.focus(Operations,2);break;
        }
    }
    void eventPanel(State& s,Book& b,Nav& n,Sheet& q){
        auto& j=s.journey;auto* m=j.missions.get(j.chapter);
        if(!m){
            q.text(n.t(L"В передатчике слышны два голоса.",L"Two voices share a transmitter."),accent);
            q.text(n.t(L"Один просит открыть дверь.",L"One asks you to open the door."));
            q.text(n.t(L"Второй отсчитывает секунды.",L"The other counts down."));
            q.row({{VListen,n.t(L"Принять сигнал",L"Listen")},{VLook,n.t(L"На планету",L"Survey")}});
            return;
        }
        auto* world=s.worlds.get(m->world);
        q.format(accent,n.t(L"Источник    %.19ls",L"Source    %.19ls"),title(world,n));
        if(!s.local(world)){q.row({{VCall,n.t(L"К источнику",L"Track source")}});return;}
        switch(m->step){
        case Scene::Waiting:
            q.text(n.t(L"Шлюз заперт. Панель в воде.",L"The lock panel is underwater."));
            q.text(n.t(L"Второй голос повторил твой позывной.",L"The second voice uses your call sign."));
            q.row({{VChoiceA,n.t(L"Ответить",L"Reply")}});
            if(engineer(j))q.row({{VChoiceB,n.t(L"Инженер · замкнуть реле",L"Engineer · bypass relay")}});
            break;
        case Scene::Listening:{
            q.text(n.t(L"Это запись из бортовой памяти.",L"It is a recording from the ship."));
            q.text(n.t(L"В конце слышно имя хранителя.",L"A Keeper's name ends the message."));
            q.row({{VChoiceA,n.t(L"Открыть затопленный ход",L"Open flooded passage")}});
            if(j.relics.learned || j.talent(Talent::Language) || j.wears(Gear::Translator))
                q.row({{VChoiceB,n.t(L"Язык хранителей · назвать имя",L"Speak the Keeper's name")}});
            break;
        }
        case Scene::Flooded:
            q.text(n.t(L"Напор воды прижал шлюз.",L"Water holds the lock shut."));
            if(j.wears(Gear::Diving)||j.help(Role::Scout))q.row({{VChoiceA,n.t(L"Поднырнуть под решётку",L"Dive under the grate")}});
            q.row({{VChoiceB,n.t(L"Насос · 20 энергии",L"Pump · 20 energy")}});
            q.row({{VChoiceC,n.t(L"Вскрыть с риском затопления",L"Force open and risk flooding")}});
            break;
        case Scene::Doors:
            q.text(n.t(L"Запаса воздуха хватит на один отсек.",L"One chamber of air remains."));
            q.text(n.t(L"В одном инженер. В другом чертёж.",L"Save the engineer or the blueprint."));
            q.row({{VChoiceA,n.t(L"Спасти инженера",L"Save engineer")}});
            q.row({{VChoiceB,n.t(L"Запечатать архив · чертёж",L"Seal the archive · blueprint")}});
            break;
        default:break;
        }
        q.row({{VQuit,n.t(L"Отказаться",L"Decline")}});
    }
    void panel(State& s,Book& b,Helm& h,Nav& n,Sheet& q){
        const wchar_t* ru[]={L"Приключения",L"Спасение",L"За шлюзом",L"Абордаж",L"Исходы"};
        const wchar_t* en[]={L"Adventures",L"Rescue",L"Airlock",L"Boarding",L"Outcomes"};
        if(!n.start(q,n.en?en[limit(n.page,0,4)]:ru[limit(n.page,0,4)],5))return;
        auto& j=s.journey;auto* ga=j.missions.get(j.scenario);
        auto* world=episodeWorld(s);const wchar_t* hint=nullptr;
        if(ga && ga->interrupted && (n.page==0 || n.page==3)){
            q.format(accent,n.t(L"Прервано    Акт %d",L"Interrupted    Act %d"),ga->stage+1);
            q.text(title(s.worlds.get(ga->world),n));
            q.row({{VReplay,n.t(L"Продолжить",L"Resume")},{VAbort,n.t(L"Отказаться",L"Decline")}});
            n.end(q,n.t(L"Итог будет учтён один раз",L"One outcome per mission"));return;
        }
        switch(n.page){
        case 0:{
            bool ready=world && !j.visit.landed() && j.scenario==None && s.navy.inside==None;
            q.text(n.t(L"Маяк у высохшей реки",L"Beacon on a dry river"),accent);
            q.text(n.t(L"Три акта    Награда — медик",L"Three acts    Reward · medic"));
            q.row({{VAuthored,n.t(L"К маяку",L"To the beacon"),false,ready}});
            if(j.chosen.ok())q.format(clearText,n.t(L"Приключение %08X",L"Adventure %08X"),j.chosen.instance);
            q.row({{VPick,n.t(L"Споропедия",L"Sporepedia"),false,!j.visit.landed()},{VUser,n.t(L"Начать",L"Play"),false,ready && j.chosen.ok()}});
            q.row({{VParty,n.t(L"Спутники",L"Crew")},{VResult,n.t(L"Исходы",L"Outcomes")}});
            hint=ready?n.t(L"У каждой миссии свой состав",L"Party rules depend on the author"):n.t(L"Вернись на борт у планеты",L"Board your ship near a planet");break;
        }
        case 1:{
            auto* m=j.missions.get(j.job==None?offer:j.job);
            if(!m || m->paid){
                q.text(n.t(L"Ищи сигналы бедствия и аварии",L"Look for wrecks and distress calls"),muted);
                q.row({{VOffer,n.t(L"Каналы связи",L"Scan channels")},{VLook,n.t(L"К высадке",L"Landing")}});
                if(m)q.text(verdictTitle(n,m->result),accent);
                break;
            }
            q.format(accent,n.t(L"%.19ls   Осталось %u с",L"%.19ls   %u s left"),title(s.worlds.get(m->world),n),m->deadline>b.second?m->deadline-b.second:0u);
            if(m->rival!=None)q.text(n.t(L"В путь уже вышел другой капитан",L"A rival is already on the way"),accent);
            if(m->opened){
                q.text(n.t(L"Учёные ждут у обломков.",L"Scientists wait at the wreck."));
                q.row({{VReach,n.t(L"К месту аварии",L"Track the wreck")}});
                q.row({{VExtract,n.t(L"Забрать отряд",L"Pick up team")},{VBandage,n.t(L"Лечение",L"Treat"),false,
                    j.help(Role::Medic)||j.wears(Gear::Kit)||j.talent(Talent::Medicine)}});
                hint=n.t(L"Нужна личная высадка рядом",L"Land in person nearby");
            }else q.row({{VAccept,n.t(L"Взять задание",L"Accept mission")}});
            q.row({{VRefuse,n.t(L"Отказаться",L"Decline")}});
            break;
        }
        case 2:eventPanel(s,b,n,q);break;
        case 3:{
            auto& p=s.navy.prize;bool ready=validPrize(s);
            if(ready){
                q.format(accent,n.t(L"Отряд %d    Противники %d",L"Crew %d    Defenders %d"),p.crew,p.enemies);
                q.text(n.t(L"Шлюз, палуба, рубка.",L"Airlock, deck, bridge."));
                q.row({{VBoard,n.t(L"Лично на абордаж",L"Board in person"),false,!p.playing && j.scenario==None && !j.visit.landed()}});
            }else q.text(n.t(L"Нужен сдавшийся корабль",L"Await a surrender"),muted);
            q.row({{VStart,n.t(L"К выбору приза",L"Prize options")}});break;
        }
        case 4:{
            auto* m=j.missions.get(report);
            if(!m || !m->paid){m=j.missions.get(j.report);report=ptrId(m);}
            if(!m){q.text(n.t(L"Нет завершённых приключений",L"No completed adventures"),muted);break;}
            q.format(accent,L"%ls    %ls",formatTitle(n,m->format),verdictTitle(n,m->result));
            q.text(title(s.worlds.get(m->world),n));
            if(m->format==Format::Adventure)q.format(clearText,n.t(L"Очки GA %d    Целей %d",L"GA points %d    Goals %d"),m->grade,m->choice);
            if(auto* c=j.team.get(m->member))q.format(positive,n.t(L"Новый спутник    %ls",L"New companion    %ls"),job(c->role,n));
            if(m->format==Format::Text && m->step==Scene::Sealed)q.text(n.t(L"Чертёж гермозатвора получен",L"Airlock blueprint recovered"),positive);
            q.row({{VPast,L"<"},{VMark,n.t(L"Метка",L"Mark")},{VNext,L">"}});
            q.row({{VParty,n.t(L"Спутники",L"Companions")}});
            break;
        }
        }
        n.end(q,hint);
    }
};
}
