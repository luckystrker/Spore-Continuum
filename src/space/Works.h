#pragma once
#include "Crises.h"
namespace galaxy {
inline bool permits(State& s,Gate& g){
    auto* w=s.worlds.get(g.anchor);auto* star=s.stars.get(g.system);auto* country=s.state();
    return country && star && w && w->star==g.system && w->known && w->owner!=None &&
        w->owner==star->empire && w->owner==g.owner && w->usable() && !w->store.blockade &&
        !threatened(s,g.system) && (g.owner==country->id || s.ally(country->id,g.owner) ||
        (country->passage && s.faction(g.owner) && s.faction(g.owner)->passage && s.allows(country->id,g.owner)));
}
inline bool gateLive(State& s,Gate& g){return g.step==3 && g.running && permits(s,g);}
inline bool pairedGates(State& s,Gate& first,Gate& second){
    return first.id!=second.id && first.system!=second.system && first.peer==second.id && second.peer==first.id &&
        first.creator==s.passport && second.creator==s.passport && s.passport!=None && gateLive(s,first) && gateLive(s,second);
}
inline bool connectGate(State& s,Gate* first,Gate* second){
    if(!first || !second || first==second || !gateLive(s,*first) || !gateLive(s,*second) ||
       first->creator!=s.passport || second->creator!=s.passport || !s.rules(first->owner) || !s.rules(second->owner) ||
       first->system==second->system || s.age.destination!=None)return false;
    for(auto* g:{first,second})if(auto* other=s.age.gates.get(g->peer))other->peer=None;
    first->peer=second->id;second->peer=first->id;return true;
}
inline int funding(int step){const int costs[]={5500,7000,9500};return in(step,0,2)?costs[step]:0;}
inline bool constructGate(State& s,Book& b,World& w){
    auto* nation=s.sovereign();auto& age=s.age;
    auto* raw=s.host(&w);
    if(!nation || !raw || w.owner!=nation->id || !w.known || !w.usable() || raw->empire!=nation->id ||
       s.passport!=b.game || threatened(s,w.star) || w.store.blockade || raw->core || raw->sol || !w.colony.settlements ||
       (w.protectedBy!=None && w.protectedBy!=s.passport))return false;
    auto* g=age.gate(w.star);int step=g?g->step:0;
    if(g && (g->creator!=b.game || g->owner!=nation->id || g->anchor!=w.id || g->due>b.turn || step==3))return false;
    if(!g && age.gates.full())return false;
    Key design=g?g->design:dockDesign(s,b);
    int fee=funding(step);if(nation->treasury<fee || !design.ok() || !workshop::available(design) || s.nextId>=0xeffffffcu)return false;
    Id receipt=s.next();
    if(!s.post(b,nation->id,None,fee,Bill::Construction,receipt))return false;
    if(!g){
        g=age.gates.add(s.next());if(!g)return false;
        g->system=w.star;g->anchor=w.id;g->creator=b.game;g->owner=nation->id;g->since=b.turn;g->design=design;
        g->pos={-108.f,26.f+float(b.roll(20)),20.f};
    }
    ++g->step;g->due=b.turn+3;g->spent+=fee;
    if(g->step==3){g->running=1;cap(age.construction,1,100000000);}
    age.node=g->id;
    b.record(Cause::Structure,nation->id,g->id,g->step,Scope::Known,receipt);return true;
}
inline void suspendGate(State& s,Gate& g){
    g.running=0;
    auto& a=s.age;
    if(a.destination==g.id || a.from==g.id){a.destination=a.from=a.arriving=None;a.focusAt=0;}
}
inline bool queueJump(State& s,Gate& g,Book& b){
    auto& a=s.age;auto* target=a.gates.get(g.peer);
    if(a.destination!=None || !target || !pairedGates(s,g,*target) || g.system!=s.system || !s.navy.flying() ||
       s.context!=int(Context::Galaxy) || b.game!=s.passport || lockedShip(s))return false;
    auto* origin=s.stars.get(g.system);auto* goal=s.stars.get(target->system);
    if(!goal || !origin || !native(goal) || !native(origin) || !avatar())return false;
    auto start=position(avatar());
    if(!start.good() || dist(start,origin->pos)>4.f)return false;
    a.from=g.id;a.destination=g.peer;a.focusAt=b.second+1;a.arriving=None;return true;
}
struct GateNetwork {
    Id last=None;
    void detach(State& s){
        if(auto* g=s.age.gates.get(last)){dismiss<Ornament>(g->body,g->custodian);g->custodian=None;}
        last=None;
    }
    void render(State& s){
        auto* g=s.age.gate(s.system);
        if(!g || s.context!=1 || !avatar() || !g->step || !s.known(s.system)){detach(s);return;}
        if(last!=g->id){detach(s);last=g->id;}
        if(!member<Ornament>(g->body,g->custodian)){
            g->custodian=avatar()->mID;
            g->body=marker(g->pos,{0,1,0},g->design,float(g->step)*.7f,avatar(),!g->running);
        }
    }
    void update(State& s,Book& b,Nav& n){
        auto& a=s.age;render(s);
        for(auto& gate:a.gates)if(gate.running && !permits(s,gate))suspendGate(s,gate);
        if(a.destination==None)return;
        auto* first=a.gates.get(a.from);auto* dest=a.gates.get(a.destination);
        bool paired=first && dest && pairedGates(s,*first,*dest);
        if(paired && a.arriving==dest->system && s.system==dest->system){
            a.from=a.destination=a.arriving=None;cap(a.jumps,1,100000000);
            s.xp(3,3);b.record(Cause::Return,s.player,dest->anchor,1,Scope::Private,s.next());n.ok();return;
        }
        if(!paired || b.second>a.focusAt+12 || (a.arriving==None &&
           (s.context!=2 || s.system!=first->system || lockedShip(s)))){
            a.from=a.destination=a.arriving=None;n.say(L"Переход отменён",L"Transit cancelled");return;
        }
        if(a.arriving!=None || a.focusAt>b.second)return;
        auto* target=native(s.stars.get(dest->system));
        if(!target){a.from=a.destination=None;n.missing();return;}
        // This call is only defined in galaxy view. Never force a context
        // change, move the captain directly or take over the native camera.
        a.arriving=dest->system;
        Simulator::SpaceTeleportTo(target);
    }
    void pin(State& s,sheets::Native& root,sheets::Markers& pins,Nav& n){
        auto* g=s.age.gate(s.system);if(!g || !s.known(s.system))return;
        if(s.context==1)pins.label(root,g->pos,n.t(L"Врата",L"Gate"),gateLive(s,*g)?positive:muted);
        if(s.context==2)if(auto* other=s.age.gates.get(g->peer))if(pairedGates(s,*g,*other))
            if(auto* end=s.stars.get(other->system))pins.label(root,end->pos,n.t(L"Выход",L"Gate exit"),positive);
    }
};
inline bool sameOrbits(const Habitat& h,const Id* keys,int n){
    if(!keys || !in(h.before,1,31) || n!=h.before+1 || keys[h.before]!=h.key)return false;
    for(int i=0;i<h.before;++i)if(keys[i]!=h.originals[i] || keys[i]==h.key)return false;
    return true;
}
inline bool indexed(NativeStar& g,const Habitat& h){
    auto& p=g.GetPlanetRecords();Id keys[32]{};
    if(p.size()>32 || int(g.mPlanetCount)!=int(p.size()))return false;
    for(int i=0;i<int(p.size());++i){
        if(!p[i] || p[i]->GetStarRecord()!=&g)return false;
        keys[i]=p[i]->mKey.internalValue;
    }
    return sameOrbits(h,keys,int(p.size())) && g.GetPlanetRecord(h.before)==p[h.before].get();
}
inline bool habitatProject(State& s,Book& b,World& anchor){
    // A genuinely new orbit, only in a lab copy while GA is rendering a
    // different system. Do not select or repurpose any existing body.
    if(!profile::session.practice || !s.rules(anchor.owner) || !anchor.known || !anchor.usable() ||
       anchor.star==s.system || s.context!=int(Context::Galaxy) || s.age.built(anchor.star) ||
       s.age.artificial.full() || s.worlds.full() || s.nextId>=0xeffffff0u || !mutableWorld(s,anchor) ||
       s.sovereign()->treasury<42000 || threatened(s,anchor.star))return false;
    auto* system=s.host(&anchor);auto* g=native(system);
    if(!g || !system || locked(s,*system) || g->mEmpireID!=s.sovereign()->native)return false;
    auto& list=g->GetPlanetRecords();
    int n=int(list.size());
    if(n!=int(g->mPlanetCount) || !in(n,1,30))return false;
    Habitat draft{};draft.system=system->id;draft.before=n;draft.since=b.turn;
    float outer=0;
    for(int i=0;i<n;++i){
        auto* p=list[i].get();if(!p || p->GetStarRecord()!=g || p->mbHomeWorld ||
            (p->mKey.internalValue>>24)!=unsigned(i) || StarManager.mAdventureIDs.find(p->mKey)!=StarManager.mAdventureIDs.end())return false;
        draft.originals[i]=p->mKey.internalValue;
        if(!p->IsMoon() && !p->mOrbit.mbNullOrbit){
            float aphelion=p->mOrbit.mCache.mSemiMajorAxis*(1.f+p->mOrbit.mEccentricity);
            if(!range(aphelion,.01f,10000.f))return false;
            outer=high(outer,aphelion);
        }
    }
    if(!range(outer,.01f,10000.f))return false;
    Simulator::PlanetID newKey(g->GetID(),unsigned(n));
    draft.key=newKey.internalValue;
    if(s.mapped(draft.key))return false;
    cPlanetRecordPtr p;
    NativePlanet::Create(newKey,p);
    if(!p || p->mKey!=newKey || !p->mCivData.empty() || !p->mTribeData.empty() || p->mbHomeWorld)return false;
    p->mFlags=0;p->mType=Simulator::PlanetType::T0;p->mTechLevel=Level::None;
    p->mName.assign(crgame::english()?u"Continuum Atoll":u"Атолл Континуума");
    p->mRotationPeriod=66.f;p->mbRotationIsNull=false;
    p->mSpiceGen=ResourceKey(spiceKey(anchor.spice),0x00b1b104,0);
    if(auto* existing=native(s,&anchor))p->mSpiceGen=existing->mSpiceGen;
    StarManager.GenerateEllipticalOrbit(g,p->mOrbit,outer*1.25f,outer*1.49f);
    if(p->mOrbit.mbNullOrbit || !range(p->mOrbit.mPeriod,.001f,10000000.f))return false;
    p->mOrbit.Precalculate();
    if(crgame::v(p->mOrbit.mPerihelion).len()<=outer)return false;
    NativePlanet::AssignTerrainT0(p.get());
    if(!crgame::key(p->GetGeneratedTerrainKey()).ok() || !range(p->mTemperatureScore,0.f,1.f) ||
        !range(p->mAtmosphereScore,0.f,1.f) || list.size()!=unsigned(n))return false;
    list.push_back(p);g->mPlanetCount=char(n+1);
    auto rollback=[&](){if(list.size()==unsigned(n+1) && list.back()==p)list.pop_back();g->mPlanetCount=char(n);return false;};
    if(!indexed(*g,draft))return rollback();
    auto* w=map(s,*system,p.get(),true,false);if(!w)return rollback();
    draft.id=s.next();draft.world=w->id;
    auto* h=s.age.artificial.add(draft.id);
    if(!h || !s.post(b,anchor.owner,None,42000,Bill::Construction,draft.id)){
        if(h)s.age.artificial.undo(h);
        s.worlds.undo(w);return rollback();
    }
    w->artificial=1;*h=draft;h->verified=1;
    s.publish(b,Cause::Structure,anchor.owner,w->id,1,h->id);return true;
}
inline void recheckWorld(State& s,Habitat& h){
    if(h.blocked)return;
    auto* g=native(s.stars.get(h.system));auto* w=s.worlds.get(h.world);
    if(!g || !w || w->key!=h.key || !indexed(*g,h)){
        if(w){w->barred=1;w->accessible=0;}
        h.blocked=1;h.verified=0;profile::mark("planet-index-error");return;
    }
    h.verified=1;if(s.planet==h.world && s.context==0)cap(h.visits,1,100000000);
}
}
