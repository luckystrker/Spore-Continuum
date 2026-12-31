#pragma once
namespace offline::politics {
using namespace galaxy;
inline void ballot(){
    auto d=world();auto& s=d->galaxy;auto& b=d->book;prepareAge(s,b);
    auto& h=s.age.house;auto& leader=s.powers[0];auto& one=s.powers[1];auto& two=s.powers[2];auto& other=s.powers[4];
    EXPECT(!enrollMember(s,b,one,true));
    EXPECT(enrollMember(s,b,leader,true) && h.leader==leader.id);
    EXPECT(!enrollMember(s,b,leader,true) && !enrollMember(s,b,s.powers[3],false));
    EXPECT(enrollMember(s,b,one,false));
    EXPECT(!openPoll(s,b,leader.id,TreatyLaw::Sanction,one.id));
    EXPECT(openPoll(s,b,leader.id,TreatyLaw::Passage));
    EXPECT(!openPoll(s,b,one.id,TreatyLaw::Union));
    EXPECT(vote(s,leader.id,true) && !vote(s,leader.id,true));
    EXPECT(!countPoll(s,b));
    EXPECT(enrollMember(s,b,two,false));
    EXPECT(!vote(s,two.id,true) && vote(s,one.id,false));
    EXPECT(countPoll(s,b) && h.result<0 && !h.commerce && !countPoll(s,b));
    auto pass=[&](TreatyLaw law,Id whom=None){
        EXPECT(openPoll(s,b,leader.id,law,whom));
        EXPECT(vote(s,leader.id,true) && vote(s,one.id,true));
        EXPECT(!countPoll(s,b));
        EXPECT(vote(s,two.id,false) && countPoll(s,b) && h.result==1);
        EXPECT(d->valid());
    };
    pass(TreatyLaw::Passage);
    EXPECT(h.commerce && one.passage && leader.passage && two.passage && !other.passage);
    pass(TreatyLaw::Sanction,other.id);
    EXPECT(!accessible(s,s.worlds[4],leader.id) && !enrollMember(s,b,other,false));
    pass(TreatyLaw::Sanction,other.id);
    EXPECT(accessible(s,s.worlds[4],leader.id));
    pass(TreatyLaw::Union);
    EXPECT(h.united && h.size(true)==2 && !charterExit(s,b,two.id));
    EXPECT(charterExit(s,b,leader.id) && !h.united && !charterExit(s,b,leader.id));
    EXPECT(h.includes(leader.id) && h.size()==3 && h.size(true)==1);
    EXPECT(openPoll(s,b,one.id,TreatyLaw::Defense));
    EXPECT(vote(s,one.id,true) && vote(s,two.id,true));
    EXPECT(leaveHouse(s,b,one.id) && !enrollMember(s,b,one,false));
    b.turn=h.until;EXPECT(countPoll(s,b) && h.result<0 && !h.defense);
    EXPECT(leaveHouse(s,b,leader.id) && h.leader==two.id && h.size()==1 && !h.commerce);
    EXPECT(!one.passage && !leader.federation && !two.passage && d->valid());
}
inline void crisis(){
    auto d=world();auto& s=d->galaxy;auto& b=d->book;prepareAge(s,b);
    auto& home=s.worlds[0];auto& colony=s.worlds[5];auto& age=s.age;
    auto& blockade=age.waves[int(Danger::Blockade)];auto& blight=age.waves[int(Danger::Blight)];
    EXPECT(!outbreak(s,b,blockade,colony));
    blockade.allowed=blight.allowed=1;
    EXPECT(!outbreak(s,b,blockade,home));
    EXPECT(outbreak(s,b,blockade,colony) && !accessible(s,colony,s.origin));
    EXPECT(!outbreak(s,b,blight,colony) && !outbreak(s,b,blockade,colony));
    Nav n;int money=s.accounts.personal;
    reinforce(s,b,blockade,n);reinforce(s,b,blockade,n);
    EXPECT(s.accounts.personal==money-950 && blockade.contributed && blockade.risk==31);
    colony.colony.defenders=9;
    for(int t=0;t<20 && blockade.ongoing;++t){++b.turn;b.second=b.turn*5;riskTurn(s,b);EXPECT(d->valid());}
    EXPECT(!blockade.ongoing && !colony.store.blockade && age.success==1 && age.savedLives==1 && blockade.history==1);
    EXPECT(accessible(s,colony,s.origin));
    resolveDanger(s,b,blockade,true);
    EXPECT(age.success==1 && age.savedLives==1);
    blockade.allowed=0;
    EXPECT(outbreak(s,b,blight,colony));
    s.powers[0].automatic=0;colony.colony.use=Service::Science;
    int treasury=s.powers[0].treasury;
    for(int t=0;t<22 && blight.ongoing;++t){++b.turn;riskTurn(s,b);}
    EXPECT(!blight.ongoing && age.success==2 && !colony.colony.damage);
    EXPECT(s.powers[0].treasury==treasury && s.accounts.personal==money-950);
    blight.allowed=0;blockade.allowed=1;
    b.turn+=65;EXPECT(outbreak(s,b,blockade,colony));
    blockade.allowed=0;riskTurn(s,b);
    EXPECT(!blockade.ongoing && !colony.store.blockade && blockade.history==1 && d->valid());
}
inline void coalition(){
    auto d=world();auto& s=d->galaxy;auto& b=d->book;prepareAge(s,b);
    auto& p=s.powers[0];auto& gx=s.powers[3];auto& w=s.worlds[6];
    for(auto& nation:s.powers)if(nation.id!=p.id)nation.automatic=0;
    EXPECT(!locate(s,s.worlds[3]) && !locate(s,s.worlds[0]));
    w.owned=1;w.owner=s.host(&w)->empire=s.grox;w.habitat=0;
    auto* outpost=locate(s,w);EXPECT(outpost && d->valid());if(!outpost)return;
    EXPECT(locate(s,w)==outpost && s.front.hubs.size==1);
    auto* fleet=commission(s,b,p,true);EXPECT(fleet && d->valid());if(!fleet)return;
    EXPECT(!advanceCoalition(s,b,*outpost) && !s.atWar(p.id,gx.id));
    s.front.decision=1;
    auto prev=s.host(&w)->pos;s.host(&w)->pos={750.f,600.f,400.f};
    p.treasury=300;
    EXPECT(consentToWar(s,p) && p.treasury<supplyCost(s,*fleet,w));
    EXPECT(!advanceCoalition(s,b,*outpost) && !s.atWar(p.id,gx.id));
    EXPECT(!s.front.active && !s.front.warSupport && p.treasury==300);
    s.host(&w)->pos=prev;p.treasury=2000;
    int fee=supplyCost(s,*fleet,w);
    EXPECT(!dispatch(s,b,*fleet,Order::Invasion,w,nullptr,false) && p.treasury==2000);
    EXPECT(advanceCoalition(s,b,*outpost) && s.atWar(p.id,gx.id));
    EXPECT(fleet->victim==gx.id && fleet->stage==Engagement::Travel && fleet->due==s.front.arrive);
    EXPECT(s.front.warSupport==1 && p.treasury==2000-fee && d->valid());
    EXPECT(!advanceCoalition(s,b,*outpost) && p.treasury==2000-fee);
    s.front.decision=-1;
    manageAdvance(s,b);
    EXPECT(!s.front.active && !s.front.warSupport && fleet->stage==Engagement::Retreat && fleet->to==s.home);
    narrative::Threads story;
    EXPECT(!settlement(s,b,AccordType::Truce,story));
    s.front.trust=35;
    EXPECT(settlement(s,b,AccordType::Truce,story) && !s.atWar(p.id,gx.id));
    EXPECT(treatyShield(s,p.id,gx.id) && !consentToWar(s,p));
    EXPECT(!agree(s,p,gx,Treaty::War,Motive::Grox,b));
    EXPECT(!settlement(s,b,AccordType::Partners,story) && d->valid());
    auto second=world();auto& t=second->galaxy;auto& clock=second->book;
    t.front.trust=65;t.powers[3].opinion=-80;
    EXPECT(!settlement(t,clock,AccordType::Partners,story));story.solved=1;
    EXPECT(settlement(t,clock,AccordType::Partners,story) && t.ally(t.origin,t.grox));
    EXPECT(t.front.result==AccordType::Partners && !t.powers[3].expand && second->valid());
}
inline void run(){puts("Council, local defences and Grox");ballot();crisis();coalition();}
}
