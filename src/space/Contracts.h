#pragma once
#include "Rescue.h"

namespace galaxy {
inline bool possible(Atlas& a,Contract& j){
    auto* p=a.faction(j.sponsor);auto* w=a.worlds.get(j.at);
    if(!p || !w || !w->usable() || (j.recipient!=None && w->owner!=j.recipient))return false;
    switch(j.kind){
    case Job::War:return j.against!=None && w->owner==j.against && a.atWar(p->id,j.against);
    case Job::Defense:return w->owner==p->id && (a.war(p->id) || w->colony.damage>0);
    case Job::Humanitarian:return w->event.live();
    case Job::Delivery:return w->store.open && w->owner!=None && a.allows(p->id,w->owner);
    case Job::Raid:return j.shipment!=None;
    case Job::Smuggle:return w->owner!=None && w->owner!=p->id;
    default:return true;
    }
}
inline Contract* issue(Atlas& a,Book& b,Empire& e,World& w,Job kind,int reward,Id cargo=None){
    if(!e.alive || !w.usable() || reward<=0 || e.treasury<reward)return nullptr;
    for(auto& j:a.jobs)if(j.active() && j.sponsor==e.id && j.at==w.id && j.kind==kind)return nullptr;
    Contract offer{};offer.sponsor=e.id;offer.at=w.id;offer.recipient=w.owner;
    offer.kind=kind;offer.against=kind==Job::War?w.owner:None;
    offer.reward=reward;offer.due=b.turn+64;offer.good=kind==Job::Smuggle?w.spice:Medicine;
    offer.quantity=kind==Job::Delivery?2:kind==Job::Smuggle?3:0;offer.shipment=cargo;
    if(!possible(a,offer))return nullptr;
    auto* dst=a.jobs.full()?nullptr:a.jobs.add(a.next());
    if(!dst){
        for(auto& j:a.jobs)if(!j.active() && b.turn>j.finished+12 && (!dst || j.finished<dst->finished))dst=&j;
        if(!dst)return nullptr;
        dst->id=a.next();
    }
    offer.id=dst->id;*dst=offer;
    if(a.known(e.id) && w.known && kind!=Job::Raid && kind!=Job::Smuggle)
        a.publish(b,Cause::Contact,e.id,w.id,offer.reward,offer.id,offer.id);
    return dst;
}
inline bool negotiate(Atlas& a,Contract& j,Officer& c){
    auto* sponsor=a.faction(j.sponsor);
    if(!sponsor || j.negotiated || j.result!=Result::Open || !possible(a,j))return false;
    int affinity=sponsor->opinion+c.standing+c.xp[1]/4+int(c.duty==Duty::Hired)*15;
    int bonus=limit(affinity/2+5,0,30);
    int raised=low(sponsor->treasury,j.reward+j.reward*bonus/100);
    j.negotiated=1;
    if(raised<=j.reward)return false;
    j.reward=raised;return true;
}
inline bool accept(Atlas& a,Book& b,Contract& j,Officer& c){
    auto* sponsor=a.faction(j.sponsor);
    if(!sponsor || !c.alive || j.result!=Result::Open || c.job!=None || c.assignment!=None ||
       j.due<=b.turn || !possible(a,j) || (c.id==a.player && (!a.known(j.id) || sponsor->wanted>40)) ||
       (c.serves!=None && (a.atWar(c.serves,sponsor->id) || c.serves==j.against)))return false;
    if(!a.post(b,sponsor->id,None,j.reward,Bill::Contract,j.id))return false;
    j.sponsor=sponsor->id;j.held=j.reward;j.claimed=b.turn;j.runner=c.id;j.result=Result::Taken;
    c.job=j.id;c.moveAt=b.turn+4;
    return true;
}
inline bool finish(Atlas& a,Book& b,Contract& j,Result result,Id actor=None){
    if(!j.active() || result==Result::Open || result==Result::Taken)return false;
    if(result==Result::Done && (j.result!=Result::Taken || actor!=j.runner || j.runner==None || j.held!=j.reward))return false;
    auto* c=a.crew.get(j.runner);auto* p=a.faction(j.sponsor);
    if(!p)result=Result::Recalled;
    if(result==Result::Done && (!c || !c->alive || c->job!=j.id))return false;
    if(j.held>0){
        Id who=result==Result::Done?j.runner:p?p->id:j.sponsor;
        // A capped recipient keeps the reservation until they have room.
        if(!a.post(b,None,who,j.held,result==Result::Done?Bill::Career:Bill::Reversal,j.id))return false;
        j.held=0;
    }
    j.result=result;j.finished=b.turn;
    if(c && c->job==j.id){
        c->job=None;
        int change=result==Result::Done?8:result==Result::Recalled?0:result==Result::Deserted?-6:-3;
        c->standing=limit(c->standing+change,-100,100);
        if(result==Result::Done){
            cap(c->contracts,1,100000000);
            if(c->id==a.player)a.xp(j.kind==Job::Survey?0:j.kind==Job::War?2:1,7);
            else if(c->contracts%2==0)c->skill=low(100,c->skill+1);
        }
        if(c->id==a.player && p){
            improve(a,*p,change);
            a.publish(b,Cause::Contract,p->id,j.at,result==Result::Done?j.reward:change,j.id,j.id);
        }
    }
    return true;
}
inline bool arrive(Atlas& a,Book& b,Contract& j,Officer& c,bool quiet=false){
    if(j.result!=Result::Taken || j.runner!=c.id || !possible(a,j) || !c.alive || c.job!=j.id)return false;
    auto* w=a.worlds.get(j.at);
    if(!w || w->star!=c.star || (c.id==a.player && !a.docked(w)))return false;
    if(j.kind==Job::Raid || j.kind==Job::Smuggle || j.kind==Job::Delivery || j.kind==Job::Humanitarian)return false;
    if(j.kind==Job::Defense || j.kind==Job::War){
        if(c.id==a.player && !c.armed && c.xp[2]==0)return false;
        if(c.id!=a.player && c.armed==0)return false;
    }
    if(!finish(a,b,j,Result::Done,c.id))return false;
    if(j.kind==Job::Defense){cap(w->colony.damage,-20);cap(w->colony.defenders,1,64);}
    if(j.kind==Job::War){cap(w->colony.damage,12);cap(w->colony.defenders,-1,64);}
    if(j.kind==Job::Survey && !quiet)b.record(Cause::Discovery,c.id,w->id,w->habitat,Scope::Local);
    if(j.kind==Job::Recovery && !quiet)b.record(Cause::Relic,c.id,w->id,1,Scope::Local);
    return true;
}
inline void contractStep(Atlas& a,Book& b){
    int open=0;
    for(auto& j:a.jobs)if(j.active()){
        if(!possible(a,j) || (j.result==Result::Taken && (!a.crew.get(j.runner) || !a.crew.get(j.runner)->alive))){
            finish(a,b,j,Result::Recalled);continue;
        }
        if(j.due<=b.turn){finish(a,b,j,j.result==Result::Taken?Result::Failed:Result::Recalled);continue;}
        if(j.result==Result::Open)++open;
    }
    if(open>=10 || !a.powers.size || !a.worlds.size)return;
    for(int attempt=0;attempt<12;attempt++){
        auto* e=attempt==0?a.faction(a.origin):&a.powers[b.roll(a.powers.size)];
        if(!e || !e->alive || !e->known || e->grox || e->treasury<400)continue;
        auto& w=a.worlds[b.roll(a.worlds.size)];
        if(!w.known || !w.usable())continue;
        Job kind=w.event.live()?Job::Humanitarian:a.atWar(e->id,w.owner)?Job::War:
            w.owner==e->id && (w.colony.damage || a.war(e->id))?Job::Defense:
            w.owner!=None && w.store.on && w.store.open && b.roll(3)==0?Job::Delivery:
            w.wildlife?Job::Survey:Job(b.roll(2)?Job::Recovery:Job::Survey);
        int pay=kind==Job::War?1100:kind==Job::Delivery?1200:kind==Job::Humanitarian?940:400+int(b.roll(5))*80;
        if(issue(a,b,*e,w,kind,pay))return;
    }
}
inline Officer* independent(Atlas& a,Empire& parent,Id at,Book& b){
    if(a.crew.full() || !parent.alive || !a.stars.get(at))return nullptr;
    auto* c=a.crew.add(a.next());if(!c)return nullptr;
    c->birth=parent.id;c->star=at;c->craft=parent.craft;c->look=parent.species;
    c->wealth=1300+int(b.roll(2101));c->skill=1+int(b.roll(5));c->armed=int(b.roll(3));c->moveAt=b.turn+4;
    return c;
}
inline void fallen(Atlas& a,Officer& c,Book& b){
    if(!c.alive || c.id==a.player)return;
    if(auto* j=a.jobs.get(c.job))if(!finish(a,b,*j,Result::Recalled))return;
    if(a.known(c.id))a.publish(b,Cause::Loss,c.id,None,c.contracts,c.id);
    c.alive=0;c.assignment=None;c.hire=0;c.serves=None;c.pilot=0;c.loss=1;
}
inline void rivals(Atlas& a,Book& b){
    if(a.crew.size<12 && a.system!=None && b.turn%2==0){
        auto* place=a.where();auto* e=place?a.faction(place->empire):nullptr;
        if(!e)e=a.birthplace();
        if(e && !e->grox)independent(a,*e,a.system,b);
    }
    if(!a.crew.size)return;
    for(auto& c:a.crew){
        if(c.id==a.player || !c.alive || c.hire || c.assignment!=None || c.pilot || c.moveAt>b.turn)continue;
        c.moveAt=b.turn+4+unsigned(b.roll(3));
        if(c.wealth>2500 && c.armed<5 && a.post(b,c.id,None,1150,Bill::Ship))++c.armed;
        auto* j=a.jobs.get(c.job);
        if(!j){
            Contract* chosen=nullptr;
            int value=-1;
            for(auto& job:a.jobs)if(job.result==Result::Open && job.kind!=Job::Smuggle && job.kind!=Job::Raid &&
                job.kind!=Job::Delivery && job.kind!=Job::Humanitarian && job.due>b.turn+5 && possible(a,job)){
                if((job.kind==Job::War || job.kind==Job::Defense) && !c.armed)continue;
                auto* w=a.worlds.get(job.at);
                if(!w || !w->known)continue;
                int bid=job.reward-int(low(500.f,distance(a,w->star,c.star)*5));
                if(bid>value){chosen=&job;value=bid;}
            }
            if(chosen)accept(a,b,*chosen,c);
            continue;
        }
        auto* w=a.worlds.get(j->at);
        if(!w || !possible(a,*j)){finish(a,b,*j,Result::Recalled);continue;}
        if(j->kind==Job::War && int(b.roll(100))<high(1,18-c.skill-2*c.armed)){
            fallen(a,c,b);continue;
        }
        if(c.star!=w->star){c.star=w->star;continue;}
        arrive(a,b,*j,c,true);
    }
}
struct RivalScene {
    struct Actor {Id id=None,noun=None,system=None;};
    Actor nearby[5]{};
    static Vessel* locate(Id noun){return nations::find<Vessel>(noun);}
    void dismiss(Actor& slot){
        if(inSpace() && slot.noun!=None)if(auto* raw=locate(slot.noun)){
            cGameDataUFOPtr hold=raw;
            if(raw!=avatar()){
                nations::erase(Space::Get()->mNPC_UFOs,raw);
                if(!raw->mbIsDestroyed)GameNounManager.DestroyInstance(raw);
            }
        }
        slot=Actor{};
    }
    void leave(){for(auto& it:nearby)dismiss(it);}
    void update(Atlas& a,Book& b){
        if(!stable())return;
        auto* player=avatar();
        for(auto& slot:nearby)if(slot.id!=None){
            auto* c=a.crew.get(slot.id);auto* raw=locate(slot.noun);
            if(!c || !c->alive || c->star!=a.system || slot.system!=a.system || a.context!=1 || c->hire || c->assignment!=None){
                dismiss(slot);continue;
            }
            if(!raw){slot=Actor{};continue;}
            if(raw->mHealthPoints<=0){fallen(a,*c,b);dismiss(slot);}
        }
        if(!player || a.context!=1)return;
        for(auto& c:a.crew)if(c.star==a.system && c.alive && c.id!=a.player && c.assignment==None && !c.hire && !c.pilot){
            bool exists=false;Actor* slot=nullptr;
            for(auto& it:nearby){if(it.id==c.id)exists=true;if(!slot && it.id==None)slot=&it;}
            if(exists || !slot || !workshop::available(c.craft))continue;
            auto* owner=native(a.faction(c.birth));if(!owner || a.atWar(c.birth,a.origin))continue;
            auto* ship=Simulator::SpawnUFO(Simulator::UfoType::SecurityDrone,owner->GetEmpireID(),workshop::resource(c.craft));
            if(!ship || ship==player)continue;
            V spot=crgame::v(player->mPosition)+V{float(18+3*(slot-nearby)),12.f,2.f};
            ship->SetPosition(crgame::vectorOf(spot));ship->mDestination=ship->mPosition;ship->mNextPosition=ship->mPosition;
            if(!nations::contains(Space::Get()->mNPC_UFOs,ship))Space::Get()->mNPC_UFOs.push_back(ship);
            *slot={c.id,ship->mID,c.star};break;
        }
    }
};
}
