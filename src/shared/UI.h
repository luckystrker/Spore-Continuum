#pragma once
#include "History.h"
namespace history {
using sheets::clearText;using sheets::accent;using sheets::positive;using sheets::muted;
inline const wchar_t* explain(Cause value,bool en){
    switch(value){
    case Cause::Begin:return en?L"Stage started":L"Начало этапа";
    case Cause::Lineage:return en?L"New species appearance":L"Новый облик вида";
    case Cause::Inheritance:return en?L"Legacy received":L"Наследие принято";
    case Cause::Adaptation:return en?L"Species adapted":L"Приспособление вида";
    case Cause::FirstNest:return en?L"First nest":L"Родовое гнездо";
    case Cause::Contact:return en?L"First contact":L"Первый контакт";
    case Cause::Clue:return en?L"Ancient clue":L"След древних";
    case Cause::Discovery:return en?L"Discovery":L"Открытие";
    case Cause::Structure:return en?L"Construction":L"Строительство";
    case Cause::Research:return en?L"Technology learned":L"Изучена технология";
    case Cause::Population:return en?L"Population change":L"Изменение населения";
    case Cause::Weather:return en?L"Weather change":L"Смена погоды";
    case Cause::Struggle:return en?L"Border battle":L"Бой у границы";
    case Cause::Accord:return en?L"Treaty signed":L"Договор заключён";
    case Cause::Separation:return en?L"Independence declared":L"Объявлена независимость";
    case Cause::Conquest:return en?L"Change of control":L"Смена власти";
    case Cause::Trade:return en?L"Market trade":L"Сделка на рынке";
    case Cause::Convoy:return en?L"Freight delivered":L"Рейс завершён";
    case Cause::Pirate:return en?L"Pirate raid":L"Нападение пиратов";
    case Cause::Contract:return en?L"Contract completed":L"Работа по договору";
    case Cause::Emergency:return en?L"Distress call":L"Сигнал бедствия";
    case Cause::Rescue:return en?L"Relief arrived":L"Помощь прибыла";
    case Cause::Loss:return en?L"Loss":L"Потери";
    case Cause::Return:return en?L"Return":L"Возвращение";
    case Cause::Expedition:return en?L"Expedition result":L"Итог экспедиции";
    case Cause::Relic:return en?L"Relic analysed":L"Разобрана находка";
    case Cause::Adventure:return en?L"Adventure outcome":L"Итог приключения";
    case Cause::Colony:return en?L"Colony founded":L"Колония основана";
    case Cause::Industry:return en?L"Production":L"Производство";
    case Cause::Consent:return en?L"Permission granted":L"Получено разрешение";
    case Cause::Climate:return en?L"Climate changed":L"Климат изменился";
    case Cause::Restoration:return en?L"Species revived":L"Вид восстановлен";
    case Cause::Rewilding:return en?L"Reserve established":L"Заповедник создан";
    case Cause::Experiment:return en?L"Experiment completed":L"Опыт завершён";
    case Cause::Awakening:return en?L"Sentience emerged":L"Появился разум";
    case Cause::Interference:return en?L"Interference":L"Вмешательство";
    case Cause::Migration:return en?L"Migration":L"Миграция";
    case Cause::Origin:return en?L"Life seeded":L"Зарождение жизни";
    case Cause::Campaign:return en?L"New species campaign":L"Новая история вида";
    case Cause::Fleet:return en?L"Fleet order":L"Приказ флоту";
    case Cause::Boarding:return en?L"Boarding":L"Абордаж";
    case Cause::Salvage:return en?L"Cargo recovered":L"Возвращён груз";
    case Cause::Grox:return en?L"Grox response":L"Отклик Гроксов";
    case Cause::Earth:return en?L"Signal from Earth":L"Сигнал с Земли";
    case Cause::Threat:return en?L"Galactic threat":L"Галактическая угроза";
    case Cause::Union:return en?L"Worlds united":L"Союз миров";
    case Cause::Resolution:return en?L"Law enacted":L"Принят закон";
    case Cause::Ending:return en?L"Fate of the galaxy":L"Судьба галактики";
    default:return L"";
    }
}

inline const wchar_t* stageName(Stage value,bool en){
    switch(value){
    case Stage::Cell:return en?L"Cell":L"Клетка";
    case Stage::Creature:return en?L"Creature":L"Существо";
    case Stage::Tribe:return en?L"Tribe":L"Племя";
    case Stage::City:return en?L"Civilization":L"Цивилизация";
    case Stage::Space:return en?L"Space":L"Космос";
    default:return L"";
    }
}

inline const wchar_t* designName(Type value,bool en){
    switch(value){
    case Type::Cell:return en?L"Cell":L"Клетка";
    case Type::Body:return en?L"Body":L"Тело";
    case Type::Outfit:return en?L"Outfit":L"Наряд";
    case Type::Building:return en?L"Building":L"Постройка";
    case Type::Vehicle:return en?L"Vehicle":L"Техника";
    case Type::Ship:return en?L"Ship":L"Корабль";
    case Type::Station:return en?L"Station":L"Станция";
    case Type::Plant:return en?L"Plant":L"Растение";
    case Type::Species:return en?L"Species":L"Вид";
    case Type::Adventure:return en?L"Adventure":L"Приключение";
    default:return L"";
    }
}

inline const wchar_t* inheritance(Origin value,bool en){
    switch(value){
    case Origin::Neutral:return en?L"Free choice":L"Свободный выбор";
    case Origin::Nurture:return en?L"Cooperation":L"Сотрудничество";
    case Origin::Force:return en?L"Strength":L"Сила";
    case Origin::Invention:return en?L"Invention":L"Изобретательство";
    default:return L"";
    }
}

// Commands below 60000 belong to the currently visible module only.
enum Common:int {
    Previous=65001,Next,Overview,Fold,Journal,Library,Help,Language,Home,Return,
    Older,Newer,Origins,Earlier,Later,EditCopy,Choose,NextType,Details,PrevLine,NextLine,
    FirstBook=65100
};
enum class Section:int {Main,Index,History,Archive,Assistance,Lineage};
struct Controls {
    float x=0,y=0,z=0;
    bool fire=false,sprint=false,alt=false;
};
struct Nav {
    int area=0,page=0,count=1,item=0,entry=0,line=0,previous=0;
    bool en=false,fold=false;
    Section section=Section::Main;
    wchar_t result[105]{};
    int ttl=0;
    const wchar_t* t(const wchar_t* ru,const wchar_t* english)const{return en?english:ru;}
    void say(const wchar_t* ru,const wchar_t* english,int hold=4300){wcsncpy_s(result,t(ru,english),_TRUNCATE);ttl=hold;}
    void busy(){say(L"Сначала заверши текущее действие",L"Finish the current action first");}
    void failed(){say(L"Здесь это действие недоступно",L"This action is unavailable here");}
    void missing(){say(L"Сначала выбери цель",L"Choose a target first");}
    void funds(){say(L"Не хватает средств",L"Insufficient funds");}
    void fit(){say(L"Нет свободного места",L"Not enough room");}
    void ok(){say(L"Готово",L"Done",2300);}
    void focus(int a,int p=0){section=Section::Main;area=a;page=p;item=0;fold=false;ttl=0;}
    void tick(int dt){ttl=remaining(ttl,dt);}
    bool start(Sheet& q,const wchar_t* title,int pages){
        count=high(1,pages);page=limit(page,0,count-1);
        return q.heading(title,Previous,Next,Overview,Fold,fold);
    }
    void end(Sheet& q,const wchar_t* hint=nullptr){
        if(fold)return;
        if(ttl || hint){q.gap();q.text(ttl?result:hint,ttl?accent:muted);}
        q.gap(4);
        if(section==Section::Main){
            q.row({{Overview,t(L"Разделы",L"Sections")},{Journal,t(L"Журнал",L"Journal")},{Library,t(L"Образы",L"Designs")}});
        }else q.row({{Return,t(L"В игру",L"Return")},{Overview,t(L"Разделы",L"Sections")},{Language,t(L"English",L"Русский")}});
    }
    bool common(int action,Book& book){
        if(action==Fold){fold=!fold;return true;}
        if(!action || fold)return false;
        if(action>=60000)ttl=0;
        switch(action){
        case Overview:section=section==Section::Index?Section::Main:Section::Index;return true;
        case Previous:case Next:
            if(section!=Section::Main){section=Section::Main;return true;}
            page=wrap(page,count,action==Next?1:-1);item=0;return true;
        case Journal:section=Section::History;entry=0;return true;
        case Origins:section=Section::Lineage;line=book.family.current;return true;
        case Library:section=Section::Archive;item=high(0,book.archive.used-1);return true;
        case Earlier:case Later:item=wrap(item,book.archive.used,action==Later?1:-1);return true;
        case PrevLine:case NextLine:line=wrap(line,book.family.used,action==NextLine?1:-1);return true;
        case Older:case Newer:entry=wrap(entry,book.used,action==Older?1:-1);return true;
        case Help:section=Section::Assistance;return true;
        case Return:section=Section::Main;item=0;return true;
        case Language:en=!en;return true;
        default:return false;
        }
    }
    template<class Knows>void extra(Sheet& q,Book& b,Knows known){
        if(section==Section::History){
            if(!q.heading(t(L"Журнал",L"Journal"),Newer,Older,Overview,Fold,fold))return;
            auto* p=b.visible(entry,known);
            if(!p && entry){entry=0;p=b.visible(0,known);}
            if(p){
                q.format(muted,t(L"%ls    %u мин назад",L"%ls    %u min ago"),stageName(p->when,en),(b.second-p->date)/60);
                q.text(explain(p->cause,en),accent);
                if(p->actor!=None)q.format(clearText,t(L"Участник  %04X",L"Actor  %04X"),p->actor&65535u);
                if(p->target!=None)q.format(clearText,t(L"Объект  %04X",L"Subject  %04X"),p->target&65535u);
                if(p->amount)q.format(positive,t(L"Результат  %+d",L"Result  %+d"),p->amount);
                p->read=1;
            }else q.text(t(L"Пока нет событий",L"No events yet"));
            q.row({{Older,t(L"Раньше",L"Older")},{Newer,t(L"Позже",L"Newer")}});
            q.row({{Origins,t(L"История вида",L"Ancestry")}});
        }else if(section==Section::Lineage){
            if(!q.heading(t(L"Родословная",L"Ancestry"),PrevLine,NextLine,Overview,Fold,fold))return;
            if(b.family.used){
                line=limit(line,0,b.family.used-1);
                auto& f=b.family.lines[line];auto& start=b.visits[int(f.stage)];
                q.format(accent,t(L"%ls    Вид %04X",L"%ls    Species %04X"),stageName(f.stage,en),f.id&65535u);
                if(f.parent!=None)q.format(clearText,t(L"Предок %04X",L"Ancestor %04X"),f.parent&65535u);
                else q.text(t(L"Начало этой истории",L"Start of this lineage"));
                q.text(inheritance(f.trait,en),positive);
                q.text(t(L"Любой путь по-прежнему открыт",L"Other paths remain open"),muted);
                q.format(muted,t(L"Время %u мин    Решения %d",L"Time %u min    Choices %d"),(start.last-start.since)/60,start.inputs);
            }
            q.row({{Journal,t(L"К событиям",L"Events")}});
        }else if(section==Section::Archive){
            if(!q.heading(t(L"Образы",L"Designs"),Earlier,Later,Overview,Fold,fold))return;
            if(b.archive.used){
                item=limit(item,0,b.archive.used-1);auto& a=b.archive.items[item];
                q.format(accent,L"%ls     %d / %d",designName(a.type,en),item+1,b.archive.used);
                q.format(clearText,t(L"Модель %08X    Вид %04X",L"Model %08X    Species %04X"),a.asset.instance,a.lineage&65535u);
                if(a.prior!=None)q.format(muted,t(L"Прошлая версия %04X",L"Previous version %04X"),a.prior&65535u);
                if(!a.compatible)q.text(t(L"Не хватает модели или деталей",L"Missing a model or parts"),accent);
                q.row({{Choose,t(L"Выбрать",L"Select"),b.archive.chosen[int(a.type)]==a.id},
                       {EditCopy,t(L"Изменить копию",L"Edit copy"),false,a.compatible!=0}});
            }else q.text(t(L"Сначала создай творение",L"Create a design first"));
        }else{
            if(!q.heading(t(L"Управление",L"Controls"),Return,Return,Overview,Fold,fold))return;
            q.text(t(L"F6 сворачивает панель",L"F6 folds the panel"));
            q.text(t(L"Стрелки над панелью меняют страницу",L"Header arrows switch pages"));
            q.text(t(L"Открой «Разделы» для выбора задач",L"Open Sections to choose an activity"));
            q.text(t(L"Журнал хранит последствия решений",L"Journal records consequences"));
            q.text(t(L"Сохраняй игру обычным способом",L"Use the standard save command"));
        }
        end(q);
    }
};
}
