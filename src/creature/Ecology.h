#pragma once
#include "World.h"

namespace creature {
// R03/R04. Groups have locations. Species have ancestry. A group can leave a
// patch without making another copy of its species or its food supply.
inline Id newLine(State& s,Key key,Id parent=None,int trait=0){
    if(!key.ok() || s.linesUsed>=Species)return None;
    const auto* previous=s.species(parent);
    if(parent!=None && !previous)return None;
    Id id;
    do{id=mix(key.instance,mix(s.game,++s.serial));}while(s.species(id));
    s.lines[s.linesUsed++]={id,parent,key,0,trait,previous?previous->depth+1:0,0};
    return id;
}
inline Id resolveSpecies(State& s,Key key){
    if(!key.ok())return None;
    for(int i=0;i<s.linesUsed;++i){
        auto& l=s.lines[i];
        if(l.form==key && l.parent==None && !l.extinct)return l.id;
    }
    return newLine(s,key);
}
inline int siteAt(State& s,V p,bool marine,int extra=0){
    if(!p.pos())return -1;
    float best=1.e7f;int nearest=-1;
    for(int i=0;i<s.patchesUsed;++i){
        if(bool(s.patches[i].sea)!=marine)continue;
        float d=dist(s.patches[i].at,p);
        if(d<best){best=d;nearest=i;}
    }
    if(best<28 || s.patchesUsed==Sites)return nearest;
    int slot=s.patchesUsed++;
    auto& spot=s.patches[slot];spot.at=p;spot.sea=marine?1:0;
    spot.capacity=limit((marine?86:64)+extra,48,120);
    spot.vegetation=spot.capacity*3/4;spot.prey=marine?50:16;
    return slot;
}
inline bool hasLivingGroup(const State& s,Id line){
    for(int i=0;i<s.groupsUsed;++i)if(s.groups[i].line==line && !s.groups[i].extinct)return true;
    return false;
}
inline void recordLoss(State& s,Group& g){
    if(g.extinct || g.owned)return;
    g.extinct=1;g.population=0;g.moving=-1;g.dest={};
    s.log(Event::LocalLoss,g.id,g.line);
    auto* l=s.species(g.line);
    if(l && !l->extinct && !hasLivingGroup(s,g.line) && s.origin!=g.line){
        l->extinct=1;s.log(Event::LostSpecies,g.line);
    }
}
inline Group* observeGroup(State& s,const Herd& herd,Host& host){
    if(herd.id==None || !herd.position.pos() || !herd.species.ok())return nullptr;
    auto* g=s.groupById(herd.id);
    if(!g){
        if(herd.extinct || !herd.active || s.groupsUsed>=Groups)return nullptr;
        Id line=herd.owned?s.origin:resolveSpecies(s,herd.species);
        if(line==None)return nullptr;
        auto at=host.surface(herd.position);
        int spot=siteAt(s,herd.position,at.wet(),herd.feedCount*11);
        if(spot<0)return nullptr;
        g=&s.groups[s.groupsUsed++];
        g->id=herd.id;g->line=line;g->site=spot;g->center=herd.position;
        g->generation=high(0,herd.generation);g->owned=int(herd.owned);
        g->initiative=12+int(mix(herd.id,s.game)%18);
        for(int i=0;i<herd.feedCount && i<4;++i){
            auto p=herd.feeding[i];
            auto ground=host.surface(p);
            if(p.pos() && ground.valid())siteAt(s,p,ground.wet(),16);
        }
    }
    // A native form change is a new branch. A dormant or missing group
    // must not be used as evidence of population loss.
    if(!herd.active || herd.extinct || g->extinct)return g;
    if(herd.owned)g->line=s.origin;
    if(auto* l=s.species(g->line)){
        if(!g->owned && l->form!=herd.species){
            Id child=newLine(s,herd.species,l->id,l->trait);
            if(child!=None){s.log(Event::Branch,child,l->id,1);g->line=child;}
        }
    }
    g->population=limit(herd.count,0,256);
    return g;
}
inline void discover(World& w,const Frame& f,Host& host){
    auto& s=w.s;
    for(int i=0;i<f.herdCount;++i)observeGroup(s,f.herds[i],host);
    // Losses are processed only after every live group in the snapshot was seen.
    for(int i=0;i<f.herdCount;++i)if(f.herds[i].extinct){
        if(auto* g=s.groupById(f.herds[i].id))recordLoss(s,*g);
    }
    if(w.ui.selectedHerd==None){
        float near=1.e7f;
        for(int j=0;j<s.groupsUsed;++j){
            auto& g=s.groups[j];
            if(g.owned || g.extinct)continue;
            float d=dist(f.hero.pos,g.center);
            if(d<near){w.ui.selectedHerd=g.id;near=d;}
        }
    }
}
inline void cycleHerd(World& w,int step){
    auto& s=w.s;int index=step<0?0:-1;
    for(int j=0;j<s.groupsUsed;++j)if(s.groups[j].id==w.ui.selectedHerd)index=j;
    for(int j=0;j<s.groupsUsed;++j){
        index=(index+s.groupsUsed+step)%s.groupsUsed;
        if(!s.groups[index].owned){w.ui.selectedHerd=s.groups[index].id;return;}
    }
    w.ui.say(Hint::NoTarget);
}
inline int siteValue(const Patch& p,bool predator){return predator?p.prey:p.vegetation;}
// A ferry or flight is never assumed for an ordinary migration. Examine the
// segment as well as its endpoints so groups cannot cross a bay by accident.
inline bool route(V a,V b,bool sea,Host& host){
    if(!a.pos() || !b.pos())return false;
    float length=dist(a,b);
    int parts=limit(int(length/7.f)+1,1,25);
    for(int i=1;i<=parts;++i){
        V p=a+(b-a)*(float(i)/parts);
        auto at=host.surface(p);
        if(!at.valid() || at.wet()!=sea)return false;
    }
    return true;
}
inline int destination(State& s,const Group& group,bool predator,Host& host){
    auto& from=s.patches[group.site];
    int best=-1,score=siteValue(from,predator)+7;
    for(int i=0;i<s.patchesUsed;++i){
        auto& p=s.patches[i];
        if(i==group.site || p.sea!=from.sea)continue;
        float distance=dist(p.at,group.center);
        if(distance>165)continue;
        auto* type=s.species(group.line);
        int candidate=siteValue(p,predator)-int(distance*(type && type->trait==3?.05f:.13f));
        for(int j=0;j<s.groupsUsed;++j){
            auto& other=s.groups[j];
            if(!other.extinct && (other.site==i || other.moving==i))candidate-=other.population/2;
        }
        if(candidate>score && route(group.center,p.at,p.sea!=0,host)){score=candidate;best=i;}
    }
    return best;
}
inline void adapt(State& s,Group& g,const Herd& herd){
    // Native species keys stay untouched. Ecotypes change their diet efficiency,
    // travelling cost or hunting success without inventing a missing GA model.
    if(herd.generation<=g.generation && g.crisis<6)return;
    int generation=high(g.generation,herd.generation);
    auto* l=s.species(g.line);
    if(l && !g.owned && g.crisis>=3 && g.evolvedAt!=generation && l->depth<8){
        int trait=herd.carnivore?2:(g.moving>=0?3:1);
        if(l->trait!=trait){
            Id id=newLine(s,l->form,g.line,trait);
            if(id!=None){
                s.log(Event::Branch,id,g.line,trait);g.line=id;
                s.log(Event::Adapt,g.id,id,trait);
                g.evolvedAt=generation;g.crisis=0;
            }
        }
    }
    g.generation=generation;
}
// R14. Relations are directional. Trust does not erase fear, nor does a
// territory warning count as an attack.
inline Relation* relation(State& s,Id observer,Id subject,bool create=true){
    if(observer==None || subject==None || subject==observer)return nullptr;
    for(int i=0;i<s.linksUsed;++i){
        auto& link=s.links[i];
        if(link.observer==observer && link.subject==subject)return &link;
    }
    if(!create || s.linksUsed>=Relationships)return nullptr;
    auto& next=s.links[s.linksUsed++];next.observer=observer;next.subject=subject;
    return &next;
}
inline Id animalLine(State& s,const Actor& a){
    if(a.owned || a.id==s.hero)return s.origin;
    if(auto* g=s.groupById(a.herd))return g->line;
    return resolveSpecies(s,a.species);
}
inline void affect(State& s,Id observer,Id subject,int trust,int fear,bool gift=false){
    if(auto* r=relation(s,observer,subject)){
        int prior=r->trust;
        r->trust=limit(prior+trust,-100,100);
        r->fear=limit(r->fear+fear,0,100);
        if(gift)r->help=low(9999,r->help+1);
        if(prior<35 && r->trust>=35)s.log(Event::Alliance,observer,subject,r->trust);
        for(int i=0;i<s.villagesUsed;++i)if(s.villages[i].line==observer && subject==s.origin){
            s.villages[i].trust=r->trust;s.villages[i].fear=r->fear;
        }
    }
}
inline const Actor* representative(const Frame& f,Id group){
    for(int i=0;i<f.count;++i){
        auto& a=f.local[i];
        if(a.herd==group && a.age>0 && a.live() && !a.owned && !f.inPack(a.id))return &a;
    }
    return nullptr;
}
inline void borders(World& w,const Frame& f,Host& host,int dt){
    auto& s=w.s;
    for(int i=0;i<s.linksUsed;++i)s.links[i].cooldown=remaining(s.links[i].cooldown,dt);
    for(int i=0;i<f.herdCount;++i){
        auto& h=f.herds[i];auto* g=s.groupById(h.id);
        if(!g || g->owned || g->extinct || !h.active || h.friendOfPlayer || g->line==s.origin)continue;
        auto* a=representative(f,g->id);if(!a || dist(a->pos,f.hero.pos)>65)continue;
        auto* r=relation(s,g->line,s.origin);if(!r || r->cooldown)continue;
        if(a->attacker==f.hero.id && a->health>0){
            affect(s,g->line,s.origin,-8,12);r->cooldown=30000;continue;
        }
        const float gap=dist(f.hero.pos,h.position);
        if(gap>limit(h.territory,.0f,55.f) || (r->trust>=35 && gap>8))continue;
        if(gap<8 && r->trust<35){
            r->intrusions=low(9999,r->intrusions+1);
            affect(s,g->line,s.origin,-2,2);
            if(w.ui.timer<1000)w.ui.say(Hint::Careful);
        }
        V away=tangent(a->pos.unit(),a->pos-f.hero.pos);
        bool retreat=r->fear>=40 && r->fear>r->trust;
        bool guard=gap<9 && r->trust<16 && ((h.giant && h.carnivore) || (!h.giant && (h.carnivore || r->intrusions>1)));
        if(retreat || guard){
            V dest=retreat?a->pos+away*12.f:approach(f.hero.pos,h.position,3.8f);
            Surface ground=host.surface(dest);
            if(ground.valid() && ground.wet()==host.surface(a->pos).wet())host.walk(a->id,dest.unit()*ground.floor);
        }
        r->cooldown=7000;
    }
}
// R17. Knowledge comes from successful activity in that population. Founding
// retains its actual species key, territory and diplomacy for the next stage.
inline void founding(World& w,Group& g,const Herd& live,bool sharedMeal,bool arrived){
    auto& s=w.s;if(g.extinct || g.owned || live.giant || g.population<2 || !sharedMeal)return;
    int points=1+(live.toolUser?2:0)+(live.friendOfPlayer?1:0)+(arrived?4:0);
    if(live.toolUser)g.evidence|=1;
    if(arrived)g.evidence|=2;
    if(g.population>=3)g.evidence|=4;
    if(live.friendOfPlayer)g.evidence|=8;
    if(g.forage>=3)g.evidence|=16;
    g.knowledge=low(100,g.knowledge+points);
    if(g.knowledge<g.initiative || bitCount(unsigned(g.evidence))<2 || s.villagesUsed>=Neighbours)return;
    for(int i=0;i<s.villagesUsed;++i)if(s.villages[i].line==g.line || s.villages[i].group==g.id)return;
    auto& village=s.villages[s.villagesUsed++];
    village.id=mix(g.line,g.id);village.group=g.id;village.line=g.line;
    village.form=live.species;village.at=g.center;village.sea=s.patches[g.site].sea;
    auto* rel=relation(s,g.line,s.origin,false);
    village.trust=rel?rel->trust:(live.friendOfPlayer?40:0);village.fear=rel?rel->fear:0;
    s.log(Event::Settlement,g.id,village.id);
    if(!w.ui.timer)w.ui.say(Hint::NewTribe);
}
inline void ecology(World& w,const Frame& f,Host& host,int dt){
    State& s=w.s;
    s.ecology+=dt;
    if(s.ecology<12000)return;
    s.ecology-=12000;++s.season;if(s.season>1000000)s.season=0;
    for(int i=0;i<s.patchesUsed;++i){
        auto& p=s.patches[i];
        p.vegetation=low(p.capacity,p.vegetation+(p.sea?6:((s.season/10)%3==1?2:5)));
        p.prey=limit(p.prey+(p.vegetation>25?2:-2),0,p.capacity);
    }
    if(!s.groupsUsed)return;
    for(int i=0;i<s.groupsUsed;++i){
        // Rotate the first claimant to avoid a permanent advantage for a low ID.
        auto& g=s.groups[(s.season+i)%s.groupsUsed];
        const auto* live=f.herd(g.id);
        if(!live || !live->active || g.extinct || g.population<=0 || g.site<0)continue;
        auto* line=s.species(g.line);
        if(!line)continue;
        line->years=low(10000000,line->years+1);
        bool arrived=false;
        if(g.moving>=0){
            bool reached=dist(live->position,g.dest)<10;
            int walkers=0,there=0;
            for(int j=0;j<f.count;++j){
                auto& a=f.local[j];
                if(a.herd!=g.id || !a.live() || a.owned || f.inPack(a.id))continue;
                ++walkers;
                if(dist(a.pos,g.dest)<12)++there;
                else if(a.age && g.travelTime<84000 && !a.flying)host.walk(a.id,g.dest);
            }
            if(reached || (walkers>0 && 2*there>=walkers)){
                g.site=g.moving;g.center=g.dest;arrived=true;
                g.moving=-1;g.dest={};g.travelTime=0;
                s.patches[g.site].visits=low(1000000,s.patches[g.site].visits+1);
                s.log(Event::Move,g.id,g.line,g.site);
            }else if((g.travelTime+=12000)>84000){g.moving=-1;g.dest={};g.travelTime=0;}
        }
        auto& patch=s.patches[g.site];
        int& stock=live->carnivore?patch.prey:patch.vegetation;
        int demand=limit(g.population*2-(line->trait==(live->carnivore?2:1)?3:0),2,18);
        bool ate=stock>=demand;
        stock=high(0,stock-demand);
        if(ate){
            g.forage=low(1000000,g.forage+1);
            if(!live->carnivore)patch.prey=low(patch.capacity,patch.prey+g.population/2);
        }
        if(stock<demand || live->hungry)g.crisis=low(500,g.crisis+1);
        else g.crisis=high(0,g.crisis-1);
        adapt(s,g,*live);
        founding(w,g,*live,ate,arrived);
        if(g.owned || g.moving>=0 || g.crisis<2 || live->giant)continue;
        g.moving=destination(s,g,live->carnivore,host);
        if(g.moving>=0){
            g.dest=s.patches[g.moving].at;g.travelTime=0;
            if(auto* a=representative(f,g.id))host.walk(a->id,g.dest);
            if(!w.ui.timer && w.ui.selectedHerd==g.id)w.ui.say(Hint::Scarce);
        }
    }
}
}
