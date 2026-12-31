#pragma once
#include "Camps.h"

namespace galaxy {
enum SurveyAction:int {
    AMap=600,AGhost,AWalk,AReturn,APlacePrev,APlaceNext,APursue,AInspect,AVehicle,ABoat,AExitCar,
    ADesignCar,ADesignBoat,AFirstAid,ASkillPrev,ASkillNext,ALearn,AEquip,AOutfit,ASelectOutfit,
    ACrewPrev,ACrewNext,AToggle,APartner,AInvite,AHousePrev,AHouseNext,ABuildHouse,AUseHouse,ADesignHouse,
    AShowPrev,AShowNext,AFindHome,ACampDrop,AHistory,ADecode,ASites,AJobs,ARelics,AReply,AHireLocal,
    AScanNear,APost,ASetTask,ARoster,ABase,ALookCrew,ANextCamp,ABackCamp,ACaptain
};
inline const wchar_t* skill(Talent k,Nav& n){
    const wchar_t* ru[]={L"Биология",L"Языки",L"Тактика",L"Пилотирование",L"Инженерия",L"Медицина"};
    const wchar_t* en[]={L"Biology",L"Languages",L"Tactics",L"Piloting",L"Engineering",L"Medicine"};
    return n.en?en[int(k)]:ru[int(k)];
}
inline const wchar_t* benefit(Talent k,Nav& n){
    const wchar_t* ru[]={L"Видит следы с большего расстояния",L"Разговор без переводчика",L"Защита в бою и при абордаже",
        L"Техника движется быстрее",L"Починка техники и работа со шлюзом",L"Быстрее восстанавливает здоровье"};
    const wchar_t* en[]={L"Detect traces from farther away",L"Speak without a translator",L"Protection in combat and boarding",
        L"Faster vehicles",L"Vehicle repair and airlock access",L"Faster and stronger first aid"};
    return n.en?en[int(k)]:ru[int(k)];
}
inline const wchar_t* gearName(Gear k,Nav& n){
    const wchar_t* ru[]={L"Сканер",L"Гидрокостюм",L"Аптечка",L"Переводчик",L"Броня",L"Ускоритель"};
    const wchar_t* en[]={L"Scanner",L"Diving suit",L"Medkit",L"Translator",L"Armour",L"Booster"};
    return n.en?en[int(k)]:ru[int(k)];
}
inline Gear unlock(Talent k){
    const Gear items[]={Gear::Scanner,Gear::Translator,Gear::Armor,Gear::Dash,Gear::Diving,Gear::Kit};
    return items[int(k)];
}
inline int captainXP(Officer& c){
    int total=0;for(int score:c.xp)total+=score;
    return total;
}
inline void abilities(State& s){
    auto* captain=s.me();if(!captain)return;
    auto& j=s.journey;
    if(!j.avatar.ok() || !workshop::available(j.avatar))j.avatar=captainAsset(s);
    // Keep the award in this campaign. The game owns captain promotions and
    // authored equipment. No account data or historical leaderboard is changed.
    int value=captainXP(*captain);
    j.rank=limit(high(captain->skill,1+value/20),1,100);
    j.points=high(0,j.rank-j.spent);
    int parts=1;
    if(auto* p=profileOf(j.avatar)){
        if(p->mHoloCharmLevel>0 || p->mInspiringSongLevel>0)parts|=1<<int(Gear::Translator);
        if(p->mShieldGenerator>0 || p->mBattleArmor>0 || p->mPoweredArmor>0)parts|=1<<int(Gear::Armor);
        if(p->mJumpJet>0)parts|=1<<int(Gear::Dash);
        if(p->mHealthRecoveryRate>0)parts|=1<<int(Gear::Kit);
        if(p->mPulseGunLevel>0 || p->mEnergyBladeLevel>0)j.known|=1;
    }
    if(j.relics.learned)parts|=1<<int(Gear::Translator);
    for(int i=0;i<6;++i)if(j.talent(Talent(i)))parts|=1<<int(unlock(Talent(i)));
    if(value>=12)parts|=1<<int(Gear::Diving);
    if(value>=24)parts|=1<<int(Gear::Kit);
    if(!j.visit.landed()){j.gear=parts;j.equipped&=parts;}
}
inline bool waitingGuide(State& s,Officer* p){
    return p && p->id!=s.player && p->alive && p->star==s.system && p->job==None && p->assignment==None &&
        p->ship==None && p->duty!=Duty::Ruler && (p->hire || p->standing>=30) && s.known(p->id);
}
inline const wchar_t* clueText(int i,Nav& n){
    const wchar_t* ru[]={L"Маяки помнят последнее отступление.",L"Корабли увезли матрицы живых клеток.",L"Исход закончился в заброшенном саду."};
    const wchar_t* en[]={L"Beacons recall one final retreat.",L"The ships carried living cell patterns.",L"The exodus ended in an empty garden."};
    return n.en?en[i]:ru[i];
}
struct Landing {
    Field field;Camps camps;
    int selected=0,clue=0;
    Id companion=None,home=None;
    bool restoring=false;
    void leave(State& s){
        camps.leave(s);field.remove(s,false);
        companion=home=None;restoring=false;
    }
    void pause(){field.pause();}
    void resume(State& s,Book& b,Nav& n){
        abilities(s);auto& j=s.journey;restoring=j.visit.landed();
        if(restoring)n.focus(Surface,1);
        companion=ptrId(j.team.cycle(None,1,[](Companion& x){return x.joined!=0;}));
        home=ptrId(j.base(s.planet));
        if(home==None)home=ptrId(j.bases.cycle(None,1,[&](Camp& c){return c.active && c.owner==s.player;}));
        if(j.visit.cost && !restoring)n.say(L"Эвакуация записана в журнал",L"Evacuation cost recorded in log");
    }
    void frame(State& s,Book& b,Helm& h,Nav& n,Controls controls,int dt,bool refresh){
        auto& j=s.journey;auto& walk=j.visit;
        camps.scene(s,b,dt);
        if(!walk.landed()){field.pause();return;}
        if(!surface(s) || walk.world!=s.planet || walk.pilot!=s.player || !avatar() || walk.ship!=s.navy.active){
            field.pause();
            if(restoring && walk.retry<6500){walk.retry+=dt;return;}
            field.board(s,b,n);restoring=false;return;
        }
        if(restoring || !field.activated){
            if(!field.spawn(s,b,n)){
                walk.retry+=dt;if(walk.retry>=6500){field.board(s,b,n);restoring=false;}
                return;
            }
            restoring=false;walk.retry=0;
        }
        if(walk.sourceVessel!=avatar()->mID){field.board(s,b,n);return;}
        field.route(s,b,n,controls,dt);
        if(refresh && walk.landed() && walk.world==s.planet){
            for(auto& c:j.sites)if(c.world==s.planet && c.type==Place::Hamlet){
                auto* p=citizen(c.source);auto* world=s.here();
                c.ready=world && inhabited(*world) && p && !p->mbDead && p->mHealthPoints>0;
                if(c.ready)c.pos=crgame::v(p->mPosition);
            }
        }
    }
    void pulse(State& s,Book& b,Nav& n){
        if(restoring)return;
        auto& j=s.journey;
        field.pulse(s,b,n);camps.tick(s,b);
        if(!j.visit.landed() && b.second%10==0)cap(j.suit,2);
        if(b.second%3==0)abilities(s);
        if(j.visit.ground() && j.talent(Talent::Combat) && j.visit.health<45 && b.second%12==0)field.heal(s,2);
    }
    void chooseSite(State& s,int step,Nav& n){
        auto& j=s.journey;
        auto* p=j.sites.cycle(j.visit.activeSite,step,[&](Curiosity& t){return t.world==j.visit.world && t.ready;});
        j.visit.activeSite=ptrId(p);j.visit.flight=0;
        if(!p)n.missing();
    }
    void conversation(State& s,Book& b,Nav& n,Curiosity* t,int choice){
        auto& j=s.journey;auto& v=j.visit;
        auto* who=t?citizen(t->source):nullptr;
        if(!t || t->type!=Place::Hamlet || !t->studied || t->conversation || !v.ground() || !who || who->mbDead ||
           !s.here() || !inhabited(*s.here()) || t->world!=s.planet ||
           dist(crgame::v(who->mPosition),v.pos)>reach(j)){n.failed();return;}
        if(choice==1){
            auto* p=s.faction(s.here()->owner);
            if(p)improve(s,*p,4);
            for(auto& x:j.sites)if(x.world==s.planet && x.ready)x.seen=1;
            n.say(L"Житель начертил карту местности",L"The local drew a map");
        }else{
            auto* p=recruit(s,b,t->model,Role::Scout,t->id);
            if(!p){n.say(L"Разведчик пока не может уйти",L"The scout cannot join yet");return;}
            companion=p->id;n.say(L"Разведчик ждёт на корабле",L"The scout is waiting aboard");
        }
        t->conversation=choice;b.record(Cause::Contact,s.player,s.planet,choice,Scope::Local,t->id);
    }
    void outfit(State& s,Book& b,Nav& n){
        auto& j=s.journey;
        if(j.visit.landed()){n.busy();return;}
        auto* design=b.archive.find(b.archive.chosen[int(Type::Outfit)]);
        if(!design || !design->owned || !design->compatible || !profileOf(design->asset)){
            n.say(L"Сохрани костюм капитана",L"Save a captain outfit");return;
        }
        if(design->editor!=Editors::cEditor::GetEditorForAssetType(kAdventurerCreature)){
            n.say(L"Нужен костюм для приключений",L"Choose an adventure outfit");return;
        }
        j.avatar=j.equipment=design->asset;abilities(s);n.ok();
    }
    void act(State& s,Book& b,Helm& h,Nav& n,int k,workshop::Session& editor){
        auto& j=s.journey;auto& v=j.visit;
        auto* w=s.here();auto* target=j.sites.get(v.activeSite);auto* partner=j.team.get(companion);
        auto* camp=j.bases.get(home);
        switch(k){
        case AMap:{
            auto* object=w && s.context==0?w:h.target(s);
            if(!object || !s.local(object)){n.say(L"Войди в нужную систему",L"Enter the target system");return;}
            auto* info=scan(s,b,*object);if(!info){n.failed();return;}
            if(surface(s) && object==w && avatar())mapSites(s,b,*w,crgame::v(avatar()->mPosition));
            h.look(object);n.say(L"Сигнал сохранён на карте",L"Signal recorded on chart");return;
        }
        case AGhost:case AWalk:field.land(s,b,n,k==AGhost?Trip::Projection:Trip::Boots);return;
        case AReturn:field.board(s,b,n);return;
        case APlacePrev:case APlaceNext:chooseSite(s,k==APlacePrev?-1:1,n);return;
        case APursue:if(v.landed() && target && target->ready && target->world==v.world)v.flight=!v.flight;else n.missing();return;
        case AInspect:if(target)investigate(s,b,*target,n);else n.missing();return;
        case AReply:case AHireLocal:conversation(s,b,n,target,k==AReply?1:2);return;
        case AScanNear:{
            if(!v.landed() || !w || !surface(s)){n.failed();return;}
            mapSites(s,b,*w,v.pos);
            Curiosity* best=nullptr;float closest=1.e7f;
            for(auto& t:j.sites)if(t.ready && t.world==w->id && !t.studied){
                auto d=dist(t.pos,v.pos);if(d<=reach(j)*2)t.seen=1;
                if(d<closest){best=&t;closest=d;}
            }
            if(best){v.activeSite=best->id;v.flight=0;}else n.say(L"Все места изучены",L"All sites studied");return;
        }
        case AVehicle:case ABoat:case AExitCar:
            field.vehicle(s,b,k==AVehicle?Mount::Rover:k==ABoat?Mount::Boat:Mount::None,n);return;
        case ADesignCar:case ADesignBoat:
            if(v.landed()){n.busy();return;}
            if(!editor.call.ask(Type::Vehicle,fieldModel(s,b,k==ADesignBoat?Mount::Boat:Mount::Rover),None,
                k==ADesignBoat?kVehicleMilitaryWater:kVehicleMilitaryLand))n.failed();
            return;
        case AFirstAid:
            if(!v.ground() || v.cooldown){n.failed();return;}
            if(v.vehicle!=Mount::None && (j.talent(Talent::Engineering)||j.help(Role::Engineer))){
                if(auto* car=member<nations::Car>(v.transport,v.sourceVessel)){
                    car->SetHealthPoints(car->GetMaxHitPoints());v.vehicleLife=100;v.cooldown=20000;n.ok();return;
                }
            }
            if(v.health>=100 || (!j.wears(Gear::Kit) && !j.help(Role::Medic))){n.failed();return;}
            field.heal(s,j.talent(Talent::Medicine)?48:26);
            v.cooldown=j.talent(Talent::Medicine)?14000:22000;n.ok();return;
        case ASkillPrev:case ASkillNext:selected=wrap(selected,6,k==ASkillPrev?-1:1);return;
        case ALearn:
            abilities(s);
            if(!j.points || j.talent(Talent(selected)) || v.landed()){n.failed();return;}
            ++j.spent;j.learned|=1<<selected;abilities(s);j.equipped|=1<<int(unlock(Talent(selected)));
            b.record(Cause::Research,s.player,s.player,selected,Scope::Private,s.next());n.ok();return;
        case AEquip:{
            if(v.landed()){n.say(L"Меняй костюм на борту",L"Change gear aboard ship");return;}
            int mask=1<<int(unlock(Talent(selected)));if(!(j.gear&mask)){n.failed();return;}
            j.equipped^=mask;n.ok();return;
        }
        case AOutfit:if(v.landed() || !editor.call.ask(Type::Outfit,captainAsset(s),None,kAdventurerCreature))n.failed();return;
        case ASelectOutfit:outfit(s,b,n);return;
        case ACrewPrev:case ACrewNext:
            companion=ptrId(j.team.cycle(companion,k==ACrewPrev?-1:1,[](Companion& c){return c.joined!=0;}));return;
        case AToggle:
            if(v.landed()){n.busy();return;}
            if(!partner || !partner->joined){n.missing();return;}
            if(partner->onDuty){partner->onDuty=0;return;}
            if(partner->fatigue>=90){n.say(L"Спутнику нужен отдых",L"Companion needs rest");return;}
            if(j.members()>=j.capacity){n.fit();return;}
            partner->cabin=s.navy.active;partner->onDuty=1;n.ok();return;
        case AInvite:{
            auto* p=h.hire(s);
            if(v.landed() || !waitingGuide(s,p)){n.say(L"Нужен свободный знакомый в системе",L"Find a free local captain");return;}
            auto* c=recruit(s,b,p->look,Role((p->id>>1)%5),p->id);if(!c){n.failed();return;}
            p->assignment=c->id;p->hire=0;companion=c->id;n.ok();return;
        }
        case AHousePrev:case AHouseNext:camps.next=Purpose(wrap(int(camps.next),4,k==AHousePrev?-1:1));return;
        case ABuildHouse:camps.found(s,b,n);home=ptrId(j.base(s.planet));return;
        case AUseHouse:camps.service(s,b,field,n);return;
        case ADesignHouse:if(v.landed() || !editor.call.ask(Type::Building,homeDesign(s,b)))n.failed();return;
        case AShowNext:case AShowPrev:camps.type=wrap(camps.type,7,k==AShowNext?1:-1);return;
        case ANextCamp:case ABackCamp:
            home=ptrId(j.bases.cycle(home,k==ABackCamp?-1:1,[&](Camp& c){return c.active && c.owner==s.player;}));return;
        case AFindHome:
            if(camp){h.look(s.worlds.get(camp->world));track(s,s.worlds.get(camp->world),n);}else n.missing();return;
        case ACampDrop:
            if(camp && surface(s) && camp->world==s.planet){
                V spot=level(camp->pos+camp->heading*4.f,false);
                if(spot.pos()){field.land(s,b,n,Trip::Boots,spot);return;}
            }
            n.say(L"База вне досягаемости",L"Base out of reach");return;
        case AHistory:clue=wrap(clue,3,1);return;
        case ADecode:if(decode(s,b))n.say(L"Переводчик доступен в снаряжении",L"Translator added to gear");else n.failed();return;
        case APost:if(j.relics.places[clue])track(s,s.worlds.get(j.relics.places[clue]),n);return;
        case ASites:n.focus(Surface,v.landed()?1:0);return;
        case AJobs:n.focus(Adventures,1);return;
        case ARelics:n.focus(Surface,6);return;
        case ARoster:n.focus(Surface,4);return;
        case ABase:n.focus(Surface,5);home=ptrId(j.base(s.planet));return;
        case ACaptain:n.focus(Surface,3);return;
        }
    }
    void panel(State& s,Book& b,Helm& h,Nav& n,Sheet& q){
        const wchar_t* ru[]={L"Высадка",L"Местность",L"Транспорт",L"Снаряжение",L"Спутники",L"Личная база",L"Реликвии",L"Адреса баз"};
        const wchar_t* en[]={L"Landing",L"Survey",L"Vehicles",L"Equipment",L"Companions",L"Private base",L"Relics",L"Base list"};
        if(!n.start(q,n.en?en[limit(n.page,0,7)]:ru[limit(n.page,0,7)],8))return;
        auto& j=s.journey;auto& walk=j.visit;auto* w=s.here();
        bool landed=walk.landed();
        bool physical=walk.ground(),aboard=!landed;
        const wchar_t* hint=nullptr;
        switch(n.page){
        case 0:{
            World* world=w && s.context==0?w:h.target(s);
            if(!w || s.context!=0)h.pick(s,n,q);
            else q.format(accent,L"%.24ls     T%d",title(world,n),world->habitat);
            auto* p=world?j.survey(world->id):nullptr;
            if(p){
                q.format(positive,n.t(L"%ls    Мест %d",L"%ls    Sites %d"),wonder(p->type,n),p->sites);
                if(p->type!=Wonder::Common && !p->observed)q.text(n.t(L"Слабый сигнал на поверхности",L"Faint surface signal"),accent);
            }else q.text(n.t(L"Нет данных о поверхности",L"No surface readings"),muted);
            if(landed){
                q.text(physical?n.t(L"Отряд на поверхности",L"Team on surface"):n.t(L"Передача голограммы",L"Hologram active"),positive);
                q.row({{ASites,n.t(L"Местность",L"Survey")},{AReturn,n.t(L"На борт",L"Return")}});
            }else{
                q.row({{AMap,n.t(L"Сканировать",L"Scan"),false,s.local(world)},{ACaptain,n.t(L"Снаряжение",L"Gear")}});
                q.row({{AGhost,n.t(L"Голограмма",L"Hologram"),false,surface(s)},{AWalk,n.t(L"Высадиться",L"Land"),false,surface(s)}});
                q.format(muted,n.t(L"Эвакуация стоит до § %d",L"Evacuation costs up to § %d"),evacuation(s));
                if(!surface(s))hint=n.t(L"Для выхода снизься к планете",L"Descend to the surface to land");
                else hint=n.t(L"Голограмма безопасна для разведки",L"Use the hologram to scout safely");
            }
            q.row({{ABase,n.t(L"База",L"Base")},{ARoster,n.t(L"Отряд",L"Crew")},{ARelics,n.t(L"Улики",L"Clues")}});
            break;
        }
        case 1:{
            if(!landed){q.text(n.t(L"Отряд на корабле",L"Expedition aboard ship"));q.row({{ASites,n.t(L"К высадке",L"Go to landing")}});break;}
            if(physical)q.format(walk.health>35?positive:accent,n.t(L"Здоровье %d    Кислород %d",L"Health %d    Oxygen %d"),walk.health,walk.oxygen);
            else q.text(n.t(L"Голограмма активна",L"Projection active"),positive);
            auto* t=j.sites.get(walk.activeSite);
            bool active=t && t->ready && t->world==walk.world;
            if(active)q.format(accent,n.t(L"%ls    %.0f м   %ls",L"%ls    %.0f m   %ls"),t->seen?place(t->type,n):n.t(L"Сигнал",L"Signal"),
                dist(walk.pos,t->pos),t->studied?n.t(L"Изучено",L"Studied"):L"");
            else q.text(n.t(L"Ищи сигнал сканером",L"Search with your scanner"),muted);
            q.row({{APlacePrev,L"<"},{APlaceNext,L">"},{AScanNear,n.t(L"Поиск",L"Scan")},{APursue,walk.flight?n.t(L"Стоп",L"Stop"):n.t(L"Идти",L"Go"),walk.flight!=0,active}});
            if(active && t->type==Place::Hamlet && t->studied && !t->conversation)
                q.row({{AReply,n.t(L"Попросить карту",L"Ask for a map")},{AHireLocal,n.t(L"Пригласить",L"Recruit")}});
            else if(active && t->type==Place::LostParty)q.row({{AJobs,n.t(L"Помочь отряду",L"Assist survivors")}});
            else if(active && t->type==Place::Base)q.row({{ABase,n.t(L"На базу",L"Use base")}});
            else q.row({{AInspect,active && t->type==Place::Hamlet?n.t(L"Поговорить",L"Talk"):n.t(L"Осмотреть",L"Examine"),false,active && !t->studied},
                    {ARelics,n.t(L"Находки",L"Relics")}});
            q.row({{AFirstAid,n.t(L"Лечение",L"Heal"),false,physical && !walk.cooldown && (j.help(Role::Medic)||j.wears(Gear::Kit))},
                {AReturn,n.t(L"На борт",L"Return")}});
            hint=n.t(L"WASD   Q/E глубина   R на борт",L"WASD   Q/E depth   R to board");break;
        }
        case 2:{
            bool driving=walk.vehicle!=Mount::None;
            q.text(driving?walk.vehicle==Mount::Boat?n.t(L"Катер на воде",L"Boat launched"):n.t(L"Вездеход на суше",L"Rover deployed"):
                aboard?n.t(L"Подбери проекты перед выходом",L"Choose designs before landing"):n.t(L"Техника на борту",L"Vehicles aboard"),accent);
            q.row({{AVehicle,n.t(L"Вездеход",L"Rover"),false,physical && !driving},{ABoat,n.t(L"Катер",L"Boat"),false,physical && !driving}});
            if(aboard)q.row({{ADesignCar,n.t(L"Проект машины",L"Design rover")},{ADesignBoat,n.t(L"Проект катера",L"Design boat")}});
            else q.row({{AExitCar,n.t(L"Выйти",L"Disembark"),false,driving},{AReturn,n.t(L"На борт",L"Return")}});
            if(driving)q.row({{AFirstAid,n.t(L"Ремонт",L"Repair"),false,!walk.cooldown && (j.talent(Talent::Engineering)||j.help(Role::Engineer))}});
            q.text(j.wears(Gear::Diving)?n.t(L"Можно выйти в воду",L"Water exit available"):n.t(L"Выход на сушу у берега",L"Disembark near a shore"),muted);
            q.row({{ASites,n.t(L"К экспедиции",L"Expedition")}});
            break;
        }
        case 3:{
            auto& score=s.me()->xp;
            auto talent=Talent(selected);Gear gear=unlock(talent);bool available=(j.gear&(1<<int(gear)))!=0;
            q.format(positive,n.t(L"Ранг %d     Очков навыков %d",L"Rank %d     Skill points %d"),j.rank,j.points);
            q.format(clearText,n.t(L"Открытия %d    Контакты %d",L"Discovery %d    Social %d"),score[0],score[1]);
            q.format(clearText,n.t(L"Бой %d    Приключения %d",L"Combat %d    Adventures %d"),score[2],score[3]);
            q.row({{ASkillPrev,L"<"},{ALearn,skill(talent,n),j.talent(talent),aboard && !j.talent(talent) && j.points>0},{ASkillNext,L">"}});
            q.text(benefit(talent,n),muted);
            q.row({{AEquip,gearName(gear,n),j.wears(gear),aboard && available},
                   {AOutfit,n.t(L"Костюм",L"Outfit"),false,aboard},{ASelectOutfit,n.t(L"Надеть",L"Wear"),false,aboard}});
            if(!aboard)hint=n.t(L"Меняй костюм на борту",L"Change gear aboard ship");
            else if(!available)hint=gear==Gear::Diving?n.t(L"Нужен навык или 12 опыта",L"Requires skill or 12 XP"):n.t(L"Изучи навык или смени костюм",L"Learn this skill or change outfit");
            else hint=n.t(L"Подсветка показывает выбор",L"Highlighted equipment is active");
            break;
        }
        case 4:{
            auto* c=j.team.get(companion);
            if(!c){c=j.team.cycle(None,1,[](Companion& item){return item.joined!=0;});companion=ptrId(c);}
            q.format(accent,n.t(L"В отряде %d / %d",L"On duty %d / %d"),j.members(),j.capacity);
            if(c){
                q.format(clearText,L"%ls   %.15ls",job(c->role,n),c->title);
                q.format(c->fatigue<90?positive:accent,n.t(L"Усталость %d",L"Fatigue %d"),c->fatigue);
                q.row({{ACrewPrev,L"<"},{AToggle,c->onDuty?n.t(L"Отдых",L"Rest"):n.t(L"В отряд",L"Join"),c->onDuty!=0,aboard},{ACrewNext,L">"}});
            }else q.text(n.t(L"Ищи спутников в экспедициях",L"Meet companions on expeditions"),muted);
            auto* p=h.hire(s);
            if(p)q.format(muted,n.t(L"Капитан %04X    Репутация %+d",L"Captain %04X   Standing %+d"),p->id&65535u,p->standing);
            q.row({{BackPilot,L"<"},{AInvite,n.t(L"Пригласить",L"Invite"),false,aboard && waitingGuide(s,p)},{ForwardPilot,L">"}});
            hint=n.t(L"В миссиях GA действует состав автора",L"GA missions keep the author's party");break;
        }
        case 5:{
            auto* base=j.base(s.planet);
            if(!base){
                q.format(accent,n.t(L"%ls    Цена § %d",L"%ls    Cost § %d"),assignment(camps.next,n),Camps::price);
                q.row({{AHousePrev,n.t(L"< Назначение",L"< Purpose")},{AHouseNext,n.t(L"Назначение >",L"Purpose >")}});
                q.row({{ABuildHouse,n.t(L"Построить",L"Build"),false,physical && friendlySite(s,w)},
                       {ADesignHouse,n.t(L"Проект",L"Design"),false,aboard}});
                hint=n.t(L"Выбери ровное место вдали от городов",L"Find flat land on an uninhabited world");
            }else{
                q.format(accent,n.t(L"%ls    Визитов %d",L"%ls    Visits %d"),assignment(base->use,n),base->visits);
                if(base->use==Purpose::Preserve || base->use==Purpose::Gallery){
                    auto* d=camps.choice(b);
                    q.format(clearText,L"%ls     %d / 8",designName(camps.exhibitType(camps.type),n.en),base->shown);
                    if(d)q.format(muted,n.t(L"Образ %08X",L"Design %08X"),d->asset.instance);
                    q.row({{AShowPrev,L"<"},{AUseHouse,n.t(L"Разместить",L"Display"),false,d && inCamp(s,base)},{AShowNext,L">"}});
                    hint=n.t(L"Проект выбирается в «Образах»",L"Choose an exhibit in Designs");
                }else{
                    if(base->use==Purpose::Laboratory)q.format(clearText,n.t(L"Запас материалов %d",L"Supplies %d"),base->stock);
                    q.row({{AUseHouse,base->use==Purpose::Home?n.t(L"Отдохнуть",L"Rest"):n.t(L"В лабораторию",L"Visit lab"),false,inCamp(s,base)}});
                    if(!inCamp(s,base))hint=n.t(L"Подойди к базе пешком",L"Approach on foot");
                }
            }
            q.row({{ASites,n.t(L"К экспедиции",L"Expedition")}});
            break;
        }
        case 6:{
            auto& r=j.relics;
            q.format(accent,n.t(L"Послание хранителей    %d / 3",L"Keepers' message   %d / 3"),r.found());
            q.row({{AHistory,n.t(L"Другой фрагмент",L"Next fragment")},{APost,n.t(L"Источник",L"Origin"),false,r.places[clue]!=0}});
            q.format(muted,n.t(L"Фрагмент %d     %.16ls",L"Fragment %d    %.16ls"),clue+1,title(s.worlds.get(r.places[clue]),n));
            q.text(r.places[clue]?clueText(clue,n):n.t(L"Предстоит найти",L"Not yet found"));
            if(r.learned){
                q.text(n.t(L"Хранители оставили свой язык.",L"The Keepers left their language."),positive);
                if(r.vanished.ok())q.text(n.t(L"В лаборатории доступна матрица",L"Visit a lab to read the matrix"),muted);
            }else q.row({{ADecode,n.t(L"Расшифровать",L"Decode"),false,r.found()==3}});
            q.row({{ASites,n.t(L"К экспедиции",L"Expedition")}});
            break;
        }
        case 7:{
            auto* base=j.bases.get(home);
            if(!base){base=j.bases.cycle(None,1,[&](Camp& x){return x.owner==s.player && x.active;});home=ptrId(base);}
            if(base){
                auto* planet=s.worlds.get(base->world);
                q.format(accent,L"%ls   %.15ls",assignment(base->use,n),title(planet,n));
                q.format(muted,n.t(L"Система %.20ls",L"System %.20ls"),systemName(s,planet,n));
                q.row({{ABackCamp,L"<"},{AFindHome,n.t(L"Метка",L"Track")},{ANextCamp,L">"}});
                q.row({{ACampDrop,n.t(L"Высадиться у входа",L"Land at base"),false,aboard && surface(s) && base->world==s.planet}});
            }else q.text(n.t(L"У капитана пока нет баз",L"No bases yet"));
            q.row({{ABase,n.t(L"Местная база",L"Local base")}});
            break;
        }
        }
        n.end(q,hint);
    }
    void pin(State& s,sheets::Native& root,sheets::Markers& pins,Nav& n){
        if(!surface(s))return;
        auto& j=s.journey;auto& walk=j.visit;
        if(n.area!=Surface && n.area!=Adventures)return;
        if(auto* base=j.base(s.planet))pins.label(root,base->pos,assignment(base->use,n),positive);
        if(!walk.landed() || walk.world!=s.planet)return;
        auto* t=j.sites.get(walk.activeSite);
        if(t && t->world==walk.world && t->ready)pins.label(root,t->pos,t->seen?place(t->type,n):n.t(L"Сигнал",L"Signal"),accent);
        for(auto& site:j.sites)if(&site!=t && site.world==walk.world && site.ready && site.seen &&
            !site.studied && site.type!=Place::Base && dist(site.pos,walk.pos)<35)
            pins.label(root,site.pos,place(site.type,n),clearText);
    }
};
}
