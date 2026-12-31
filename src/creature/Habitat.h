#pragma once
#include "Actions.h"

namespace creature {
// R05. A reef lives in a column of water, not on the bottom. Fish and kelp
// replenish independently. The same saved site survives leaving the coast.
inline int reefNear(const State& s,V p,float range){
    int nearest=-1;
    for(int i=0;i<s.reefCount;++i){
        float d=dist(s.reefs[i].at,p);
        if(d<=range){range=d;nearest=i;}
    }
    return nearest;
}
inline Key marineForm(const Frame& f){
    int choice=-1;float best=1.e7f;
    for(int i=0;i<f.count;++i){
        auto& a=f.local[i];
        if(!a.live() || a.giant || a.owned || a.species==f.hero.species || f.inPack(a.id) || !a.species.ok())continue;
        float score=dist(f.hero.pos,a.pos)+a.mass*.2f+(a.predator?40.f:0.f);
        if(score<best){choice=i;best=score;}
    }
    if(choice>=0)return f.local[choice].species;
    for(int i=0;i<f.herdCount;++i){
        auto& h=f.herds[i];if(!h.giant && !h.owned && !h.extinct && h.species.ok() && h.species!=f.hero.species)return h.species;
    }
    return {};
}
inline void survey(World& w,const Frame& f,Host& host){
    auto& s=w.s;auto& u=w.ui;
    V pos=f.hero.pos;auto surf=host.surface(pos);
    if(!surf.valid()){u.say(Hint::WrongPlace);return;}
    if(!s.aquatic()){
        if(auto* a=target(w,f,false,95)){
            u.marked=a->id;u.selectedHerd=a->herd;u.say(Hint::Scan,int(dist(a->pos,pos)));
        }else u.say(Hint::NoTarget);
        return;
    }
    if(surf.depth()<1.2f){u.say(Hint::FindCoast);return;}
    int index=reefNear(s,pos,27);
    if(index<0){
        if(s.reefCount>=Fields){u.say(Hint::Full);return;}
        index=s.reefCount++;
        auto& z=s.reefs[index];
        z.at=pos.unit()*limit(pos.len(),surf.floor+.5f,surf.sea-.45f);
        z.discovered=1;s.log(Event::Discovery,s.hero,None,index);
        siteAt(s,z.at,true,22);
    }
    auto& z=s.reefs[index];
    int colonies=0;
    for(int k=0;k<s.reefCount;k++)if(s.reefs[k].herd!=None)++colonies;
    if(z.herd==None && !z.retry && colonies<3 && surf.depth()>2.2f){
        auto form=marineForm(f);
        if(form.ok()){
            V spawn=pos+tangent(pos.unit(),s.heading)*10.f;
            Surface at=host.surface(spawn);
            if(at.valid() && at.depth()>2.2f && host.clear(pos,spawn,.55f,f.hero.id)){
                spawn=spawn.unit()*limit(pos.len(),at.floor+.7f,at.sea-.7f);
                z.herd=host.establish(spawn,form,3,true);
                if(z.herd!=None)s.log(Event::Spawn,z.herd,None,index);
            }
        }
        z.retry=24000;
    }
    u.say(Hint::Habitat,z.kelp+z.shoal);
}
inline void reefStep(World& w,const Frame& f,Host& host,int dt){
    State& s=w.s;
    for(int j=0;j<s.reefCount;++j){
        auto& r=s.reefs[j];r.retry=remaining(r.retry,dt);r.refill+=dt;
        if(r.refill>=26000){
            r.refill-=26000;r.kelp=low(5,r.kelp+1);r.shoal=low(4,r.shoal+1);
        }
        if(r.herd==None)continue;
        // Limit 3D steering to the residents this mod established. Native
        // herds travelling on land retain the normal locomotive strategy.
        for(int i=0;i<f.count;++i){
            auto& a=f.local[i];
            if(a.herd!=r.herd || f.inPack(a.id) || w.ui.held==a.id)continue;
            if(!a.live() || !s.aquatic() || dist(a.pos,f.hero.pos)>95){host.release(a.id);continue;}
            V up=r.at.unit();
            float time=float(s.age%96000)*.00017f+float(a.id%20);
            V fish=r.at+turn(tangent(up,{0,1,0}),up,time)*float(3+a.id%6)+up*(1.3f*sinf(time));
            auto at=host.surface(fish);
            if(!at.valid() || at.depth()<1.4f)fish=r.at;
            else fish=fish.unit()*limit(fish.len(),at.floor+.48f,at.sea-.4f);
            if(a.predator && dist(a.pos,f.hero.pos)<9)fish=f.hero.pos;
            accompany(host,a,fish,dt,true,false);
        }
    }
}
inline void eatSea(World& w,const Frame& f,Host& host){
    auto& s=w.s;auto& u=w.ui;
    if(!s.aquatic()){u.say(Hint::UseNative);return;}
    if(s.gatherWait){u.say(Hint::Busy);return;}
    int index=reefNear(s,f.hero.pos,13);
    if(index<0){u.say(Hint::NoFood);return;}
    auto& z=s.reefs[index];
    int* take=(f.hero.eatsPlants && z.kelp)?&z.kelp:(f.hero.eatsMeat && z.shoal)?&z.shoal:nullptr;
    if(!take){u.say(Hint::NoFood);return;}
    bool hungry=f.hero.hunger<96;
    Home* store=nullptr;
    for(int i=0;i<s.homeCount;++i)if(s.homes[i].complete() && dist(f.hero.pos,s.homes[i].at)<12 &&
        s.homes[i].pantry<8){store=s.homes+i;break;}
    if(!hungry && !store){u.say(Hint::Full);return;}
    if(hungry && !host.feed(f.hero.id,take==&z.kelp?18.f:24.f)){u.say(Hint::NotAvailable);return;}
    if(!hungry)++store->pantry;
    --*take;s.gatherWait=s.technique?1600:3000;s.meals=low(100000,s.meals+1);
    learned(w,take==&z.kelp?Skill::Collect:Skill::Hunt);
    u.say(Hint::Fed,z.kelp+z.shoal);
}
inline void share(World& w,const Frame& f,Host& host){
    auto& s=w.s;auto& u=w.ui;
    if(s.shareWait){u.say(Hint::Busy);return;}
    auto* a=target(w,f,false,10);
    if(!a || a->giant || dist(f.hero.pos,a->pos)>reach(f.hero,*a)+5){u.say(Hint::MoveCloser);return;}
    if(f.hero.hunger<20){u.say(Hint::NoFood);return;}
    if(!host.share(f.hero.id,a->id,6)){u.say(Hint::NotAvailable);return;}
    s.shareWait=12500;
    learned(w,Skill::Share,true);
    auto line=animalLine(s,*a);
    affect(s,line,s.origin,s.inherited==Trait::Empathy?23:18,-5,true);
    // A consenting, well-fed neighbour can accompany underwater play even
    // when GA has no terrestrial posse slot available. Never replace a native slot.
    if(auto* r=relation(s,line,s.origin,false)){
        if(s.aquatic() && r->trust>=35 && !a->predator && !a->owned && !s.member(a->id)){
            int guests=0;for(auto& b:s.friends)if(b.guest)++guests;
            if(guests<2 && f.packCount<LivePack){
                for(auto& c:s.friends)if(c.id==None){
                    c.id=a->id;c.form=a->species;c.firstSeen=s.age;c.guest=1;c.bravery=1;
                    u.say(Hint::NewGroup);return;
                }
            }
        }
    }
    u.say(Hint::Given);
}
// R08/R16. Picking a physical item preserves its GA object and identity.
// A loose branch can also be taken from a real material source (plant, rock
// or reef). The source is not ripped out of the landscape.
inline Harvest* gathered(State& s,Id id,V at){
    Harvest* free=nullptr;
    for(auto& it:s.picked){
        if(it.id==id || (it.at.pos() && dist(at,it.at)<1.55f))return &it;
        if(!it.cooldown && !free)free=&it;
    }
    return free;
}
inline void pick(World& w,const Frame& f,Host& host){
    auto& s=w.s;auto& u=w.ui;
    if(u.held!=None || s.hand.part!=Part::Empty){u.say(Hint::HandsFull);return;}
    if(s.gatherWait){u.say(Hint::Busy);return;}
    Find found{};float nearest=Reach+f.hero.radius;
    for(int i=0;i<f.itemCount;++i){
        auto& e=f.objects[i];float d=dist(e.pos,f.hero.pos);
        if(!e.pos.pos() || e.part==Part::Empty || e.id==None || d>=nearest || (e.loose && s.built(e.id)))continue;
        auto* used=gathered(s,e.id,e.pos);
        if(!used || used->cooldown)continue;
        found=e;nearest=d;
    }
    int reef=reefNear(s,f.hero.pos,13);
    if(s.aquatic() && reef>=0){
        auto& z=s.reefs[reef];
        if(z.kelp || z.shoal)found={mix(0xa4c5u,reef),z.at,z.kelp?Part::Reed:Part::Shell,false};
    }
    if(found.id==None){u.say(Hint::NeedItem);return;}
    auto* recent=gathered(s,found.id,found.pos);
    if(!recent || recent->cooldown){u.say(Hint::Busy);return;}
    if(found.loose && !host.placeItem(found.id,f.hero.pos+f.hero.pos.unit()*f.hero.radius)){
        u.say(Hint::Occupied);return;
    }
    if(reef>=0 && s.aquatic() && found.id==mix(0xa4c5u,reef)){
        auto& zone=s.reefs[reef];if(zone.kelp)--zone.kelp;else --zone.shoal;
    }
    s.hand={found.loose?found.id:mix(++s.serial,s.game),found.part,{},int(found.loose)};
    *recent={found.id,found.pos,found.loose?120000:(s.aquatic()?5000:12000)};
    s.gatherWait=1300;learned(w,Skill::Collect);u.say(Hint::Picked);
}
inline void drop(World& w,const Frame& f,Host& host){
    auto& hand=w.s.hand;
    if(hand.part==Part::Empty){w.ui.say(Hint::NeedItem);return;}
    V end=f.hero.pos+tangent(f.hero.pos.unit(),f.hero.forward)*1.6f;
    auto site=host.surface(end);
    if(!site.valid()){w.ui.say(Hint::WrongPlace);return;}
    if(hand.loose && !host.placeItem(hand.id,end.unit()*(site.floor+.18f))){
        // The native pickup may have despawned while the player was away.
        for(int i=0;i<f.itemCount;++i)if(f.objects[i].id==hand.id){w.ui.say(Hint::Blocked);return;}
    }
    hand={};w.ui.say(Hint::Drop);
}
inline bool validSite(const Frame& f,Host& host,V place,bool marine){
    auto surface=host.surface(place);
    if(!surface.valid() || (marine?surface.depth()<=1.25f:surface.wet()))return false;
    V normal=place.unit(),side=tangent(normal,f.hero.forward);
    for(int i=0;i<8;i++){
        V sample=place+turn(side,normal,i*.785398f)*2.8f;
        auto edge=host.surface(sample);
        if(!edge.valid() || edge.wet()!=marine)return false;
        if(!marine && fabsf(edge.floor-surface.floor)>1.4f)return false;
        if(marine && (edge.depth()<1.1f || place.len()<edge.floor+.16f))return false;
    }
    return host.clear(place+normal*.7f,place+normal*1.9f,1.25f,f.hero.id);
}
inline void chooseHome(World& w,const Frame& f,Host& host,bool colony){
    auto& s=w.s;auto& u=w.ui;
    if(s.airborne()){u.say(Hint::Grounded);return;}
    if(colony && (!s.homeCount || !s.homes[s.active].complete())){u.say(Hint::BuildFirst);return;}
    V place=f.hero.pos;auto surface=host.surface(place);
    if(!surface.valid()){u.say(Hint::WrongPlace);return;}
    if(!s.aquatic())place=place.unit()*surface.floor;
    if(!colony){
        for(int i=0;i<s.homeCount;i++)if(dist(place,s.homes[i].at)<7){
            s.build=i;u.piece=0;u.say(Hint::HomeSet,i+1);return;
        }
    }
    if(!validSite(f,host,place,s.aquatic())){u.say(Hint::Occupied);return;}
    if(colony){
        if(s.homeCount>=Homes){u.say(Hint::Full);return;}
        if(!s.homes[s.build].complete()){u.say(Hint::BuildFirst);return;}
        auto& root=s.homes[s.active];
        if(!root.pantry && f.hero.hunger<32){u.say(Hint::NoFood);return;}
        for(int i=0;i<s.homeCount;++i)if(dist(place,s.homes[i].at)<30){u.say(Hint::WrongPlace);return;}
        Id founders[2]={None,None};
        int count=0,total=0;
        for(int i=0;i<f.count;++i){
            auto& a=f.local[i];
            if(!a.live() || a.id==f.hero.id || !a.owned || a.age<1)continue;
            bool assigned=false;
            for(int j=1;j<s.homeCount;++j)for(int k=0;k<s.homes[j].founderCount;++k)
                if(s.homes[j].founders[k]==a.id)assigned=true;
            if(assigned)continue;
            ++total;
            if(count<2 && dist(a.pos,place)<80)founders[count++]=a.id;
        }
        if(total<2 || !count){u.say(Hint::NoAdults);return;}
        int send=low(count,total-1);
        int assigned=0;Home candidate{};
        for(int i=0;i<send;++i){
            auto* a=f.unit(founders[i]);
            if(!a || (!s.aquatic() && !host.walk(a->id,place)))continue;
            candidate.founders[assigned++]=founders[i];
        }
        if(!assigned){u.say(Hint::Blocked);return;}
        if(root.pantry)--root.pantry;else host.feed(f.hero.id,-5);
        candidate.founderCount=assigned;s.build=s.homeCount++;
        s.homes[s.build]=candidate;
    }else if(!s.homeCount){s.homeCount=1;s.build=s.active=0;}
    else if(s.homes[s.build].count){
        u.say(Hint::Occupied);return;
    }
    Home& home=s.homes[s.build];
    home.at=place;home.coast=int(s.aquatic());
    home.loft=int(!s.aquatic() && s.landings>0 && surface.floor>surface.sea+6.f);
    u.piece=0;
    if(colony)s.log(Event::Camp,s.hero,None,s.build);
    u.say(colony?Hint::NewColony:Hint::HomeSet,s.build+1);
}
inline void switchHome(World& w,const Frame& f,Host& host){
    auto& s=w.s;auto& u=w.ui;
    if(!s.homeCount){u.say(Hint::NeedHome);return;}
    int pick=-1;
    for(int i=0;i<s.homeCount;++i)if(dist(f.hero.pos,s.homes[i].at)<8)pick=i;
    if(pick<0){u.say(Hint::MoveCloser);return;}
    Home& h=s.homes[pick];
    if(!h.complete()){u.say(Hint::BuildFirst);return;}
    if(!validSite(f,host,h.at,bool(h.coast)) || !host.nest(h.at)){u.say(Hint::Occupied);return;}
    s.active=s.build=pick;u.piece=0;s.anchor=h.at;u.say(Hint::Family,pick+1);
}
inline void useTool(World& w,const Frame& f,Host& host){
    auto& s=w.s;auto& u=w.ui;
    if(s.hand.part==Part::Empty){u.say(Hint::NeedItem);return;}
    if(!s.adult()){u.say(Hint::Childhood);return;}
    if(u.practiceTimer || s.hand.offset.len2()>.01f){u.say(Hint::Already);return;}
    int reef=reefNear(s,f.hero.pos,13);bool ok=false;
    if(s.aquatic() && reef>=0){
        auto& z=s.reefs[reef];
        if(z.shoal<5){++z.shoal;ok=true;}
    }else{
        for(int i=0;i<f.itemCount;++i){
            auto& stone=f.objects[i];
            if(stone.id==s.hand.id || dist(f.hero.pos,stone.pos)>Reach+2)continue;
            if(stone.part==Part::Stone || stone.part==Part::Bone || (s.hand.part==Part::Stone && stone.part==Part::Branch)){
                s.stamina=low(100.f,s.stamina+5.f);ok=true;break;
            }
        }
        if(!ok && s.homeCount && dist(f.hero.pos,s.homes[s.build].at)<=8 && s.homes[s.build].count>=1){
            auto& home=s.homes[s.build];
            if(home.pantry<8 && f.hero.hunger>=20 && host.feed(f.hero.id,-4.f)){++home.pantry;ok=true;}
        }
    }
    if(!ok){u.say(Hint::FindRock);return;}
    s.technique=1;s.hand.offset={0,0,1};s.toolUses=low(99999,s.toolUses+1);
    learned(w,Skill::Tool);u.practiceTimer=2300;u.say(Hint::Learned);
}
inline void place(World& w,const Frame& f,Host& host,bool reposition){
    auto& s=w.s;auto& u=w.ui;
    if(!s.homeCount){u.say(Hint::NeedHome);return;}
    Home& h=s.homes[s.build];
    float range=dist(f.hero.pos,h.at);
    if(range>8 || s.airborne()){u.say(Hint::MoveCloser);return;}
    if(reposition && !h.count){u.say(Hint::NeedItem);return;}
    if(!reposition && s.hand.part==Part::Empty){u.say(Hint::NeedItem);return;}
    if(!reposition && h.count>=Pieces){u.say(Hint::Full);return;}
    int index=reposition?u.piece%h.count:h.count;
    V up=h.at.unit();
    V front=tangent(up,f.hero.forward);
    V offset=(f.hero.pos-h.at).plane(up);
    if(offset.len()<1.6f || offset.len()>4.2f)offset=turn(front,up,float(index)*.84f)*2.6f;
    // Always leave a gap for the birth point. If an item is already there,
    // find the next free spot on the ring rather than stacking it.
    bool free=false;
    for(int i=0;i<12 && !free;i++){
        free=true;
        for(int j=0;j<h.count;++j)if(j!=index && dist(offset,h.parts[j].offset)<1.05f)free=false;
        if(!free)offset=turn(offset,up,.5235988f);
    }
    if(!free){u.say(Hint::Occupied);return;}
    V point=h.at+offset;auto ground=host.surface(point);
    if(!ground.valid() || fabsf(ground.floor-h.at.len())>8.f && !h.coast || (ground.wet()!=bool(h.coast))){u.say(Hint::WrongPlace);return;}
    point=point.unit()*(h.coast?limit(h.at.len(),ground.floor+.12f,high(ground.floor+.12f,ground.sea)):ground.floor+.03f);
    Component c=reposition?h.parts[index]:s.hand;
    if(c.loose && !host.placeItem(c.id,point)){u.say(Hint::Occupied);return;}
    // A secondary nest is managed as a colony with assigned adults. GA
    // has one avatar nest. Only the player's main birth site is relocated.
    if(!reposition && h.count==1 && s.build==s.active && !host.nest(h.at)){
        if(c.loose)host.placeItem(c.id,f.hero.pos);
        u.say(Hint::NotAvailable);return;
    }
    c.offset=point-h.at;h.parts[index]=c;u.piece=index;
    if(reposition){u.say(Hint::Moved);return;}
    ++h.count;s.hand={};
    if(h.count==2){
        learned(w,Skill::Nest);s.log(s.build?Event::Settlement:Event::Camp,s.hero,None,s.build);
        u.say(Hint::HomeSet,s.build+1);
    }else u.say(Hint::Placed,h.count);
}
// R09/R15. Residents are referenced by their actual individual IDs. A birth
// is committed once, after GA returns an ID. Re-entering a save never spawns it.
inline void child(World& w,const Frame& f,Host& host){
    auto& s=w.s;auto& u=w.ui;
    if(!s.adult()){u.say(Hint::Childhood);return;}
    if(s.nurseryWait){u.say(Hint::Busy);return;}
    if(!s.homeCount || !s.homes[s.build].complete()){u.say(Hint::BuildFirst);return;}
    auto& h=s.homes[s.build];
    if(dist(f.hero.pos,h.at)>9){u.say(Hint::MoveCloser);return;}
    if(!h.pantry && f.hero.hunger<35){u.say(Hint::NoFood);return;}
    if(s.children>=Family || f.hero.herd==None){u.say(Hint::Full);return;}
    V spawn=h.at+tangent(h.at.unit(),f.hero.forward)*.97f;
    auto floor=host.surface(spawn);
    if(!floor.valid() || bool(h.coast)!=floor.wet() || !host.clear(h.at,spawn,.36f,f.hero.id)){
        u.say(Hint::Blocked);return;
    }
    if(!h.coast)spawn=spawn.unit()*floor.floor;
    Id born=host.offspring(f.hero.herd,spawn);
    if(born==None || born==f.hero.id){u.say(Hint::NotAvailable);return;}
    for(int i=0;i<s.children;i++)if(s.young[i].id==born){u.say(Hint::Already);return;}
    if(h.pantry)--h.pantry;else host.feed(f.hero.id,-10);
    s.young[s.children++]={born,f.hero.id,f.hero.species,s.next,0,s.build,0};
    s.nurseryWait=60000;s.log(Event::Birth,born,f.hero.id,int(s.next));u.say(Hint::NewChild);
}
inline void homeStep(World& w,const Frame& f,Host& host,int dt){
    auto& s=w.s;auto& u=w.ui;s.nurseryWait=remaining(s.nurseryWait,dt);
    s.gatherWait=remaining(s.gatherWait,dt);s.shareWait=remaining(s.shareWait,dt);
    for(auto& recent:s.picked)recent.cooldown=remaining(recent.cooldown,dt);
    if(s.hand.loose && s.hand.id!=None && f.hero.live()){
        auto& a=f.hero;
        host.placeItem(s.hand.id,a.pos+a.pos.unit()*a.radius*.77f+a.forward*(.76f*a.radius));
    }
    if(!s.adult()){
        s.childMs=low(500000,s.childMs+dt);
        if(f.hero.age>0){s.maturity=1;u.say(Hint::Adult);}
    }
    for(int i=0;i<s.children;++i){
        auto& c=s.young[i];auto* a=f.unit(c.id);
        if(!a || !a->live() || a->species!=c.form)continue;
        if(a->age>0)c.mature=1;
        if(!c.mature){
            c.age=low(400000,c.age+dt);
            if(c.age>=95000 && a->hunger>12 && a->id!=s.hero && host.growUp(a->id)){
                c.mature=1;u.say(Hint::Adult);
            }
        }
        Home& h=s.homes[c.home];
        if(!c.mature && h.coast && s.aquatic() && dist(a->pos,h.at)>3)accompany(host,*a,h.at,dt,true,false);
        if(!c.mature && dist(a->pos,h.at)<12 && h.pantry && a->hunger<40 && host.feed(a->id,16)){--h.pantry;++s.care;}
    }
    u.assisting=remaining(u.assisting,dt);
    for(int i=1;i<s.homeCount;++i){
        auto& h=s.homes[i];int living=0;
        for(int j=0;j<h.founderCount;++j){
            auto* a=f.unit(h.founders[j]);
            if(!a || !a->live() || !a->owned || f.inPack(a->id) || a->id==f.hero.id)continue;
            if(dist(a->pos,h.at)<12){++living;continue;}
            if(h.coast && s.aquatic())accompany(host,*a,h.at,dt,true,false);
            else if(!u.assisting && !h.coast)host.walk(a->id,h.at);
        }
        if(!u.assisting && h.complete() && living>0){
            int near=reefNear(s,h.at,20);
            if(h.coast && near>=0 && s.reefs[near].kelp && h.pantry<8){--s.reefs[near].kelp;++h.pantry;}
        }
    }
    if(!u.assisting)u.assisting=8500;
}
}
