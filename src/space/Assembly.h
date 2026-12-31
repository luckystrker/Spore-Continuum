#pragma once
#include "Grox.h"
namespace galaxy {
inline void applyLaws(State& s){
    auto& h=s.age.house;
    for(auto& e:s.powers){
        e.federation=h.includes(e.id);e.restricted=e.id==h.ban;
        e.passage=e.federation && h.commerce;
    }
}
inline Membership* enrollMember(State& s,Book& b,Empire& e,bool founder){
    auto& h=s.age.house;
    if(!e.alive || !e.known || e.grox || h.includes(e.id) || e.capital==None || e.successor!=None)return nullptr;
    auto* entry=h.members.get(e.id);
    if(entry && entry->until>b.turn)return nullptr;
    if(founder){if(h.size() || !s.rules(e.id))return nullptr;}
    else{
        auto* leader=s.faction(h.leader);
        if(!leader || !h.includes(leader->id) || s.atWar(e.id,leader->id) ||
           (!s.rules(e.id) && e.opinion<18 && !s.ally(e.id,leader->id)) || e.id==h.ban)return nullptr;
        for(auto& other:h.members)if(other.active && s.atWar(other.id,e.id))return nullptr;
    }
    if(!entry)entry=h.members.add(e.id);
    if(!entry)return nullptr;
    if(founder)h.leader=e.id;
    entry->active=1;entry->since=b.turn;entry->vote=entry->eligible=entry->treaty=0;
    entry->capital=e.capital;entry->people=e.species;entry->founder=founder;
    applyLaws(s);s.publish(b,Cause::Union,e.id,e.capital,1,s.next());return entry;
}
inline bool leaveHouse(State& s,Book& b,Id id,bool exile=false){
    auto& a=s.age.house;auto* m=a.members.get(id);
    if(!m || !m->active || (exile && (id==a.leader || !s.rules(a.leader))))return false;
    m->active=m->treaty=m->eligible=0;m->vote=0;m->until=b.turn+(exile?32:8);
    if(a.leader==id){
        auto* successor=a.members.cycle(id,1,[&](Membership& x){return x.active && s.faction(x.id);});
        a.leader=ptrId(successor);
    }
    if(a.size()<2){
        a.pending=0;a.ban=None;a.defense=a.commerce=0;
    }
    if(a.size(true)<2)a.united=0;
    applyLaws(s);
    s.publish(b,Cause::Union,id,m->capital,exile?-2:-1,s.next());return true;
}
inline bool openPoll(State& s,Book& b,Id proposer,TreatyLaw what,Id target=None){
    auto& h=s.age.house;
    if(h.pending || !h.includes(proposer) || h.size()<2 || h.ballot==0xfffffffeu)return false;
    if(what==TreatyLaw::Sanction){
        auto* e=s.faction(target);
        if(!e || !e->known || h.includes(target) || target==proposer)return false;
    }else target=None;
    h.initiator=proposer;h.target=target;h.law=what;h.until=b.turn+10;h.opened=b.turn;
    h.pending=1;h.total=h.size();h.result=h.yes=h.no=0;++h.ballot;
    for(auto& x:h.members){x.vote=0;x.eligible=x.active;x.proposed=h.ballot;}
    return true;
}
inline bool vote(State& s,Id whom,bool yes){
    auto& h=s.age.house;auto* m=h.members.get(whom);
    if(!h.pending || !m || !m->active || !m->eligible || m->vote || m->proposed!=h.ballot)return false;
    m->vote=yes?1:-1;return true;
}
inline bool decideVote(State& s,Membership& x,Empire& e){
    auto& h=s.age.house;
    if(h.law==TreatyLaw::Sanction){
        auto* target=s.faction(h.target);if(!target)return false;
        if(h.ban==target->id)return !s.atWar(e.id,target->id);
        return !s.ally(e.id,target->id) && (s.atWar(e.id,target->id) || target->wanted>=20 || target->opinion< -15);
    }
    if(h.law==TreatyLaw::Union)return e.opinion>=35 || (s.ally(e.id,h.leader) && e.opinion>=12);
    if(h.law==TreatyLaw::Defense)return h.defense?(e.doctrine==Doctrine::Develop && !s.war(e.id)):e.opinion>=20 || s.war(e.id);
    return h.commerce?e.opinion< -5:e.opinion>=5;
}
inline bool countPoll(State& s,Book& b){
    auto& h=s.age.house;if(!h.pending)return false;
    h.yes=h.no=0;
    for(auto& x:h.members)if(x.active && x.eligible && x.proposed==h.ballot){
        if(x.vote==1)++h.yes;else if(x.vote<0)++h.no;
    }
    if(h.yes+h.no<h.total && b.turn<h.until)return false;
    h.pending=0;h.result=h.yes>h.total/2 && h.includes(h.initiator)?1:-1;
    if(h.result>0){
        switch(h.law){
        case TreatyLaw::Sanction:
            if(!s.faction(h.target) || h.includes(h.target))h.result=-1;
            else h.ban=h.ban==h.target?None:h.target;
            break;
        case TreatyLaw::Defense:h.defense=!h.defense;break;
        case TreatyLaw::Passage:h.commerce=!h.commerce;break;
        case TreatyLaw::Union:
            for(auto& x:h.members)if(x.active && x.eligible && x.vote==1)x.treaty=1;
            h.united=h.size(true)>=2;
            break;
        }
    }
    applyLaws(s);h.last=s.next();
    s.publish(b,Cause::Union,h.initiator,None,h.result*(int(h.law)+1),h.last);
    return true;
}
inline bool charterExit(State& s,Book& b,Id empire){
    auto& h=s.age.house;auto* m=h.members.get(empire);
    if(!m || !m->active || !m->treaty || !s.rules(empire))return false;
    m->treaty=0;h.united=h.size(true)>=2;
    s.publish(b,Cause::Union,empire,m->capital,-3,s.next());return true;
}
inline void govern(State& s,Book& b){
    auto& h=s.age.house;
    for(auto& m:h.members)if(m.active){
        auto* e=s.powers.get(m.id);if(!e || !e->alive){leaveHouse(s,b,m.id);continue;}
        if(!s.rules(e->id) && e->opinion< -22 && b.turn>=m.since+10){leaveHouse(s,b,m.id);continue;}
        if(h.pending && b.turn>h.opened && !s.rules(e->id) && !m.vote)vote(s,e->id,decideVote(s,m,*e));
        if((h.defense || m.treaty) && b.turn%6==0 && !s.rules(e->id) && e->treasury>=500){
            for(auto& peer:h.members)if(peer.active && peer.id!=e->id &&
                (h.defense || peer.treaty) && s.war(peer.id) && !s.atWar(peer.id,e->id)){
                if(s.post(b,e->id,peer.id,140,Bill::Law))break;
            }
        }
        if(m.treaty && b.turn%12==0 && e->science>10){
            for(auto& peer:h.members)if(peer.treaty && peer.id!=m.id)
                if(auto* other=s.faction(peer.id))if(other->science<e->science)cap(other->science,1,100000000);
        }
    }
    if(h.ban!=None && !s.faction(h.ban)){h.ban=None;applyLaws(s);}
    if(h.pending)countPoll(s,b);
}
inline const wchar_t* proposal(const Assembly& h,TreatyLaw which,Id who,Nav& n){
    switch(which){
    case TreatyLaw::Passage:return h.commerce?n.t(L"Отменить общий рынок",L"End common market"):n.t(L"Открыть общий рынок",L"Open common market");
    case TreatyLaw::Sanction:return h.ban!=None && h.ban==who?n.t(L"Снять санкции",L"Lift sanctions"):n.t(L"Ввести санкции",L"Apply sanctions");
    case TreatyLaw::Defense:return h.defense?n.t(L"Отменить помощь",L"End mutual aid"):n.t(L"Взаимопомощь",L"Mutual aid");
    default:return n.t(L"Общий союз",L"Galactic union");
    }
}
}
