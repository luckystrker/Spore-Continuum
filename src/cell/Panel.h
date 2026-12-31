#pragma once
#include "Cell.h"
namespace plankton {
inline const wchar_t* habitat(int area,bool en){
    const wchar_t* ru[]={L"Тихая заводь",L"Солнечная отмель",L"Горячий источник",L"Риф"};
    const wchar_t* eng[]={L"Tidal pool",L"Sunlit shallows",L"Thermal spring",L"Reef"};
    return (en?eng:ru)[limit(area,0,3)];
}
inline void parts(Sheet& q,Nav& n,Workshop& bench,State& s){
    if(!bench.editing)bench.start(s);
    auto& p=options[bench.slot];
    q.format(accent,L"%ls    %d / %d",n.en?p.en:p.ru,bench.slot+1,PartCount);
    const wchar_t* ru[]={L"Снижает расход при столкновении",L"Более дальний и экономный рывок",
        L"Заранее обнаруживает хищников",L"Усиливает питание светом и теплом"};
    const wchar_t* en[]={L"Less energy lost on impact",L"Longer and cheaper dart",
        L"Detect approaching predators",L"Collect extra light and heat"};
    q.text((n.en?en:ru)[p.role],muted);
    q.format(clearText,n.t(L"Вещества %d    Цена %d",L"Nutrients %d    Cost %d"),s.stock,s.known&(1<<bench.slot)?0:p.cost);
    q.row({{Prior,n.t(L"Назад",L"Previous")},{Forward,n.t(L"Следующая",L"Next")}});
    q.row({{BindPart,n.t(L"Установить",L"Fit"),bench.plan.parts[p.role]==bench.slot,s.open(bench.slot)},
           {FreePart,n.t(L"Снять",L"Remove"),false,bench.plan.parts[p.role]>=0}});
    q.format(positive,n.t(L"Функции %d   В связке %d",L"Functions %d    Linked %d"),
        bitCount(bench.plan.traits()),bitCount(bench.plan.linked));
    q.row({{Link,n.t(L"Соединить",L"Link"),bench.plan.linked!=0},{Unlink,n.t(L"Разделить",L"Separate")}});
    q.row({{Undo,n.t(L"Отменить",L"Undo")},{Reset,n.t(L"Сброс",L"Reset")},{Commit,n.t(L"Сохранить",L"Apply")}});
}
inline void panel(Sheet& q,Nav& n,Workshop& bench,State& s,const Frame& f){
    auto t=[&](const wchar_t* a,const wchar_t* b){return n.t(a,b);};
    const wchar_t* title[]={t(L"Клетка",L"Cell"),t(L"Организм",L"Body plan"),t(L"Поколение",L"Generation"),
                            t(L"Среда",L"Ecology"),t(L"Мелководье",L"Shallows")};
    n.page=limit(n.page,0,4);
    if(!n.start(q,title[n.page],5))return;
    if(n.page==0){
        q.text(habitat(s.area,n.en),accent);
        q.format(clearText,t(L"Свет %d    Тепло %d    Рост %d",L"Light %d    Heat %d    Growth %d"),s.bright,s.currentHeat,s.food);
        q.format(positive,t(L"Энергия %d    Приток %d    Расход %d",L"Energy %d    In %d    Out %d"),s.charge,s.energyIn,s.energyOut);
        const wchar_t* food[]={t(L"Растения",L"Plants"),t(L"Охота",L"Hunting"),t(L"Фотосинтез",L"Photosynthesis"),t(L"Тепло",L"Heat")};
        q.format(clearText,t(L"Питание — %ls",L"Nutrition — %ls"),food[s.source]);
        if(s.source==Photo || s.source==Thermal)
            q.text(s.source==Photo?t(L"Плыви там, где свет выше 55",L"Swim in light of 55 or more"):t(L"Плыви там, где тепло выше 65",L"Swim in heat of 65 or more"),muted);
        if(s.traits()&Sensor)q.format(accent,t(L"Хищников рядом %d",L"Predators nearby %d"),f.threats);
        q.row({{Diet,t(L"Сменить питание",L"Change diet")},{Burst,t(L"Рывок  F7",L"Dart  F7"),false,!s.burstWait}});
        q.row({{OpenParts,t(L"Собрать организм",L"Organise body")}});
    }else if(n.page==1)parts(q,n,bench,s);
    else if(n.page==2){
        const wchar_t* names[]={t(L"Обычная клетка",L"No mutation"),t(L"Подвижность",L"Agility"),t(L"Прочная оболочка",L"Tough membrane"),
            t(L"Экономный обмен",L"Efficient metabolism"),t(L"Тяжёлое тело",L"Heavy body")};
        q.format(accent,t(L"Поколение %d    Запас %d",L"Generation %d    Stock %d"),s.generation+1,s.stock);
        q.text(names[s.actualMutation()]);
        if(s.buffered)q.text(t(L"Действие мутации подавлено",L"Mutation suppressed"),positive);
        else if(s.mutation==Heavy)q.text(t(L"Выше расход и короче рывок",L"More drain and shorter bursts"),muted);
        else if(s.mutation==Quick)q.text(t(L"Рывок дальше и чаще",L"Faster cooldown and longer dart"),muted);
        else if(s.mutation==Strong)q.text(t(L"Рывок отпугивает хищника",L"A dart can repel a predator"),muted);
        else if(s.mutation==Thrifty)q.text(t(L"Меньше расход энергии",L"Reduced energy drain"),muted);
        q.row({{Buffer,t(L"Подавить  −5",L"Suppress  −5"),false,s.actualMutation()!=0}});
        q.row({{Develop,t(L"Следующее поколение  −10",L"Next generation  −10")}});
    }else if(n.page==3){
        q.format(accent,L"%ls    %d / 4",habitat(s.area,n.en),bitCount(s.visits));
        auto& r=s.sites[s.area];
        const wchar_t* labels[]={t(L"Мелкие",L"Small"),t(L"Защищённые",L"Armoured"),t(L"Охотники",L"Hunters"),t(L"Одиночки",L"Lone")};
        int total=0;for(int chance:r.chances)total+=chance;
        for(int i=0;i<4;i++)q.format(clearText,L"%ls    %d    %d%%",labels[i],f.count[i],(r.chances[i]+(i==s.area?6:0))*100/(total+6));
        q.text(t(L"Рядом и шанс нового появления",L"Nearby and chance of a new arrival"),muted);
        q.row({{Spawn,t(L"Привлечь соседей",L"Attract neighbours"),false,!s.nextSpawn}});
    }else{
        q.text(s.ready?t(L"Можешь покинуть океан",L"Ready to leave the ocean"):t(L"Пока рано выходить",L"Keep growing"),accent);
        q.format(clearText,t(L"Функций организма %d    Биомов %d",L"Body functions %d    Biomes %d"),bitCount(s.traits()),bitCount(s.visits));
        q.text(t(L"Связанные функции перейдут дальше",L"Linked functions carry forward"),muted);
        q.row({{Stay,t(L"Остаться",L"Stay"),s.decision==1},{Go,t(L"К берегу",L"To shore"),s.decision==2,s.ready!=0}});
        if(s.decision==2)q.text(t(L"Переход через кнопку эволюции",L"Use the standard evolve button"),positive);
    }
    n.end(q,n.page==1 && !s.open(bench.slot)?t(L"Деталь откроется по мере роста",L"Grow to unlock this part"):nullptr);
}
}
