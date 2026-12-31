#pragma once
#include "Navigation.h"
#include "Ecology.h"
namespace creature {
// R16. Only completed outcomes reach this function. Practice is distinct
// from heritable knowledge. Neither reads nor spends a DNA point.
inline void learned(World& w,Skill kind,bool social=false){
    State& s=w.s;int slot=int(kind),mask=1<<slot;
    int previous=s.practice[slot];
    s.practice[slot]=low(9999,previous+1);
    if(!(s.skills&mask)){
        s.skills|=mask;
        s.insight=low(MindMax,s.insight+8);
        s.log(Event::Learn,s.hero,None,slot);
    }else if(previous<5)s.insight=low(MindMax,s.insight+1);
    for(int i=0;i<w.ui.witnessCount;++i)
        if(auto* c=s.member(w.ui.witnesses[i]))c->witness|=mask;
    if(social && previous<9)s.bonds=low(MindMax,s.bonds+(previous?3:7));
}
inline bool rival(const Frame& f,const Actor& a){
    return a.live() && a.id!=f.hero.id && !a.owned && !a.friendOfPlayer && a.age>0 && !f.inPack(a.id) &&
        (a.herd==None || a.herd!=f.hero.herd);
}
inline const Actor* target(const World& w,const Frame& f,bool combat,float range,bool aimOnly=false){
    auto ok=[&](const Actor* a){return a && a->live() && a->id!=f.hero.id && (!combat || rival(f,*a)) &&
        dist(f.hero.pos,a->pos)<=range+a->radius;};
    if(w.ui.marked!=None){
        auto* a=f.unit(w.ui.marked);
        return ok(a)?a:nullptr;
    }
    if(f.target!=None && ok(f.unit(f.target)))return f.unit(f.target);
    if(aimOnly)return nullptr;
    float best=range*2.f;const Actor* pick=nullptr;
    V front=w.s.medium==Medium::Land?f.hero.forward:w.s.heading;
    for(int i=0;i<f.count;++i){
        auto& a=f.local[i];
        if(!ok(&a))continue;
        V delta=a.pos-f.hero.pos;
        float score=delta.len()+(1.f-front.dot(delta.unit()))*range*.3f;
        if(!combat && f.inPack(a.id))score+=5;
        if(score<best){best=score;pick=&a;}
    }
    return pick;
}
inline void selectTarget(World& w,const Frame& f,bool next){
    if(!next && w.ui.marked!=None){w.ui.marked=None;w.ui.say(Hint::Released);return;}
    const Actor* picked=nullptr;
    if(!next)picked=target(w,f,false,95);
    else{
        Id best=None,wrap=None;
        for(int i=0;i<f.count;++i){
            auto& a=f.local[i];if(!a.live() || a.id==f.hero.id || dist(f.hero.pos,a.pos)>75)continue;
            wrap=low(wrap,a.id);if(a.id>w.ui.marked)best=low(best,a.id);
        }
        picked=f.unit(best==None?wrap:best);
    }
    if(!picked){w.ui.marked=None;w.ui.say(Hint::NoTarget);return;}
    w.ui.marked=picked->id;
    if(picked->herd!=None)w.ui.selectedHerd=picked->herd;
    w.ui.say(Hint::Scan,int(dist(f.hero.pos,picked->pos)));
}
inline float reach(const Actor& a,const Actor& b){return 1.65f+a.radius*1.35f+b.radius*.86f;}
inline bool strikes(V start,V facing,V victim,float range,float radius,bool evading){
    V delta=victim-start;float d=delta.len();
    if(evading || d>range || !finite(d) || facing.len2()<.01f)return false;
    return d<.01f || facing.unit().dot(delta.unit())>=limit(.69f-radius/high(d,.15f)*.42f,.25f,.69f);
}
// Attacks and grabs must use the same actor as the visible target. Never
// substitute the nearest rival for an ally, a juvenile or a lost selection.
inline const Actor* opponent(const World& w,const Frame& f){
    auto* a=target(w,f,false,95);
    return a && rival(f,*a)?a:nullptr;
}
inline bool strikeReady(const World& w,const Frame& f,const Actor* enemy){
    const auto& u=w.ui;auto& a=f.hero;
    return w.s.adult() && a.live() && !u.recovery && !u.attackMs && u.held==None && !u.dodgeMs &&
        enemy && rival(f,*enemy) && dist(a.pos,enemy->pos)<=reach(a,*enemy)+2.5f && w.s.stamina>=12;
}
inline bool dodgeReady(const World& w){
    const auto& u=w.ui;return !u.dodgeMs && u.held==None && !u.recovery && w.s.stamina>=18;
}
inline bool tooBig(const Actor& a,const Actor& b){
    return b.giant || b.mass>a.mass*1.15f || b.radius>a.radius*1.45f;
}
inline bool gripReady(const World& w,const Frame& f,const Actor* other){
    auto& a=f.hero;
    return w.ui.held!=None || (strikeReady(w,f,other) && w.s.stamina>=16 && a.hands &&
        w.s.hand.part==Part::Empty && !tooBig(a,*other) &&
        strikes(a.pos,w.s.medium==Medium::Land?a.forward:w.s.heading,other->pos,reach(a,*other),other->radius,false));
}
inline bool pay(World& w,const Actor& a,Host& host,float amount){
    if(w.s.stamina<amount || !host.spend(a.id,high(.35f,amount*.12f))){w.ui.say(Hint::NoEnergy);return false;}
    w.s.stamina-=amount;return true;
}
// R12. Wind-up fixes the direction, never the result. Re-check the target
// at contact, including blockers and death. No extra damage on a normal bite.
inline void attack(World& w,const Frame& f,Host& host){
    auto& u=w.ui;auto& a=f.hero;
    if(!w.s.adult()){u.say(Hint::Childhood);return;}
    if(u.recovery || u.attackMs || u.held!=None || u.dodgeMs){u.say(Hint::Busy);return;}
    const auto* enemy=opponent(w,f);
    if(!enemy){u.say(Hint::NoTarget);return;}
    if(dist(a.pos,enemy->pos)>reach(a,*enemy)+2.5f){u.say(Hint::TooFar);return;}
    if(!pay(w,a,host,12))return;
    u.attack=enemy->id;u.face=(w.s.medium==Medium::Land?a.forward:w.s.heading).unit();
    if(w.s.medium!=Medium::Land){
        V up=a.pos.unit();
        float rise=limit((enemy->pos-a.pos).unit().dot(up),-.7f,.7f);
        u.face=(u.face+up*rise).unit();
    }
    u.strikeFrom=a.pos;
    u.attackMs=a.giant?620:360;
    u.say(Hint::WindUp,0,u.attackMs);
    host.windup(a.id,enemy->id);
}
inline void dodge(World& w,const Frame& f,Host& host,Input input){
    auto& u=w.ui;auto& a=f.hero;
    if(u.dodgeMs || u.held!=None || u.recovery){u.say(Hint::Busy);return;}
    V up=a.pos.unit(),front=tangent(up,w.s.medium==Medium::Land?a.forward:w.s.heading);
    float side=input.right;
    if(w.s.medium==Medium::Land && !side)side=input.yaw;
    V dir=front*input.forward+front.cross(up)*side;
    if(dir.len2()<.01f)dir=front.cross(up);
    float range=limit(3.2f+a.radius*1.1f,3.8f,7.f);
    V goal=a.pos+dir.unit()*range;
    auto floor=host.surface(goal);
    if(!floor.valid() || (w.s.medium==Medium::Land && (floor.wet() || fabsf(floor.floor-a.pos.len())>1.3f)) ||
       !host.clear(a.pos+up*.5f,goal+up*.5f,a.radius*.55f,a.id)){u.say(Hint::Blocked);return;}
    if(!pay(w,a,host,18))return;
    u.attack=None;u.attackMs=0;u.dodgeMs=280;
    u.dodgeTo=goal.unit()*(w.s.medium==Medium::Land?floor.floor:high(floor.floor+.25f,a.pos.len()));
    u.recovery=1150;u.say(Hint::Evaded,0,1200);
}
inline bool dodging(const World& w,Id id){return w.s.hero==id && w.ui.dodgeMs>35 && w.ui.dodgeMs<250;}
inline void combat(World& w,const Frame& f,Host& host,int dt){
    auto& s=w.s;auto& u=w.ui;auto& a=f.hero;
    if(!a.live()){u.attack=None;u.dodgeMs=u.attackMs=0;return;}
    if(u.dodgeMs>0){
        int left=u.dodgeMs;u.dodgeMs=remaining(left,dt);
        V start=s.medium==Medium::Land?a.pos:s.position;
        V to=approach(start,u.dodgeTo,low(3.7f,float(dt)*dist(start,u.dodgeTo)/high(1,left)));
        if(!safeStep(host,a.id,start,to,a.radius,s.medium==Medium::Land) ||
           !host.move(a.id,to,(to-start).unit(),s.medium!=Medium::Land)){
            u.dodgeMs=0;u.say(Hint::Blocked);
        }else if(s.medium!=Medium::Land)s.position=to;
    }
    if(!u.attackMs)return;
    u.attackMs=remaining(u.attackMs,dt);
    if(u.attackMs)return;
    auto* victim=f.unit(u.attack);u.attack=None;u.recovery=a.giant?1700:1020;
    if(!victim || !rival(f,*victim) || dist(a.pos,u.strikeFrom)>3.5f ||
        !strikes(a.pos,u.face,victim->pos,reach(a,*victim),victim->radius,false) ||
        !host.clear(a.pos+a.pos.unit()*a.radius*.62f,victim->pos+victim->pos.unit()*victim->radius*.6f,.2f,a.id,victim->id)){
        u.say(Hint::Miss);return;
    }
    float impact=limit(a.attack*1.1f+1,2.f,24.f)*sqrtf(s.growth)*(s.inherited==Trait::Strength?1.18f:1.f);
    if(!host.harm(a.id,victim->id,impact,victim->pos)){u.say(Hint::Miss);return;}
    u.say(Hint::Hit,int(impact));
    affect(s,animalLine(s,*victim),s.origin,-14,20);
    learned(w,Skill::Hunt,false);
}
// R13. The grip is transient. A participant is released on every invalidation
// path and the engine's own collision correction resumes.
inline void letGo(World& w,Host& host){
    if(w.ui.held!=None)host.release(w.ui.held);
    w.ui.held=None;w.ui.gripMs=0;
}
inline void grasp(World& w,const Frame& f,Host& host,bool push){
    auto& u=w.ui;auto& a=f.hero;
    if(u.held!=None){
        auto* held=f.unit(u.held);
        if(push && held && rival(f,*held) && dist(held->pos,a.pos)<=reach(a,*held)+2){
            float d=limit(4.f*a.mass/high(.1f,held->mass),1.2f,8.f);
            V start=held->pos;
            V dir=tangent(a.pos.unit(),held->pos-a.pos);
            for(float travel=.5f;travel<=d;travel+=.5f){
                V next=held->pos+dir*travel;
                Surface at=host.surface(next);
                if(!at.valid() || (at.wet() && !host.surface(held->pos).wet()))break;
                next=next.unit()*high(at.floor+.06f,held->pos.len()-.15f*travel);
                if(!host.clear(start,next,held->radius*.5f,held->id,a.id) ||
                   !host.move(held->id,next,dir,false))break;
                start=next;
            }
            affect(w.s,animalLine(w.s,*held),w.s.origin,-7,9);
        }
        letGo(w,host);u.say(Hint::Released);u.recovery=900;return;
    }
    if(push){u.say(Hint::NoTarget);return;}
    if(!w.s.adult() || !a.hands){u.say(Hint::NoHands);return;}
    if(u.attackMs || u.dodgeMs || u.recovery || w.s.hand.part!=Part::Empty){u.say(Hint::Busy);return;}
    auto* b=opponent(w,f);
    if(!b){u.say(Hint::NoTarget);return;}
    if(tooBig(a,*b)){u.say(Hint::TooBig);return;}
    if(!strikes(a.pos,w.s.medium==Medium::Land?a.forward:w.s.heading,b->pos,reach(a,*b),b->radius,false)){
        u.say(Hint::TooFar);return;
    }
    if(!host.clear(a.pos,b->pos,.24f,a.id,b->id)){u.say(Hint::Blocked);return;}
    if(!pay(w,a,host,16))return;
    u.held=b->id;u.gripMs=limit(int(3900*a.mass/high(.25f,b->mass)),1800,5500);
    u.say(Hint::Held,0,u.gripMs);
}
inline void updateGrip(World& w,const Frame& f,Host& host,int dt){
    auto& u=w.ui;if(u.held==None)return;
    auto* b=f.unit(u.held);auto& a=f.hero;
    u.gripMs=remaining(u.gripMs,dt);
    if(!u.gripMs || !a.live() || !a.hands || !b || !rival(f,*b) || dist(a.pos,b->pos)>reach(a,*b)+2.5f){
        letGo(w,host);u.say(Hint::Released);return;
    }
    V front=w.s.medium==Medium::Land?a.forward:w.s.heading;
    V contact=a.pos+a.pos.unit()*(a.radius*.45f)+front.unit()*((a.radius+b->radius)*.76f);
    V dest=approach(b->pos,contact,.015f*dt);auto level=host.surface(dest);
    if(!level.valid() || dest.len()<level.floor-.2f || !host.clear(b->pos,dest,b->radius*.5f,b->id,a.id) ||
        !host.move(b->id,dest,front*(-1),true)){letGo(w,host);u.say(Hint::Released);}
}
// R10/R11. The permanent job, current order, and skill record are distinct.
inline void packSync(World& w,const Frame& f,Host& host){
    auto& s=w.s;auto& u=w.ui;
    for(auto& c:s.friends)if(c.id!=None && !f.inPack(c.id) && c.departed==0){
        c.departed=1;c.command=Work::Follow;c.role=Work::Follow;c.target=c.threat=None;host.release(c.id);
    }
    for(int j=0;j<f.packCount;++j){
        Id id=f.pack[j];auto* a=f.unit(id);if(!a || !a->live())continue;
        auto* c=s.member(id);
        if(c && c->form!=a->species){*c=Companion{};c=nullptr;}
        if(!c){
            for(auto& friend_:s.friends)if(friend_.id==None){c=&friend_;break;}
            if(!c)for(auto& old:s.friends)if(old.departed && (!c || old.firstSeen<c->firstSeen))c=&old;
            if(!c)continue;
            *c=Companion{};c->id=id;c->form=a->species;c->firstSeen=s.age;c->bravery=int(mix(id,s.game)%3);
        }
        c->departed=0;
    }
    u.buddy=limit(u.buddy,0,high(0,f.packCount-1));
}
inline Companion* current(World& w,const Frame& f){
    int i=w.ui.buddy;return i>=0 && i<f.packCount?w.s.member(f.pack[i]):nullptr;
}
inline void recall(Companion& c,const Frame& f,Host& host,bool clearRole=false){
    c.target=c.threat=None;c.ms=0;c.wait=300;
    if(clearRole)c.role=Work::Follow;
    c.command=c.role;
    if(c.command==Work::Guard)c.dest=c.post;
    else if(c.command==Work::Scout)c.dest=c.anchor;
    else c.dest=f.hero.pos;
    if(f.inPack(c.id) && f.unit(c.id) && f.unit(c.id)->live())host.walk(c.id,c.dest);
}
inline void order(World& w,const Frame& f,Host& host,Work job){
    auto* c=current(w,f);auto& u=w.ui;
    if(!c || !f.unit(c->id) || !f.unit(c->id)->live()){u.say(Hint::NeedPack);return;}
    if(job==Work::Follow){
        bool running=c->command==Work::Hunt || c->command==Work::Scout;
        recall(*c,f,host,!running);u.say(Hint::Recalled);return;
    }
    if(job==Work::Guard){
        c->post=c->dest=f.hero.pos;c->role=job;c->anchor=c->post;
    }else if(job==Work::Hunt){
        auto* enemy=target(w,f,true,65);
        if(!enemy || (enemy->giant && c->bravery<2)){u.say(Hint::NoTarget);return;}
        c->target=enemy->id;c->dest=enemy->pos;
    }else{
        V at=f.aim;
        if(!at.pos() || dist(at,f.hero.pos)<7 || dist(at,f.hero.pos)>65)
            at=f.hero.pos+tangent(f.hero.pos.unit(),f.look)*24;
        auto floor=host.surface(at);
        if(!floor.valid() || (floor.wet() && !w.s.aquatic())){u.say(Hint::Blocked);return;}
        c->anchor=f.hero.pos;c->dest=at.unit()*(floor.wet()?high(floor.floor+.3f,floor.sea-1.6f):floor.floor);
        c->target=u.marked;
    }
    c->command=job;c->ms=0;c->wait=0;u.say(Hint::Ordered);
}
inline void train(World& w,Companion& c,Work job,Skill skill){
    if(c.lessonWait)return;
    c.xp[int(job)]=low(999,c.xp[int(job)]+1);
    c.lessonWait=9000;learned(w,skill,true);
    w.ui.say(Hint::Trained,c.xp[int(job)]);
}
inline void teach(World& w,const Frame& f){
    auto& s=w.s;auto& u=w.ui;auto* c=current(w,f);
    if(!c || !f.unit(c->id) || !f.unit(c->id)->live()){u.say(Hint::NeedPack);return;}
    if(dist(f.hero.pos,f.unit(c->id)->pos)>13.f){u.say(Hint::MoveCloser);return;}
    if(u.lessonGap){u.say(Hint::Busy);return;}
    int choices=s.skills&c->witness&~c->lessons&~(1<<int(Skill::Teach));
    if(!choices){u.say(Hint::NoLesson);return;}
    int bit=choices&-choices;c->lessons|=bit;s.lessons|=bit;
    learned(w,Skill::Teach,true);u.lessonGap=5500;u.say(Hint::Learned);
}
inline bool accompany(Host& host,const Actor& a,V end,int dt,bool sea,bool air){
    if(!end.pos())return false;
    if(!sea && !(air && a.wings))return host.walk(a.id,end);
    auto dest=approach(a.pos,end,.008f*dt);
    auto surf=host.surface(dest);if(!surf.valid())return false;
    if(sea && surf.wet())dest=dest.unit()*limit(dest.len(),surf.floor+.2f,high(surf.sea,surf.floor+.2f));
    if(air && a.wings)dest=dest.unit()*high(dest.len(),high(surf.floor,surf.sea)+.15f);
    if(!host.clear(a.pos,dest,.3f,a.id))return false;
    return host.move(a.id,dest,(end-a.pos).unit(),true);
}
inline void packStep(World& w,const Frame& f,Host& host,int dt){
    auto& s=w.s;
    for(int i=0;i<f.packCount;++i){
        auto* a=f.unit(f.pack[i]);auto* buddy=s.member(f.pack[i]);
        if(!buddy || !a || !a->live()){if(buddy)host.release(buddy->id);continue;}
        auto& c=*buddy;
        c.wait=remaining(c.wait,dt);c.lessonWait=remaining(c.lessonWait,dt);
        c.ms=low(999999,c.ms+dt);
        const bool mobile=s.aquatic() || (s.airborne() && a->wings);
        if(c.command==Work::Follow){
            if(mobile && dist(a->pos,f.hero.pos)>3.1f)accompany(host,*a,f.hero.pos,dt,s.aquatic(),s.airborne());
            else if(!mobile && c.guest)host.release(c.id);
            continue;
        }
        if(!mobile && c.guest)host.release(c.id);
        if(c.command==Work::Scout){
            if(c.ms>33000 || (c.target!=None && (!f.unit(c.target) || !f.unit(c.target)->live()))){
                recall(c,f,host);continue;
            }
            if(dist(a->pos,c.dest)<4.5f){
                train(w,c,Work::Scout,Skill::Scout);
                auto at=host.surface(c.dest);if(at.valid())siteAt(s,c.dest,at.wet(),10+low(12,c.xp[1]));
                w.ui.destination=c.dest;recall(c,f,host);continue;
            }
        }
        const Actor* prey=nullptr;
        if(c.command==Work::Guard){
            c.dest=c.post;
            for(int j=0;j<f.count;++j){
                auto& b=f.local[j];
                if(rival(f,b) && !b.giant && dist(b.pos,c.post)<8.f+c.bravery &&
                   (b.predator || a->attacker==b.id || f.hero.attacker==b.id)){prey=&b;break;}
            }
        }
        if(c.command==Work::Hunt){
            prey=f.unit(c.target);
            if(!prey || !rival(f,*prey) || c.ms>=37000 || dist(f.hero.pos,prey->pos)>82 ||
               (prey->giant && c.bravery<2)){recall(c,f,host);continue;}
        }
        if(prey){
            c.dest=prey->pos;
            if(dist(a->pos,prey->pos)<reach(*a,*prey) && !c.wait &&
               host.clear(a->pos,prey->pos,.24f,a->id,prey->id)){
                host.windup(a->id,prey->id);
                if(host.harm(a->id,prey->id,limit(a->attack+.3f*low(10,c.xp[int(c.command)]),1.f,15.f),prey->pos)){
                    train(w,c,c.command,c.command==Work::Guard?Skill::Guard:Skill::Hunt);
                    affect(s,animalLine(s,*prey),s.origin,-6,9);
                }
                c.wait=2100;continue;
            }
        }
        if(dist(a->pos,c.dest)>2.7f && (mobile || !c.wait)){
            if(!accompany(host,*a,c.dest,dt,s.aquatic(),s.airborne()) && c.ms>9000){recall(c,f,host);continue;}
            if(!mobile)c.wait=c.command==Work::Hunt?900:2600;
        }
    }
}
}
