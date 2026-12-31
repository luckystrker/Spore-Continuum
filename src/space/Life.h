#pragma once
#include "Transfer.h"
namespace galaxy {
inline const wchar_t* bloomName(Bloom k,Nav& n){
    const wchar_t* ru[]={L"Микробы",L"Существа",L"Племена",L"Города",L"Империя"};
    const wchar_t* en[]={L"Microbes",L"Creatures",L"Tribes",L"Cities",L"Empire"};
    return n.en?en[int(k)]:ru[int(k)];
}
struct LifeOffice {
    Cultivator creator;
    HabitatVisit visit;
    Nursery web;
    Id previous=None,partner=None;
    Feeding role=Feeding::Grazer;
    Niche niche=Niche::Plains;
    void sync(State& s){
        auto* x=s.life.selected();
        if(x && x->id!=previous){previous=x->id;role=x->diet;niche=x->niche;}
    }
    void show(State& s,Nav& n,Sheet& q){
        auto* k=s.life.selected();
        if(k){
            auto* p=s.worlds.get(k->world);
            q.format(accent,L"%.15ls  ·  %.14ls   #%u",speciesLabel(k,n),title(p,n),unsigned(k-s.life.catalog.begin())+1);
        }else q.text(n.t(L"Отсканируй мир или создай вид",L"Scan a planet or design a species"),muted);
        q.row({{LPrevKind,L"<"},{LSurvey,n.t(L"Сканировать",L"Survey")},{LNextKind,L">"}});
    }
    Ship* otherBay(State& s,bool next=false){
        auto* ship=s.navy.flying();if(!ship)return nullptr;
        auto allow=[&](Ship& v){
            return v.alive && v.at==s.system && v.owner==s.player && v.id!=ship->id &&
                (v.id==s.navy.aboard || v.carrier==ship->id);
        };
        auto* old=s.navy.ships.get(partner);
        if(next || !old || !allow(*old))partner=ptrId(s.navy.ships.cycle(partner,1,allow));
        return s.navy.ships.get(partner);
    }
    void act(State& s,Book& b,Helm& helm,Nav& n,int k,workshop::Session& edit,Consent& c){
        sync(s);
        auto& l=s.life;auto* p=helm.target(s);auto* x=l.selected();auto* v=s.navy.flying();
        if(k==LStart){crossing.request(s,p,b,n,helm);return;}
        if(k==LAbort){crossing.cancel(s,b,n);return;}
        if(k==LSurvey){
            if(!s.here() || !surface(s)){n.say(L"Для сканирования войди на планету",L"Enter a planet to scan it");return;}
            helm.look(s.here());
            if(scanWorld(s,b,*s.here()))n.say(L"Виды добавлены в архив",L"Species catalogued");
            else n.say(L"Новых видов пока нет",L"No new species found");
            return;
        }
        if(k==LPrevKind || k==LNextKind){
            auto* pick=l.catalog.cycle(l.choice,k==LPrevKind?-1:1,[](Kind& item){return true;});
            if(!pick){n.missing();return;}
            l.choice=pick->id;sync(s);return;
        }
        if(k==LPreviousLocal || k==LNextLocal){
            if(!p){n.missing();return;}
            auto* pick=l.catalog.cycle(l.choice,k==LPreviousLocal?-1:1,[&](Kind& item){return l.population(p->id,item.id)!=nullptr;});
            if(pick){l.choice=pick->id;sync(s);}else n.missing();return;
        }
        if(k==LSize){creator.size=wrap(creator.size,3);return;}
        if(k==LPlant || k==LAnimal || k==LCopy || k==LReconstruct){
            Type type=k==LPlant || (k==LCopy && x && x->diet==Feeding::Plant)?Type::Plant:Type::Species;
            creator.begin(s,b,n,edit,type,k==LCopy,k==LReconstruct);return;
        }
        if(k==LNew){
            for(Type type:{Type::Species,Type::Body,Type::Plant}){
                Key a=availableDesign(b,type);
                if(a.ok() && !scanLookup(s,a) && registerKind(s,b,a,s.here(),type==Type::Plant,true)){n.ok();return;}
            }
            n.say(L"Выбери новый образ в архиве",L"Select a new design in the archive");return;
        }
        if(k==LPlaceWeb || k==LRelease){web.apply(s,p,b,n,k==LPlaceWeb,c);return;}
        if(k==LReserve){
            if(!c.allow(s,p,b,n,k,6))return;
            if(setReserve(s,*p,b))n.ok();else n.failed();return;
        }
        if(k==LMonolith){
            auto* civ=p?l.society(p->id):nullptr;
            if(!civ || civ->level==Bloom::Ships || !c.allow(s,p,b,n,k,7,false))return;
            if(!civ->monolith && !s.post(b,s.player,None,6000,Bill::Lab,civ->id)){n.funds();return;}
            civ->monolith=1;civ->stopped=0;n.ok();return;
        }
        if(k==LHold){
            if(auto* civ=p?l.society(p->id):nullptr){civ->stopped=!civ->stopped;n.ok();}else n.missing();
            return;
        }
        if(!x || x->lost && k!=LCousin){n.missing();return;}
        if(k==LCousin){
            if(auto* parent=l.catalog.get(x->parent))l.choice=parent->id;
            else if(auto* child=l.catalog.cycle(x->id,1,[&](Kind& a){return a.parent==x->id;}))l.choice=child->id;
            else n.missing();
            return;
        }
        if(k==LSeed){
            if(!c.allow(s,p,b,n,k,12) || !v)return;
            int slot=v->hold.sample(x->id);
            if(slot<0){blocked(NurseryIssue::NoSample,n);return;}
            if(!freeSite(s,*p) || !workshop::available(x->asset) || !beginCulture(s,b,*p,*x,false)){
                n.say(L"Нужен свободный мир и животное",L"Need an unclaimed world and fauna");return;
            }
            v->hold.samples[slot]=0;n.ok();return;
        }
        if(k==LKeep){
            for(int i=0;i<l.group;++i)if(l.roster[i]==x->id){n.say(L"Уже в наборе",L"Already in template");return;}
            if(l.group>=FoodWeb){n.fit();return;}
            l.roster[l.group++]=x->id;n.ok();return;
        }
        if(k==LForget){
            for(int i=0;i<l.group;++i)if(l.roster[i]==x->id){l.roster[i]=l.roster[--l.group];n.ok();return;}
            n.missing();return;
        }
        if(k==LEat){
            for(int i=0;i<3;++i){role=Feeding(wrap(int(role),3));if(x->can(role))break;}
            return;
        }
        if(k==LEnvironment){
            niche=Niche(wrap(int(niche),4));
            if(niche==Niche::Reef && !x->marine){niche=Niche::Desert;n.say(L"Тело не подходит для рифов",L"This body cannot use reefs");}
            return;
        }
        if(k==LRestore){
            if(bench(s)==None){n.say(L"Нужна лаборатория",L"Use a laboratory");return;}
            if((x->diet!=role || x->niche!=niche) && branch(s,b,*x,niche,role,false))n.ok();else n.failed();return;
        }
        if(!v){n.missing();return;}
        if(k==LDuplicate){
            auto lab=bench(s);
            if(lab==None){n.say(L"Нужна лаборатория или родной мир",L"Use a lab or your homeworld");return;}
            if(!workshop::available(x->asset)){blocked(NurseryIssue::Unavailable,n);return;}
            if(!v->room() || v->hold.sample(0)<0){n.fit();return;}
            if(replicate(s,b,*v,*x,lab))n.ok();else n.funds();
        }else if(k==LRecycle){
            int slot=v->hold.sample(x->id);
            if(slot<0){n.missing();return;}
            v->hold.samples[slot]=0;cap(l.abandoned,1,100000000);n.ok();
        }else if(k==LNextTool)otherBay(s,true);
        else if(k==LTransfer || k==LRebuild){
            auto* peer=otherBay(s);
            if(peer && (k==LTransfer?moveSpecimen(s,*v,*peer,x->id):moveSpecimen(s,*peer,*v,x->id)))n.ok();
            else n.say(L"Проверь стыковку и место в трюме",L"Check docking and cargo room");
        }
    }
    void panel(State& s,Book& b,Helm& helm,Nav& n,Sheet& q,Consent& c){
        sync(s);
        auto& l=s.life;auto* p=helm.target(s);auto* x=l.selected();auto* v=s.navy.flying();
        const wchar_t* ru[]={L"Архив жизни",L"Мастерская",L"Образцы",L"Возрождение",L"Сообщество",L"Наблюдения",L"Новый разум",L"Кампания вида"};
        const wchar_t* en[]={L"Life archive",L"Workshop",L"Specimens",L"Restoration",L"Ecosystem",L"Populations",L"Intelligence",L"New campaign"};
        if(!n.start(q,n.en?en[limit(n.page,0,7)]:ru[limit(n.page,0,7)],8))return;
        if(n.page>=4 || n.page==2)helm.pick(s,n,q);
        if(n.page!=3)show(s,n,q);
        auto* herd=p && x?l.population(p->id,x->id):nullptr;
        bool active=x && !x->lost;
        const wchar_t* hint=nullptr;
        switch(n.page){
        case 0:
            if(x){
                q.format(clearText,L"%ls   ·   %ls    #%08X",food(x->diet,n),habitatName(x->niche,n),x->asset.instance);
                auto* ancestor=l.catalog.get(x->parent);
                q.format(muted,n.t(L"Предок    %.23ls",L"Ancestor    %.23ls"),ancestor?speciesLabel(ancestor,n):L"—");
                if(x->restored)q.text(n.t(L"Линия восстановлена по находкам",L"Reconstructed from evidence"),positive);
            }
            q.row({{LCousin,n.t(L"Родство",L"Lineage")},{LNew,n.t(L"Из образов",L"Import design")}});
            q.row({{LToSample,n.t(L"К образцам",L"Specimens")},{LClimate,n.t(L"Климат",L"Climate")}});
            hint=n.t(L"Сканирование не занимает трюм",L"Scans take no cargo space");break;
        case 1:
            q.row({{LPlant,n.t(L"Растение",L"Plant")},{LSize,sizeName(creator.size,n)},{LAnimal,n.t(L"Животное",L"Animal")}});
            q.row({{LCopy,n.t(L"Изменить копию",L"Edit a copy"),false,active},{LNew,n.t(L"Из образов",L"Import design")}});
            q.row({{LEat,food(role,n),false,active},{LEnvironment,habitatName(niche,n),false,active}});
            q.row({{LRestore,n.t(L"Создать отдельную ветвь",L"Create a separate branch"),false,active && (x->niche!=niche || x->diet!=role)}});
            hint=bench(s)==None?n.t(L"Нужна лаборатория или родной мир",L"Use a lab or your homeworld"):n.t(L"Доступна лаборатория",L"Lab available");break;
        case 2:{
            int quantity=0;
            if(v && active)for(Id id:v->hold.samples)if(id==x->id)++quantity;
            auto* peer=otherBay(s);
            q.format(clearText,n.t(L"Проб %d    Мест %d    § %d",L"Samples %d    Room %d    § %d"),quantity,v?v->room():0,s.accounts.personal);
            q.row({{LDuplicate,L"§ 180",false,active},{LRelease,n.t(L"Заселить",L"Release"),false,quantity>0},
                {LRecycle,n.t(L"Убрать",L"Discard"),false,quantity>0}});
            if(peer){
                q.format(muted,n.t(L"Стыковка    Борт #%08X",L"Docked    Ship #%08X"),peer->id);
                q.row({{LNextTool,n.t(L"Борт >",L"Ship >")},{LTransfer,n.t(L"Отдать",L"Send")},{LRebuild,n.t(L"Забрать",L"Take")}});
            }
            hint=n.t(L"Воспроизведение в лаборатории",L"Duplicate samples at a laboratory");break;
        }
        case 3:{
            auto& r=s.journey.relics;
            q.format(accent,n.t(L"Свидетельства    %d / 3",L"Evidence    %d / 3"),r.found());
            for(int i=0;i<3;++i)q.format(clearText,L"%d   ·   %.23ls",i+1,r.places[i]?title(s.worlds.get(r.places[i]),n):L"—");
            q.text(r.copied?n.t(L"Сохранилась новая ветвь",L"New branch archived"):
                r.learned?n.t(L"Осталось воссоздать облик",L"Reconstruct the original form"):n.t(L"Изучи находки на трёх мирах",L"Study finds on three worlds"),muted);
            q.row({{LReconstruct,n.t(L"Восстановить в редакторе",L"Reconstruct in editor"),false,r.learned && r.vanished.ok() && !r.copied}});
            hint=n.t(L"Находки расшифрует лаборатория",L"Decode finds in a laboratory");break;
        }
        case 4:{
            bool reserve=p && l.park(p->id);
            int totals[3]{};for(int i=0;i<l.group;++i)if(auto* it=l.catalog.get(l.roster[i]))++totals[int(it->diet)];
            q.format(clearText,n.t(L"Растений %d   Травоядных %d   Хищников %d",L"Plants %d   Grazers %d   Hunters %d"),totals[0],totals[1],totals[2]);
            q.row({{LKeep,n.t(L"В набор",L"Include"),false,active},{LForget,n.t(L"Убрать",L"Exclude"),false,active}});
            q.row({{LPlaceWeb,n.t(L"Перенести",L"Transplant"),false,l.group>0},{LReserve,reserve?n.t(L"Открыть",L"Lift reserve"):L"§ 2300",reserve}});
            hint=n.t(L"§ 180 за вид. Заповедник § 2300",L"§ 180 per species. Reserve § 2300");break;
        }
        case 5:
            if(herd){
                q.format(clearText,n.t(L"Особи %d    Устойчивость %d%%",L"Population %d    Fitness %d%%"),herd->count,herd->fitness);
                q.format(accent,n.t(L"Поколение %d    %ls",L"Generation %d    %ls"),herd->aged,herd->extinct?n.t(L"Вымер",L"Extinct"):
                    herd->intelligent?n.t(L"Разум",L"Sapient"):n.t(L"Дикий",L"Wild"));
            }else q.text(n.t(L"Здесь этой линии нет",L"No population here"),muted);
            q.row({{LPreviousLocal,n.t(L"< Местные",L"< Local")},{LNextLocal,n.t(L"Местные >",L"Local >")}});
            q.row({{LCousin,n.t(L"Родство",L"Lineage")},{LToSample,n.t(L"Образцы",L"Samples")}});break;
        case 6:{
            auto* civ=p?l.society(p->id):nullptr;
            if(civ){
                q.format(accent,L"%ls   ·   %d%%   %.12ls",bloomName(civ->level,n),civ->progress,speciesLabel(l.catalog.get(civ->kind),n));
                q.format(muted,L"1·%u   2·%u   3·%u   4·%u   5·%u",civ->record[0],civ->record[1],civ->record[2],civ->record[3],civ->record[4]);
                q.row({{LHold,civ->stopped?n.t(L"Продолжить",L"Resume"):n.t(L"Пауза",L"Pause"),civ->stopped!=0,civ->level!=Bloom::Ships},
                    {LMonolith,n.t(L"Монолит § 6000",L"Monolith § 6000"),civ->monolith!=0,!civ->monolith && civ->level!=Bloom::Ships}});
                if(civ->ready)hint=n.t(L"Покинь планету для контакта",L"Leave the planet for contact");
            }else{
                q.text(n.t(L"Образец задаёт облик потомков",L"One sample guides evolution"),muted);
                q.row({{LSeed,n.t(L"Начать с простейших",L"Seed simple life"),false,active && x->diet!=Feeding::Plant}});
                hint=n.t(L"Нужен свободный мир с T1 и выше",L"Requires an unclaimed T1+ world");
            }
            break;
        }
        case 7:crossing.draw(s,n,q);break;
        }
        c.explain(s,p,b,n,q);
        n.end(q,hint);
    }
    void pin(State& s,sheets::Native& root,sheets::Markers& pins,Nav& n){
        if(n.area!=Life || !s.here() || !surface(s))return;
        auto& l=s.life;auto* h=l.population(s.planet,l.choice);
        if(h && !h->extinct && h->focus.pos())pins.label(root,h->focus,speciesLabel(l.selected(),n),positive);
    }
};
}
