#pragma once
#include "Harvest.h"
namespace district {
inline Tribe* villageFor(Tribe* t,Id id){return id==t->mPoliticalID?t:live::neighbour(t,id);}
inline void effect(Id a,Id b,bool peace,float magnitude){
    if(!Simulator::cRelationshipManager::Get() || a==None || b==None || a==b)return;
    RelationshipManager.ApplyRelationship(a,b,peace?Simulator::kRelationshipEventTribeGift:Simulator::kRelationshipEventTribeAttack,magnitude);
}
inline int mood(Id a,Id b){
    if(!Simulator::cRelationshipManager::Get() || !RelationshipManager.RelationshipExists(a,b))return 0;
    float raw=RelationshipManager.CalculateRelationship(a,b,true);
    return creature::finite(raw)?int(limit(raw,-100.f,100.f)):0;
}
inline void remember(State& s,Book& b,Tribe* player){
    for(auto& obj:Simulator::GetData<Tribe>()){
        auto* tribe=obj.get();if(tribe==player || !live::alive(tribe) || tribe->mPoliticalID==None)continue;
        auto id=tribe->mPoliticalID;
        auto* p=s.find(id);
        if(tribe->mbDefeated){if(p)p->alive=0;continue;}
        if(!live::settled(tribe))continue;
        V at=crgame::v(tribe->mpHut->mPosition);
        if(!at.pos())continue;
        if(!p){
            if(s.nations>=Villages)continue;
            p=s.folk+s.nations++;p->id=id;p->prosperity=5+int(b.roll(12));p->culture=int(b.roll(16));
            p->relations=mood(id,s.tribe);s.relation(s.tribe,id);
        }
        p->at=at;p->alive=1;
        if(!p->form.ok())for(auto& it:tribe->mTribeMembers)if(live::alive(it.get())){p->form=crgame::key(it->mSpeciesKey);break;}
        if(!p->known){
            bool near=dist(s.home,at)<85.f || mood(s.tribe,id)!=0;
            if(!near)for(auto& adult:player->mTribeMembers)if(live::able(adult.get(),player) && dist(at,location(adult.get()))<28.f){near=true;break;}
            if(near){
                p->known=1;b.record(Cause::Contact,s.tribe,id,0,Scope::Local);
                if(p->form.ok())b.archive.record(b.family.head(),p->form,None,Type::Species,false);
            }
        }
        if(auto* stock=base().partner(id)){
            if(stock->deals>p->gifts){
                int completed=stock->deals-p->gifts;
                p->relations=limit(p->relations+5*completed,-100,100);
                p->known=1;
                b.record(Cause::Trade,s.tribe,id,completed,Scope::Local);
            }
            p->gifts=stock->deals;
        }
    }
}
inline void recall(Dispute& d,Tribe* t){
    auto* tribe=villageFor(t,d.attacker);
    if(tribe && live::citizen(tribe,d.agent)){
        live::Commands(tribe).home(d.agent);
        if(tribe==t)if(auto* person=base().worker(d.agent))person->retry=4200;
    }
    d.agent=d.attacker=None;d.progress=d.taken=0;
}
inline void treaty(Dispute& d,Tribe* me,Book& b,Phase phase,int span){
    if(d.agent!=None)recall(d,me);
    d.state=phase;d.until=b.turn+span;d.guard=None;
    bool positive=phase==Phase::Ally || phase==Phase::Pact || phase==Phase::Truce;
    if(positive){effect(d.left,d.right,true,.45f);effect(d.right,d.left,true,.45f);}
    b.record(positive?Cause::Accord:Cause::Struggle,d.left,d.right,int(phase),Scope::Local);
}
inline Worker* raider(Tribe* t,State& s,Id preferred=None){
    Worker* free=nullptr;
    for(auto& ptr:t->mTribeMembers){
        auto* c=ptr.get();
        if(!live::able(c,t) || live::hasFood(c) || c->mHealthPoints<18 || (c->mGeneralFlags&Simulator::kCreatureFlagIsHungry))continue;
        if(t->mPoliticalID==s.tribe){
            auto* p=base().worker(c->mID);
            if(!p || p->wood || s.duty(c->mID) || p->task!=village::Task::Idle || c->mID==base().ui.pilot)continue;
        }
        bool taken=false;
        for(int i=0;i<s.links;i++)if(s.ties[i].agent==c->mID)taken=true;
        if(taken)continue;
        if(preferred==c->mID)return c;
        if(!free)free=c;
    }
    return free;
}
inline bool strike(State& s,Book& b,Tribe* from,Tribe* to,Id who=None,bool siege=false){
    if(!from || !to || !live::settled(from) || !live::settled(to))return false;
    auto* d=s.relation(from->mPoliticalID,to->mPoliticalID);
    if(!d || d->agent!=None || d->state==Phase::Ally || d->state==Phase::Pact ||
       (d->state==Phase::Truce && b.turn<d->until) || (!siege && to->GetTotalFood()<3))return false;
    auto* c=raider(from,s,who);if(!c || (who!=None && who!=c->mID))return false;
    d->state=siege?Phase::War:Phase::Raid;d->attacker=from->mPoliticalID;d->agent=c->mID;
    d->until=b.turn+(siege?12:7);d->progress=0;d->violation=0;d->taken=to->GetTotalFood();d->guard=None;
    if(siege)c->DoAction(Simulator::kCitizenActionRaidHuts,to->mpHut.get());
    else c->DoAction(Simulator::kCitizenActionRaidFood,to->mpFoodMat.get());
    if(auto* p=base().worker(c->mID))p->retry=59000;
    effect(to->mPoliticalID,from->mPoliticalID,false,siege?1.1f:.6f);
    b.record(Cause::Struggle,from->mPoliticalID,to->mPoliticalID,siege?2:1,Scope::Local);
    return true;
}
inline void intervene(State& s,Book& b,Tribe* me,Dispute& incident){
    if(incident.violation || incident.agent==None)return;
    Id victim=incident.left==incident.attacker?incident.right:incident.left;
    auto* owner=villageFor(me,incident.attacker);
    auto* target=villageFor(me,victim);
    if(!owner || !target)return;
    Worker* thief=live::citizen(owner,incident.agent);
    if(!thief || dist(location(thief),crgame::v(target->mpFoodMat->mPosition))>21)return;
    incident.violation=1;
    for(int i=0;i<s.links;i++){
        auto& alliance=s.ties[i];
        if(alliance.state!=Phase::Ally || (alliance.left!=victim && alliance.right!=victim))continue;
        Id supporter=alliance.left==victim?alliance.right:alliance.left;
        if(supporter==incident.attacker || supporter==s.tribe)continue;
        auto* ally=villageFor(me,supporter);
        if(!ally)continue;
        if(auto* guard=raider(ally,s)){
            guard->DoAction(Simulator::kCitizenActionAttack,thief);
            incident.guard=guard->mID;
            effect(supporter,incident.attacker,false,.7f);
            b.record(Cause::Rescue,supporter,victim,1,Scope::Local);break;
        }
    }
}
inline void peace(State& s,Dispute& d,Tribe* me,Book& b,int span=10){
    if(d.guard!=None)for(int i=0;i<s.nations;i++){
        auto* friendTribe=live::neighbour(me,s.folk[i].id);
        if(friendTribe && live::citizen(friendTribe,d.guard))live::Commands(friendTribe).home(d.guard);
    }
    d.violation=0;treaty(d,me,b,Phase::Truce,span);
}
struct Deal {
    Id to=None,tribe=None;
    int food=0,wood=0,theirs=0,ours=0,seconds=0;
    bool giveFood=false;
    void clear(){*this=Deal{};}
    void quote(State& s,Tribe* t,Partner& whom,Nav& n,bool send){
        clear();
        auto* npc=live::neighbour(t,whom.id);auto* goods=base().partner(whom.id);
        auto* d=s.relation(s.tribe,whom.id);
        if(!npc || !d || !goods || goods->wait || live::conflict(t,npc) || d->state==Phase::War || d->state==Phase::Raid){n.failed();return;}
        to=whom.id;tribe=s.tribe;ours=t->GetTotalFood();theirs=npc->GetTotalFood();
        auto rate=village::price(*goods,theirs,send);
        food=rate.food;wood=rate.wood;giveFood=send;
        if(s.coastReady && s.met && s.exchange.pos() && s.meeting){
            auto* envoy=live::citizen(t,s.assembly);
            if(envoy && dist(location(envoy),s.exchange)<8){
                if(send)food=high(1,food-1);
                else ++food;
            }
        }
        if(s.culture.way==Way::Traders){if(send)++wood;else wood=high(1,wood-1);}
        seconds=15;whom.known=1;n.say(L"Условия действуют 15 секунд",L"Offer valid for 15 seconds");
    }
    void accept(State& s,Book& b,Tribe* t,Partner& other,Nav& n){
        if(!seconds || to!=other.id || tribe!=s.tribe){n.missing();return;}
        auto* npc=live::neighbour(t,to);auto* p=base().partner(to);
        auto* link=s.relation(s.tribe,to);
        if(!npc || !link || !p || p->wait || live::conflict(t,npc) || (npc->GetTotalFood()<12)!=(theirs<12) ||
           (npc->GetTotalFood()>22)!=(theirs>22) || link->state==Phase::War || link->state==Phase::Raid){
            clear();n.say(L"Условия изменились",L"Terms changed");return;
        }
        if(giveFood && !allow(t,food,n))return;
        auto& m=base();
        if((giveFood && (p->wood<wood || m.s.wood+wood>village::MaxWood)) ||
          (!giveFood && (m.availableWood()<wood || p->wood+wood>18 || npc->GetTotalFood()<food+5))){
            n.say(L"Не хватает свободных запасов",L"Not enough unreserved stock");return;
        }
        int df=giveFood?-food:food,dw=giveFood?wood:-wood;
        live::Commands command(t);
        if(!command.exchange(to,df)){clear();n.failed();return;}
        if(giveFood)m.ui.overrideMs=0;
        p->wood-=dw;m.s.wood+=dw;p->deals++;m.s.trades++;
        p->wait=s.culture.learned(Knowledge::Agreements)?17000:30000;
        updateFood(t);command.goodwill(other.id);
        if(other.agreement==1){other.agreement=0;other.relations=limit(other.relations+7,-100,100);}
        if(p->deals>=2 && link->state==Phase::Peace)treaty(*link,t,b,Phase::Pact,32);
        clear();n.ok();
    }
};
inline void offerPeace(State& s,Book& b,Tribe* me,Partner& p,bool allies,Nav& n){
    auto* npc=live::neighbour(me,p.id);if(!npc){n.failed();return;}
    auto* d=s.relation(s.tribe,p.id);
    if(!d || d->state==Phase::Ally){n.failed();return;}
    if(allies){
        if((p.relations<15 && mood(p.id,s.tribe)<30) || d->state==Phase::War || d->state==Phase::Raid){
            n.say(L"Сначала нужен мир и доверие",L"Peace and trust are required");return;
        }
        treaty(*d,me,b,Phase::Ally,0);p.coalition=1;
    }else{
        if(d->state==Phase::Truce && b.turn<d->until){n.busy();return;}
        if(d->state==Phase::Peace && !live::conflict(me,npc)){treaty(*d,me,b,Phase::Pact,18);}
        else peace(s,*d,me,b);
        p.relations=high(0,p.relations);
    }
    p.known=1;n.ok();
}
inline void donate(State& s,Book& b,Tribe* me,Partner& p,Nav& n){
    auto* target=live::neighbour(me,p.id);
    auto* stock=base().partner(p.id);
    if(!target || !stock || stock->wait){n.busy();return;}
    if(!allow(me,4,n))return;
    auto change=live::Commands::foodOperation();
    if(!change){n.failed();return;}
    auto transfer=village::transfer(me,target,4,change);
    if(transfer!=village::StockResult::Applied){
        if(transfer==village::StockResult::CheckFailed)profile::mark("stock-error");
        n.failed();return;
    }
    me->UpdateFoodVisuals(-4);target->UpdateFoodVisuals(4);
    updateFood(me);base().ui.overrideMs=0;stock->wait=18000;
    p.known=1;p.relations=limit(p.relations+10,-100,100);
    effect(p.id,s.tribe,true,.6f);s.culture.count(Way::Traders);
    b.record(Cause::Trade,s.tribe,p.id,-4,Scope::Local);n.ok();
}
inline void neighbours(State& s,Book& b,Tribe* me){
    for(int i=0;i<s.links;i++){
        Dispute& d=s.ties[i];
        if(d.state==Phase::Peace || d.state==Phase::Ally)continue;
        if(d.state==Phase::Truce || d.state==Phase::Pact){
            if(d.until && b.turn>=d.until)d.state=Phase::Peace;
            continue;
        }
        auto* from=villageFor(me,d.attacker);
        auto* to=villageFor(me,d.attacker==d.left?d.right:d.left);
        if(from && to && live::citizen(from,d.agent) && d.until>b.turn){
            ++d.progress;intervene(s,b,me,d);
            if(d.state!=Phase::Raid || !d.violation || to->GetTotalFood()>=d.taken)continue;
            b.record(Cause::Loss,to->mPoliticalID,d.attacker,d.taken-to->GetTotalFood(),Scope::Local);
        }
        peace(s,d,me,b,7+int(b.roll(6)));
    }
    if(!s.nations)return;
    auto& p=s.folk[b.turn%unsigned(s.nations)];
    auto* from=live::neighbour(me,p.id);
    if(!from || !p.alive)return;
    int food=from->GetTotalFood();
    cap(p.prosperity,food>8?2:-1);
    cap(p.culture,1+int(food>9)+int(p.coalition!=0));
    if(p.culture>=76 && !p.city){
        p.city=1;p.cityId=mix(p.id,0xc17a113);
        b.record(Cause::Structure,p.id,p.cityId,1,Scope::Local);
    }
    if(p.agreement && b.turn>=unsigned(p.due)){p.agreement=0;p.relations=limit(p.relations-2,-100,100);}
    if(!p.agreement && food<12){p.agreement=1;p.due=int(b.turn+12);}
    auto* playerTie=s.relation(s.tribe,p.id);
    if(b.turn<s.lastPatrol+4 || !playerTie)return;
    float best=-1000000.f;
    Tribe* chosen=nullptr;
    for(int i=0;i<s.nations;i++){
        auto& q=s.folk[i];if(!q.alive || q.id==p.id)continue;
        auto* other=live::neighbour(me,q.id);
        if(!other)continue;
        auto* rel=s.relation(p.id,q.id);
        if(!rel || rel->state==Phase::Raid || rel->state==Phase::War || rel->state==Phase::Truce)continue;
        float score=other->GetTotalFood()-food-dist(p.at,q.at)*.06f+float(mood(p.id,q.id))*.15f;
        if(score>best){best=score;chosen=other;}
    }
    if(!chosen){
        if(food<6 && playerTie->state==Phase::Peace && (p.relations<0 || live::conflict(me,from)) &&
            me->GetTotalFood()>=base().s.reserve+8 && strike(s,b,from,me))s.lastPatrol=b.turn;
        return;
    }
    auto* edge=s.relation(p.id,chosen->mPoliticalID);
    if(!edge)return;
    int affinity=mood(p.id,chosen->mPoliticalID);
    if(affinity<-28 && food<10 && strike(s,b,from,chosen)){s.lastPatrol=b.turn;return;}
    if(edge->state==Phase::Pact && affinity>20){treaty(*edge,me,b,Phase::Ally,0);return;}
    auto* mine=base().partner(p.id);auto* their=base().partner(chosen->mPoliticalID);
    auto change=live::Commands::foodOperation();
    if(change && mine && their && mine->wood>=2 && their->wood<=16 && food+5<chosen->GetTotalFood() && !mine->wait && !their->wait){
        auto result=village::transfer(chosen,from,3,change);
        if(result==village::StockResult::Applied){
            mine->wood-=2;their->wood+=2;mine->wait=their->wait=20000;
            chosen->UpdateFoodVisuals(-3);from->UpdateFoodVisuals(3);
            effect(p.id,chosen->mPoliticalID,true,.2f);
            if(edge->state==Phase::Peace)treaty(*edge,me,b,Phase::Pact,15);
            b.record(Cause::Trade,chosen->mPoliticalID,p.id,3,Scope::Local);
        }else if(result==village::StockResult::CheckFailed)profile::mark("stock-error");
    }
}
}
