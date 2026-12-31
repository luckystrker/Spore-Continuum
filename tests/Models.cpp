#define NOMINMAX
#include <windows.h>
#undef near
#undef far
#undef small
#include "Inspect.h"
#include "../src/shared/Record.h"
#include "../src/cell/Panel.h"
#include "../src/creature/Panel.h"
#include "../src/creature/Save.h"
#include "../src/story/Threads.h"
#include "../src/space/State.h"

namespace tests {
using checks::Inspector;
using checks::Memory;
using history::Book;
using history::Stage;
struct Cell:plankton::Host {
    bool allow=false;
    int grown=0,pulses=0;
    bool grow(int n,bool)override{if(allow)grown+=n;return allow;}
    bool neighbour(plankton::Variant)override{return allow;}
    bool dash(float distance,int)override{return allow && distance>0;}
    void sense(int active)override{if(active)++pulses;}
};
void cell(Inspector& layouts,bool en){
    using namespace plankton;
    auto b=std::make_unique<Book>();EXPECT(b->enter(44,Stage::Cell,{12,77,0}));
    Frame f{};f.world=31;f.alive=true;f.form={12,77,0};f.pos={10,45,0};f.hp=12;
    State s{};Cell host;Nav n{};n.en=en;Workshop bench{};
    s.observe(*b,f,50);EXPECT(s.valid() && s.started);
    int power=s.charge;
    act(s,*b,n,bench,host,Burst);EXPECT(s.charge==power && !s.burstWait);
    host.allow=true;act(s,*b,n,bench,host,Burst);EXPECT(s.charge<power && s.burstWait);
    power=s.charge;act(s,*b,n,bench,host,Burst);EXPECT(s.charge==power);
    for(int stage=0;stage<3;++stage){
        if(stage==1){f.food=f.plants=45;f.unlocked=8191;f.deaths++;f.scale=1;}
        if(stage==2){f.finalSize=true;f.kills+=17;f.food=95;f.deaths++;f.scale=2;}
        s.observe(*b,f,500);EXPECT(s.valid());
        for(int page=0;page<5;page++)for(int pick=0;pick<(page==1?PartCount:4);++pick){
            n.focus(0,page);bench.start(s);bench.slot=pick;s.source=pick%4;
            if(stage==1)n.say(L"Сначала подрасти",L"Grow a little first");
            sheets::Sheet q(en);panel(q,n,bench,s,f);layouts.panel(q,"cell",stage,page,pick);
        }
    }
    EXPECT(s.ready);
    act(s,*b,n,bench,host,Stay);EXPECT(s.decision==1 && !s.shoreline);
    act(s,*b,n,bench,host,Go);EXPECT(s.decision==2 && s.shoreline);
    s.stock=120;s.known=0;bench.start(s);
    for(int i=0;i<PartCount;++i){bench.slot=i;EXPECT(bench.handle(BindPart,s,n));}
    EXPECT(bench.handle(Link,s,n) && bench.plan.valid() && bench.plan.linked!=0);
    int before=s.stock;EXPECT(bench.handle(Commit,s,n) && s.stock<before);
    before=s.stock;bench.start(s);EXPECT(bench.handle(Commit,s,n) && s.stock==before);
    unsigned stamp=b->sequence;s.mutate(*b);EXPECT(b->sequence==stamp);
    int growth=s.generation;
    for(int frame=0;frame<1800;++frame){
        f.pos.x+=.6f;if(frame%83==15)++f.deaths;
        f.pos.y+=.16f;f.hp=frame%20+1;
        s.observe(*b,f,100);if(frame%10==0)s.pulse(*b,f,host);
        EXPECT(s.valid());
    }
    EXPECT(s.generation>growth && b->valid());
}
struct Planet final:creature::Host {
    using Id=creature::Id;using V=creature::V;using Key=creature::Key;
    bool wet=false,free=true,follow=false;
    int hits=0,steps=0,releaseCount=0,next=500;
    creature::Surface surface(V p)override{return {wet?491.f:503.f,500.f};}
    bool clear(V,V,float,Id,Id)override{return free;}
    bool walk(Id,V d)override{return d.pos();}
    bool move(Id,V pos,V heading,bool)override{++steps;return pos.pos() && heading.good();}
    void release(Id)override{++releaseCount;}
    bool dive(bool on)override{return !on || wet;}
    bool camera(const creature::View* v)override{follow=v!=nullptr;return true;}
    bool scale(Id,float f)override{return f>0;}
    bool spend(Id,float n)override{return n<=100;}
    bool feed(Id,float)override{return true;}
    bool share(Id,Id,float)override{return true;}
    bool harm(Id,Id,float dmg,V)override{++hits;return dmg>0;}
    void windup(Id,Id)override{}
    bool placeItem(Id,V p)override{return p.pos();}
    bool nest(V p)override{return p.pos();}
    Id offspring(Id,V)override{return ++next;}
    bool growUp(Id)override{return true;}
    Id establish(V,Key,int,bool)override{return ++next;}
    bool progress()override{return true;}
};
void combatLab(Inspector& layouts,bool en){
    using namespace creature;
    Frame f{};f.game=91;f.home={503,0,0};f.aim={503,2,0};f.look={0,1,0};
    auto& a=f.hero;
    a.alive=a.owned=a.hands=true;
    a.hunger=a.energy=a.health=100;a.age=1;a.id=122;a.herd=11;a.species={70,2,1};
    a.pos=f.home;a.forward=f.look;a.mass=2;a.attack=8;
    auto& foe=f.local[0];foe=a;foe.id=126;foe.owned=false;foe.herd=18;foe.species={72,2,1};foe.pos.y=3;
    auto& ally=f.local[1];ally=a;ally.id=127;ally.pos.y=2;ally.friendOfPlayer=true;
    f.count=2;f.target=foe.id;f.packCount=1;f.pack[0]=ally.id;
    Planet env;World w{};w.ui.english=en;
    EXPECT(bind(w,f,env));w.ui.page=Page::Field;
    auto sample=[&](int i,bool canStrike,bool canDodge,bool canGrab){
        sheets::Sheet q(en);Names d{};wcscpy_s(d.target,en?L"Cliff stalker":L"Скальный бегун");
        panel(q,w,f,d);layouts.panel(q,"combat",0,0,i);
        EXPECT(!summary(w).valid());w.ui.fold=true;layouts.compact(summary(w));w.ui.fold=false;
        EXPECT(q.action(int(Action::Strike))->enabled==canStrike);
        EXPECT(q.action(int(Action::Dodge))->enabled==canDodge);
        EXPECT(q.action(int(Action::Grab))->enabled==canGrab);
    };
    sample(0,true,true,true);
    f.target=ally.id;sample(1,false,true,false);
    command(w,f,env,Action::Strike);command(w,f,env,Action::Grab);
    EXPECT(!w.ui.attackMs && w.ui.held==None && !env.hits && w.s.stamina==100);
    f.target=foe.id;foe.age=0;sample(2,false,true,false);
    command(w,f,env,Action::Strike);EXPECT(!w.ui.attackMs);
    foe.age=1;w.s.stamina=11;sample(3,false,false,false);
    command(w,f,env,Action::Strike);EXPECT(!w.ui.attackMs && w.ui.hint==Hint::NoEnergy);
    w.s.stamina=100;command(w,f,env,Action::Strike);
    EXPECT(w.ui.attackMs==360 && w.ui.attack==foe.id && w.s.stamina==88);
    sample(4,false,true,false);
    command(w,f,env,Action::Strike);EXPECT(w.s.stamina==88);
    combat(w,f,env,359);EXPECT(!env.hits);combat(w,f,env,1);
    EXPECT(env.hits==1 && w.ui.hint==Hint::Hit && w.ui.recovery>0 && w.s.practice[int(Skill::Hunt)]==1);
    combat(w,f,env,700);EXPECT(env.hits==1);
    sample(5,false,false,false);
    for(int cause=0;cause<6;++cause){
        w.ui.tick(2000);w.s.stamina=100;command(w,f,env,Action::Strike);
        EXPECT(w.ui.attackMs>0);
        auto before=foe;
        switch(cause){
        case 0:foe.pos.y=-2;break;
        case 1:foe.pos.y=9;break;
        case 2:foe.friendOfPlayer=true;break;
        case 3:foe.alive=false;break;
        case 4:env.free=false;break;
        case 5:foe.herd=a.herd;break;
        }
        combat(w,f,env,360);
        EXPECT(!w.ui.attackMs && w.ui.hint==Hint::Miss && env.hits==1);
        foe=before;env.free=true;
    }
    w.ui.tick(1500);w.s.stamina=100;
    command(w,f,env,Action::Strike);
    Input steer{};steer.yaw=-1;
    command(w,f,env,Action::Dodge,steer);
    EXPECT(w.ui.dodgeMs==280 && !w.ui.attackMs && w.ui.dodgeTo.z>0 && w.s.stamina==70);
    combat(w,f,env,135);EXPECT(dodging(w,a.id));combat(w,f,env,150);
    EXPECT(!w.ui.dodgeMs && env.hits==1 && env.steps>=2);
    w.ui.tick(1600);env.free=false;
    command(w,f,env,Action::Dodge);
    EXPECT(!w.ui.dodgeMs && w.ui.hint==Hint::Blocked && w.s.stamina==70);
    env.free=true;foe.giant=true;sample(6,true,true,false);
    command(w,f,env,Action::Grab);EXPECT(w.ui.hint==Hint::TooBig && w.ui.held==None);
    foe.giant=false;command(w,f,env,Action::Grab);EXPECT(w.ui.held==foe.id);
    sample(7,false,false,true);
    int released=env.releaseCount;command(w,f,env,Action::Throw);EXPECT(w.ui.held==None && env.releaseCount==released+1);
    w.ui.tick(1500);command(w,f,env,Action::Grab);foe.alive=false;
    updateGrip(w,f,env,16);EXPECT(w.ui.held==None && env.releaseCount==released+2);
    EXPECT(validSnapshot(w.s));
}
void creatureStage(Inspector& layouts,bool en){
    using namespace creature;
    Frame f{};f.game=91;f.home={503,0,0};f.aim={503,2,0};f.look={0,1,0};
    auto& a=f.hero;
    a.alive=a.owned=a.wings=a.hands=true;
    a.hunger=a.energy=a.health=100;a.age=1;a.id=122;a.herd=11;a.species={70,2,1};a.pos=f.home;a.forward=f.look;
    Planet env;World w{};w.ui.english=en;
    EXPECT(bind(w,f,env));tick(w,f,env,100);EXPECT(validSnapshot(w.s));
    Names empty{},labels{};
    wcscpy_s(labels.target,L"Сверхдлинноименный");
    wcscpy_s(labels.buddy,L"Приятель стаи");
    wcscpy_s(labels.group,L"Исполины");
    for(int variant=0;variant<4;++variant){
        if(variant==1){
            auto& friend1=f.local[0];friend1=a;friend1.id=150;friend1.pos.y=2;friend1.friendOfPlayer=true;
            f.pack[0]=friend1.id;f.packCount=1;
            auto& other=f.local[1];other=a;other.id=151;other.owned=false;other.herd=17;other.species={71,2,1};other.pos.y=3;
            f.count=2;f.target=other.id;
            auto& strangers=f.herds[0];strangers.id=17;strangers.species=other.species;strangers.position=other.pos;
            strangers.count=4;strangers.active=true;strangers.target=8;f.herdCount=1;
            env.wet=true;f.hero.pos={500,0,0};f.home=f.hero.pos;tick(w,f,env,100,{},Action::Swim);
        }
        if(variant==1){
            Names demo{};wcscpy_s(demo.target,en?L"Reef hunter":L"Рифовый охотник");
            w.ui.page=Page::Field;auto& m=f.local[1];m.health=42;m.pos=f.hero.pos+V{0,3,0};
            w.ui.marked=m.id;w.s.heading=f.look;command(w,f,env,Action::Strike);
            EXPECT(w.ui.attack==m.id && w.ui.attackMs==360);
            sheets::Sheet q(en);panel(q,w,f,demo);layouts.panel(q,"fight",0,0,0);
            combat(w,f,env,360);EXPECT(env.hits==1);w.ui.tick(1600);w.ui.marked=None;
        }
        if(variant==2){env.wet=false;a.pos=f.home={503,0,0};f.brain=4;f.canAdvance=true;tick(w,f,env,100,{},Action::Fly);}
        w.ui.fold=true;layouts.compact(summary(w));w.ui.fold=variant==3;
        for(int i=0;i<=int(Page::Help);++i){
            w.ui.page=Page(i);
            w.ui.history=variant==2;
            sheets::Sheet q(en);panel(q,w,f,variant?labels:empty);layouts.panel(q,"creature",variant,i,0);
        }
    }
    w.ui.fold=false;w.ui.page=Page::Field;
    for(int i=0;i<int(Hint::Count);++i){
        w.ui.say(Hint(i),100);
        w.ui.fold=true;layouts.compact(summary(w));w.ui.fold=false;
        sheets::Sheet q(en);panel(q,w,f,labels);layouts.panel(q,"hints",0,0,i);
    }
    Id parent=w.s.origin;int count=w.s.linesUsed;
    a.species={99,2,1};EXPECT(bind(w,f,env) && w.s.origin!=parent && w.s.linesUsed==count+1);
    auto branch=w.s.origin;EXPECT(bind(w,f,env) && w.s.origin==branch);
    for(int i=0;i<800;++i){
        tick(w,f,env,80);if(i%20==0)EXPECT(validSnapshot(w.s));
    }
    Memory data{};EXPECT(storeCampaign(&data,w.s));
    if(!data.bytes.empty()){
        State copy{};data.cursor=0;
        EXPECT(loadCampaign(&data,copy) && copy.origin==w.s.origin && copy.game==91);
        auto before=checksum(copy);data.cursor=0;data.bytes.back()^=4;
        EXPECT(!loadCampaign(&data,copy) && checksum(copy)==before);
    }
    f.game=350;a.id=912;EXPECT(bind(w,f,env) && w.s.game==350 && w.s.linesUsed==1);
}
void journal(Inspector& layouts,bool en){
    using namespace history;
    auto b=std::make_unique<Book>();Nav n{};n.en=en;
    auto* book=b.get();
    Stage chapters[]={Stage::Cell,Stage::Creature,Stage::Tribe,Stage::City,Stage::Space};
    narrative::Threads t;
    for(auto chapter:chapters){
        Passage inheritance;inheritance.who=44;
        EXPECT(book->enter(44,chapter,{Id(21+int(chapter)),23,0},inheritance));
        int granted=0;book->grant(chapter,[&](auto&){++granted;return true;});
        book->grant(chapter,[&](auto&){++granted;return true;});
        EXPECT(granted==1 && book->valid());
        book->sight({Id(51+int(chapter)),23,0},Type::Body);
        EXPECT(!book->enter(45,chapter,{}));
        for(auto mode:{Section::History,Section::Lineage,Section::Archive,Section::Assistance}){
            n.section=mode;sheets::Sheet q(en);n.extra(q,*book,[](Id){return true;});
            layouts.panel(q,"journal",int(chapter),int(mode),0);
        }
        n.focus(12);narrative::trace(t,*book,book->second);
        for(int page=0;page<6;++page){
            n.page=page;sheets::Sheet q(en);narrative::panel(t,*book,n,q);
            layouts.panel(q,"clues",int(chapter),page,0);
        }
    }
    EXPECT(t.valid() && book->valid());
    int ticks=0,turns=0;
    for(int i=0;i<500;++i)book->advance(100,[&](auto){++ticks;},[&](auto){++turns;});
    EXPECT(ticks==50 && turns==10 && book->valid());
    for(int i=0;i<300;++i)book->record(Cause::Trade,1,2,i);
    EXPECT(book->recent(0) && book->recent(0)->amount==299 && book->valid());
}
struct Snapshot {
    history::Book book{};galaxy::State space{};
    bool valid()const{return book.valid() && space.valid();}
    template<class Archive>bool transfer(Archive& io){
        return io.template upgrade<Book,history::SavedV1>(0x43424f4b,2,book,history::convert) && space.transfer(io);
    }
};
void persistence(){
    auto initial=std::make_unique<Snapshot>();auto result=std::make_unique<Snapshot>();
    auto& a=initial->space;auto& b=initial->book;
    EXPECT(b.enter(31,Stage::Space,{22,23,24}));
    EXPECT(a.valid());
    galaxy::Stack goods{},dest{};
    EXPECT(goods.add(10,1001,22,43));EXPECT(goods.move(dest,4));
    EXPECT(goods.quantity==6 && goods.basis+dest.basis==1001);
    EXPECT(!goods.move(dest,7) && !goods.move(goods,1));
    EXPECT(dest.move(goods,4));EXPECT(goods.quantity==10 && goods.basis==1001 && dest.basis==0);
    auto* v=a.navy.issue(a.next());EXPECT(v);
    if(v){v->hold.goods[0]=goods;v->hull=galaxy::Hull::Merchant;v->health=40;}
    EXPECT(initial->valid());
    Memory bytes{};EXPECT(history::write(&bytes,*initial));
    if(bytes.bytes.empty())return;
    bytes.cursor=0;EXPECT(history::read(&bytes,*result));
    EXPECT(result->space.navy.ships.size==1 && result->space.navy.ships[0].hold.goods[0].basis==1001);
    auto signature=history::stamp(*result);
    for(size_t offset:{size_t(0),size_t(4),size_t(8),size_t(12),bytes.bytes.size()/2,bytes.bytes.size()-1}){
        bytes.cursor=0;bytes.bytes[offset]^=1;EXPECT(!history::read(&bytes,*result));
        EXPECT(signature==history::stamp(*result));bytes.bytes[offset]^=1;
    }
    bytes.cursor=0;bytes.bytes.resize(bytes.bytes.size()-4);EXPECT(!history::read(&bytes,*result));
    EXPECT(signature==history::stamp(*result));
}
}
int main(){
    checks::Inspector layouts("models.tsv");
    for(bool en:{false,true}){
        tests::cell(layouts,en);tests::creatureStage(layouts,en);tests::combatLab(layouts,en);tests::journal(layouts,en);
    }
    tests::persistence();
    return layouts.result();
}
