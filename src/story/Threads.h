#pragma once
#include "../shared/UI.h"
namespace narrative {
using namespace history;
enum StoryKey:int {Inspect=52000,Recover,Compare,Analysis,Reply,Skip,Source};
struct Threads {
    Id owner=None,seen=0,substitute=0,confirmed=0,last=0;
    Id origin[MaxVisits]{},evidence[2]{};
    uint32_t date[MaxVisits]{};
    int solved=0,shared=0,witness=0,archived=0;
    bool valid()const{
        return !(seen&~31u) && !(substitute&~seen) && !(confirmed&~seen) &&
            bit(solved) && bit(shared) && in(witness,0,2) && in(archived,0,5) &&
            (!solved || (evidence[0] && evidence[1] && evidence[0]!=evidence[1]));
    }
};
inline bool relevant(Stage stage,Cause cause){
    switch(stage){
    case Stage::Cell:return cause==Cause::Adaptation || cause==Cause::Research;
    case Stage::Creature:return cause==Cause::FirstNest || cause==Cause::Contact;
    case Stage::Tribe:return cause==Cause::Trade || cause==Cause::Research || cause==Cause::Structure;
    case Stage::City:return cause==Cause::Research || cause==Cause::Convoy;
    case Stage::Space:return cause==Cause::Expedition || cause==Cause::Relic || cause==Cause::Discovery || cause==Cause::Adventure;
    default:return false;
    }
}
inline void found(Threads& t,Book& b,int i,Id actor,bool replica){
    if(!in(i,0,4) || (t.seen&(1u<<i)) || (t.owner!=None && t.owner!=b.game))return;
    if(t.owner==None)t.owner=b.game;
    t.seen|=1u<<i;
    if(replica){t.substitute|=1u<<i;++t.archived;}
    t.origin[i]=actor;t.date[i]=b.second;b.clues|=1u<<i;
    b.record(Cause::Clue,b.family.head(),actor,i,Scope::Private,1u<<i);
}
inline void trace(Threads& t,Book& b,uint32_t second){
    if(!stage(b.mode) || b.game==None || t.last==b.sequence)return;
    if(t.owner==None)t.owner=b.game;
    if(t.owner!=b.game)return;
    Id before=t.last;t.last=b.sequence;
    int here=int(b.mode);
    if(t.seen&(1u<<here))return;
    for(int i=0;i<b.used;++i){
        auto* e=b.recent(i);if(!e || e->sequence<=before)break;
        if(e->when==b.mode && relevant(b.mode,e->cause)){
            // The generating interaction has its own persistent ID. Reopening
            // this card or rereading the log cannot grant another clue.
            Id actor=e->target!=None?e->target:e->actor;
            found(t,b,here,actor,false);return;
        }
    }
}
inline void act(Threads& t,Book& b,Nav& n,int k){
    if(t.owner!=None && t.owner!=b.game){n.failed();return;}
    if(!stage(b.mode))return;
    int i=limit(n.page,0,4);
    Id mask=1u<<i;
    if(k==Analysis){n.focus(12,5);return;}
    if(k==Source){n.focus(12,int(b.mode));return;}
    if(k==Recover && b.mode==Stage::Space && n.page<5 && !(mask&t.seen)){
        found(t,b,i,b.family.head(),true);n.say(L"Найдена архивная копия",L"An archived copy was recovered");return;
    }
    if(k==Inspect && n.page<5 && (t.seen&mask)){
        b.readClues|=mask;t.confirmed|=mask;n.ttl=0;
        // Fossils and medical records are independent evidence. The signal
        // alone cannot establish an origin or the cause of the disaster.
        if(i==0 || i==1)t.evidence[0]=0xc0700001u;
        if(i==2 || i==3)t.evidence[1]=0xc0700002u;
        return;
    }
    if(k==Compare && b.mode==Stage::Space && t.evidence[0] && t.evidence[1] && (t.confirmed&16u)){
        if(!t.solved){t.solved=1;b.record(Cause::Research,b.family.head(),None,1,Scope::Private,0xc0700003u);}
        n.focus(12,5);return;
    }
    if(k==Reply && t.solved && !t.shared && b.mode==Stage::Space){
        t.shared=1;b.record(Cause::Grox,b.family.head(),None,1,Scope::Private);n.ok();return;
    }
    if(k==Skip){t.witness=wrap(t.witness,3);return;}
    n.failed();
}
inline void description(int i,Nav& n,Sheet& q){
    switch(i){
    case 0:
        q.text(n.t(L"В мембране застрял осколок льда.",L"Ice caught in the membrane."));
        q.text(n.t(L"Внутри видна цепь клеток.",L"A chain of cells lies inside."));
        q.text(n.t(L"Металл повторяет форму оболочки.",L"Metal follows each cell wall."));break;
    case 1:
        q.text(n.t(L"В гнезде лежит полый камень.",L"A hollow stone rests in the nest."));
        q.text(n.t(L"Под спиралью торчит тонкая кость.",L"A thin bone juts out of a spiral."));
        q.text(n.t(L"Кость старше металлической муфты.",L"The bone predates the metal joint."));break;
    case 2:
        q.text(n.t(L"На чаше с лекарством четыре знака.",L"Four signs on a medicine bowl."));
        q.text(n.t(L"Последний повторён на протезе.",L"The last repeats on a prosthesis."));
        q.text(n.t(L"Знак врача или клеймо мастера?",L"A healer or an artisan's mark?"));break;
    case 3:
        q.text(n.t(L"Старая сеть ответила на сигнал.",L"An old network answered the call."));
        q.text(n.t(L"Сохранились карты пациентов.",L"Patient records survived."));
        q.text(n.t(L"После эвакуации всем нужны фильтры.",L"After evacuation all needed filters."));break;
    case 4:
        q.text(n.t(L"В посылке осталась метка Гроксов.",L"The package carries a Grox seal."));
        q.text(n.t(L"Указаны коды врача и семьи.",L"It lists a physician and a family."));
        q.text(n.t(L"Сопоставь их с ранними находками.",L"Compare them with earlier finds."));break;
    }
}
inline void panel(Threads& t,Book& b,Nav& n,Sheet& q){
    bool space=b.mode==Stage::Space;
    if(!n.start(q,n.page==5?n.t(L"Расследование",L"Investigation"):n.t(L"Следы древних",L"Ancient clues"),6))return;
    const wchar_t* hint=nullptr;
    if(n.page<5){
        int i=n.page;Id mask=1u<<i;
        q.format(accent,L"%d / 5    %ls",i+1,stageName(Stage(i),n.en));
        if(t.seen&mask){
            q.format(muted,n.t(L"%ls    Найдено на %u с",L"%ls    Found at %u s"),
                t.substitute&mask?n.t(L"Копия",L"Archive"):n.t(L"Наблюдение",L"Observation"),t.date[i]);
            description(i,n,q);
            q.row({{Inspect,(t.confirmed&mask)?n.t(L"Изучено",L"Examined"):n.t(L"Изучить",L"Examine"),(t.confirmed&mask)!=0,!(t.confirmed&mask)}});
        }else{
            const wchar_t* ru[]={L"Проследи за мутацией.",L"Отыщи гнездо другой группы.",L"Обменяйся с соседями или построй дом.",
                L"Соверши рейс или освой технологию.",L"Изучи находку или пройди приключение."};
            const wchar_t* en[]={L"Observe a mutation.",L"Find another group's nest.",L"Trade with neighbours or build.",
                L"Complete a trip or learn a technology.",L"Explore a find or play an adventure."};
            q.text(n.en?en[i]:ru[i]);
            if(space)q.row({{Recover,n.t(L"Запросить копию из архива",L"Request an archive copy")}});
            else q.text(n.t(L"Позднее след можно найти в архиве.",L"Find a copy in the archive later."),muted);
        }
        q.row({{Source,n.t(L"Мой этап",L"My stage")},{Analysis,n.t(L"Сопоставить",L"Investigate")}});
    }else{
        q.text(n.t(L"История Continuum",L"Continuum story"),accent);
        if(t.solved){
            q.text(n.t(L"Гроксы когда-то были живыми",L"The Grox once had organic bodies."));
            q.text(n.t(L"организмами. Пережив катастрофу,",L"After a catastrophe they survived"));
            q.text(n.t(L"они заменили часть тела машинами.",L"with mechanical replacements."));
            if(t.witness==1)q.text(n.t(L"Версия врача — ядовитый воздух.",L"Physician's theory — toxic air."),accent);
            else if(t.witness==2)q.text(n.t(L"Версия пилота — авария на станции.",L"Pilot's theory — station accident."),accent);
            else q.text(n.t(L"Причина катастрофы неизвестна.",L"The cause remains unknown."),muted);
            q.row({{Skip,n.t(L"Свидетели",L"Accounts")},{Reply,t.shared?n.t(L"Передано",L"Shared"):n.t(L"Передать",L"Share"),t.shared!=0,!t.shared && space}});
            hint=n.t(L"Версии свидетелей расходятся.",L"The accounts disagree.");
        }else{
            q.text(n.t(L"Останки    Клетка или Существо",L"Remains    Cell or Creature"),t.evidence[0]?positive:muted);
            q.text(n.t(L"Лечение    Племя или Цивилизация",L"Care    Tribe or Civilization"),t.evidence[1]?positive:muted);
            q.text(n.t(L"Отправитель    Космос",L"Sender    Space"),(t.confirmed&16u)?positive:muted);
            q.row({{Compare,n.t(L"Сверить коды",L"Compare records"),false,space && t.evidence[0] && t.evidence[1] && (t.confirmed&16u)}});
            hint=n.t(L"Нужна одна улика из каждой строки",L"Examine one clue from each row");
        }
        q.row({{Source,n.t(L"След на моём этапе",L"Current stage clue")}});
    }
    n.end(q,hint);
}
}
