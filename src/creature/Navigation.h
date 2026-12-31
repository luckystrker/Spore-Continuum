#pragma once
#include "World.h"

namespace creature {
// R01. Frame a body and its target along the local horizon. Trace in short
// segments so a tree or a slope shortens the boom instead of hiding the player.
inline View compose(const Actor& a,V heading,float zoom,float pitch,const Actor* target,Host& host){
    V up=a.pos.unit();
    V front=tangent(up,heading);
    float size=limit(a.radius,.45f,18.f);
    V focus=a.pos+up*(.91f*size);
    float reach=limit((5.5f+size*3.1f)*zoom,3.f,65.f);
    if(target && target->live() && dist(target->pos,a.pos)<28){
        V gap=target->pos-a.pos;
        if(gap.dot(front)>0){
            focus=focus+gap*limit(.18f*reach/high(1.f,gap.len()),.03f,.32f);
            reach=high(reach,low(32.f,gap.len()*1.1f));
        }
    }
    V ray=(up*sinf(pitch)-front*cosf(pitch)).unit();
    V tip=focus+ray*reach;
    auto floor=host.surface(tip);
    if(floor.valid() && tip.len()<floor.floor+.55f)tip=tip.unit()*(floor.floor+.55f);
    if(!host.clear(focus,tip,.28f,a.id,target?target->id:None)){
        float start=.04f,end=1;
        for(int i=0;i<7;++i){
            float test=(start+end)*.5f;
            if(host.clear(focus,focus+(tip-focus)*test,.25f,a.id,target?target->id:None))start=test;
            else end=test;
        }
        tip=focus+(tip-focus)*high(.06f,start-.03f);
    }
    return {tip,focus,up,dist(tip,focus)};
}
inline void follow(World& w,const Frame& f,Host& host,int dt){
    auto& s=w.s;auto& u=w.ui;
    if((!s.camera && s.medium==Medium::Land) || !f.hero.live()){
        if(u.following){host.camera(nullptr);u.following=false;u.cachedEye={};}
        return;
    }
    Actor hero=f.hero;
    if(s.medium!=Medium::Land && s.position.pos())hero.pos=s.position;
    V front=s.medium!=Medium::Land?s.heading:hero.forward;
    front=turn(front,hero.pos.unit(),u.orbit);
    View v=compose(hero,front,u.zoom,u.pitch,f.unit(u.marked==None?f.target:u.marked),host);
    // Only smooth when moving away. Obstructions take effect immediately.
    if(u.cachedEye.pos() && dist(u.cachedEye,v.eye)<18 && dist(v.focus,u.cachedEye)<v.distance){
        V blend=approach(u.cachedEye,v.eye,high(.16f,float(dt)*.028f));
        if(host.clear(v.focus,blend,.22f,hero.id))v.eye=blend;
    }
    if(v.eye.pos() && v.focus.pos() && v.up.good() && host.camera(&v)){
        u.cachedEye=v.eye;u.following=true;
    }else{
        host.camera(nullptr);u.following=false;s.camera=0;
    }
}
inline void endMotion(World& w,Host& host,bool landing=true){
    auto& s=w.s;auto& u=w.ui;
    if(s.medium!=Medium::Land && s.hero!=None)host.release(s.hero);
    if(u.water){host.dive(false);u.water=false;}
    if(u.following){host.camera(nullptr);u.following=false;}
    u.cachedEye={};u.safeToMove=false;u.requested=false;u.seaRoute={};
    if(landing){s.medium=Medium::Land;s.position={};s.heading={};}
}
inline void releaseAll(World& w,Host& host,bool ground){
    if(w.ui.held!=None)host.release(w.ui.held);
    w.ui.held=w.ui.attack=None;w.ui.gripMs=w.ui.attackMs=w.ui.dodgeMs=0;
    endMotion(w,host,ground);
}
// R02/R07. The same integrator is used for swimming and gliding. Free
// movement is never persisted as a change to the animal's vanilla AI.
inline V shore(V p,V facing,Host& host,bool wet,float max){
    V up=p.unit(),run=tangent(up,facing);
    for(float r=2;r<=max;r+=(r<22?2.f:5.f)){
        for(int j=0;j<20;++j){
            int dir=(j&1)?-(j+1)/2:j/2;
            V test=(p+turn(run,up,float(dir)*Pi*.1f)*r).unit();
            auto ground=host.surface(test*p.len());
            if(!ground.valid())continue;
            if(wet?ground.depth()<1.25f:ground.depth()>-.4f)continue;
            return test*(wet?ground.sea:ground.floor);
        }
    }
    return {};
}
inline bool startSwim(World& w,const Frame& f,Host& host,bool automatic=false){
    State& s=w.s;auto& u=w.ui;
    V p=f.hero.pos;auto surf=host.surface(p);
    if(!surf.valid() || s.airborne()){u.say(Hint::WrongPlace);return false;}
    if(!surf.wet()){
        if(automatic)return false;
        V at=shore(p,f.look,host,true,130);
        if(!at.pos()){u.say(Hint::FindCoast);return false;}
        if(!host.dive(true)){u.say(Hint::SwimmingBlocked);return false;}
        u.water=true;u.requested=true;u.seaRoute=at;u.recenter=26000;
        u.say(Hint::FindCoast,int(dist(at,p)));
        if(!host.walk(f.hero.id,at)){endMotion(w,host);u.say(Hint::Blocked);return false;}
        return true;
    }
    if(!u.water && !host.dive(true)){u.say(Hint::SwimmingBlocked);return false;}
    u.water=true;u.requested=false;u.safeToMove=true;u.seaRoute={};
    s.position=p;
    s.medium=Medium::Water;
    s.heading=tangent(p.unit(),f.look.len2()>.01f?f.look:f.hero.forward);
    u.say(Hint::InWater);return true;
}
inline void takeOff(World& w,const Frame& f,Host& host){
    auto& s=w.s;auto& u=w.ui;auto& a=f.hero;
    if(!a.wings){u.say(Hint::NoWings);return;}
    if(!s.adult()){u.say(Hint::Childhood);return;}
    if(s.aquatic() || u.requested || u.held!=None){u.say(Hint::Grounded);return;}
    if(s.airborne()){s.medium=Medium::Landing;u.say(Hint::Landing);return;}
    if(s.flightRest || s.stamina<22 || !host.spend(a.id,1.f)){u.say(Hint::NoEnergy);return;}
    s.position=a.pos;s.heading=tangent(a.pos.unit(),f.look.len2()>.001f?f.look:a.forward);
    s.medium=Medium::Air;u.safeToMove=true;u.recenter=850;s.stamina-=8;
    u.say(Hint::InAir);
}
inline bool safeStep(Host& host,Id who,V from,V to,float r,bool land){
    if(!from.pos() || !to.pos() || dist(from,to)>4.1f)return false;
    auto hit=host.surface(to);
    if(!hit.valid())return false;
    if(land && (hit.wet() || fabsf(from.len()-hit.floor)>1.55f))return false;
    return host.clear(from+from.unit()*r*.55f,to+to.unit()*r*.55f,r*.44f,who);
}
inline void restoreMotion(World& w,const Frame& f,Host& host){
    auto& s=w.s;auto& u=w.ui;
    if(s.medium==Medium::Land || u.safeToMove)return;
    V here=f.hero.pos,old=s.position;
    auto at=host.surface(here);
    // Restore depth only for the same animal over the same patch. A new
    // avatar, editor relocation or respawn must never be dragged back.
    if(!at.valid() || !old.pos() || dist(here.unit()*old.len(),old)>10.f ||
       (s.aquatic() && (!at.wet() || !host.dive(true)))){
        endMotion(w,host);u.say(Hint::Grounded);return;
    }
    u.water=s.aquatic();
    if(s.airborne() && !f.hero.wings)s.medium=Medium::Landing;
    float minR=at.floor+.28f,maxR=s.aquatic()?high(minR,at.sea):high(at.sea,at.floor)+50.f;
    s.position=here.unit()*limit(old.len(),minR,maxR);
    u.safeToMove=true;
}
inline void motion(World& w,const Frame& f,Host& host,Input input,int dt){
    auto& s=w.s;auto& u=w.ui;auto& a=f.hero;
    if(!a.live()){releaseAll(w,host,true);return;}
    s.flightRest=remaining(s.flightRest,dt);
    if(s.medium==Medium::Land){
        auto at=host.surface(a.pos);
        if(at.valid() && !at.wet())s.lastSafe=a.pos;
        if(u.requested){
            if(at.wet())startSwim(w,f,host,true);
            else if(!u.recenter){endMotion(w,host);host.release(a.id);u.say(Hint::FindCoast);}
        }
        s.stamina=low(100.f,s.stamina+.009f*dt);return;
    }
    restoreMotion(w,f,host);
    if(s.medium==Medium::Land || !u.safeToMove)return;
    const bool wet=s.aquatic();
    if(!wet && (!a.wings || s.stamina<=0 || !s.adult()))s.medium=Medium::Landing;
    V p=s.position;
    if(!p.pos() || dist(a.pos.unit()*p.len(),p)>14.f){
        endMotion(w,host);u.say(Hint::Grounded);return;
    }
    if(wet)s.waterTime=low(1000000000,s.waterTime+dt);
    else s.airTime=low(1000000000,s.airTime+dt);
    float endurance=s.inherited==Trait::Endurance?1.27f:1.f;
    float burn=wet?.0f:((input.rise>.1f || u.recenter)?5.5f:2.1f);
    s.stamina=limit(s.stamina+(wet?4.f:-burn/endurance)*float(dt)*.001f,0.f,100.f);
    float speed=(wet?7.3f:12.3f)*(s.adult()?1.f:.74f);
    if(s.growth>1.75f)speed*=.81f;
    bool land=false;
    for(int left=dt;left>0;){
        int ms=low(left,24);left-=ms;
        float seconds=float(ms)*.001f;
        V up=p.unit();
        float spin=limit(input.yaw,-1.f,1.f)*seconds*2.15f;
        s.heading=tangent(up,turn(s.heading,up,-spin));
        V forward=s.heading;
        V right=forward.cross(up);
        V vel=forward*input.forward+right*input.right;
        if(vel.len2()>1)vel=vel.unit();
        float vertical=limit(input.rise,-1.f,1.f);
        if(!wet && u.recenter)vertical=1;
        if(s.medium==Medium::Landing)vertical=-1;
        if(wet && u.seaRoute.pos()){
            if(dist(p.unit()*u.seaRoute.len(),u.seaRoute)<1.f){u.seaRoute={};}
            else if(input.move())u.seaRoute={};
            else {vel=tangent(up,u.seaRoute-p);vertical=1.f;}
        }
        V n=(p+vel*(speed*seconds)).unit();
        auto surf=host.surface(n*p.len());if(!surf.valid())break;
        float clearance=limit(a.radius*.32f,.22f,1.3f);
        float minR=surf.floor+(wet?clearance:.12f);
        float maxR=wet?high(minR,surf.sea):high(surf.sea,surf.floor)+50;
        float altitude=p.len()+vertical*(wet?5.4f:7.f)*seconds;
        if(wet && surf.depth()<=.35f){
            if(fabsf(surf.floor-p.len())>1.35f){u.say(Hint::Blocked);break;}
            altitude=surf.floor;land=true;
        }else if(!wet && vertical<0 && altitude<=high(surf.sea,surf.floor)+.2f){
            altitude=high(surf.floor,surf.sea);land=true;
        }else{
            float edge=limit(altitude,minR,maxR);
            // Recover from native terrain correction continuously, also at cliffs.
            altitude=limit(edge,p.len()-seconds*9.f,p.len()+seconds*9.f);
            if(altitude<surf.floor-.04f && (n-up).len2()>1.e-10f)break;
        }
        V next=n*altitude;
        if(!safeStep(host,a.id,p,next,a.radius,false)){if(!u.timer)u.say(Hint::Blocked);land=false;break;}
        p=next;if(land)break;
    }
    if(!host.move(a.id,p,s.heading,true)){endMotion(w,host);u.say(Hint::Blocked);return;}
    s.position=p;
    if(land){
        if(!wet){s.flightRest=3400;s.landings=low(99999,s.landings+1);}
        endMotion(w,host);u.say(Hint::Grounded);
    }
}
inline void requestLand(World& w,const Frame& f,Host& host){
    auto& s=w.s;auto& u=w.ui;
    if(s.airborne()){s.medium=Medium::Landing;u.recenter=0;u.say(Hint::Landing);return;}
    if(u.requested){endMotion(w,host);host.release(f.hero.id);u.say(Hint::Grounded);return;}
    if(!s.aquatic()){u.say(Hint::Grounded);return;}
    V best=shore(f.hero.pos,s.heading,host,false,200);
    if(!best.pos() && s.lastSafe.pos())best=s.lastSafe;
    if(!best.pos()){u.say(Hint::NoRoute);return;}
    u.seaRoute=best;u.say(Hint::Landing);
}
// R06. Scale the instance only. Its baseline is captured before any change.
// Body growth costs food and leaves room around the current model.
inline void changeSize(World& w,const Frame& f,Host& host,bool larger){
    auto& s=w.s;auto& u=w.ui;auto& a=f.hero;
    if(!s.adult()){u.say(Hint::Childhood);return;}
    if(u.held!=None || u.attackMs || u.dodgeMs || s.airborne()){u.say(Hint::Busy);return;}
    float next=limit(s.growth+(larger?.5f:-.5f),1.f,4.0f);
    if(next==s.growth){u.say(larger?Hint::Full:Hint::Normal);return;}
    float size=a.radius*next/s.growth;
    V centre=a.pos+a.pos.unit()*size;
    if(larger){
        if(a.hunger<28 || s.meals+s.toolUses<int(next-1)){u.say(Hint::NoFood);return;}
        if(!host.clear(centre,centre+a.pos.unit()*.2f,size,a.id)){u.say(Hint::Occupied);return;}
    }
    if(!host.scale(a.id,next*s.baseScale)){u.say(Hint::NotAvailable);return;}
    if(larger && !host.feed(a.id,-8)){
        host.scale(a.id,s.baseScale*s.growth);u.say(Hint::NoFood);return;
    }
    s.growth=next;u.say(next>1?Hint::Growing:Hint::Normal,int(next*100.f));
}
}
