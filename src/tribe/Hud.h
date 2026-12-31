#pragma once
#include "Village.h"
#include "../shared/Sheet.h"
#include <cwchar>
#include <cstdarg>

namespace village {
using Ink=uint32_t;
constexpr Ink snow=0xffffffff, soft=0xffbed9ec, gold=0xffffd66a, mint=0xff99ddff;
struct Zone {
    int x,y,w,h;
    Action action;
    bool contains(int px,int py) const {return px>=x && py>=y && px<x+w && py<y+h;}
};
struct Canvas {
    virtual void text(int x,int y,Ink c,const wchar_t* t)=0;
    virtual void button(const Zone& area,const wchar_t* label,bool chosen,bool dim)=0;
    virtual ~Canvas()=default;
};
struct Hud {
    static constexpr int width=346,full=398,collapsedHeight=38;
    Zone list[24]{};
    int used=0;
    int height(const Village& m) const {return m.ui.folded?collapsedHeight:full;}
    Action at(int x,int y) const {
        for(int i=0;i<used;++i)if(list[i].contains(x,y))return list[i].action;
        return Action::None;
    }
    void button(Canvas& g,int x,int y,int w,int h,Action a,const wchar_t* t,bool chosen=false,bool dim=false){
        if(used<24)list[used++]={x,y,w,h,a};
        g.button({x,y,w,h,a},t,chosen,dim);
    }
    static void line(Canvas& g,int x,int y,Ink c,const wchar_t* fmt,...){
        wchar_t buf[110]{};va_list args;va_start(args,fmt);
        _vsnwprintf_s(buf,_countof(buf),_TRUNCATE,fmt,args);va_end(args);
        g.text(x,y,c,buf);
    }
    static const wchar_t* status(Person& p,bool en){
        if(p.wood)return en?L"Carrying wood":L"Несёт груз";
        switch(p.task) {
            case Task::Outbound:return en?L"Going to forest":L"Идёт к лесу";
            case Task::Cutting:return en?L"Cutting wood":L"Рубит ветки";
            case Task::Hunting:return en?L"Hunting":L"На охоте";
            case Task::Foraging:return en?L"Gathering":L"Собирает еду";
            case Task::Home:return en?L"Returning":L"Домой";
            default:return p.role==Role::Free?(en?L"Free":L"Свободен"):(en?L"Waiting":L"Ждёт цели");
        }
    }
    static const wchar_t* notice(Note note,bool en){
        switch(note) {
            case Note::Welcome:return en?L"Select a villager and send them for wood":L"Выбери жителя и отправь за деревом";
            case Note::Working:return en?L"New job assigned":L"Работа назначена";
            case Note::NoAdult:return en?L"Select an adult":L"Нужен взрослый житель";
            case Note::NoTarget:return en?L"No suitable target nearby":L"Поблизости нет подходящей цели";
            case Note::NoForest:return en?L"No safe grove nearby":L"Нет доступной рощи";
            case Note::Back:return en?L"Returning to the food mat":L"Возвращается к складу";
            case Note::Unloaded:return en?L"Wood delivered   +%d":L"Древесина на складе   +%d";
            case Note::Blocked:return en?L"Road blocked. Choose a new job":L"Путь закрыт. Дай другое задание";
            case Note::Reserve:return en?L"Not enough food above reserve":L"Не хватит еды сверх резерва";
            case Note::Poor:return en?L"Neighbour needs these supplies":L"У соседей мало запасов";
            case Note::Busy:return en?L"Give them time to prepare":L"Нужно время на подготовку";
            case Note::Trade:return en?L"Exchange complete. Trust grew":L"Обмен завершён. Доверие выросло";
            case Note::NewSeason:return en?L"Season changed. Check supplies":L"Сезон сменился. Проверь запасы";
            case Note::Storm:return en?L"Rain ruined wood   -%d":L"Под дождём сгнило дерева   -%d";
            case Note::Protected:return en?L"Canopy kept your timber dry":L"Навес защитил запасы от дождя";
            case Note::Built:return en?L"Village upgrade ready":L"Улучшение деревни готово";
            case Note::Exists:return en?L"Already built":L"Уже построено";
            case Note::NoWood:return en?L"Need %d more wood":L"Не хватает дерева   %d";
            case Note::NoRoom:return en?L"Storage full, change trade direction":L"Нет места. Попробуй обратный обмен";
            case Note::WildFood:return en?L"Smoked provisions   +%d food":L"Коптильня   +%d еды";
            case Note::Full:return en?L"Wood storage full":L"Склад заполнен";
            case Note::Stop:return en?L"Job released. Native orders still apply":L"Работа снята. Обычный приказ остаётся";
            case Note::NoNeighbour:return en?L"No trade partners yet":L"Соседи пока не появились";
            case Note::Direct:return en?L"WASD to move. F7 marks a grove":L"Ходьба на WASD. F7 отметит рощу";
            case Note::Overview:return en?L"Back in command. Job resumed":L"Снова обзор. Поручение возвращено";
            case Note::Lost:return en?L"Control returned to the village":L"Управление возвращено деревне";
            case Note::Attack:return en?L"Make peace before trading":L"Сначала помирись с соседями";
            case Note::GoodDeal:return en?L"Regular partners. Better prices!":L"Партнёрство! Теперь цены лучше";
            case Note::Rest:return en?L"Let this villager eat or recover":L"Жителю нужно поесть или отдохнуть";
            case Note::Supply:return en?L"Low food. A gatherer is on the way":L"Еды мало. Собиратель в пути";
            case Note::NoTrade:return en?L"Store unavailable. Deal cancelled":L"Склад недоступен. Сделка отменена";
            case Note::Camp:return en?L"Feast! +3 to each skill (max 8)":L"Пир! +3 к навыкам (до 8)";
            case Note::Carry:return en?L"Carry the load home using F9":L"Доставь груз вручную через F9";
            case Note::Finished:return en?L"First camp complete   +%d wood":L"Первый очаг устроен   +%d дерева";
            case Note::FinishedFull:return en?L"First camp complete. Storage full":L"Первый очаг устроен. Склад заполнен";
            case Note::ReachGrove:return en?L"Walk to the grove or press F7 again":L"Иди к роще или снова нажми F7";
            case Note::WaitAtGrove:return en?L"Stay close until the load is ready":L"Подожди у дерева до конца сбора";
            case Note::BringItHome:return en?L"Carry %d wood home or use F9":L"Верни на склад %d дерева или жми F9";
            case Note::BusyHands:return en?L"Let them deliver the food first":L"Пусть житель сначала донесёт еду";
            case Note::Unknown:return en?L"Save version unsupported":L"Версия сохранения не поддерживается";
            default:return en?L"Ready":L"Деревня готова";
        }
    }
    void paint(Canvas& g,Village& village,const Scene& w,const wchar_t* personName,const wchar_t* tribeName) {
        auto& m=village.s;auto& ui=village.ui;
        auto& t=ui.toast;
        bool en=ui.english;
        used=0;
        if(ui.folded){
            line(g,14,11,snow,en?L"Food  %d    Wood  %d    Village  %d":L"Еда  %d    Дерево  %d    Жители  %d",w.food,village.availableWood(),w.population);
            button(g,290,7,48,24,Action::Fold,L"+ F6");return;
        }
        g.text(14,11,mint,en?L"Continuum    First camp":L"Continuum    Первый очаг");
        button(g,211,7,40,24,Action::Language,en?L"RU":L"EN");
        button(g,255,7,29,24,Action::Help,L"?",ui.page==3);
        button(g,288,7,50,24,Action::Fold,L"- F6");
        line(g,14,43,snow,en?L"Food   %d":L"Еда   %d",w.food);
        line(g,110,43,gold,en?L"Wood   %d / %d":L"Дерево   %d / %d",village.availableWood(),MaxWood);
        line(g,246,43,snow,en?L"People  %d":L"Жители  %d",w.population);
        const wchar_t* names[]={en?L"Bloom":L"Расцвет",en?L"Drought":L"Засуха",en?L"Rains":L"Дожди"};
        int secs=(SeasonMs-m.clock+999)/1000;
        line(g,14,67,soft,L"%s   %d:%02d",names[m.season%3],secs/60,secs%60);
        line(g,159,67,soft,en?L"Next   %s":L"Далее   %s",names[(m.season+1)%3]);
        if(m.season%3==1 && !m.has(Build::Store))g.text(289,67,gold,L"-4");
        button(g,10,104,101,28,Action::People,en?L"Jobs":L"Жители",ui.page==0);
        button(g,115,104,111,28,Action::Works,en?L"Village":L"Деревня",ui.page==1);
        button(g,230,104,106,28,Action::Trade,en?L"Trade":L"Соседи",ui.page==2);
        if(ui.page==0){
            button(g,10,143,28,27,Action::Previous,L"<");
            button(g,308,143,28,27,Action::Next,L">");
            auto* p=village.worker(ui.choice);
            wchar_t label[48]{};
            sheets::Sheet::shortName(label,personName,186);
            line(g,48,149,snow,L"%d / %d    %ls",w.index(ui.choice)+1,w.count,label);
            if(p) {
                line(g,15,180,ui.pilot==Invalid?soft:mint,L"%s",ui.pilot==Invalid?status(*p,en):(en?L"Direct control":L"Вручную"));
                const auto* actor=w.byId(p->id);
                if(ui.pilot!=Invalid && actor && (p->wood || ui.manualChop)){
                    auto target=p->wood?w.home:ui.waypoint;
                    int d=int(distance(actor->pos,target));
                    if(!p->wood && d<=6)line(g,171,180,mint,en?L"Cutting    %d%%":L"Заготовка  %d%%",ui.chopMs*100/cutTime(m,*p));
                    else line(g,171,180,gold,p->wood?(en?L"Home    %d":L"До склада   %d"):(en?L"Grove    %d":L"До рощи   %d"),d);
                }
                else if(ui.pilot!=Invalid)g.text(171,180,mint,L"W   A   S   D");
                else if(p->wood)line(g,171,180,gold,en?L"Load  %d":L"Груз  %d",p->wood);
                else if(p->task==Task::Cutting)line(g,171,180,mint,en?L"Progress    %d%%":L"Собрано    %d%%",p->effort*100/cutTime(m,*p));
                else line(g,171,180,soft,en?L"Skill %d    XP %d":L"Навык %d   Опыт %d",level(practice(*p)),practice(*p));
            }
            button(g,10,206,101,30,Action::PickWood,en?L"Wood  F7":L"Лес  F7",p && p->role==Role::Wood);
            button(g,115,206,111,30,Action::Hunt,en?L"Hunt  F8":L"Охота  F8",p && p->role==Role::Hunter);
            button(g,230,206,106,30,Action::Gather,en?L"Forage":L"Сбор еды",p && p->role==Role::Picker);
            button(g,10,241,140,30,Action::Pilot,ui.pilot==Invalid?(en?L"Control  F9":L"Управлять  F9"):(en?L"Release  F9":L"Отпустить  F9"),ui.pilot!=Invalid);
            button(g,154,241,83,30,Action::Recall,en?L"Home":L"Домой");
            button(g,241,241,95,30,Action::Stop,en?L"End job":L"Снять");
        }else if(ui.page==1){
            auto project=[&](int y,Action a,Build b,const wchar_t* name,const wchar_t* effect){
                wchar_t txt[48]{};
                swprintf_s(txt,m.has(b)?L"%s  +":L"%s   %d",name,cost(b));
                button(g,10,y,150,29,a,txt,m.has(b),!m.has(b) && village.availableWood()<cost(b)); g.text(170,y+6,soft,effect);
            };
            project(142,Action::Workshop,Build::Workshop,en?L"Workshop":L"Мастерская",en?L"+1 wood per trip":L"+1 дерево за рейс");
            project(176,Action::Dryer,Build::Dryer,en?L"Smokehouse":L"Коптильня",en?L"+1 food for every 5":L"+1 еда за каждые 5");
            project(210,Action::Store,Build::Store,en?L"Canopy":L"Навес",en?L"Rain protection":L"От сырости");
            button(g,10,244,150,28,Action::Picnic,en?L"Camp feast":L"Пир у костра");
            g.text(170,250,soft,en?L"5 wood + 8 food":L"5 дерева и 8 еды");
        }else if(ui.page==2){
            if(w.partnerCount){
                auto& n=w.neighbours[ui.neighbour];
                auto* p=village.partner(n.id);
                button(g,10,141,28,26,Action::PrevNeighbour,L"<");
                wchar_t label[48]{};
                sheets::Sheet::shortName(label,tribeName,208);
                line(g,47,146,snow,L"%d/%d   %ls",ui.neighbour+1,w.partnerCount,label);
                button(g,308,141,28,26,Action::NextNeighbour,L">");
                if(p){
                    auto buy=price(*p,n.food,false),sell=price(*p,n.food,true);
                    line(g,14,174,soft,en?L"Stock   %d food   %d wood":L"Запас соседей   %d еды   %d дерева",n.food,p->wood);
                    wchar_t offer[80]{};
                    swprintf_s(offer,en?L"Give %d food     >     Get %d wood":L"Отдать %d еды     >     Взять %d дерева",sell.food,sell.wood);
                    button(g,10,197,326,26,Action::SellFood,offer,false,n.hostile || p->wait || !village.canSpend(w.food,sell.food));
                    swprintf_s(offer,en?L"Give %d wood     >     Get %d food":L"Отдать %d дерева     >     Взять %d еды",buy.wood,buy.food);
                    button(g,10,228,326,26,Action::BuyFood,offer,false,n.hostile || p->wait || village.availableWood()<buy.wood);
                    if(n.hostile)g.text(14,260,gold,en?L"At war":L"Вражда");
                    else if(p->wait)line(g,14,260,gold,en?L"Next trade in %d s":L"Новый обмен через %d с",(p->wait+999)/1000);
                    else g.text(14,260,mint,p->deals>=2?(en?L"Partners":L"Союз торговцев"):(en?L"2 trades for better prices":L"После двух обменов цены лучше"));
                }
            }else{
                g.text(16,155,mint,en?L"No neighbours in sight":L"Соседей пока нет");
                g.text(16,182,snow,en?L"Gather wood, build an upgrade":L"Собери дерево и улучши деревню.");
                g.text(16,207,snow,en?L"and host a feast while you wait.":L"Устрой пир, пока ждёшь.");
                g.text(16,239,soft,en?L"Offers appear here automatically.":L"Предложения появятся здесь.");
            }
        }else{
            g.text(15,143,mint,m.completed?(en?L"First camp complete":L"Первый очаг устроен"):(en?L"First camp   /   +5 wood":L"Первый очаг   /   +5 дерева"));
            line(g,15,168,snow,en?L"Gather %d/6 wood and %d/10 food":L"Принеси %d/6 дерева и %d/10 еды",smaller(m.delivered,6),smaller(m.meals,10));
            line(g,15,192,m.works?mint:snow,en?L"Build one upgrade   %d/1":L"Улучши деревню   %d/1",m.works?1:0);
            line(g,15,216,(m.feasts||m.trades)?mint:snow,en?L"Feast or trade   %d/1":L"Устрой пир или обмен   %d/1",(m.feasts||m.trades)?1:0);
            g.text(15,243,soft,en?L"Select a portrait or use < and >.":L"Нажми на портрет или выбери < и >.");
            g.text(15,263,soft,en?L"F9 and WASD to steer. F6 to hide.":L"F9 и WASD для ходьбы. F6 свернуть.");
        }
        line(g,14,298,snow,en?L"Reserve   %d":L"Резерв   %d",m.reserve);
        button(g,10,354,326,29,Action::Extended,en?L"Village affairs    F5":L"Дела поселения    F5");
        button(g,121,291,34,27,Action::ReserveDown,L"-");
        button(g,160,291,34,27,Action::ReserveUp,L"+");
        button(g,199,291,137,27,Action::Auto,m.autoReturn?(en?L"Auto food on":L"Автосбор вкл."):(en?L"Auto food off":L"Автосбор выкл."),m.autoReturn!=0);
        if(t.visible>0)line(g,14,333,gold,notice(t.note,en),t.amount);
        else if(m.season%3==1 && !m.has(Build::Store))g.text(14,333,gold,en?L"Build a canopy before the rains":L"Построй навес до дождей");
        else if(!m.completed)g.text(14,333,mint,en?L"First camp   /   Press ? for goals":L"Нажми «?», чтобы увидеть цели");
        else line(g,14,333,mint,en?L"Wood  %d    Trades  %d":L"Дерево  %d    Обмены  %d",m.delivered,m.trades);
    }
};
}
