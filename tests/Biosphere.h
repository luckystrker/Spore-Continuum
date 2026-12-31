#pragma once
namespace offline {
namespace lab {
using namespace galaxy;
inline Kind& kind(State& s,Feeding diet,int index){
    auto* k=s.life.catalog.add(s.next());
    k->diet=diet;k->roles=1<<int(diet);k->asset={10000u+index,2,1};k->owned=1;
    name(k->label,index==0?L"Algae":index==1?L"Жвачник":L"Волк");
    EXPECT(k->valid());return *k;
}
inline void nursery(){
    auto data=world();auto& s=data->galaxy;auto& b=data->book;auto& w=s.worlds[6];
    auto& l=s.life;auto& v=*s.navy.flying();
    auto& flora=kind(s,Feeding::Plant,0);auto& grazer=kind(s,Feeding::Grazer,1);auto& wolf=kind(s,Feeding::Hunter,2);
    EXPECT(scanLookup(s,grazer.asset)==&grazer);
    EXPECT(!branch(s,b,grazer,Niche::Reef,grazer.diet,false));
    EXPECT(!branch(s,b,wolf,Niche::Polar,Feeding::Grazer,false));
    EXPECT(branch(s,b,grazer,Niche::Desert,grazer.diet,false));
    auto branchId=l.choice;
    EXPECT(branch(s,b,grazer,Niche::Desert,grazer.diet,false) && l.choice==branchId && l.catalog.size==4);
    EXPECT(scanLookup(s,grazer.asset)==&grazer);
    Nursery job;
    EXPECT(job.arrange(s,w,v,true)==NurseryIssue::Chain);
    l.choice=wolf.id;
    EXPECT(job.arrange(s,w,v,false)==NurseryIssue::Food);
    l.choice=flora.id;
    EXPECT(job.arrange(s,w,v,false)==NurseryIssue::NoSample);
    l.group=3;l.roster[0]=wolf.id;l.roster[1]=grazer.id;l.roster[2]=flora.id;
    int start=s.accounts.personal;s.accounts.personal=539;
    EXPECT(job.arrange(s,w,v,true)==NurseryIssue::Money);
    s.accounts.personal=start;
    EXPECT(job.arrange(s,w,v,true)==NurseryIssue::Clear);
    EXPECT(job.cost==540 && job.species[0]==flora.id && job.species[1]==grazer.id && job.species[2]==wolf.id);
    // A native call can fail after modifying one species. Keep the successful
    // change, refund only the rest, and do not duplicate it on the next press.
    int tries=0;
    EXPECT(!job.enact(s,w,v,b,[&](Kind&,V){return ++tries==1;}));
    EXPECT(tries==2 && job.done==1 && aliveHere(s,w,flora) && l.herds.size==1);
    EXPECT(s.accounts.personal==start-180);
    EXPECT(!job.enact(s,w,v,b,[](Kind&,V){return true;}));
    EXPECT(job.arrange(s,w,v,true)==NurseryIssue::Clear && job.already==1 && job.cost==360);
    EXPECT(job.enact(s,w,v,b,[](Kind&,V){return true;}));
    EXPECT(job.arrange(s,w,v,true)==NurseryIssue::Already);
    EXPECT(l.herds.size==3 && s.accounts.personal==start-540);
    for(int tick=0;tick<45;tick++){
        ++b.turn;b.second+=5;upwell(s,b);
        EXPECT(data->valid());
    }
    EXPECT(l.society(w.id) && l.society(w.id)->level==Bloom::Tribes);
    auto& outsider=s.worlds[7];
    EXPECT(createHerd(s,b,outsider,wolf,2,false));
    ++b.turn;upwell(s,b);
    EXPECT(l.population(outsider.id,wolf.id)->extinct && !aliveHere(s,outsider,wolf));
    EXPECT(l.catalog.get(wolf.id)==&wolf && data->valid());
    EXPECT(bench(s)==v.id && replicate(s,b,v,wolf,v.id));
    auto& cargo=*s.navy.ships.add(s.next());
    cargo.at=s.system;cargo.owner=s.player;cargo.hull=Hull::Carrier;
    EXPECT(!moveSpecimen(s,v,cargo,wolf.id));
    s.navy.aboard=cargo.id;
    EXPECT(moveSpecimen(s,v,cargo,wolf.id) && v.hold.sample(wolf.id)<0);
    EXPECT(!moveSpecimen(s,v,cargo,wolf.id) && cargo.hold.sample(wolf.id)>=0);
    for(int i=0;i<12;++i)EXPECT(replicate(s,b,v,flora,v.id));
    int paid=s.accounts.personal;
    EXPECT(!replicate(s,b,v,wolf,v.id) && s.accounts.personal==paid);
    EXPECT(!moveSpecimen(s,cargo,v,wolf.id) && cargo.hold.sample(wolf.id)>=0);
    v.hold=Hold{};EXPECT(l.catalog.get(flora.id) && replicate(s,b,v,flora,v.id));
    l.choice=flora.id;
    EXPECT(job.arrange(s,outsider,v,false)==NurseryIssue::Clear);
    EXPECT(!job.enact(s,outsider,v,b,[](Kind&,V){return false;}));
    EXPECT(v.hold.sample(flora.id)>=0 && !aliveHere(s,outsider,flora));
    EXPECT(job.enact(s,outsider,v,b,[](Kind&,V){return true;}));
    EXPECT(v.hold.sample(flora.id)<0 && aliveHere(s,outsider,flora));
    EXPECT(data->valid());
}
inline void climateOrder(){
    auto data=world();auto& s=data->galaxy;auto& b=data->book;auto& w=s.worlds[5];
    int money=s.accounts.personal;
    EXPECT(!enroll(s,w,b,climate(w)) && !enroll(s,w,b,{1.9f,0.f}));
    EXPECT(s.accounts.personal==money);
    EXPECT(enroll(s,w,b,{.8f,.2f}));
    auto* task=s.life.work(w.id);EXPECT(task && s.accounts.personal==money-3500);
    if(!task)return;
    Id receipt=task->receipt;
    auto change=[&](ClimatePair c){w.heat=c.heat;w.air=c.air;return true;};
    EXPECT(!advanceProject(s,w,*task,b,false,change));
    ++b.second;EXPECT(advanceProject(s,w,*task,b,false,change));
    ++b.second;EXPECT(!advanceProject(s,w,*task,b,true,change) && task->hand && !task->running);
    EXPECT(enroll(s,w,b,{.4f,.7f}));
    ++b.second;w.heat=.2f;
    EXPECT(!advanceProject(s,w,*task,b,false,change) && !task->running);
    EXPECT(enroll(s,w,b,{.3f,.6f}));
    EXPECT(s.accounts.personal==money-3500 && task->receipt==receipt);
    for(int i=0;i<40 && task->running;++i){
        ++b.second;EXPECT(advanceProject(s,w,*task,b,false,change));
        EXPECT(!advanceProject(s,w,*task,b,false,change));
    }
    EXPECT(task->complete && task->stable==4 && task->target.near(climate(w)));
    EXPECT(enroll(s,w,b,{.61f,.41f}) && task->receipt!=receipt);
    EXPECT(s.accounts.personal==money-7000);
    auto& foreign=s.powers[1];w.owner=foreign.id;s.host(&w)->empire=foreign.id;
    ++b.second;EXPECT(!advanceProject(s,w,*task,b,false,change) && !task->running);
    int opinion=foreign.opinion;
    EXPECT(enroll(s,w,b,{.4f,.5f}));
    for(int i=0;i<15 && task->running;++i){++b.second;EXPECT(advanceProject(s,w,*task,b,false,change));}
    EXPECT(task->complete && foreign.opinion==opinion-12);
    witness(s,w,b,12,task->receipt);
    EXPECT(foreign.opinion==opinion-12);
    EXPECT(data->valid());
}
inline void intelligent(){
    auto data=world();auto& s=data->galaxy;auto& b=data->book;auto& w=s.worlds[6];
    auto& flora=kind(s,Feeding::Plant,0);auto& grazer=kind(s,Feeding::Grazer,1);
    EXPECT(!beginCulture(s,b,w,flora,false));EXPECT(!beginCulture(s,b,s.worlds[0],grazer,false));
    EXPECT(createHerd(s,b,w,flora,22,true));
    auto* c=beginCulture(s,b,w,grazer,false);
    EXPECT(c && !beginCulture(s,b,w,grazer,false));if(!c)return;
    auto& a=*c;int count=0;a.monolith=1;
    auto found=[&]()->Empire*{
        if(++count==1)return nullptr;
        auto* e=s.powers.add(s.next());e->known=1;e->species=grazer.asset;
        s.host(&w)->empire=w.owner=e->id;return e;
    };
    s.planet=w.id;
    for(int i=0;i<20 && !a.ready;++i){
        ++b.turn;b.second+=5;upwell(s,b);
        int before=int(a.level);bool all=evolve(s,b,w,a,grazer,found);
        EXPECT(int(a.level)==before+int(all));
        EXPECT(!evolve(s,b,w,a,grazer,found) && data->valid());
    }
    EXPECT(a.ready && a.level==Bloom::Cities && count==0);
    s.planet=s.home;++b.turn;
    EXPECT(!evolve(s,b,w,a,grazer,found) && count==1);
    ++b.turn;EXPECT(evolve(s,b,w,a,grazer,found) && a.level==Bloom::Ships && count==2);
    ++b.turn;EXPECT(!evolve(s,b,w,a,grazer,found) && count==2);
    EXPECT(a.empire==w.owner && s.faction(w.owner)->opinion==0);
    for(int i=1;i<5;++i)EXPECT(a.record[i]>a.record[i-1]);
    EXPECT(data->valid());
}
inline void linked(){
    Kinship a;a.group=97;a.game[0]=114;a.empire[0]=314;a.version[0]=1;
    for(int i=0;i<2;++i){a.form[i]={900u+i,2,1};a.planet[i]=400+i;}
    EXPECT(a.valid());
    Kinship b=a;b.game[1]=115;b.empire[1]=315;b.version[1]=1;
    EXPECT(a.merge(b,0) && a.game[1]==115 && a.empire[1]==315);
    auto stale=a;
    a.met=1;++a.version[0];
    EXPECT(b.merge(a,1) && b.met && b.version[0]==2);
    ++b.version[1];EXPECT(a.merge(b,0) && a.version[1]==2);
    EXPECT(!a.merge(stale,0));
    auto foreign=b;foreign.group=3;EXPECT(!a.merge(foreign,0));
    foreign=b;foreign.planet[1]=foreign.planet[0]|(1u<<24);EXPECT(!foreign.valid());
    foreign=b;foreign.form[1].instance+=3;EXPECT(!a.merge(foreign,0));
    foreign=b;foreign.empire[1]=None;foreign.met=0;
    EXPECT(!a.merge(foreign,0) && a.valid() && a.empire[1]==315);
    Kinship first=b;first.game[1]=first.empire[1]=None;first.met=0;first.version[1]=0;
    auto fresh=first;fresh.game[1]=115;
    EXPECT(fresh.merge(first,1) && fresh.game[1]==115 && fresh.empire[0]==314);
    KinshipFile payload;payload.value=b;payload.header={0x53434c4bu,1,sizeof(b),history::stamp(b)};
    EXPECT(payload.good(97) && !payload.good(96));
    ++payload.value.version[1];EXPECT(!payload.good(97));
}
inline void run(){
    puts("Planting and cargo");nursery();
    puts("Terraformation");climateOrder();
    puts("Civilisations");intelligent();
    puts("Campaign transfer");linked();
}
}
}
