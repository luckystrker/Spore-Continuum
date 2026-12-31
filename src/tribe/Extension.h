#pragma once
#include "Treaties.h"

namespace district {
inline const wchar_t* chapter(Nav& n,int i){
    const wchar_t* ru[]={L"Деревня",L"Занятия",L"Промысел",L"Постройки",L"Лагеря",L"Животные",L"Знания",L"Соседи",L"Будущий город"};
    const wchar_t* en[]={L"Village",L"Work",L"Foraging",L"Workshops",L"Camps",L"Animals",L"Knowledge",L"Neighbours",L"First city"};
    return n.en?en[i]:ru[i];
}
inline const wchar_t* role(Nav& n,int i){
    const wchar_t* ru[]={L"Свободен",L"Лесоруб",L"Охотник",L"Собиратель"};
    const wchar_t* en[]={L"Free",L"Logger",L"Hunter",L"Forager"};
    return n.en?en[i]:ru[i];
}
inline const wchar_t* placeName(Nav& n,Kind k){
    const wchar_t* ru[]={L"Охота",L"Рыбалка",L"Заготовка",L"Отмель"};
    const wchar_t* en[]={L"Hunting",L"Fishing",L"Logging",L"Tidal pools"};
    return n.en?en[int(k)]:ru[int(k)];
}
inline const wchar_t* workName(Nav& n,Job k){
    const wchar_t* ru[]={L"В загоне",L"Перевозка",L"Охрана",L"Поход"};
    const wchar_t* en[]={L"Pen",L"Hauling",L"Guard",L"March"};
    return n.en?en[int(k)]:ru[int(k)];
}
inline const wchar_t* belief(Nav& n,Way k){
    const wchar_t* ru[]={L"Без традиции",L"Следопыты",L"Купцы",L"Хранители",L"Мастера"};
    const wchar_t* en[]={L"No tradition",L"Trackers",L"Traders",L"Keepers",L"Builders"};
    return n.en?en[int(k)]:ru[int(k)];
}
inline const wchar_t* workshopName(Nav& n,int i){
    const wchar_t* ru[]={L"Каменные топоры",L"Копья",L"Факелы",L"Дудки",L"Маракасы",L"Рожки",L"Корзины",L"Удочки",L"Знахари"};
    const wchar_t* en[]={L"Stone axes",L"Spears",L"Torches",L"Pipes",L"Maracas",L"Horns",L"Gathering baskets",L"Fishing poles",L"Healing rods"};
    return n.en?en[i-1]:ru[i-1];
}
inline const wchar_t* skill(Nav& n,int i){
    const wchar_t* ru[]={L"Сети",L"Столярное дело",L"Выслеживание",L"Припасы",L"Приручение",L"Переговоры",L"Лодки",L"Планировка"};
    const wchar_t* en[]={L"Nets",L"Joinery",L"Tracking",L"Preserving",L"Taming",L"Agreements",L"Boats",L"Town planning"};
    return n.en?en[i]:ru[i];
}
inline const wchar_t* benefit(Nav& n,int i){
    const wchar_t* ru[]={L"Больше рыбы за выход",L"Мастерские дешевле на 1",L"Охотники раньше готовы к выходу",
        L"Дождь не портит припасы",L"Разведение животных в загоне",L"Новые сделки без долгого ожидания",L"Больше еды с отмелей",L"Готовность к городу +20"};
    const wchar_t* en[]={L"More fish per catch",L"Workshops cost 1 less",L"Shorter hunting recovery",
        L"Food survives the rain",L"Breed animals in the pen",L"Shorter trade cooldown",L"Larger catches in the shallows",L"Town readiness +20"};
    return n.en?en[i]:ru[i];
}
inline const wchar_t* accord(Nav& n,Phase k){
    const wchar_t* ru[]={L"Мир",L"Договор",L"Набег",L"Перемирие",L"Союз",L"Война"};
    const wchar_t* en[]={L"Peace",L"Pact",L"Raid",L"Truce",L"Alliance",L"War"};
    return n.en?en[int(k)]:ru[int(k)];
}
inline bool isOurs(Tribe* t,State& s){return t && scene().tribe==s.tribe && base().s.tribe==s.tribe;}
struct Driver {
    Residents people{};
    Deal deal{};
    V cursor{};
    int camp=0,type=1,tech=0,way=1,nation=0,pet=0,prey=0;
    Kind kind=Kind::Hunting;
    int seconds=0;
    Id observed=None;
    bool active=false;
    void enter(State& s,Book& b){
        active=true;
        b.grant(Stage::Tribe,[&](const Passage& prior){
            if(prior.who!=None){
                s.marine=prior.sea!=0;
                if(prior.body.ok())s.form=prior.body;
                if(prior.ideas>1)s.culture.learn(b,Knowledge::Joinery,2);
                if(prior.peace>1)s.culture.learn(b,Knowledge::Agreements,2);
                if(prior.force>1)s.culture.learn(b,Knowledge::Tracking,2);
                if(s.marine)s.culture.learn(b,Knowledge::Nets,2);
            }
            return true;
        });
    }
    void leave(){
        if(!active)return;
        active=false;people.close();cursor={};deal.clear();
        base().ui.lockedWood=base().ui.managedCount=base().ui.preferredCount=0;
        observed=None;camp=tech=nation=pet=prey=seconds=0;type=way=1;kind=Kind::Hunting;
    }
    void pickAnimal(State& s,int delta){
        int count=scene().animalCount;
        if(!count){s.quarry=None;return;}
        int old=0;for(int i=0;i<count;i++)if(scene().animals[i].id==s.quarry)old=i;
        prey=wrap(old,count,delta);s.quarry=scene().animals[prey].id;
    }
    void nextAnimal(State& s,int dir){
        for(int i=0;i<Animals;i++){pet=wrap(pet,Animals,dir);if(s.pets[pet].id!=None)return;}
    }
    bool frame(State& s,Book& b,Nav& n,int dt,bool refresh){
        auto* t=live::player();if(!t || scene().tribe==None || scene().tribe!=t->mPoliticalID)return false;
        if(s.tribe==None){
            s.tribe=scene().tribe;s.home=v(scene().home);s.culture.lastSeason=base().s.season;
            s.culture.workCount=base().s.delivered;s.culture.mealCount=base().s.meals;s.culture.tradeCount=base().s.trades;
        }
        if(!isOurs(t,s))return false;
        if(people.icon && (!continuity::more || n.page!=0 || n.area!=0 || n.fold || n.section!=Section::Main))people.icon->SetVisible(false);
        if(refresh){
            reconcile(t,s);people.select(t);
            if(!continuity::more && base().ui.choice!=None && base().ui.choice!=observed){
                observed=base().ui.choice;people.chosen=observed;people.select(t);
            }
            if(s.form.ok() && s.form!=b.family.lines[b.family.current].current)b.sight(s.form,Type::Body);
            if(seconds==0){remember(s,b,t);animals(s,b,t);reopen(t,s);seconds=1;}
            if(!s.recheck){
                coast(s,t);
                if(s.marine && s.coastReady && !s.adopted){
                    if(!s.camps[0].serial)openCamp(s,b,t,0,Kind::Shore,s.beach);
                    s.adopted=1;
                    n.say(L"Отмель доступна. Назначь рыбака",L"Shallows found. Assign a fisher");
                }
            }
            if(!wild(s.quarry))pickAnimal(s,0);
            if(s.pets[pet].id==None)nextAnimal(s,1);
            if(s.nations)nation=limit(nation,0,s.nations-1);
        }
        people.camera(t);
        return true;
    }
    void pulse(State& s,Book& b,Nav& n){
        auto* t=live::player();if(!isOurs(t,s))return;
        if(deal.seconds && --deal.seconds==0)deal.clear();
        if(s.tameWait>0)--s.tameWait;if(s.readyDelay>0)--s.readyDelay;
        if(s.catchWait>0)--s.catchWait;
        if(s.recheck>0)--s.recheck;
        auto& m=base();
        if(m.ui.lockedWood && s.hold>m.s.wood)unhold(s);
        if(b.second%3==0){remember(s,b,t);animals(s,b,t);}
        if(b.second%9==0)reopen(t,s);
        if(s.joined){
            auto* leader=m.worker(s.leader);
            bool delivered=leader && leader->hunting>s.huntingBefore;
            if(delivered && s.promised!=None){
                if(auto* other=s.find(s.promised)){
                    other->relations=limit(other->relations+9,-100,100);effect(other->id,s.tribe,true,.55f);
                    b.record(Cause::Accord,other->id,s.tribe,1,Scope::Local);
                }
            }
            if(s.teamTime)--s.teamTime;
            if(delivered || !s.teamTime || !leader){
                s.targetPrey=s.marked=s.promised=s.leader=None;s.joined=0;
            }
        }
        if(s.meeting && s.coastReady && s.exchange.pos()){
            auto* person=live::citizen(t,s.assembly);
            if(!person || ++s.siteAge>75){s.meeting=s.siteAge=0;s.assembly=None;}
            else if(dist(location(person),s.exchange)<8){
                if(!s.met){
                    s.met=1;b.record(Cause::Contact,s.tribe,s.assembly,1,Scope::Local);
                    for(int i=0;i<s.nations;i++)if(auto* other=live::neighbour(t,s.folk[i].id)){
                        s.folk[i].known=1;
                        if(auto* envoy=raider(other,s)){
                            if(!live::conflict(t,other) && dist(location(envoy),s.exchange)<155)
                                live::Commands(other).walk(envoy->mID,pos(s.exchange));
                        }
                    }
                }
            }
        }
        for(auto& p:m.s.people)if(p.id!=None && s.highPriority(p.id) && p.task==village::Task::Idle)
            p.retry=high(0,p.retry-600);
        if(s.culture.learned(Knowledge::Tracking) || s.culture.way==Way::Trackers)
            for(auto& p:m.s.people)if(p.role==village::Role::Hunter && p.task==village::Task::Idle && p.retry>0)
                p.retry=high(0,p.retry-(s.culture.way==Way::Trackers?900:500));
        migration(s,b,t);
        for(auto& site:s.camps)upkeep(s,site,t);
        for(auto& w:s.people)haul(s,b,t,w);
        for(auto& a:s.pets)journey(s,b,t,a);
        practiceTick(s,b);reconcile(t,s);
        if(s.marine && m.s.autoReturn && t->GetTotalFood()<m.s.reserve && s.coastReady){
            bool busy=false;
            for(auto& trip:s.people)if(trip.worker!=None)busy=true;
            if(!busy)for(auto& it:t->mTribeMembers){
                if(!live::able(it.get(),t) || it->mbIsSelected || it->mID==m.ui.pilot)continue;
                auto* job=m.worker(it->mID);if(!job || job->role!=village::Role::Free)continue;
                for(auto& site:s.camps)if(site.serial && site.kind==Kind::Shore && signUp(s,t,it.get(),site)){
                    if(auto* route=s.duty(it->mID))route->done=1;busy=true;break;
                }
                if(busy)break;
            }
        }
        int p=low(30,(s.adults+s.small)*4)+low(30,bitCount(s.culture.flags)*6)+low(25,(m.s.trades+m.s.feasts+s.seasonHunts)*5)
            +low(15,bitCount(m.s.works)*5)+(s.culture.learned(Knowledge::Planning)?20:0);
        if(s.readiness<100 && p>=100)n.say(L"Готовы заложить город",L"Ready to plan a city");
        s.readiness=limit(high(s.readiness,p),0,100);
    }
    void round(State& s,Book& b,uint32_t turn){
        if(auto* me=live::player())if(isOurs(me,s))neighbours(s,b,me);
    }
    void act(State& s,Book& b,Nav& n,int key){
        auto* t=live::player();if(!isOurs(t,s))return;
        auto& m=base();auto& w=scene();auto& site=s.camps[camp];
        auto& petInfo=s.pets[pet];
        Worker* c=people.adult(t);
        auto* who=c?m.worker(c->mID):nullptr;
        Partner* other=s.nations?s.folk+nation:nullptr;
        live::Commands game(t);
        auto order=[&](JobAction command){
            if(!c || !who){n.say(L"Нужен взрослый житель",L"An adult is required");return;}
            if(s.duty(c->mID) && command!=JobAction::Pilot){n.say(L"Сперва отзови из лагеря",L"Recall from camp first");return;}
            m.ui.choice=c->mID;m.command(command,w,game);
            if(command==JobAction::Pilot){continuity::more=false;return;}
            if(m.ui.toast.note==village::Note::Working || m.ui.toast.note==village::Note::Stop)n.ok();
            else n.say(L"Нет доступной работы поблизости",L"No suitable work nearby");
        };
        switch(key){
        case Last:case NextResident:people.select(t,key==Last?-1:1);return;
        case Recruit:recruit(s,b,n,t);return;
        case FeedChild:{
            auto* baby=people.get(t);
            if(!baby || baby->mAge!=0 || !creature::finite(baby->mHunger) || baby->mHunger<0 ||
               baby->mHunger>=98 || dist(location(baby),s.home)>18){n.failed();return;}
            if(t->GetTotalFood()<1 || !give(t,-1)){n.funds();return;}
            baby->mHunger=low(100.f,baby->mHunger+28.f);
            b.record(Cause::Rescue,s.tribe,baby->mID,1,Scope::Local);n.ok();return;
        }
        case Direct:order(JobAction::Pilot);return;
        case SetCut:order(JobAction::PickWood);return;
        case SetFood:order(JobAction::Gather);return;
        case SetHunt:order(JobAction::Hunt);return;
        case PickOff:order(JobAction::Stop);return;
        case PlusReserve:case MinusReserve:m.command(key==PlusReserve?JobAction::ReserveUp:JobAction::ReserveDown,w,game);return;
        case StoreEmergency:m.command(JobAction::Auto,w,game);return;
        case AllowOnce:m.ui.overrideMs=m.ui.overrideMs?0:15000;return;
        case Priority:if(c){s.prioritize(c->mID);reconcile(t,s);}else n.missing();return;
        case BestHunt:pickAnimal(s,1);return;
        case TeamHunt:case Combat:hunt(s,b,t,c,key==TeamHunt,n);return;
        case MoveLeft:case MoveRight:case MoveIn:case MoveOut:{
            if(!c){n.missing();return;}
            if(!cursor.pos())cursor=location(c);
            V front=heading(c),right=front.cross(location(c).unit());
            V d=key==MoveLeft?right*(-1.f):key==MoveRight?right:key==MoveOut?front:front*(-1.f);
            V move=offset(cursor,d,2.f);
            if(move.pos() && dist(move,s.home)<90.f){cursor=move;unhold(s);}else n.failed();return;
        }
        case Pick:if(c){cursor=location(c);unhold(s);}else n.missing();return;
        case SelectTool:case PriorTool:type=1+wrap(type-1,Sheds,key==SelectTool?1:-1);unhold(s);return;
        case Plan:preview(s,n,t,c,type,cursor);return;
        case Build:build(s,n,b,t);return;
        case Cancel:unhold(s);cursor={};return;
        case TakeTool:{
            auto* tool=t->GetToolByType(type);
            if(!c || !live::alive(tool) || s.duty(c->mID)){n.missing();return;}
            c->DoAction(Simulator::kCitizenActionGrabTool,tool);n.ok();return;
        }
        case PreviousCamp:case FollowingCamp:camp=wrap(camp,Camps,key==PreviousCamp?-1:1);return;
        case ChangeJob:kind=Kind(wrap(int(kind),4));return;
        case NewCamp:case ReadyFish:{
            if(key==ReadyFish){
                if(!coast(s,t)){n.say(L"Нет доступного берега",L"No reachable shore");return;}
                for(int i=0;i<Camps;i++)if(s.camps[i].serial && !s.camps[i].closed &&
                  (s.camps[i].kind==Kind::Fishing || s.camps[i].kind==Kind::Shore)){
                    camp=i;
                    if(signUp(s,t,c,s.camps[i]))n.ok();else n.busy();
                    return;
                }
                for(int i=0;i<Camps;i++)if(!s.camps[i].serial){camp=i;break;}
            }
            Kind job=key==ReadyFish?Kind::Shore:kind;
            V spot=cursor.pos()?cursor:location(c);
            if(!openCamp(s,b,t,camp,job,spot)){n.say(L"Проверь место, путь и материалы",L"Check route, site and timber");return;}
            if(key==ReadyFish && !signUp(s,t,c,s.camps[camp])){n.say(L"Лагерь готов. Нужен работник",L"Camp ready. Assign a worker");return;}
            n.ok();return;
        }
        case Shut:if(site.serial){cancelRoute(s,t,site);n.ok();}return;
        case Enroll:if(signUp(s,t,c,site))n.ok();else n.say(L"Выбери свободного взрослого",L"Choose a free adult");return;
        case CallHome:{
            if(!c){n.missing();return;}
            if(auto* trip=s.duty(c->mID)){trip->done=1;turnBack(*trip,t);n.ok();}
            else{m.ui.choice=c->mID;m.command(JobAction::Recall,w,game);}
            return;
        }
        case NextFish:case InspectCoast:
            if(coast(s,t,key==NextFish))n.say(L"Береговая тропа отмечена",L"Path to shore marked");else n.failed();return;
        case TradePoint:
            if(s.coastReady && c && approachClear(s,s.beach) && game.walk(c->mID,pos(s.beach))){
                s.exchange=s.beach;s.assembly=c->mID;s.siteAge=0;s.meeting=1;n.say(L"Встреча на берегу",L"Meeting at the shore");
            }else n.failed();return;
        case LastPet:case NextPet:nextAnimal(s,key==LastPet?-1:1);return;
        case Domesticate:befriend(s,t,c,n);return;
        case PetJob:assignPet(s,t,petInfo,c?c->mID:None,site,n);return;
        case Breed:breed(s,b,t,n);return;
        case EarlierTech:case LaterTech:tech=wrap(tech,8,key==EarlierTech?-1:1);return;
        case Study:
            if(s.culture.learned(Knowledge(tech)) || !s.culture.available(tech)){n.failed();return;}
            s.culture.active=s.culture.active==tech?-1:tech;s.culture.timer=0;return;
        case EarlierWay:case LaterWay:way=wrap(way,5,key==EarlierWay?-1:1);return;
        case Adopt:if(s.culture.adopt(b,Way(way)))n.ok();else n.say(L"Нужны три завершённых дела",L"Finish three matching activities");return;
        case LastNation:case NextNation:
            nation=wrap(nation,s.nations,key==LastNation?-1:1);deal.clear();return;
        case Reject:deal.clear();n.ok();return;
        case Stay:s.choice=1;n.say(L"Племя продолжает жить",L"Remain a tribe");return;
        case Advance:
            if(s.readiness<100){n.failed();return;}
            if(s.choice!=2)b.record(Cause::Resolution,s.tribe,None,s.readiness,Scope::Local);
            s.choice=2;n.say(L"Проект готов. Переход через кнопку GA",L"Plan ready. Use GA to advance");return;
        default:break;
        }
        if(!other || !other->alive){n.missing();return;}
        switch(key){
        case Friend:case Peace:offerPeace(s,b,t,*other,key==Friend,n);return;
        case Honour:deal.accept(s,b,t,*other,n);return;
        case Offer:case OfferHome:deal.quote(s,t,*other,n,key==Offer);return;
        case SendGift:donate(s,b,t,*other,n);return;
        case HelpHunt:s.closeFriend=s.closeFriend==other->id?None:other->id;n.focus(0,2);return;
        case Raid:case Settle:
            if(c && strike(s,b,t,live::neighbour(t,other->id),c->mID,key==Settle)){
                other->relations=limit(other->relations-20,-100,100);other->known=1;n.ok();
            }else n.say(L"Нужен свободный отряд без договора",L"Check the treaty and idle fighters");
            return;
        default:n.failed();return;
        }
    }
    void index(Sheet& q,Nav& n){
        for(int i=0;i<8;i+=2)q.row({{FirstBook+i,chapter(n,i)},{FirstBook+i+1,chapter(n,i+1)}});
        q.row({{FirstBook+8,chapter(n,8)}});
    }
    void pin(State& s,sheets::Native& root,sheets::Markers& pins,Nav& n){
        auto* me=live::player();if(!me)return;
        auto* person=people.get(me);
        if(n.page==0)people.portrait(me,root);
        if(person)pins.label(root,location(person),n.t(L"Житель",L"Villager"),positive);
        if(n.page==3){
            if(cursor.pos())pins.label(root,cursor,n.t(L"Здесь",L"Here"));
            if(s.hold)pins.label(root,s.proposal.entry,n.t(L"Вход",L"Entrance"),positive);
            if(auto* hut=me->GetToolByType(type))pins.label(root,crgame::v(hut->mPosition),workshopName(n,type));
        }
        if(n.page==4 || n.page==2 || n.page==8){
            for(auto& c:s.camps)if(c.serial)pins.label(root,c.at,placeName(n,c.kind),c.closed?muted:accent);
            if(s.coastReady)pins.label(root,s.shallows,n.t(L"Мелководье",L"Shallows"));
            if(s.exchange.pos())pins.label(root,s.exchange,n.t(L"Пристань",L"Landing"),positive);
        }
        if(n.page==2 || n.page==5)if(auto* a=wild(s.quarry))
            pins.label(root,crgame::v(a->mPosition),n.t(L"Добыча",L"Prey"));
        if(n.page==5)if(auto* p=tame(me,s.pets[pet].id))pins.label(root,crgame::v(p->mPosition),workName(n,s.pets[pet].job));
        if((n.page==7 || n.page==8) && s.nations){
            const auto& group=s.folk[nation];
            if(group.known)pins.label(root,group.at,group.city?n.t(L"Город",L"City"):n.t(L"Соседи",L"Neighbours"));
        }
    }
    struct Facts {
        Id citizen=None;
        const wchar_t* name=nullptr;
        const wchar_t* neighbour=nullptr;
        int food=0,theirs=-1,health=-1,range=0,cost=0;
        bool young=false,equipped=false;
    };
    void panel(State& s,Book& b,Nav& n,Sheet& q){
        auto* t=live::player();
        if(!t){if(n.start(q,chapter(n,limit(n.page,0,8)),9))n.end(q);return;}
        Facts f{};f.food=t->GetTotalFood();
        auto* c=people.get(t);
        if(c){
            f.citizen=c->mID;f.young=c->mAge==0;
            if(!c->mCreatureName.empty())f.name=reinterpret_cast<const wchar_t*>(c->mCreatureName.c_str());
        }
        if(n.page==2 || n.page==5)if(auto* a=wild(s.quarry)){
            f.health=int(a->mHealthPoints);f.range=int(dist(c?location(c):s.home,crgame::v(a->mPosition)));
        }
        if(n.page==3){f.cost=price(s,t,type);f.equipped=t->GetToolByType(type)!=nullptr;}
        if(n.page==7 && in(nation,0,s.nations-1))if(auto* npc=live::neighbour(t,s.folk[nation].id)){
            if(!npc->mName.empty())f.neighbour=reinterpret_cast<const wchar_t*>(npc->mName.c_str());
            f.theirs=npc->GetTotalFood();
        }
        draw(s,b,n,q,f);
    }
    void draw(State& s,Book& b,Nav& n,Sheet& q,const Facts& details){
        if(!n.start(q,chapter(n,limit(n.page,0,8)),9))return;
        auto& m=base();auto& knowledge=s.culture;auto& site=s.camps[camp];
        auto* p=details.citizen==None?nullptr:m.worker(details.citizen);
        auto* trip=details.citizen==None?nullptr:s.duty(details.citizen);
        int food=details.food;int free=m.availableWood();
        const wchar_t* name=details.name?details.name:n.t(L"Житель",L"Villager");
        auto target=[&](){
            q.format(clearText,L"%d / %d    %.21ls",people.count?people.index+1:0,people.count,name);
            q.row({{Last,L"<"},{NextResident,L">"},{Direct,m.ui.pilot!=None?n.t(L"Обзор",L"Release"):n.t(L"Вести",L"Lead"),m.ui.pilot!=None,p!=nullptr}});
        };
        auto stock=[&](){
            q.format(positive,n.t(L"Еда %d   Резерв %d   Дерево %d",L"Food %d   Reserve %d   Wood %d"),food,m.s.reserve,free);
        };
        auto route=[&](){
            int workers=0;for(auto& it:s.people)if(it.worker!=None && it.camp==site.serial)workers++;
            q.format(accent,n.t(L"Лагерь %d   %ls    Жители %d",L"Camp %d   %ls    Crew %d"),camp+1,placeName(n,site.serial?site.kind:kind),workers);
        };
        auto find=[&](){
            if(details.health>=0)q.format(accent,n.t(L"Зверь %d   Силы %d    До цели %d",L"Prey %d   Health %d   Range %d"),prey+1,details.health,details.range);
            else q.text(n.t(L"Рядом нет дичи",L"No game nearby"),muted);
        };
        const wchar_t* hint=nullptr;
        switch(n.page){
        case 0:
            q.format(accent,n.t(L"Жители %d / 20   Дети %d",L"Residents %d / 20   Young %d"),s.adults+s.small,s.small);
            q.format(clearText,n.t(L"Взрослые %d    Выбор GA %d",L"Adults %d   GA selection %d"),s.adults,s.selectable);
            target();stock();
            if(details.young)q.row({{FeedChild,n.t(L"Накормить детёныша   −1",L"Feed child   −1")}});
            q.row({{Recruit,n.t(L"Рождение   −6 еды",L"Birth   −6 food"),false,s.adults+s.small<20},
                   {AllowOnce,n.t(L"Взять из резерва",L"Use reserve"),m.ui.overrideMs>0}});
            q.row({{MinusReserve,L"−5"},{PlusReserve,L"+5"},{StoreEmergency,n.t(L"Автосбор",L"Foraging"),m.s.autoReturn!=0}});
            q.format(muted,n.t(L"Следующий сезон через %d с",L"Next season in %d s"),(village::SeasonMs-m.s.clock+999)/1000);
            hint=m.ui.overrideMs?n.t(L"Одно списание в ближайшие 15 секунд",L"Allow one use within 15 seconds"):
                m.s.season%3==1?n.t(L"Скоро дожди. Сохрани 4 дерева",L"Rain soon. Set aside 4 wood"):n.t(L"F5   Основное управление",L"F5   Main controls");
            break;
        case 1:
            target();
            if(p){
                q.format(positive,L"%ls   %ls",role(n,int(p->role)),trip?n.t(L"В лагере",L"At camp"):n.t(L"В деревне",L"Village"));
                q.format(clearText,n.t(L"Опыт   лес %d   охота %d   сбор %d",L"XP   wood %d   hunt %d   fruit %d"),p->logging,p->hunting,p->gathering);
            }else q.text(n.t(L"Подрасти до первого задания",L"Too young for assignments"),muted);
            q.row({{SetCut,n.t(L"Лес",L"Wood")},{SetHunt,n.t(L"Охота",L"Hunt")},{SetFood,n.t(L"Плоды",L"Fruit")}});
            q.row({{Priority,n.t(L"Приоритет",L"High priority"),details.citizen!=None && s.highPriority(details.citizen)},
                   {PickOff,n.t(L"Отдых",L"Rest")},{CallHome,n.t(L"Домой",L"Home")}});
            if(trip)q.format(accent,n.t(L"Рейсов %d    Еда %d    Дерево %d",L"Trips %d   Food %d   Wood %d"),trip->runs,trip->food,trip->timber);
            hint=n.t(L"При нехватке еды первым идёт свободный",L"Free workers can cover a food shortage");
            break;
        case 2:
            target();find();
            q.row({{BestHunt,n.t(L"Другая",L"Next prey")},{Combat,n.t(L"Охота",L"Hunt")},{TeamHunt,n.t(L"Вдвоём",L"Pair up")}});
            q.text(s.coastReady?n.t(L"Путь к отмели открыт",L"Shallows reachable"):n.t(L"Нужна дорога к воде",L"Find a route to water"),s.coastReady?positive:muted);
            q.row({{InspectCoast,n.t(L"К берегу",L"Shore")},{NextFish,n.t(L"Дальше",L"Next site")},{ReadyFish,n.t(L"Ловить",L"Fish")}});
            q.row({{TradePoint,n.t(L"Встреча на берегу",L"Coastal meeting")},{FirstBook+4,chapter(n,4)}});
            hint=s.marine?n.t(L"Первая отмель не требует дерева",L"The first shore camp needs no timber"):n.t(L"Отмель кормит даже без удочек",L"Gather in pools without fishing rods");
            break;
        case 3:
            q.format(accent,n.t(L"%ls    Цена %d",L"%ls    Cost %d"),workshopName(n,type),details.cost);
            q.format(clearText,n.t(L"Свободно %d    Отложено %d",L"Available %d    Held %d"),free,s.hold);
            q.row({{PriorTool,L"<"},{SelectTool,L">"},{TakeTool,n.t(L"Взять",L"Take"),false,details.equipped}});
            q.row({{Pick,n.t(L"У жителя",L"At unit")},{MoveIn,L"−"},{MoveOut,L"+"},{MoveLeft,n.t(L"Влево",L"Left")}});
            q.row({{MoveRight,n.t(L"Вправо",L"Right")},{Plan,n.t(L"Разметить",L"Plan")},{Build,n.t(L"Поставить",L"Place"),false,s.hold>0}});
            q.row({{Cancel,n.t(L"Снять разметку",L"Cancel plan")}});
            if(cursor.pos())q.format(clearText,n.t(L"От склада   %d",L"From food pile   %d"),int(dist(cursor,s.home)));
            hint=n.t(L"Сначала поставь метку, затем подтверди",L"Place a marker, then confirm the site");
            break;
        case 4:
            route();target();
            q.row({{PreviousCamp,L"<"},{FollowingCamp,L">"},{ChangeJob,n.t(L"Тип",L"Kind"),false,!site.serial}});
            if(site.serial){
                q.format(clearText,n.t(L"Ресурс %d / %d    Путь %d",L"Stock %d / %d    Route %d"),site.supply,site.capacity,int(dist(site.at,s.home)));
                q.row({{Enroll,n.t(L"Назначить",L"Assign")},{CallHome,n.t(L"Отозвать",L"Recall")},{Shut,n.t(L"Свернуть",L"Close"),false,!site.closed}});
                q.text(site.closed?n.t(L"Ждём возврата жителей",L"Waiting for the return"):n.t(L"Доставка на общий склад",L"Delivers to the village"),muted);
            }else{
                q.format(clearText,n.t(L"Цена   %d дерева    Свободно %d",L"Cost   %d wood    Available %d"),siteCost(kind),free);
                q.row({{NewCamp,n.t(L"Разбить лагерь",L"Make camp")},{Pick,n.t(L"У жителя",L"By villager")}});
            }
            hint=n.t(L"Лагерь использует жителей деревни",L"Camp workers count toward the village");
            break;
        case 5:{
            auto& current=s.pets[pet];
            if(current.id!=None){
                q.format(accent,n.t(L"Зверь %d    %ls    Груз %d",L"Pet %d    %ls    Load %d"),pet+1,workName(n,current.job),current.food+current.timber);
                q.text(current.home?n.t(L"В загоне",L"In the pen"):n.t(L"В пути",L"In the field"),clearText);
            }else q.text(n.t(L"В загоне пока нет животных",L"No tame animals yet"),muted);
            q.row({{LastPet,L"<"},{NextPet,L">"},{PetJob,n.t(L"Роль",L"Role"),false,current.id!=None}});
            route();find();
            q.row({{BestHunt,n.t(L"Выбор",L"Choose")},{Domesticate,n.t(L"Приручить",L"Tame")},{Breed,n.t(L"Пара",L"Breed"),false,knowledge.learned(Knowledge::Taming)}});
            q.row({{FirstBook+4,chapter(n,4)},{FirstBook+6,chapter(n,6)}});
            hint=n.t(L"Перевозка требует лагеря с грузом",L"Hauling requires a camp with cargo");
            break;
        }
        case 6:{
            bool done=knowledge.learned(Knowledge(tech));
            q.format(accent,L"%ls    %d / %d",skill(n,tech),knowledge.points[tech],knowledge.cost(tech));
            q.text(benefit(n,tech),positive);
            q.row({{EarlierTech,L"<"},{LaterTech,L">"},{Study,done?n.t(L"Освоено",L"Known"):knowledge.active==tech?n.t(L"Пауза",L"Pause"):n.t(L"Изучать",L"Study"),
                knowledge.active==tech,!done && knowledge.available(tech)}});
            int missing=knowledge.needs(tech)&~knowledge.flags;
            if(missing){
                int first=0;while(first<7 && !(missing&(1<<first)))++first;
                q.format(muted,n.t(L"Сначала изучи   %ls",L"Requires   %ls"),skill(n,first));
            }else if(knowledge.active>=0)q.format(muted,n.t(L"В работе   %ls",L"Studying   %ls"),skill(n,knowledge.active));
            else q.text(n.t(L"Опыт тоже даёт открытия",L"Earn discoveries through practice"),muted);
            q.gap();
            q.format(accent,n.t(L"Традиция   %ls",L"Tradition   %ls"),belief(n,knowledge.way));
            q.format(clearText,L"%ls    %d / 3",belief(n,Way(way)),low(3,knowledge.habits[way]));
            q.row({{EarlierWay,L"<"},{LaterWay,L">"},{Adopt,n.t(L"Выбрать",L"Adopt"),int(knowledge.way)==way}});
            hint=way==1?n.t(L"Быстрый отдых охотников",L"Hunters rest faster"):
                way==2?n.t(L"Выгоднее обмен запасами",L"Better terms of trade"):
                way==3?n.t(L"Дожди не испортят пищу",L"Rain does not spoil food"):
                way==4?n.t(L"Постройкам нужно меньше дерева",L"Buildings cost less wood"):n.t(L"Можно сменить образ жизни",L"Change your way of life");
            break;
        }
        case 7:{
            if(!in(nation,0,s.nations-1)){q.text(n.t(L"Пока нет соседних деревень",L"No neighbouring villages yet"));break;}
            auto& p=s.folk[nation];
            auto* d=s.relation(s.tribe,p.id,false);
            const wchar_t* full=details.neighbour?details.neighbour:n.t(L"Поселение",L"Settlement");
            q.format(accent,L"%.18ls   %ls   %+d",full,d?accord(n,d->state):L"",p.relations);
            q.row({{LastNation,L"<"},{NextNation,L">"},{Friend,n.t(L"Союз",L"Alliance"),p.coalition!=0}});
            if(details.theirs<0){q.text(n.t(L"Сейчас нет связи",L"Currently unavailable"),muted);break;}
            q.format(clearText,n.t(L"Еда у соседей %d   Наша %d",L"Their food %d   Our food %d"),details.theirs,food);
            if(deal.to==p.id && deal.seconds){
                q.format(positive,n.t(L"Нам   еда %+d   дерево %+d   %d с",L"For us   food %+d   wood %+d   %d s"),
                    deal.giveFood?-deal.food:deal.food,deal.giveFood?deal.wood:-deal.wood,deal.seconds);
                q.row({{Honour,n.t(L"Согласиться",L"Accept")},{Reject,n.t(L"Отказаться",L"Decline")}});
            }else{
                q.row({{Offer,n.t(L"Дать еду",L"Sell food")},{OfferHome,n.t(L"Купить",L"Buy food")},{SendGift,n.t(L"Дар   4",L"Gift   4")}});
            }
            q.row({{Peace,n.t(L"Договор",L"Treaty")},{Raid,n.t(L"Набег",L"Raid")},{Settle,n.t(L"Война",L"War")}});
            q.row({{HelpHunt,n.t(L"Общая охота",L"Hunt together"),s.closeFriend==p.id},{AllowOnce,n.t(L"Резерв",L"Reserve"),m.ui.overrideMs>0}});
            hint=p.agreement?n.t(L"Нужна еда. Обмен укрепит доверие",L"Food needed. Trade builds trust"):
                p.city?n.t(L"Соседи уже основали город",L"They already founded a city"):n.t(L"Перемирие отзывает отряд",L"A truce recalls the raiders");
            break;
        }
        case 8:{
            q.format(positive,n.t(L"Готовность к городу   %d%%",L"Town readiness   %d%%"),s.readiness);
            q.format(clearText,n.t(L"Жители %d    Открытия %d / 8",L"Residents %d    Discoveries %d / 8"),s.adults+s.small,bitCount(knowledge.flags));
            q.format(clearText,n.t(L"Традиция   %ls",L"Tradition   %ls"),belief(n,knowledge.way));
            int towns=0;for(int i=0;i<s.nations;i++)if(s.folk[i].alive && s.folk[i].city)++towns;
            q.format(clearText,n.t(L"Соседние города   %d",L"Neighbouring cities   %d"),towns);
            q.row({{Stay,n.t(L"Остаться",L"Remain"),s.choice==1},{Advance,n.t(L"План города",L"City plan"),s.choice==2,s.readiness==100}});
            q.row({{FirstBook+6,chapter(n,6)},{FirstBook+7,chapter(n,7)}});
            q.text(n.t(L"Поселения и договоры перейдут",L"Settlements and agreements carry"),muted);
            q.text(n.t(L"в следующий этап вместе с видом",L"over into Civilization with your species"),muted);
            hint=n.t(L"Переход выполняет игра",L"Use the native game transition");break;
        }
        }
        n.end(q,hint);
    }
};
}
