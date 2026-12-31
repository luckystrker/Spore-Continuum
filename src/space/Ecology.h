#pragma once
#include "Catalog.h"

namespace galaxy {
inline bool aliveHere(State& s,World& w,Kind& k){
    auto* h=s.life.population(w.id,k.id);return h && !h->extinct && h->count;
}
inline int fitFor(State& s,World& w,Kind& k){
    int fit=comfort(w,k.niche);
    if(auto* edit=s.life.scene(w.id))for(int i=0;i<edit->style.used;++i)
        if(edit->style.zones[i].niche==k.niche)fit=high(fit,2);
    return fit;
}
enum class NurseryIssue:int {Clear,NoSample,NoPlanet,Habitat,Food,Space,Money,Already,Unavailable,Chain,Water};
inline void blocked(NurseryIssue reason,Nav& n){
    switch(reason){
    case NurseryIssue::Clear:n.ok();break;
    case NurseryIssue::NoSample:n.say(L"Создай образец в лаборатории",L"Make a sample in the lab");break;
    case NurseryIssue::NoPlanet:n.say(L"Спустись на выбранный мир",L"Enter the selected world");break;
    case NurseryIssue::Habitat:n.say(L"Нужен другой климат или биом",L"Needs a different climate or biome");break;
    case NurseryIssue::Food:n.say(L"Не хватает корма или добычи",L"Missing food or prey");break;
    case NurseryIssue::Space:n.say(L"В пищевой цепи нет места",L"Food web is full");break;
    case NurseryIssue::Money:n.funds();break;
    case NurseryIssue::Already:n.say(L"Линия уже живёт здесь",L"Lineage already established");break;
    case NurseryIssue::Chain:n.say(L"Добавь растения и травоядных",L"Add plants and grazers");break;
    case NurseryIssue::Water:n.say(L"Нужен подходящий берег или риф",L"Find suitable land or sea");break;
    default:n.say(L"Модель недоступна",L"Model unavailable");break;
    }
}
inline bool shores(State& s,World& w,Kind& k,V& pos){
    V center=position(avatar());auto* home=s.journey.base(w.id);
    if(home && home->use==Purpose::Preserve)center=home->pos;
    if(auto* e=s.life.scene(w.id))for(int i=0;i<e->style.used;++i)if(e->style.zones[i].niche==k.niche){
        center=localPoint(e->style.zones[i].ray);break;
    }
    bool sea=k.niche==Niche::Reef;
    pos=explore(center,mix(w.id,k.id),sea,sea?1.8f:0.f,96);
    return pos.pos();
}
inline bool exists(NativePlanet& p,Kind& k){
    auto& set=k.diet==Feeding::Plant?p.mPlantSpecies:p.mAnimalSpecies;
    for(auto& obj:set)if(crgame::key(obj)==k.asset)return true;
    return false;
}
struct Nursery {
    Id species[FoodWeb]{};
    V place[FoodWeb]{};
    int count=0,cost=0,done=0,already=0,miss=0;
    bool diet[3]{};
    NurseryIssue arrange(State& s,World& w,Ship& v,bool community){
        *this=Nursery{};
        auto& l=s.life;
        const int rows=community?l.group:1;
        if(!rows)return NurseryIssue::Chain;
        for(int i=0;i<3;++i)diet[i]=l.present(w.id,Feeding(i))>0;
        for(int role=0;role<3;++role)for(int j=0;j<rows;++j){
            auto* k=l.catalog.get(community?l.roster[j]:l.choice);
            if(!k || k->lost)return NurseryIssue::Unavailable;
            if(int(k->diet)!=role)continue;
            if(aliveHere(s,w,*k)){++already;continue;}
            if(!fitFor(s,w,*k)){miss=j;return NurseryIssue::Habitat;}
            if(role && !diet[role-1]){miss=j;return NurseryIssue::Food;}
            if(!community && v.hold.sample(k->id)<0)return NurseryIssue::NoSample;
            diet[role]=true;species[count++]=k->id;
        }
        if(!count)return NurseryIssue::Already;
        if(l.herds.size+count>1024 || s.nextId>=0xefffff00u)return NurseryIssue::Space;
        cost=community?count*180:0;
        return s.accounts.personal<cost?NurseryIssue::Money:NurseryIssue::Clear;
    }
    NurseryIssue inspect(State& s,World& w,Ship& v,bool community){
        if(!presentWorld(s,w))return NurseryIssue::NoPlanet;
        auto* raw=native(s,&w);
        if(!raw)return NurseryIssue::NoPlanet;
        auto result=arrange(s,w,v,community);
        if(result!=NurseryIssue::Clear)return result;
        int flora=int(raw->mPlantSpecies.size()),fauna=int(raw->mAnimalSpecies.size());
        for(int i=0;i<count;++i){
            auto* k=s.life.catalog.get(species[i]);
            if(!k || !workshop::available(k->asset))return NurseryIssue::Unavailable;
            if(!shores(s,w,*k,place[i]))return NurseryIssue::Water;
            bool need=!exists(*raw,*k);
            for(int j=0;j<i;++j)if(s.life.catalog.get(species[j])->asset==k->asset)need=false;
            if(need){
                int& amount=k->diet==Feeding::Plant?flora:fauna;
                if(++amount>low(9,3*high(1,w.habitat)))return NurseryIssue::Space;
            }
        }
        return NurseryIssue::Clear;
    }
    template<class Commit>
    bool enact(State& s,World& w,Ship& v,Book& b,Commit action){
        if(!count || done || cost>s.accounts.personal)return false;
        Id payment=s.next();
        if(cost && !s.post(b,s.player,None,cost,Bill::Lab,payment))return false;
        for(int i=0;i<count;++i){
            auto* k=s.life.catalog.get(species[i]);if(!k || aliveHere(s,w,*k))break;
            int slot=v.hold.sample(k->id);
            if(!cost && slot<0)break;
            if(!action(*k,place[i]))break;
            auto* h=createHerd(s,b,w,*k,k->diet==Feeding::Plant?28:k->diet==Feeding::Hunter?3:12,true,place[i]);
            if(!h)break;
            if(!cost)v.hold.samples[slot]=0;
            ++done;b.record(Cause::Rewilding,k->id,w.id,h->count,Scope::Local,h->id);
        }
        if(cost && done<count)s.post(b,None,s.player,(count-done)*180,Bill::Reversal,payment);
        if(done){
            witness(s,w,b,8,payment);s.xp(0,done*2);
            s.life.holder=w.id;s.life.surveyed=payment;
        }
        return done==count;
    }
    void apply(State& s,World* p,Book& b,Nav& n,bool community,Consent& c){
        auto* v=s.navy.flying();if(!p || !v){n.missing();return;}
        auto result=inspect(s,*p,*v,community);
        if(result!=NurseryIssue::Clear){blocked(result,n);return;}
        if(!c.allow(s,p,b,n,community?LPlaceWeb:LRelease,8))return;
        if(!enact(s,*p,*v,b,[&](Kind& k,V){
            auto* raw=native(s,p);if(!raw || !workshop::available(k.asset))return false;
            if(exists(*raw,k))return true;
            auto& target=k.diet==Feeding::Plant?raw->mPlantSpecies:raw->mAnimalSpecies;
            if(target.size()>=9)return false;
            target.push_back(workshop::resource(k.asset));return exists(*raw,k);
        })){
            n.say(L"Остаток возвращён. Повтори посадку",L"Unspent funds returned. Try again");return;
        }
        n.say(L"Заселение завершено",L"Settlement complete");
    }
};
inline bool setReserve(State& s,World& w,Book& b){
    auto* g=native(s,&w);
    if(!g || w.tech>=2 || w.owner!=None || !mutableWorld(s,w) || s.life.society(w.id))return false;
    auto& parks=s.life.parks;
    auto* z=Biosphere::local(parks.begin(),parks.end(),w.id);
    if(z){
        if(z->owner!=s.player)return false;
        z->active=!z->active;
    }else{
        if(w.wildlife || parks.full() || !s.post(b,s.player,None,2300,Bill::Lab))return false;
        z=parks.add(s.next());if(!z)return false;
        z->owner=s.player;z->world=w.id;
    }
    w.wildlife=z->active;
    if(z->active)g->mFlags|=Simulator::kPlanetFlagHasWildlifeSanctuary;
    else g->mFlags&=~Simulator::kPlanetFlagHasWildlifeSanctuary;
    b.record(Cause::Rewilding,s.player,w.id,z->active,Scope::Local,z->id);return true;
}
inline void foodCycle(State& s,Book& b,Herd& h,World& w,Kind& k,uint32_t now){
    if(h.changed>=now || h.extinct || h.intelligent || !w.usable() || w.protectedBy!=None)return;
    h.changed=now;cap(h.aged,1,100000000);
    int fit=fitFor(s,w,k);
    bool sanctuary=w.wildlife || s.life.park(w.id);
    int prey=k.diet==Feeding::Plant?999:s.life.present(w.id,Feeding(int(k.diet)-1));
    int need=k.diet==Feeding::Grazer?3:2;
    int health=(fit?fit: -6)+(prey<need?-8:1)+(sanctuary?3:0);
    cap(h.fitness,health);
    const int limitHere=(k.diet==Feeding::Plant?25:k.diet==Feeding::Grazer?13:5)*high(fit,1);
    if(health<0)cap(h.count,sanctuary?-1:-2,2000);
    else if(h.count<limitHere)cap(h.count,k.diet==Feeding::Plant?4:1,limitHere);
    if(k.diet==Feeding::Hunter && h.count && prey>=5 && h.aged%3==0){
        for(auto& game:s.life.herds)if(game.world==w.id && game.count>=4 && !game.intelligent){
            auto* food=s.life.catalog.get(game.kind);if(!food || food->diet!=Feeding::Grazer)continue;
            --game.count;break;
        }
    }
    if(!h.count){
        h.extinct=1;b.record(Cause::Loss,h.kind,w.id,0,Scope::Local,h.id);return;
    }
    if(!h.split && h.aged>=15 && h.count>=12 && !s.life.herds.full() && h.fitness>35 && fit<=2){
        Niche home=habitatFor(&w);if(home==Niche::Reef && !k.marine)home=Niche::Plains;
        if(home!=k.niche && branch(s,b,k,home,k.diet,true)){
            auto* variant=s.life.catalog.get(s.life.lastVariant);
            if(variant && !s.life.population(w.id,variant->id)){
                auto* population=createHerd(s,b,w,*variant,4,h.planted!=0,h.focus);
                if(population){population->parent=h.id;h.count-=4;h.split=1;}
            }
        }
    }
    if(!sanctuary && w.owner==None && w.tech<2 && h.aged>=30 && h.count>=8 && h.fitness>84 && k.diet!=Feeding::Plant){
        h.intelligent=1;h.sapient=b.turn;b.record(Cause::Awakening,k.id,w.id,2,Scope::Local,h.id);
    }
}
inline Culture* beginCulture(State& s,Book& b,World& w,Kind& k,bool natural){
    if(w.habitat<1 || protectedLife(w) || w.wildlife || w.owner!=None || w.tech>1 ||
       k.diet==Feeding::Plant || k.lost || !fitFor(s,w,k) || s.life.society(w.id) || s.life.civilizations.full())return nullptr;
    auto* c=s.life.civilizations.add(s.next());if(!c)return nullptr;
    c->kind=k.id;c->world=w.id;c->founder=s.player;c->advanced=b.turn;
    c->level=natural?Bloom::Tribes:Bloom::Microbes;
    c->record[int(c->level)]=b.turn;
    b.record(Cause::Awakening,k.id,w.id,int(c->level),Scope::Local,c->id);return c;
}
template<class Establish>
inline bool evolve(State& s,Book& b,World& w,Culture& c,Kind& k,Establish establish){
    if(c.stopped || c.advanced>=b.turn || c.level==Bloom::Ships || protectedLife(w) || w.wildlife ||
       c.world!=w.id || w.owner!=None || w.tech>=2 || k.lost || k.id!=c.kind || !fitFor(s,w,k))return false;
    c.advanced=b.turn;cap(c.progress,c.monolith?40:10+fitFor(s,w,k)*3);
    if(c.progress<100)return false;
    auto next=Bloom(int(c.level)+1);
    if(next==Bloom::Animals){
        if(!aliveHere(s,w,k)){
            auto* h=createHerd(s,b,w,k,16,true);if(!h)return false;
        }
    }else if(next==Bloom::Tribes){
        auto* h=s.life.population(w.id,k.id);
        if(!h || !h->count || h->extinct){c.stopped=1;return false;}
        h->intelligent=1;if(!h->sapient)h->sapient=b.turn;
    }else if(next==Bloom::Ships){
        // Instantiate the native empire once, outside the rendered planet.
        if(s.planet==w.id){c.ready=1;return false;}
        auto* p=establish();
        if(!p){c.ready=1;return false;}
        c.empire=p->id;p->opinion=0;c.contact=p->known;c.ready=0;
        if(auto* d=s.bond(p->id,ptrId(s.state()),true)){
            d->status=Treaty::None;d->affinity=0;d->reason=Motive::Peaceful;
        }
        s.publish(b,Cause::Contact,p->id,w.id,1,c.id);
    }
    c.level=next;c.progress=0;c.record[int(next)]=b.turn;
    b.record(Cause::Awakening,k.id,w.id,int(next),Scope::Local,c.id);
    return true;
}
inline void upwell(State& s,Book& b){
    auto& l=s.life;
    int span=low(48,l.herds.size);
    for(int count=0;count<span;++count){
        l.cursor%=l.herds.size;auto& h=l.herds[l.cursor++];l.cursor%=l.herds.size;
        auto* w=s.worlds.get(h.world);auto* k=l.catalog.get(h.kind);
        if(!w || !k || w->protectedWorld())continue;
        // Bound catch-up even on galaxies with hundreds of active worlds.
        for(int i=0;i<24 && h.changed<b.turn && !h.extinct && !h.intelligent;++i)
            foodCycle(s,b,h,*w,*k,h.changed+1);
        if(h.intelligent && !l.society(w->id))beginCulture(s,b,*w,*k,true);
    }
    for(auto& c:l.civilizations){
        auto* w=s.worlds.get(c.world);auto* k=l.catalog.get(c.kind);
        if(!w || !k || !mutableWorld(s,*w))continue;
        evolve(s,b,*w,c,*k,[&](){
            return newPower(s,*w,b,ptrId(s.state()),k->asset,None,0,true);
        });
    }
}
struct HabitatVisit {
    // At most eight physical representatives for the survey. They do not
    // own population, loot or a second reproductive clock.
    struct Display {Id herd=None,noun=None,craft=None;V nest{};int root=0;};
    Display local[8]{};
    Id planet=None;
    uint32_t updated=0;
    void drop(Display& obj){
        if(obj.root)dismiss<Ornament>(obj.noun,obj.craft);else dismiss<Person>(obj.noun,obj.craft);
        obj=Display{};
    }
    void close(){
        for(auto& obj:local)if(obj.noun!=None)drop(obj);
        planet=None;updated=0;
    }
    void sync(State& s,Book& b){
        if(planet!=s.planet || !surface(s) || !s.here() || !avatar() || !s.journey.visit.landed()){
            if(planet!=None)close();return;
        }
        if(updated>=b.second)return;
        updated=b.second;
        auto& l=s.life;auto& w=*s.here();
        for(auto& obj:local)if(obj.noun!=None){
            auto* h=l.herds.get(obj.herd);auto* k=h?l.catalog.get(h->kind):nullptr;
            if(!h || !h->count || !k || h->intelligent || obj.craft!=avatar()->mID ||
               dist(obj.nest,s.journey.visit.pos)>110.f){drop(obj);continue;}
            if(obj.root){if(!member<Ornament>(obj.noun,obj.craft))drop(obj);continue;}
            auto* a=member<Person>(obj.noun,obj.craft);
            if(!a || !live::alive(a)){drop(obj);continue;}
            V here=crgame::v(a->mPosition);
            float angle=float((b.second*9+h->id)%64)*.1f;
            V up=obj.nest.unit();
            V target=obj.nest+creature::turn(creature::tangent(up,{1,.3f,1}),up,angle)*5.f;
            if(k->diet==Feeding::Hunter)for(auto& food:local)if(food.noun!=None && !food.root && food.herd!=h->id){
                auto* prey=l.herds.get(food.herd);auto* species=prey?l.catalog.get(prey->kind):nullptr;
                if(!species || species->diet!=Feeding::Grazer || (species->niche==Niche::Reef)!=(k->niche==Niche::Reef))continue;
                if(auto* other=member<Person>(food.noun,food.craft)){target=crgame::v(other->mPosition);break;}
            }
            if(k->niche==Niche::Reef){
                auto wet=level(creature::approach(here,target,2.4f),true,1.8f);
                if(wet.pos())a->SetPosition(crgame::vectorOf(wet));
                else a->SetPosition(crgame::vectorOf(obj.nest));
            }else{
                auto next=level(target,false);if(next.pos())a->WalkTo(Simulator::cCreatureBase::kStandardSpeed,
                    crgame::vectorOf(next),crgame::vectorOf((target-here).unit()),.8f,1.4f);
            }
        }
        for(auto& h:l.herds)if(h.world==planet && h.planted && h.count && !h.intelligent){
            auto* k=l.catalog.get(h.kind);if(!k || !workshop::available(k->asset))continue;
            Display* slot=nullptr;bool existsHere=false;
            for(auto& obj:local){if(obj.herd==h.id)existsHere=true;if(!slot && obj.noun==None)slot=&obj;}
            if(existsHere || !slot)continue;
            if(!h.focus.pos())shores(s,w,*k,h.focus);
            if(!h.focus.pos() || dist(h.focus,s.journey.visit.pos)>85.f)continue;
            Id noun=None;
            if(k->diet==Feeding::Plant)noun=marker(h.focus,{0,1,1},k->asset,.7f+.3f*k->size,avatar(),false);
            else if(auto* unit=appear(k->asset,h.focus,avatar()))noun=unit->mID;
            if(noun!=None){*slot={h.id,noun,avatar()->mID,h.focus,k->diet==Feeding::Plant};cap(h.observed,1,10000);}
        }
    }
    void pulse(State& s,Book& b){
        if(planet!=s.planet)close();
        if(planet==None && s.here() && surface(s) && s.journey.visit.landed())planet=s.planet;
        if(planet!=None)sync(s,b);
    }
};
}
