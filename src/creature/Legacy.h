#pragma once
#include "Habitat.h"

namespace creature {
// R18. The simulation owns the prerequisites and the record. GA owns the
// timeline, editor, actual stage transition and the player's choice to stay.
inline void choosePath(World& w,Path path){
    auto& s=w.s;
    if(path==Path::Wait){
        s.preference=path;
        if(s.legacy.claimed==None)s.legacy=Heritage{};
        w.ui.say(Hint::Delay);return;
    }
    if(path==Path::Tools?!s.tools():!s.group()){w.ui.say(Hint::Knowledge);return;}
    s.preference=path;w.ui.say(Hint::Legacy);
}
inline bool prepareLegacy(State& s){
    if(s.legacy.claimed!=None || s.game==None || s.origin==None || !s.form.ok())return false;
    Heritage out{};
    out.game=s.game;out.line=s.origin;out.form=s.form;out.trait=s.inherited;
    out.knowledge=s.insight;out.cooperation=s.bonds;out.lessons=s.lessons;
    out.path=s.preference;
    if(out.path==Path::Tools && !s.tools())out.path=Path::Wait;
    if(out.path==Path::Group && !s.group())out.path=Path::Wait;
    auto& h=s.homes[s.active];
    out.at=s.homeCount && h.complete()?h.at:(s.anchor.pos()?s.anchor:s.lastSafe);
    out.sea=int(s.aquatic() || h.coast || (s.waterTime>90000 && !s.lastSafe.pos()));
    for(auto& c:s.friends)if(c.id!=None && !c.departed)++out.members;
    for(int i=0;i<s.villagesUsed;++i){
        auto v=s.villages[i];
        if(v.form==s.form)continue;
        if(auto* r=relation(s,v.line,s.origin,false)){v.trust=r->trust;v.fear=r->fear;}
        out.rivals[out.count++]=v;
    }
    out.ready=1;s.legacy=out;return true;
}
inline void advance(World& w,const Frame& f,Host& host){
    auto& s=w.s;auto& u=w.ui;
    if(s.preference==Path::Wait || (s.preference==Path::Group?!s.group():!s.tools())){
        u.say(Hint::Knowledge);return;
    }
    if(!s.adult() || u.held!=None || u.attackMs || u.dodgeMs || s.airborne()){
        u.say(Hint::Busy);return;
    }
    if(s.homeCount && s.homes[s.active].complete() && dist(f.hero.pos,s.homes[s.active].at)>12){
        u.say(Hint::MoveCloser);return;
    }
    if(!prepareLegacy(s)){u.say(Hint::NotAvailable);return;}
    if(f.canAdvance){u.say(Hint::UseSpore);return;}
    // Grant no more than one normal evolution step per native brain level.
    // Repeated clicks, leaving the stage, and save/load cannot farm bonuses.
    if(u.advanceDelay || f.brain==s.lastBrain || s.stageAwards>=4){u.say(Hint::UseSpore);return;}
    if(f.brain<0 || f.brain>3 || !host.progress()){u.say(Hint::NotAvailable);return;}
    s.lastBrain=f.brain;++s.stageAwards;u.advanceDelay=3500;u.say(Hint::UseSpore,0,8000);
}
struct Founders {
    int wood=0,logging=0,hunting=0,foraging=0,cooperation=0,coast=0;
};
inline bool claim(Heritage& h,Id game,Id village,Founders& traits){
    if(!h.ready || h.claimed!=None || game==None || game!=h.game || village==None || !h.form.ok())return false;
    traits={};
    if(h.path==Path::Tools){traits.wood=3;traits.logging=3;}
    if(h.path==Path::Group){traits.cooperation=1;traits.hunting=2;traits.foraging=2;}
    if(h.trait==Trait::Strength)++traits.hunting;
    if(h.trait==Trait::Endurance)++traits.logging;
    if(h.trait==Trait::Empathy)++traits.foraging;
    if(h.sea){traits.coast=1;++traits.foraging;}
    h.claimed=village;return true;
}
inline Landmark* matching(Heritage& legacy,Id game,Id village,Key species){
    if(!legacy.ready || legacy.game!=game || village==None || !species.ok())return nullptr;
    for(int j=0;j<legacy.count;++j)if(legacy.rivals[j].village==village)return nullptr;
    for(int j=0;j<legacy.count;++j){
        auto& r=legacy.rivals[j];
        if(r.form==species && r.village==None){r.village=village;return &r;}
    }
    return nullptr;
}
}
