#pragma once
#include "Engine.h"
#include "../shared/Mission.h"
#include "Captions.h"
#include "../shared/Sheet.h"
namespace creature {
struct Names {
    wchar_t target[24]{},buddy[24]{},group[24]{};
};
inline mission::Status summary(const World& w){
    mission::Status card;
    auto& u=w.ui;if(!u.fold)return card;
    bool en=u.english;
    auto* label=en?L"Creature":L"Существо";
    if(u.held!=None)card.set(1,int(Action::Fold),label,en?L"Hold %.1f s\nRelease F9":L"Захват %.1f с\nОтпустить F9",u.gripMs*.001f);
    else if(u.attackMs)card.set(1,int(Action::Fold),label,en?L"Wind-up %.1f s\nDodge F8":L"Замах %.1f с\nРывок F8",u.attackMs*.001f);
    else if(u.recovery)card.set(1,int(Action::Fold),label,en?L"Recovery %.1f s\nStamina %d":L"Отдых %.1f с\nСилы %d",u.recovery*.001f,int(w.s.stamina));
    else if(u.timer && (u.hint==Hint::NoEnergy || u.hint==Hint::NoTarget || u.hint==Hint::TooFar || u.hint==Hint::TooBig ||
                         u.hint==Hint::Blocked || u.hint==Hint::NoHands || u.hint==Hint::Miss || u.hint==Hint::Hit)){
        const wchar_t* info;
        switch(u.hint){
        case Hint::NoEnergy:info=en?L"Rest first":L"Нужен отдых";break;
        case Hint::NoTarget:info=en?L"No enemy":L"Нет противника";break;
        case Hint::TooFar:info=en?L"Get closer":L"Подойди ближе";break;
        case Hint::TooBig:info=en?L"Too heavy":L"Слишком тяжёлый";break;
        case Hint::Blocked:info=en?L"Path blocked":L"Путь закрыт";break;
        case Hint::NoHands:info=en?L"Hands required":L"Нужны руки";break;
        case Hint::Miss:info=en?L"Missed":L"Промах";break;
        default:info=en?L"Hit":L"Попадание";break;
        }
        card.set(1,int(Action::Fold),label,en?L"%ls\nStamina %d":L"%ls\nСилы %d",info,int(w.s.stamina));
    }
    else if(w.s.aquatic() || w.s.airborne())card.set(1,int(Action::Fold),en?(w.s.aquatic()?L"Swimming":L"Flight"):(w.s.aquatic()?L"Вода":L"Полёт"),
        en?L"Stamina %d\nWASD   Q / E":L"Силы %d\nWASD   Q / E",int(w.s.stamina));
    else card.set(1,int(Action::Fold),label,en?L"Stamina %d\nStrike F7  Dash F8":L"Силы %d\nУдар F7  Рывок F8",int(w.s.stamina));
    return card;
}
inline void panel(sheets::Sheet& q,World& w,const Frame& f,const Names& names){
    using A=Action;
    using namespace sheets;
    auto& s=w.s;auto& u=w.ui;
    bool en=u.english;
    auto t=[&](const wchar_t* a,const wchar_t* b){return en?b:a;};
    if(!q.heading(u.fold?t(L"Существо    F6",L"Creature    F6"):section(u.page,en),
        A::PrevPage,A::NextPage,A::Help,A::Fold,u.fold))return;
    if(u.page==Page::Help){
        q.text(t(L"Переключай страницы стрелками",L"Use the header arrows to switch pages"),accent);
        q.text(t(L"F6  Свернуть     F7  Удар",L"F6  Fold     F7  Strike"));
        q.text(t(L"F8  Рывок по WASD     F9  Захват",L"F8  Dodge with WASD     F9  Grab"));
        q.text(t(L"Силы   удар 12   рывок 18   захват 16",L"Stamina   strike 12   dodge 18   grab 16"));
        q.text(t(L"В воде и полёте",L"Swimming and flight"),accent);
        q.text(t(L"W / S  Ход     A / D  Поворот",L"W / S  Move     A / D  Turn"));
        q.text(t(L"E / Q  Высота     Стрелки  Вбок",L"E / Q  Height     Arrows  Strafe"));
        q.text(t(L"Колесо меняет обзор камеры",L"Scroll to zoom in or out"));
        q.text(t(L"Зажми колесо для поворота камеры",L"Hold the wheel to orbit"));
        q.gap();
        q.row({{A::More,t(L"История вида    F5",L"Species history    F5")}});
        q.row({{A::Help,t(L"Вернуться",L"Return")},{A::Language,t(L"English",L"Русский")}});
        return;
    }
    const Actor* mark=target(w,f,false,95);
    auto* mate=current(w,f);
    int reef=reefNear(s,f.hero.pos,13);
    auto& h=s.homes[s.build];
    switch(u.page){
    case Page::Field:{
        q.format(clearText,t(L"%ls    Сытость %d    Силы %d",L"%ls    Food %d    Stamina %d"),
            habitat(s.medium,en),int(f.hero.hunger),int(s.stamina));
        if(mark){
            q.format(accent,t(L"%ls    %d м    Жизнь %d",L"%ls    %d m    Health %d"),
                 names.target[0]?names.target:t(L"Существо",L"Creature"),int(dist(mark->pos,f.hero.pos)),int(mark->health));
            if(!rival(f,*mark))
                q.text(mark->age<=0?t(L"Детёныш. Атака недоступна",L"Young. Protected from attacks"):
                    t(L"Союзник. Атака недоступна",L"Friendly. Protected from attacks"),positive);
            else if(u.held!=None)q.format(positive,t(L"Захват   %.1f с",L"Hold   %.1f s"),u.gripMs*.001f);
            else if(u.attackMs)q.format(accent,t(L"До удара   %.1f с",L"Strike in   %.1f s"),u.attackMs*.001f);
            else if(u.recovery)q.format(muted,t(L"Восстановление   %.1f с",L"Recovery   %.1f s"),u.recovery*.001f);
            else if(mark->giant)q.text(mark->predator?t(L"Исполин охраняет участок",L"Giant guarding its territory"):
                                                     t(L"Мирный исполин",L"Peaceful giant"),positive);
            else if(mark->flying)q.text(t(L"Цель в воздухе",L"Airborne target"),positive);
            else if(dist(f.hero.pos,mark->pos)>reach(f.hero,*mark))
                q.text(t(L"Подойди ближе для удара",L"Move closer to strike"),muted);
            else if(!strikes(f.hero.pos,s.medium==Medium::Land?f.hero.forward:s.heading,mark->pos,reach(f.hero,*mark),mark->radius,false))
                q.text(t(L"Повернись лицом к цели",L"Face the target"),muted);
            else q.text(t(L"Цель в пределах удара",L"Within striking distance"),positive);
        }else{
            q.text(t(L"Цель не выбрана",L"No current target"),muted);
            q.text(t(L"Исследуй окрестности или риф",L"Survey a nearby creature or a reef"));
        }
        q.row({{A::Mark,u.marked==None?t(L"Отметить",L"Mark"):t(L"Снять",L"Clear"),u.marked!=None},
               {A::NextTarget,t(L"Другая",L"Cycle")},{A::Survey,t(L"Изучить",L"Survey")}});
        q.row({{A::Strike,t(L"Удар  F7",L"Strike  F7"),u.attackMs>0,strikeReady(w,f,mark)},
               {A::Dodge,t(L"Рывок  F8",L"Dodge  F8"),u.dodgeMs>0,dodgeReady(w)}});
        q.row({{A::Grab,u.held==None?t(L"Схватить  F9",L"Hold  F9"):t(L"Отпустить  F9",L"Release  F9"),u.held!=None,gripReady(w,f,mark)},
               {A::Throw,t(L"Оттолкнуть",L"Push away"),false,u.held!=None}});
        q.row({{A::Share,t(L"Угостить  −6",L"Share  −6")},{A::Eat,t(L"Еда на рифе",L"Feed at reef"),false,s.aquatic()}});
        if(s.aquatic() && reef>=0){
            auto& food=s.reefs[reef];
            q.format(positive,t(L"Водоросли %d    Рыба %d",L"Kelp %d    Fish %d"),food.kelp,food.shoal);
        }
        break;
    }
    case Page::Body:{
        q.format(accent,t(L"%ls    Размер %d%%    Силы %d",L"%ls    Size %d%%    Stamina %d"),
            habitat(s.medium,en),int(s.growth*100),int(s.stamina));
        q.text(!s.adult()?t(L"Детство. Держись рядом со стаей",L"Juvenile. Stay with the pack"):
            f.hero.wings?t(L"Крылья позволяют искать уступы",L"Seek high perches with your wings"):
            t(L"На мелководье выбери «В воду»",L"Choose Dive in the shallows"));
        q.gap();
        q.row({{A::Swim,s.aquatic()?t(L"К берегу",L"To shore"):u.requested?t(L"Отмена",L"Cancel"):t(L"В воду",L"Dive"),s.aquatic()},
               {A::Fly,s.airborne()?t(L"Сесть",L"Land"):t(L"Взлететь",L"Take off"),s.airborne(),!s.aquatic()}});
        q.row({{A::Camera,s.camera?t(L"Обычная камера",L"Standard camera"):t(L"За существом",L"Follow body"),s.camera!=0},
               {A::Land,t(L"На землю",L"Return to land"),false,s.medium!=Medium::Land || u.requested}});
        q.text(t(L"Рост стоит 8 еды. Предел 400%",L"Growth costs 8 food. Limit 400%"),muted);
        q.row({{A::Grow,t(L"Вырасти",L"Grow"),false,s.growth<4.f},{A::Reduce,t(L"Уменьшиться",L"Shrink"),false,s.growth>1.f}});
        q.text(t(L"Вода и полёт    W S   A D   E Q",L"Water and flight    W S   A D   E Q"),muted);
        break;
    }
    case Page::Pack:{
        if(mate){
            q.format(accent,L"%ls   %d / %d    %ls",names.buddy,u.buddy+1,f.packCount,orderName(mate->command,en));
            const wchar_t* nature=mate->bravery==2?t(L"Смелый",L"Bold"):mate->bravery?t(L"Спокойный",L"Steady"):t(L"Осторожный",L"Cautious");
            q.format(clearText,t(L"%ls    Роль — %ls",L"%ls    Role — %ls"),nature,orderName(mate->role,en));
            q.format(positive,t(L"Разведка %d    Охрана %d    Охота %d",L"Scout %d    Guard %d    Hunt %d"),
                mate->xp[1],mate->xp[2],mate->xp[3]);
            q.format(muted,t(L"Видел умений %d    Освоил %d",L"Observed %d    Learned %d"),
                bitCount(unsigned(mate->witness)),bitCount(unsigned(mate->lessons)));
        }else{
            q.text(t(L"Пока без спутника",L"Travelling alone"),accent);
            q.text(t(L"Пригласи союзника в стаю.",L"Invite an ally into the pack."));
            q.text(t(L"В воде угости мирного соседа.",L"Underwater, share with a peaceful"));
            q.text(t(L"Понадобится его доверие.",L"neighbour until it trusts you."),muted);
        }
        q.row({{A::PrevBuddy,t(L"Предыдущий",L"Previous"),false,f.packCount>1},{A::NextBuddy,t(L"Следующий",L"Next"),false,f.packCount>1}});
        q.row({{A::Scout,t(L"Разведка",L"Scout"),mate && mate->command==Work::Scout},
               {A::Guard,t(L"Охрана",L"Guard"),mate && mate->role==Work::Guard},
               {A::Hunt,t(L"Охота",L"Hunt"),mate && mate->command==Work::Hunt}});
        q.row({{A::Recall,t(L"Отозвать",L"Recall")},{A::Teach,t(L"Обучить",L"Teach")}});
        break;
    }
    case Page::Home:{
        if(s.homeCount)q.format(accent,t(L"Гнездо %d    Детали %d / 8    Еда %d",L"Nest %d    Parts %d / 8    Food %d"),s.build+1,h.count,h.pantry);
        else q.text(t(L"Найди ровное место для гнезда",L"Find a level clearing for a nest"),accent);
        q.format(clearText,t(L"В руках — %ls    Детёныши %d",L"Held — %ls    Young %d"),piece(s.hand.part,en),s.children);
        if(h.count)q.format(muted,t(L"%ls    Деталь %d — %ls",L"%ls    Piece %d — %ls"),
            h.coast?t(L"Море",L"Sea"):h.loft?t(L"Уступ",L"Ledge"):t(L"Суша",L"Land"),
            1+u.piece%h.count,piece(h.parts[u.piece%h.count].part,en));
        else q.text(t(L"Две детали откроют рождение",L"Place two pieces before a birth"),muted);
        q.row({{A::MakeHome,t(L"Место",L"Site")},{A::Colony,t(L"Колония",L"Colony")},{A::SwitchHome,t(L"Родовое",L"Home"),h.complete() && s.active==s.build}});
        q.row({{A::Pick,t(L"Подобрать",L"Pick up")},{A::Tool,t(L"Орудие",L"Use tool")},{A::Drop,t(L"Бросить",L"Drop"),false,s.hand.part!=Part::Empty}});
        q.row({{A::Place,t(L"Положить",L"Place")},{A::NextPiece,t(L"Деталь",L"Cycle")},{A::MovePiece,t(L"Сдвинуть",L"Move")}});
        q.format(positive,t(L"Наследование — %ls",L"Inherit — %ls"),trait(s.next,en));
        q.row({{A::Inherit,t(L"Сменить черту",L"Change trait")},{A::Child,t(L"Потомство",L"Offspring")}});
        q.row({{A::Route,t(L"Где гнездо?",L"Find nest")},{A::ClearRoute,t(L"Снять метку",L"Clear markers")}});
        break;
    }
    case Page::Species:{
        auto* g=s.groupById(u.selectedHerd);
        if(u.history){
            auto* item=s.recent(u.story);
            q.format(accent,t(L"События    %d / %d",L"Events    %d / %d"),item?u.story+1:0,s.memoryCount);
            if(item){
                q.text(eventName(item->what,en));
                q.format(muted,t(L"%u мин назад   Запись %04X",L"%u min ago   Record %04X"),
                    unsigned((s.age-item->tick)/60000),item->first&0xffffu);
                if(item->what==Event::Branch)
                    q.format(positive,t(L"Родитель %04X   Потомок %04X",L"Parent %04X   Branch %04X"),item->second&0xffffu,item->first&0xffffu);
            }else q.text(t(L"Пока нет записей",L"No records yet"),muted);
        }else if(g){
            auto* line=s.species(g->line);
            auto* r=relation(s,g->line,s.origin,false);
            q.format(accent,t(L"%ls    Ветвь %04X",L"%ls    Line %04X"),names.group[0]?names.group:t(L"Стадо",L"Herd"),g->line&0xffffu);
            if(g->extinct)q.text(line && line->extinct?t(L"Живых групп больше не известно",L"No known survivors"):t(L"Это стадо исчезло",L"This local herd is gone"));
            else q.format(clearText,t(L"Особей %d    Знания %d    %d м",L"Members %d    Knowledge %d    %d m"),g->population,g->knowledge,int(dist(f.hero.pos,g->center)));
            q.format(positive,t(L"Доверие %d    Страх %d",L"Trust %d    Fear %d"),r?r->trust:0,r?r->fear:0);
            bool settled=false;for(int i=0;i<s.villagesUsed;i++)if(s.villages[i].group==g->id)settled=true;
            if(settled)q.text(t(L"Здесь возникло поселение",L"A settlement was founded here"),accent);
            else if(g->moving>=0)q.text(t(L"Стадо ищет новый участок",L"Moving to fresh feeding grounds"),muted);
            else if(g->site>=0)q.format(muted,t(L"Растения %d    Добыча %d",L"Plants %d    Prey %d"),s.patches[g->site].vegetation,s.patches[g->site].prey);
        }else q.text(t(L"Исследуй местность вокруг гнезда",L"Explore the land around the nest"));
        q.row({{A::PrevHerd,t(L"Назад",L"Previous")},{A::NextHerd,t(L"Дальше",L"Next")}});
        q.row({{A::Stories,u.history?t(L"К стадам",L"Herds"):t(L"События",L"History"),u.history},
               {A::Visit,t(L"Показать",L"Locate"),false,!u.history && g && !g->extinct}});
        q.row({{A::Look,t(L"Вернуться к существу",L"Back to creature")}});
        break;
    }
    case Page::Legacy:{
        q.format(accent,t(L"%ls    %ls",L"%ls    %ls"),s.adult()?t(L"Взрослый",L"Adult"):t(L"Детёныш",L"Young"),trait(s.inherited,en));
        q.format(clearText,t(L"Знания %d / 24    Орудия %d",L"Insight %d / 24    Tool uses %d"),s.insight,s.toolUses);
        q.text((s.skills&2)?t(L"Гнездо уже построено",L"Nest building learned"):t(L"Заверши первое гнездо",L"Complete your first nest"),muted);
        q.format(clearText,t(L"Связи %d / 20    Уроки %d",L"Bonds %d / 20    Lessons %d"),s.bonds,bitCount(unsigned(s.lessons)));
        q.text(t(L"Помогай соседям и обучай стаю",L"Help neighbours and teach the pack"),muted);
        q.row({{A::ChooseTools,t(L"Путь орудий",L"Tools"),s.preference==Path::Tools,s.tools()},
               {A::ChooseGroup,t(L"Путь стаи",L"Cooperation"),s.preference==Path::Group,s.group()}});
        q.row({{A::Defer,t(L"Остаться",L"Stay"),s.preference==Path::Wait},
               {A::Advance,f.canAdvance?t(L"К Племени",L"To Tribe"):t(L"Развить разум",L"Develop mind"),false,s.preference!=Path::Wait}});
        q.row({{A::More,t(L"Общий журнал    F5",L"Campaign history    F5")}});
        q.format(muted,t(L"Поселений соседей %d    Разум %d",L"Settlements %d    Brain level %d"),s.villagesUsed,f.brain);
        break;
    }
    default:break;
    }
    q.gap(4);
    if(u.timer)q.text(notice(u.hint,en),accent);
    else if(u.destination.pos())q.format(accent,t(L"До отметки %d м",L"Waypoint %d m"),int(dist(u.destination,f.hero.pos)));
    else if(u.page==Page::Home)q.text(t(L"Предметы ищи у деревьев и скал",L"Collect near trees and rocks"),muted);
    else q.text(t(L"Стрелки над панелью меняют раздел",L"Use header arrows to change page"),muted);
}
}
