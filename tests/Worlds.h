#pragma once
// In-memory data with the same types and validation as in GA.  No game objects.
namespace offline {
using checks::Inspector;
using checks::Memory;
using history::Book;
using history::Nav;
using history::Stage;
using history::Id;
using history::None;
using sheets::Sheet;
using Save=continuity::Campaign;
constexpr wchar_t longName[]=L"Широкоизвестная межзвёздная конфедерация";
constexpr wchar_t wideName[]=L"WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW";
inline const wchar_t* caption(int kind,const wchar_t* normal){
    return kind==2?longName:kind==3?wideName:normal;
}
inline void empire(galaxy::State& s,int variant){
    using namespace galaxy;
    int rich=variant>=2;
    auto* p=s.crew.add(s.next());s.player=p->id;
    for(int i=0;i<(variant?5:1);++i){
        auto* e=s.powers.add(s.next());
        e->species={500u+i,2,1};e->craft={600u+i,2,1};e->known=1;
        name(e->title,caption(variant,i?L"Orion":L"Туманность"));
        e->treasury=rich?80000000:35000;e->armed=rich?116:5;e->opinion=i==3?-100:50;
        if(!i){s.origin=e->id;e->authority=s.player;p->serves=p->birth=e->id;p->duty=Duty::Ruler;p->look=e->species;p->craft=e->craft;}
        if(i==3){s.grox=e->id;e->grox=1;}
    }
    for(int i=0;i<(variant?8:1);++i){
        auto* x=s.stars.add(s.next());x->key=200u+i;x->known=x->seen=1;
        x->pos={float(i*5+5),4.f,9.f};name(x->title,caption(variant,i?L"Altair":L"Deneb"));
        auto* w=s.worlds.add(s.next());w->key=1000u+i;w->star=x->id;w->visited=w->known=1;
        name(w->title,caption(variant,i?L"Новый свет":L"Terra"));w->habitat=i==3?0:2;
        if(i<=5){
            auto& e=s.powers[i==5?0:i];w->owner=x->empire=e.id;w->owned=1;
            w->inhabitants=e.species;w->tech=5;
            if(e.capital==None){e.capital=w->id;w->home=1;}
            w->colony.settlements=w->colony.available=w->colony.observed=2;
            w->store.on=1;
            for(int j=0;j<Goods;++j){w->store.stock[j]=rich?999:14;w->store.demand[j]=8;w->store.quoted[j]=600+j*70;}
        }
        if(!i){s.home=s.planet=w->id;s.system=p->star=x->id;}
    }
    s.accounts.personal=rich?80000000:25000;s.spaceReady=1;s.context=0;
    auto* v=s.navy.ships.add(s.next());v->owner=s.player;v->at=s.system;v->design=p->craft;
    v->installed[int(Part::Lab)]=1;s.navy.active=v->id;s.navy.initialized=1;p->ship=v->id;
    if(variant){
        auto* pilot=s.crew.add(s.next());pilot->star=s.system;pilot->birth=s.origin;pilot->look={441,2,1};
        auto* contract=s.jobs.add(s.next());contract->sponsor=s.powers[1].id;contract->at=s.worlds[1].id;
        contract->kind=Job::Survey;contract->reward=2500;contract->due=900;
        auto* station=s.navy.stations.add(s.next());station->owner=s.origin;station->system=s.system;
        station->pos={42,0,0};station->lab=station->yard=1;
    }
    EXPECT(s.valid());
}
inline void city(nations::State& s,int variant){
    s.countries=s.cities=variant?3:1;
    for(int i=0;i<s.cities;++i){
        auto& e=s.nations[i];auto& t=s.towns[i];
        e.id=110+i;t.id=200+i;t.owner=e.id;e.capital=t.id;
        e.wealth=variant>1?80000000:3000;e.era=variant?3:0;
        galaxy::name(e.title,caption(variant,i?L"Orion":L"Горцы"));
        t.at={100.f,float(i*25),3.f};t.coast=t.open=variant?1:0;t.port={99.f,float(i*25),3.f};t.homes=3;
    }
    s.player=s.nations[0].id;s.home=s.towns[0].id;
    if(variant){
        s.vehicles=s.lines=1;auto& v=s.units[0];auto& l=s.routes[0];
        v.id=483912275u;v.owner=s.player;v.home=v.base=s.home;v.at=s.towns[0].at;
        v.road=nations::Road(variant%3);v.role=nations::Purpose(variant%3);v.order=nations::Order(variant+2);
        l.id=408;l.from=s.home;l.to=s.towns[1].id;l.carrier=v.id;
    }
    EXPECT(s.valid());
}
inline std::unique_ptr<Save> world(int variant=1){
    auto d=std::make_unique<Save>();auto& b=d->book;
    EXPECT(b.enter(55,Stage::Space,{500,2,1}));b.second=125;b.turn=25;
    b.sight({500,2,1},history::Type::Body);
    d->galaxy.passport=b.game;d->galaxy.decision=b.second;empire(d->galaxy,variant);
    EXPECT(d->valid());return d;
}
inline void persistence(){
    auto data=world(2);auto copy=world(0);Memory file;
    city(data->cities,2);EXPECT(history::write(&file,*data));
    printf("Campaign bytes: %zu\n",file.bytes.size());
    if(file.bytes.size()<=128){EXPECT(false);return;}
    auto original=history::stamp(*copy);
    size_t critical[]={0,4,8,12,16,128,file.bytes.size()/2,file.bytes.size()-1};
    for(size_t offset:critical){
        file.bytes[offset]^=0x40;file.cursor=0;
        EXPECT(!history::read(&file,*copy));EXPECT(history::stamp(*copy)==original);
        file.bytes[offset]^=0x40;
    }
    auto last=file.bytes.back();file.bytes.pop_back();file.cursor=0;
    EXPECT(!history::read(&file,*copy));EXPECT(history::stamp(*copy)==original);
    file.bytes.push_back(last);file.cursor=0;
    EXPECT(history::read(&file,*copy));EXPECT(file.cursor==file.bytes.size());
    EXPECT(!memcmp(data.get(),copy.get(),sizeof(Save)));
    auto& s=copy->galaxy;
    s.nextId=1;EXPECT(!copy->valid());EXPECT(!history::write(&file,*copy));
    s.nextId=data->galaxy.nextId;s.worlds.size=galaxy::MaxWorlds+1;EXPECT(!copy->valid());
    s.worlds.size=data->galaxy.worlds.size;s.navy.ships[0].hold.samples[0]=1;EXPECT(!copy->valid());
    s.navy.ships[0].hold.samples[0]=0;EXPECT(copy->valid());
}
template<class Paint>void pages(Inspector& ui,const char* group,int section,int variant,Book& b,Paint paint){
    for(bool en:{false,true}){
        Nav n;n.en=en;n.focus(section);
        int limit=1;
        for(int p=0;p<limit;++p){
            Sheet page(en);paint(n,page);
            if(p==0)limit=n.count;
            EXPECT(n.count==limit && limit>=1 && limit<=32 && p==n.page);
            if(limit>32 || !page.used){printf("Empty page %s %d/%d\n",group,section,p);EXPECT(false);return;}
            ui.panel(page,group,section,p,variant);
            EXPECT(page.action(history::Fold) && page.action(history::Previous) && page.action(history::Next));
            EXPECT(n.common(history::Fold,b) && n.fold);
            Sheet closed(en);paint(n,closed);
            EXPECT(closed.used==1 && closed.action(history::Fold));
            ui.panel(closed,std::string(group)+"-closed",section,p,variant);
            EXPECT(n.common(history::Fold,b) && !n.fold);
            EXPECT(n.common(history::Next,b) && n.page==(p+1)%limit);
        }
        EXPECT(n.common(history::Previous,b) && n.page==limit-1);
        EXPECT(n.common(history::Next,b) && n.page==0);
    }
}
template<class T>void directory(Inspector& ui,const char* group,int count,int variant,T& d){
    for(bool en:{false,true}){
        Nav n;n.en=en;n.section=history::Section::Index;Sheet q(en);
        q.heading(n.t(L"Разделы",L"Sections"),history::Return,history::Return,history::Help,history::Fold,n.fold);
        d.index(q,n);n.end(q);
        for(int i=0;i<count;++i)EXPECT(q.action(history::FirstBook+i));
        ui.panel(q,group,-1,0,variant);
    }
}
inline void tribePanels(Inspector& ui){
    for(int i=0;i<4;i++){
        district::Driver d;district::State s;Book b;district::Driver::Facts f;
        b.enter(55,Stage::Tribe,{500,2,1});s.tribe=101;s.home={102,0,0};
        d.tech=i*2;d.way=i+1;
        if(i){
            d.people.count=s.adults=19;s.small=1;s.nations=1;auto& side=s.folk[0];
            side.id=202;side.at={99,100,0};side.known=1;side.relations=-100;
            f.citizen=10001;f.name=caption(i,L"Антарес");f.food=990;f.neighbour=caption(i,L"Созвездие");
            f.theirs=1010;f.young=i==2;f.health=1099;f.range=205;f.cost=45;
            auto& m=district::base();
            m.s.wood=30;m.s.reserve=15;m.s.people[0].id=f.young?None:f.citizen;m.s.season=i;
            auto& camp=s.camps[0];camp.owner=s.tribe;camp.serial=1;camp.kind=district::Kind(i);
            camp.at={99,0,15};camp.capacity=30;camp.supply=28;
            s.people[0].worker=f.citizen;s.people[0].camp=1;s.pets[0].id=303;
            if(i==1){d.deal.to=side.id;d.deal.seconds=30;}
            auto* tie=s.relation(s.tribe,side.id,true);if(tie)tie->state=district::Phase::Truce;
        }
        directory(ui,"tribe",9,i,d);
        pages(ui,"tribe",0,i,b,[&](Nav& n,Sheet& q){d.draw(s,b,n,q,f);});
        EXPECT(s.valid() && b.valid());
    }
}
inline void cityPanels(Inspector& ui){
    for(int i=0;i<4;++i){
        nations::State s;Book b;nations::Driver d;
        b.enter(55,Stage::City,{500,2,1});
        d.target=1;d.country=1;d.building=nations::Building(i);s.path=nations::Victory(i);
        city(s,i);profile::session.practice=i>=2;
        directory(ui,"cities",9,i,d);
        pages(ui,"cities",0,i,b,[&](Nav& n,Sheet& q){d.panel(s,b,n,q);});
        EXPECT(s.valid() && b.valid());profile::session.practice=false;
    }
}
inline void spacePanels(Inspector& ui){
    for(int i=0;i<4;++i){
        auto save=world(i);auto& s=save->galaxy;auto& b=save->book;galaxy::Driver d;
        profile::session.practice=i>=2;
        d.h.sync(s,1);
        if(i>0)d.h.look(&s.worlds[i==1?0:i==2?5:1]);
        directory(ui,"space",12,i,d);
        if(i==1){
            auto& v=*s.navy.flying();v.hull=galaxy::Hull::Fighter;v.installed[int(galaxy::Part::Lab)]=0;
            for(auto part:{galaxy::Part::Ray,galaxy::Part::Drive,galaxy::Part::Rocket,galaxy::Part::Barrier})v.installed[int(part)]=1;
            v.shield=24;v.health=83;v.energy=76;v.defending=1;d.fleet.pilot.direct=true;
            for(bool en:{false,true})for(int step=0;step<2;++step){
                Nav n;n.en=en;n.focus(galaxy::Flight);Sheet q(en);v.rocketWait=step*1800;
                d.fleet.pilot.weapon=step?galaxy::Part::Rocket:galaxy::Part::Ray;
                d.fleet.flightDetails(s,b,d.h,n,q,{0x17a3,42.f,57,true});
                ui.panel(q,"dogfight",0,0,step);
                EXPECT(q.action(galaxy::FRocket)->enabled==!step && q.action(galaxy::FRay)->enabled);
            }
            d.fleet.pilot.direct=false;
        }
        for(int area=0;area<12;++area){
            pages(ui,"space",area,i,b,[&](Nav& n,Sheet& q){d.panel(s,save->story,b,n,q);});
        }
        pages(ui,"story",12,i,b,[&](Nav& n,Sheet& q){narrative::panel(save->story,b,n,q);});
        EXPECT(save->valid());profile::session.practice=false;
    }
    puts("");
}
}
