#pragma once
#include "World.h"
namespace creature {
inline const wchar_t* notice(Hint value,bool en){
    switch(value){
    case Hint::Ready:return en?L"Open ? for controls":L"Помощь по управлению в меню «?»";
    case Hint::FindCoast:return en?L"Approach a gently sloping shore":L"Нужен пологий берег. Подойди ближе";
    case Hint::InWater:return en?L"Swimming. E up, Q down, A/D turn":L"В воде. E вверх, Q вниз, A/D поворот";
    case Hint::InAir:return en?L"In flight. E climb, Q descend":L"Полёт. E набор высоты, Q снижение";
    case Hint::Landing:return en?L"Returning to solid ground":L"Ищем место для выхода";
    case Hint::Grounded:return en?L"Back on land":L"Снова на земле";
    case Hint::NoWings:return en?L"Wings required for flight":L"Для полёта нужны крылья";
    case Hint::WrongPlace:return en?L"Choose a different site":L"Выбери другую площадку";
    case Hint::Blocked:return en?L"Path obstructed":L"Путь преграждает препятствие";
    case Hint::NoEnergy:return en?L"Let your creature rest":L"Дай существу отдохнуть";
    case Hint::NoTarget:return en?L"Choose a nearby target":L"Выбери цель поблизости";
    case Hint::TooFar:return en?L"Move closer and face the target":L"Подойди и повернись к цели";
    case Hint::TooBig:return en?L"Too heavy to carry":L"Добыча слишком тяжёлая";
    case Hint::Busy:return en?L"Finish the current action first":L"Сначала заверши текущее действие";
    case Hint::NoHands:return en?L"Graspers required":L"Нужны хватательные конечности";
    case Hint::WindUp:return en?L"Winding up a forward strike":L"Замах. Удар по направлению взгляда";
    case Hint::Miss:return en?L"Miss":L"Промах";
    case Hint::Hit:return en?L"Hit":L"Попадание";
    case Hint::Evaded:return en?L"Sidestep":L"Рывок в сторону";
    case Hint::Held:return en?L"Holding prey. F9 releases it":L"Держишь добычу. F9 отпускает";
    case Hint::Released:return en?L"Released":L"Цель свободна";
    case Hint::NoFood:return en?L"Find food first":L"Сначала найди пищу";
    case Hint::Fed:return en?L"Food collected":L"Запасы пополнены";
    case Hint::Given:return en?L"Your neighbour accepted food":L"Сосед принял угощение";
    case Hint::Rest:return en?L"Recovering stamina":L"Восстанавливается выносливость";
    case Hint::Careful:return en?L"Near another species’ nest":L"Ты у чужого гнезда";
    case Hint::NewGroup:return en?L"A new swimming companion":L"Новый спутник в воде";
    case Hint::Scarce:return en?L"The herd seeks new land":L"Стадо ищет новое место";
    case Hint::NewSpecies:return en?L"A related lineage emerged":L"Появилась родственная ветвь";
    case Hint::NewTribe:return en?L"Neighbours founded a settlement":L"Соседи основали поселение";
    case Hint::NeedPack:return en?L"Recruit a companion first":L"Нужен спутник в стае";
    case Hint::Ordered:return en?L"Order given":L"Приказ отдан";
    case Hint::Recalled:return en?L"Order cancelled":L"Приказ отменён";
    case Hint::Trained:return en?L"Companion gained experience":L"Спутник набрался опыта";
    case Hint::Learned:return en?L"A skill was learned":L"Освоено новое умение";
    case Hint::Already:return en?L"Already done":L"Действие уже выполнено";
    case Hint::NeedHome:return en?L"Choose a nest site first":L"Сначала выбери место гнезда";
    case Hint::HomeSet:return en?L"Nest site selected":L"Место гнезда выбрано";
    case Hint::MoveCloser:return en?L"Move closer":L"Подойди ближе";
    case Hint::Occupied:return en?L"Not enough room here":L"Здесь тесно. Найди свободное место";
    case Hint::Picked:return en?L"Material picked up":L"Материал подобран";
    case Hint::HandsFull:return en?L"Put the item down first":L"Сначала положи предмет";
    case Hint::BuildFirst:return en?L"Complete a nest with two pieces":L"Гнезду нужны две детали";
    case Hint::Placed:return en?L"Piece selected":L"Деталь выбрана";
    case Hint::Moved:return en?L"Piece moved":L"Деталь передвинута";
    case Hint::NewColony:return en?L"Settlers assigned":L"Переселенцы направились к гнезду";
    case Hint::NoAdults:return en?L"Bring more adults of your kind":L"Приведи взрослых своего вида";
    case Hint::Full:return en?L"Limit reached":L"Достигнут предел";
    case Hint::NewChild:return en?L"A new hatchling":L"Родился детёныш";
    case Hint::Childhood:return en?L"Available after growing up":L"Эта способность откроется с ростом";
    case Hint::Adult:return en?L"Creature matured":L"Существо повзрослело";
    case Hint::Knowledge:return en?L"Meet the path requirements first":L"Сначала освой выбранный путь";
    case Hint::Delay:return en?L"Remain in Creature":L"Остаёмся на этапе Существа";
    case Hint::Legacy:return en?L"Path chosen. You can change it":L"Путь выбран. Можно передумать";
    case Hint::UseSpore:return en?L"Use Spore’s evolve button when ready":L"Для перехода нажми кнопку эволюции";
    case Hint::UseNative:return en?L"Use normal feeding on land":L"На суше ешь как обычно";
    case Hint::NoLesson:return en?L"Learn a new skill to teach":L"Сначала покажи новое умение";
    case Hint::NoCost:return en?L"No supplies needed yet":L"Запас пока не нужен";
    case Hint::Growing:return en?L"Body enlarged":L"Тело выросло";
    case Hint::Normal:return en?L"Standard mode":L"Обычный режим";
    case Hint::NotAvailable:return en?L"Action unavailable here":L"Игра отклонила действие";
    case Hint::NeedItem:return en?L"Find a branch, bone, rock or reef":L"Найди ветку, кость, камень или риф";
    case Hint::FindRock:return en?L"Use near rock, nest or reef":L"Используй у скалы, гнезда или рифа";
    case Hint::Scan:return en?L"Target marked":L"Цель отмечена";
    case Hint::NoGrowth:return en?L"More food and experience required":L"Нужны пища и опыт";
    case Hint::SwimmingBlocked:return en?L"Cannot dive on this world":L"Погружение недоступно в этом мире";
    case Hint::Habitat:return en?L"Feeding grounds mapped":L"Кормовой участок найден";
    case Hint::Drop:return en?L"Material dropped":L"Материал оставлен";
    case Hint::NoRoute:return en?L"No safe route to the shore":L"Нет пути к берегу";
    case Hint::Sky:return en?L"Airborne prey nearby":L"Добыча поднялась в воздух";
    case Hint::Family:return en?L"Family nest selected":L"Выбрано родовое гнездо";
    default:return L"";
    }
}

inline const wchar_t* section(Page value,bool en){
    switch(value){
    case Page::Field:return en?L"Creature":L"Существо";
    case Page::Body:return en?L"Movement":L"Движение";
    case Page::Pack:return en?L"Pack":L"Стая";
    case Page::Home:return en?L"Nest":L"Гнездо";
    case Page::Species:return en?L"Neighbours":L"Соседи";
    case Page::Legacy:return en?L"Legacy":L"Наследие";
    case Page::Help:return en?L"Controls":L"Управление";
    default:return L"";
    }
}

inline const wchar_t* piece(Part value,bool en){
    switch(value){
    case Part::Empty:return en?L"empty":L"пусто";
    case Part::Branch:return en?L"branch":L"ветка";
    case Part::Bone:return en?L"bone":L"кость";
    case Part::Stone:return en?L"stone":L"камень";
    case Part::Reed:return en?L"kelp":L"водоросль";
    case Part::Shell:return en?L"shell":L"ракушка";
    default:return L"";
    }
}

inline const wchar_t* trait(Trait value,bool en){
    switch(value){
    case Trait::Endurance:return en?L"stamina":L"выносливость";
    case Trait::Empathy:return en?L"empathy":L"дружелюбие";
    case Trait::Strength:return en?L"strength":L"сила";
    default:return L"";
    }
}

inline const wchar_t* orderName(Work value,bool en){
    switch(value){
    case Work::Follow:return en?L"follow":L"вместе";
    case Work::Scout:return en?L"scout":L"разведка";
    case Work::Guard:return en?L"guard":L"охрана";
    case Work::Hunt:return en?L"hunt":L"охота";
    default:return L"";
    }
}

inline const wchar_t* eventName(Event value,bool en){
    switch(value){
    case Event::Move:return en?L"Herd relocated":L"Стадо переселилось";
    case Event::LocalLoss:return en?L"A herd disappeared":L"Исчезло одно стадо";
    case Event::LostSpecies:return en?L"Last known group lost":L"Исчез последний известный очаг";
    case Event::Branch:return en?L"New lineage":L"Отделилась ветвь вида";
    case Event::Discovery:return en?L"Underwater site mapped":L"Открыт подводный участок";
    case Event::Camp:return en?L"Nest founded":L"Заложено гнездо";
    case Event::Birth:return en?L"Hatchling born":L"Рождение детёныша";
    case Event::Settlement:return en?L"New settlement":L"Новое поселение";
    case Event::Alliance:return en?L"Trust established":L"Закрепилось доверие";
    case Event::Learn:return en?L"Skill learned":L"Освоено умение";
    case Event::Adapt:return en?L"Population adapted":L"Вид приспособился к среде";
    case Event::Spawn:return en?L"Herd established at reef":L"На рифе появилось стадо";
    default:return L"";
    }
}

inline const wchar_t* habitat(Medium value,bool en){
    switch(value){
    case Medium::Land:return en?L"Land":L"Суша";
    case Medium::Water:return en?L"Water":L"Вода";
    case Medium::Air:return en?L"Flight":L"Полёт";
    case Medium::Landing:return en?L"Landing":L"Посадка";
    default:return L"";
    }
}

}
