#pragma once
#include "../creature/World.h"
#include "Sheet.h"
#include <cstdint>
#include <cstring>
#include <type_traits>

// The common campaign clock advances from simulation time only. Neither
// wall time, launcher time nor a jump between saves advances an empire.
namespace history {
using creature::Id;using creature::None;using creature::V;using creature::Key;
using creature::mix;using creature::limit;using creature::low;using creature::high;
using creature::dist;using creature::bitCount;using creature::remaining;
using sheets::Sheet;
enum class Stage:int {Cell,Creature,Tribe,City,Space,None};
enum class Cause:int {
    Begin,Lineage,Inheritance,Adaptation,FirstNest,Contact,Clue,Discovery,Structure,Research,Population,
    Weather,Struggle,Accord,Separation,Conquest,Trade,Convoy,Pirate,Contract,Emergency,Rescue,Loss,Return,
    Expedition,Relic,Adventure,Colony,Industry,Consent,Climate,Restoration,Rewilding,Experiment,Awakening,
    Interference,Migration,Origin,Campaign,Fleet,Boarding,Salvage,Grox,Earth,Threat,Union,Resolution,Ending,Count
};
enum class Scope:int {Private,Local,Known,Public};
enum class Origin:int {Neutral,Nurture,Force,Invention};
constexpr int Records=192,Ancestors=96,Designs=96,MaxVisits=5;
constexpr int Interval=5000,MaximumBalance=1000000000;
inline bool in(int value,int lo,int hi){return value>=lo && value<=hi;}
inline bool bit(int v){return !v || v==1;}
inline bool stage(Stage t){return in(int(t),0,int(Stage::Space));}
inline bool pay(int& wallet,int amount){
    if(amount<0 || amount>wallet)return false;
    wallet-=amount;return true;
}
inline bool credit(int& account,int amount){
    if(amount<0 || account<0 || account>MaximumBalance-amount)return false;
    account+=amount;return true;
}
inline bool transfer(int& source,int& dest,int amount){
    if(&source==&dest || amount<=0 || source<amount || !credit(dest,amount))return false;
    source-=amount;return true;
}
inline int wrap(int index,int n,int delta=1){return n?(index+n+delta%n)%n:0;}
inline void cap(int& value,int delta,int top=100){value=int(limit(int64_t(value)+delta,int64_t(0),int64_t(top)));}
struct Stamp {
    Id sequence=0,actor=None,target=None,source=0;
    uint32_t date=0;
    Stage when=Stage::None;
    Cause cause=Cause::Begin;
    Scope scope=Scope::Private;
    int amount=0,read=0;
};
struct Line {
    Id id=None,parent=None;
    Key first{},current{};
    Stage stage=Stage::None;
    Origin trait=Origin::Neutral;
    int depth=0;
};
enum class Type:int {Cell,Body,Outfit,Building,Vehicle,Ship,Station,Plant,Species,Adventure,Count};
struct Design {
    Key asset{};
    Id id=None,lineage=None,prior=None,editor=None;
    Type type=Type::Body;
    int owned=0,compatible=0,parts=0;
    Id required[12]{};
};
struct Passage {
    Id who=None,place=None;
    Key body{};
    Origin choice=Origin::Neutral;
    int sea=0,ideas=0,peace=0,force=0,traits=0;
};
struct Visit {
    Id lineage=None;
    uint32_t since=0,last=0;
    int direct=0,granted=0,inputs=0,repeat=0,lastAction=0;
    Passage arrival{};
};
struct Family {
    Id banner=None;
    int current=0,used=0;
    Line lines[Ancestors]{};
    Line* find(Id id){
        if(id!=None)for(int i=0;i<used;++i)if(lines[i].id==id)return lines+i;
        return nullptr;
    }
    Id fork(Id game,Key body,Stage at,Origin choice,Id parent=None){
        if(used>=Ancestors || (parent!=None && !find(parent)))return None;
        Id id=mix(game,0xa200u+unsigned(used));
        while(find(id))id=mix(id,game);
        lines[used]={id,parent,body,body,at,choice,parent==None?0:find(parent)->depth+1};
        current=used++;if(banner==None)banner=id;
        return id;
    }
    Id head()const{return used?lines[current].id:None;}
};
struct Collection {
    int used=0;
    Design items[Designs]{};
    Id chosen[int(Type::Count)]{};
    const Design* find(Id id)const{
        for(int i=0;i<used;++i)if(items[i].id==id)return &items[i];
        return nullptr;
    }
    const Design* record(Id lineage,const Key& k,Id editor,Type type,bool owned,const Id* needs=nullptr,int count=0){
        if(!k.ok() || lineage==None || count<0 || count>12 || (count && !needs))return nullptr;
        Id& selection=chosen[int(type)];
        for(int i=0;i<used;++i)if(items[i].asset==k && items[i].type==type && items[i].lineage==lineage){
            selection=items[i].id;return items+i;
        }
        if(used==Designs)return nullptr;
        auto& next=items[used];next.lineage=lineage;
        next.asset=k;next.type=type;next.editor=editor;next.owned=int(owned);
        next.id=mix(k.instance,0x4900u+unsigned(used));
        while(find(next.id))next.id=mix(next.id,used+1);
        auto* earlier=find(selection);
        if(earlier && earlier->lineage==lineage)next.prior=earlier->id;
        next.parts=count;
        for(int j=0;j<count;++j)next.required[j]=needs[j];
        next.compatible=1;selection=next.id;++used;return &next;
    }
    template<class Check>
    bool select(Id id,Type type,Check available){
        for(int i=0;i<used;++i){
            auto& target=items[i];if(target.id!=id || target.type!=type)continue;
            target.compatible=available(target.asset);
            for(int j=0;j<target.parts && target.compatible;++j)
                target.compatible=available(Key{target.required[j],0x00b1b104,0x40606000});
            if(!target.compatible)return false;
            chosen[int(type)]=id;return true;
        }
        return false;
    }
};
struct Book {
    Id game=None,rng=0,sequence=0;
    uint32_t second=0,turn=0;
    int sub=0;
    Stage mode=Stage::None;
    Family family{};
    Collection archive{};
    Visit visits[MaxVisits]{};
    Stamp entries[Records]{};
    int used=0,cursor=0;
    Id clues=0,readClues=0,seenMenus=0;
    unsigned roll(unsigned n){
        if(!rng)rng=mix(game,0xc0ad);
        rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;
        return n?rng%n:0;
    }
    Stamp& record(Cause what,Id actor=None,Id target=None,int amount=0,Scope scope=Scope::Private,Id source=0){
        auto& item=entries[cursor];
        if(++sequence==0)++sequence;
        item={sequence,actor,target,source,second,mode,what,scope,amount,0};
        used=low(Records,used+1);cursor=(cursor+1)%Records;
        return item;
    }
    Stamp* recent(int index){
        return index>=0 && index<used?entries+(cursor+Records-1-index)%Records:nullptr;
    }
    template<class Knows>Stamp* visible(int index,Knows known,bool news=false){
        for(int i=0;i<used;++i){
            auto* p=recent(i);
            if(news && p->scope==Scope::Private)continue;
            if(p->scope==Scope::Known &&
               ((p->actor!=None && !known(p->actor)) || (p->target!=None && !known(p->target))))continue;
            if(index--==0)return p;
        }
        return nullptr;
    }
    void input(int action){
        if(!stage(mode) || !action)return;
        auto& v=visits[int(mode)];
        cap(v.inputs,1,100000000);
        if(v.lastAction==action)cap(v.repeat,1,100000000);
        v.lastAction=action;
    }
    // A one-shot effect is guarded by its owning subsystem. Displaying,
    // filtering and expiring the corresponding log entry never repeats it.
    bool enter(Id campaign,Stage which,Key body,Passage prior={}){
        if(campaign==None || !stage(which) || (game!=None && game!=campaign))return false;
        if(game==None){game=campaign;rng=mix(game,0xadc2);}
        mode=which;
        auto& here=visits[int(which)];
        if(here.lineage!=None)return false;
        const bool related=int(which)>0 && visits[int(which)-1].lineage!=None && prior.who==game;
        if(!related)prior=Passage{};
        here.arrival=prior;here.direct=int(!related);
        here.since=here.last=second;
        if(!body.ok())body=prior.body;
        here.lineage=family.fork(game,body,which,prior.choice,related?visits[int(which)-1].lineage:None);
        if(here.lineage==None)here.lineage=family.head();
        record(Cause::Begin,here.lineage,prior.place,here.direct);
        return true;
    }
    template<class Apply>bool grant(Stage which,Apply apply){
        if(!stage(which) || mode!=which)return false;
        auto& v=visits[int(which)];
        if(v.lineage==None || v.granted || !apply(v.arrival))return false;
        v.granted=1;record(Cause::Inheritance,v.lineage,v.arrival.place,int(v.arrival.choice));return true;
    }
    void sight(Key body,Type type,Id editor=None){
        if(!stage(mode) || !body.ok())return;
        auto& v=visits[int(mode)];
        auto* line=family.find(v.lineage);if(!line)return;
        if(!line->first.ok())line->first=body;
        if(line->current!=body){
            Id previous=line->current.instance;line->current=body;
            record(Cause::Lineage,v.lineage,body.instance,0,Scope::Private,previous);
        }
        archive.record(v.lineage,body,editor,type,true);
    }
    template<class Second,class Coarse>
    void advance(int dt,Second fine,Coarse far){
        if(dt<=0 || !stage(mode))return;
        sub+=low(dt,60000);
        while(sub>=1000){
            sub-=1000;
            ++second;visits[int(mode)].last=second;
            fine(second);
            if(second%(Interval/1000)==0)far(++turn);
        }
    }
    bool valid()const{
        if(!in(used,0,Records) || !in(cursor,0,Records-1) || !in(sub,0,999) ||
           !in(family.used,0,Ancestors) || !in(family.current,0,high(0,family.used-1)) ||
           !in(archive.used,0,Designs) || !in(int(mode),0,int(Stage::None)) ||
           (clues&~31u) || (readClues&~clues))return false;
        if(game==None)return mode==Stage::None && !used && !family.used && !archive.used;
        if(!stage(mode) || !family.used)return false;
        auto past=[&](Id id,int n){
            if(id!=None)for(int i=0;i<n;++i)if(family.lines[i].id==id)return true;
            return false;
        };
        for(int i=0;i<family.used;++i){
            auto& t=family.lines[i];
            if(t.id==None || past(t.id,i) || (t.parent!=None && !past(t.parent,i)) ||
               !stage(t.stage) || !in(int(t.trait),0,3) || !in(t.depth,0,Ancestors))return false;
        }
        for(auto& v:visits)if(!bit(v.direct) || !bit(v.granted) || (v.lineage!=None && !past(v.lineage,family.used)) ||
            !in(int(v.arrival.choice),0,3) || !bit(v.arrival.sea) || !in(v.inputs,0,100000000) ||
            !in(v.repeat,0,v.inputs))return false;
        for(auto& s:entries)if(!in(int(s.cause),0,int(Cause::Count)-1) || !in(int(s.when),0,5) ||
            !bit(s.read) || !in(int(s.scope),0,3))return false;
        for(int j=0;j<archive.used;++j){
            auto& a=archive.items[j];
            if(!a.asset.ok() || a.id==None || archive.find(a.id)!=&a || !past(a.lineage,family.used) ||
               !in(a.parts,0,12) || !bit(a.owned) || !bit(a.compatible) || !in(int(a.type),0,int(Type::Count)-1))return false;
            if(a.prior!=None && (!archive.find(a.prior) || archive.find(a.prior)>=&a))return false;
        }
        for(int j=0;j<int(Type::Count);++j)if(archive.chosen[j] &&
           (!archive.find(archive.chosen[j]) || int(archive.find(archive.chosen[j])->type)!=j))return false;
        return true;
    }
};
}
