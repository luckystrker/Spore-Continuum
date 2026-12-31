#pragma once
#include "Sculptor.h"
namespace galaxy {
inline const wchar_t* food(Feeding k,Nav& n){
    return k==Feeding::Plant?n.t(L"Флора",L"Flora"):k==Feeding::Grazer?n.t(L"Травоядное",L"Grazer"):n.t(L"Хищник",L"Hunter");
}
inline const wchar_t* speciesLabel(Kind* k,Nav& n){
    if(!k)return n.t(L"Нет образца",L"No specimen");
    if(k->lost)return n.t(L"Исчезнувшая линия",L"Extinct lineage");
    return k->label[0]?k->label:food(k->diet,n);
}
inline const wchar_t* sizeName(int size,Nav& n){
    const wchar_t* ru[]={L"Малое",L"Среднее",L"Крупное"};
    const wchar_t* en[]={L"Small",L"Medium",L"Large"};
    return n.en?en[size]:ru[size];
}
inline Niche habitatFor(World* w){
    if(!w)return Niche::Plains;
    return w->water>.67f?Niche::Reef:w->heat<.33f?Niche::Polar:w->heat>.61f && w->water<.39f?Niche::Desert:Niche::Plains;
}
inline Id bench(State& s){
    auto* v=s.navy.flying();
    if(!v || v->owner!=s.player || v->at!=s.system || s.navy.loss.pending)return None;
    if(s.journey.visit.landed()){
        auto* camp=s.journey.base(s.planet);
        return inCamp(s,camp) && camp->use==Purpose::Laboratory && camp->owner==s.player?camp->id:None;
    }
    if(v->level(Part::Lab))return v->id;
    auto* host=s.navy.carrier();
    if(host && host->owner==s.player && host->level(Part::Lab) && host->at==s.system &&
       host->level(Part::Hangar) && s.navy.aboard==host->id && host->duty==VoyageType::Free)return host->id;
    auto* port=s.navy.post(s.system);
    if(port && port->lab && postAccess(s,*port) && port->id==s.navy.inside && s.navy.insidePlace==2)return port->id;
    if(s.here() && s.rules(s.here()->owner) && s.context==0 &&
        (s.here()->id==s.home || s.here()->colony.use==Service::Science))return s.here()->id;
    return None;
}
inline bool moveSpecimen(State& s,Ship& from,Ship& to,Id kind){
    if(!s.life.catalog.get(kind) || from.id==to.id || !from.alive || !to.alive || from.owner!=s.player || to.owner!=s.player ||
       from.at!=s.system || to.at!=s.system || !to.room())return false;
    bool aboard=from.carrier==to.id || to.carrier==from.id ||
        (s.navy.aboard==from.id && s.navy.active==to.id) || (s.navy.aboard==to.id && s.navy.active==from.id);
    int slot=from.hold.sample(kind);
    if(!aboard || slot<0 || !to.hold.put(kind))return false;
    from.hold.samples[slot]=0;return true;
}
inline bool replicate(State& s,Book& b,Ship& v,Kind& k,Id facility){
    if(facility==None || facility!=bench(s) || k.lost || !v.alive || v.owner!=s.player ||
        !v.room() || v.hold.sample(0)<0 || v.id!=s.navy.active)return false;
    Id receipt=s.next();if(receipt==None || !s.post(b,s.player,None,180,Bill::Lab,receipt))return false;
    v.hold.put(k.id);cap(s.life.issued,1,100000000);
    b.record(Cause::Experiment,k.id,v.id,1,Scope::Private,receipt);return true;
}
inline Kind* scanLookup(State& s,Key value){
    for(auto& k:s.life.catalog)if(k.asset==value && !k.lost && k.parent==None)return &k;
    for(auto& k:s.life.catalog)if(k.asset==value && !k.lost)return &k;
    return nullptr;
}
inline Kind* registerKind(State& s,Book& b,Key value,World* p,bool plant,bool owned,Id parent=None,bool rebuilt=false,int size=1){
    if(!value.ok() || !workshop::available(value))return nullptr;
    auto& l=s.life;
    if(auto* known=scanLookup(s,value)){
        if(parent!=None && known->parent!=parent)return nullptr;
        return known;
    }
    if(parent!=None && !l.catalog.get(parent))return nullptr;
    auto* profile=profileOf(value);
    if(!plant && (!profile || profile->mIsPlant))return nullptr;
    auto* x=l.catalog.add(s.next());if(!x)return nullptr;
    x->world=ptrId(p);x->asset=value;x->owned=owned;x->born=b.turn;
    x->parent=parent;x->author=owned?b.family.head():None;x->restored=rebuilt;x->size=limit(size,0,2);
    x->roles=1;x->diet=Feeding::Plant;x->marine=plant?1:0;
    if(profile){
        name(x->label,profile->mCreatureName.c_str());
        if(plant){
            if(profile->mModelType==kPlantSmall)x->size=0;
            if(profile->mModelType==kPlantLarge)x->size=2;
        }else{
            int hunt=profile->mMouthCarnivorous>0,graze=profile->mMouthHerbivorous>0;
            x->roles=(hunt?4:0)|(graze || !hunt?2:0);
            x->diet=hunt && (!graze || profile->mAttackSum>profile->mSocialSum)?Feeding::Hunter:Feeding::Grazer;
            x->marine=profile->mNumFeet<1 || profile->mTribeFishingLevel>0 || profile->mCreatureAbilityFlapping>0;
        }
    }
    x->niche=habitatFor(p);
    if(x->niche==Niche::Reef && !x->marine)x->niche=Niche::Plains;
    l.choice=x->id;b.record(rebuilt?Cause::Restoration:Cause::Discovery,x->id,x->world,int(x->diet),Scope::Private,parent);
    s.xp(0,2);return x;
}
inline Herd* createHerd(State& s,Book& b,World& w,Kind& k,int number,bool planted,V at={}){
    auto& l=s.life;auto* h=l.population(w.id,k.id);
    if(h && !h->extinct)return h;
    if(!h)h=l.herds.add(s.next());
    if(!h)return nullptr;
    Id row=h->id;*h=Herd{};h->id=row;
    h->kind=k.id;h->world=w.id;h->created=h->changed=b.turn;h->count=limit(number,1,2000);h->fitness=50;
    h->planted=planted;h->focus=at;return h;
}
inline int scanWorld(State& s,Book& b,World& w){
    auto* p=native(s,&w);if(!p || !presentWorld(s,w))return 0;
    int seen=0;Id first=None;
    // The full resource key is identity. First detection fixes provenance,
    // a later visit only adds a local population.
    for(int group=0;group<2;++group){
        auto& records=group?p->mAnimalSpecies:p->mPlantSpecies;
        for(auto& resource:records){
            Key key=crgame::key(resource);
            bool already=false;
            for(auto& herd:s.life.herds)if(herd.world==w.id){
                auto* x=s.life.catalog.get(herd.kind);if(x && x->asset==key){already=true;break;}
            }
            if(already)continue;
            auto* k=registerKind(s,b,key,&w,!group,false);
            if(!k)continue;
            if(createHerd(s,b,w,*k,group?12:32,false)){
                if(first==None)first=k->id;++seen;
            }
        }
    }
    if(seen){s.life.choice=first;s.life.scanned=w.id;}
    return seen;
}
inline bool branch(State& s,Book& b,Kind& before,Niche niche,Feeding diet,bool natural){
    if(s.life.catalog.full() || !before.can(diet) || before.lost ||
       (niche==Niche::Reef && !before.marine) || niche==Niche::Ash)return false;
    for(auto& other:s.life.catalog)if(other.parent==before.id && other.diet==diet && other.niche==niche && !other.lost){
        s.life.lastVariant=other.id;if(!natural)s.life.choice=other.id;
        return true;
    }
    auto* k=s.life.catalog.add(s.next());if(!k)return false;
    auto copy=*k;*k=before;k->id=copy.id;k->parent=before.id;k->born=b.turn;k->niche=niche;k->diet=diet;
    if(!natural){k->owned=1;k->author=b.family.head();s.life.choice=k->id;}
    s.life.lastVariant=k->id;b.record(Cause::Adaptation,k->id,before.id,int(niche),Scope::Private,k->id);return true;
}
struct Cultivator {
    int size=1;
    Id requested=None,prior=None,world=None,source=None,model=None;
    Type creating=Type::Count;
    bool restoring=false;
    void clear(){creating=Type::Count;world=source=prior=requested=model=None;restoring=false;}
    bool begin(State& s,Book& b,Nav& n,workshop::Session& edit,Type type,bool copy,bool recover){
        Id place=bench(s);auto& l=s.life;
        if(place==None){n.say(L"Нужна лаборатория или родной мир",L"Use a lab or your homeworld");return false;}
        if(l.catalog.full() || b.archive.used>=Designs){n.fit();return false;}
        auto* selected=l.selected();
        if(copy && (!selected || (selected->diet==Feeding::Plant)!=(type==Type::Plant))){n.missing();return false;}
        Key templateKey=copy?selected->asset:Key{};
        auto& r=s.journey.relics;
        if(recover){
            if(!r.learned || r.found()<3 || !r.vanished.ok() || r.copied || !workshop::available(r.vanished)){
                n.say(L"Сначала изучи три находки",L"Study the three clues first");return false;
            }
            templateKey=r.vanished;
        }
        Id asset=type==Type::Plant?(size==0?kPlantSmall:size==1?kPlantMedium:kPlantLarge):kCreature;
        if(!edit.call.ask(type,templateKey,None,asset)){n.say(L"Редактор GA сейчас недоступен",L"The GA editor is unavailable");return false;}
        clear();creating=type;requested=place;world=s.planet;source=copy?selected->id:None;restoring=recover;
        prior=b.archive.chosen[int(type)];model=b.game;return true;
    }
    void finish(State& s,Book& b,Nav& n,workshop::Session& edit){
        if(creating==Type::Count || edit.call.pending || edit.on)return;
        auto& l=s.life;auto& r=s.journey.relics;auto* d=b.archive.find(b.archive.chosen[int(creating)]);
        if(model!=b.game || !d || !d->owned || d->type!=creating || prior==d->id){clear();return;}
        if(restoring && r.learned && r.vanished.ok() && d->asset!=r.vanished && !r.copied){
            if(l.fossil==None && l.catalog.size+2<=512){
                if(auto* ancestor=l.catalog.add(s.next())){
                    ancestor->asset=r.vanished;ancestor->world=r.places[0];ancestor->roles=6;
                    ancestor->diet=Feeding::Grazer;ancestor->lost=1;l.fossil=ancestor->id;
                }
            }
            source=l.fossil;
        }
        if(restoring && source==None){clear();n.missing();return;}
        auto* k=registerKind(s,b,d->asset,s.worlds.get(world),creating==Type::Plant,true,source,restoring,size);
        if(k){l.choice=k->id;if(restoring && k->restored)r.copied=1;n.say(L"В архиве новая линия",L"New lineage archived");}
        else n.say(L"Не удалось прочитать новую модель",L"Could not read the new model");
        clear();
    }
};
}
