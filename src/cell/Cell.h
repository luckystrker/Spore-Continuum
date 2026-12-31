#pragma once
#include "../shared/UI.h"

namespace plankton {
using namespace history;
enum Area:int {Pool,Light,Vent,Reef};
enum Feeding:int {Grazer,Predation,Photo,Thermal};
enum Function:int {Membrane=1,Motor=2,Sensor=4,Collector=8};
enum Mutation:int {Ordinary,Quick,Strong,Thrifty,Heavy};
enum Variant:int {Small,Shell,Chaser,Solitary};
enum Button:int {Diet=1,Burst,Develop,Prior,Forward,BindPart,FreePart,Buffer,Spawn,Link,Unlink,Go,Stay,OpenParts,Body,Undo,Commit,Reset,Forget};
struct Part {
    Function use;
    int slot,role,cost;
    const wchar_t* ru;
    const wchar_t* en;
};
// Unlock indices are the cell resource's UnlockType. Combine a function
// with an already available organ. The model stays the user's own creation.
inline constexpr Part options[]={
    {Membrane,7,0,9,L"Защитная оболочка",L"Protective membrane"},
    {Motor,9,1,7,L"Связка жгутиков",L"Flagellar bundle"},
    {Sensor,8,2,7,L"Чувствительные реснички",L"Sensory cilia"},
    {Collector,3,3,7,L"Световой фильтр",L"Light filter"},
    {Membrane,5,0,11,L"Химический барьер",L"Chemical barrier"},
    {Motor,10,1,10,L"Импульсная струя",L"Pulse jet"},
    {Sensor,6,2,8,L"Электрорецептор",L"Electroreceptor"},
    {Collector,4,3,9,L"Тепловой хоботок",L"Thermal proboscis"},
    {Collector,2,3,6,L"Парные челюсти",L"Paired mandibles"}
};
constexpr int PartCount=int(sizeof(options)/sizeof(Part));
struct Frame {
    Key form{};
    V pos{};
    float radius=1;
    int scale=0,food=0,plants=0,kills=0,deaths=0,hp=0,unlocked=0;
    int light=50,heat=50,water=50;
    int count[4]{},threats=0;
    Id world=0;
    bool alive=false,finalSize=false,editor=false;
};
struct Host {
    virtual bool grow(int points,bool plant)=0;
    virtual bool neighbour(Variant type)=0;
    virtual bool dash(float distance,int protection)=0;
    virtual void sense(int active)=0;
protected:~Host()=default;
};
struct Region {
    int chances[4]{30,25,20,25};
    int observed[4]{},loss[4]{};
    int kills=0,stress=0;
    void change(int strategy){
        // Reversible pressure with a floor for all four competing variants.
        for(int i=0;i<4;i++){
            int advantage=limit(observed[i]/5-loss[i],-4,4);
            if(i==Shell)advantage+=low(8,kills*2);
            if(i==Chaser)advantage+=strategy==Photo?2:-(stress>3);
            if(i==Small)advantage-=low(6,kills);
            if(i==Solitary)advantage+=low(5,stress);
            chances[i]=limit(chances[i]+advantage+(25-chances[i])/5,7,60);
            observed[i]=loss[i]=0;
        }
        kills=stress=0;
    }
    Variant choose(Book& b,Area at){
        int sum=0,weights[4]{};
        for(int i=0;i<4;i++){
            weights[i]=chances[i]+(int(at)==i?6:0);
            sum+=weights[i];
        }
        int n=int(b.roll(sum));for(int j=0;j<4;j++)if((n-=weights[j])<0)return Variant(j);
        return Small;
    }
};
struct BodyPlan {
    int parts[4]{-1,-1,-1,-1};
    int linked=0;
    int traits()const{
        int mask=0;for(int index:parts)if(index>=0 && index<PartCount)mask|=options[index].use;
        return mask;
    }
    bool valid()const{
        int j=0;
        for(int i:parts){if(i!=-1 && (!in(i,0,PartCount-1) || options[i].role!=j))return false;++j;}
        return linked>=0 && !(linked&~traits()) && (!linked || bitCount(linked)>=2);
    }
};
struct State {
    Id world=None;
    Key parent{},current{};
    V lastPos{};
    Region sites[4]{};
    BodyPlan body{};
    int started=0,scale=0,seed=0,visits=0,food=0,plants=0,kills=0,deaths=0,lastHealth=0;
    int unlocked=0,known=0,generation=0,mutAt=-1,mutation=0,buffered=0;
    int charge=60,nutrients=0,stock=20,energyIn=0,energyOut=0;
    int light=0,heat=0,water=0,area=0,source=Grazer,bright=0,currentHeat=0;
    int moving=0,samples=0,previous[4]{},nextSpawn=0,burstWait=0,burstTime=0;
    int shoreline=0,ready=0,spent=0,harvested=0,lives=0,decision=0;
    float x=0,y=0;
    int actualMutation()const{return buffered?Ordinary:mutation;}
    int traits()const{return body.traits();}
    bool open(int slot)const{
        if(!in(slot,0,PartCount-1))return false;
        int n=options[slot].slot;
        return (unlocked&(1<<n)) || (known&(1<<slot)) ||
               (slot<=3 && (slot==3 || slot==1 || generation>=1 || food>=4 || harvested>1));
    }
    bool valid()const{
        if(!body.valid() || !lastPos.good() || !creature::finite(x) || !creature::finite(y) ||
            fabsf(x)>100000 || fabsf(y)>100000 || !in(area,0,3) || !in(source,0,3) ||
            !in(mutation,0,4) || !in(charge,0,100) || !in(stock,0,120) || !in(nutrients,0,200) ||
            !in(unlocked,0,8191) || !in(known,0,(1<<PartCount)-1) || !in(visits,0,15) ||
            !in(generation,0,1000000) || !in(mutAt,-1,generation) || !in(decision,0,2))return false;
        for(int n:{buffered,ready,shoreline,started,spent})if(!bit(n))return false;
        for(int v:{currentHeat,bright,water,light,heat})if(!in(v,0,100))return false;
        for(int n:{food,plants,kills,deaths,lastHealth,moving,samples,nextSpawn,burstWait,burstTime,harvested,lives})
            if(!in(n,0,100000000))return false;
        for(auto& site:sites)for(int j=0;j<4;j++)if(!in(site.chances[j],7,60) ||
            !in(site.loss[j],0,10000) || !in(site.observed[j],0,10000))return false;
        return true;
    }
    void mutate(Book& b){
        if(mutAt>=generation)return;
        mutAt=generation;buffered=0;
        unsigned outcome=b.roll(10);
        mutation=outcome<3?Ordinary:outcome<5?Quick:outcome<7?Strong:outcome<9?Thrifty:Heavy;
        for(auto& r:sites)r.change(source);
        b.record(Cause::Adaptation,current.instance,parent.instance,mutation);
    }
    void climate(){
        float phase=float(seed%1000)*.006283f;
        bright=limit(int(light+32*sinf(x*.073f+phase)+13*cosf(y*.043f)),0,100);
        currentHeat=limit(int(heat+36*cosf(y*.099f-phase)-9*sinf(x*.12f)),0,100);
        area=currentHeat>=72?Vent:bright>=58?Light:(sinf((x+y)*.052f)+water*.006f>.7f?Reef:Pool);
        visits|=1<<area;
    }
    void observe(Book& b,const Frame& f,int ms){
        if(!f.alive || !f.pos.good() || f.editor || ms<=0)return;
        bool first=!started;
        if(first){
            world=f.world;seed=int(mix(b.game,world)&0xffff);started=1;
            light=limit(f.light,28,72);heat=limit(f.heat,37,77);water=limit(f.water,0,100);
            x=float(seed%53);y=float((seed/53)%53);lastPos=f.pos;current=f.form;
            food=f.food;plants=f.plants;kills=f.kills;deaths=f.deaths;lastHealth=f.hp;scale=f.scale;
            if(f.kills>0)source=Predation;
        }
        unlocked|=f.unlocked&8191;
        if((f.form.ok() && f.form!=current) || f.deaths>deaths){
            parent=current;if(f.form.ok())current=f.form;
            cap(generation,1,1000000);mutate(b);lastPos=f.pos;
            if(f.deaths>deaths){charge=high(40,charge);++lives;}
        }
        if(f.scale==scale){
            V step=f.pos-lastPos;
            float size=limit(f.radius,.24f,35.f);
            if(step.good() && step.len()<size*18.f){
                x=fmodf(x+step.x/size,90000.f);y=fmodf(y+step.y/size,90000.f);
                cap(moving,int(low(100.f,step.len()*100/size)),8000);
            }
        }
        lastPos=f.pos;scale=f.scale;climate();
        int gain=limit(f.food-food,0,20);
        int plant=limit(f.plants-plants,0,gain);
        int suited=source==Grazer?plant:source==Predation?gain-plant:0;
        if(gain){
            cap(charge,gain*4+suited*8);cap(stock,gain*2+suited,120);
            cap(harvested,gain,10000000);
        }
        auto& r=sites[area];
        cap(r.kills,limit(f.kills-kills,0,20),1000);
        if(f.hp<lastHealth){cap(r.stress,1,1000);cap(charge,-((traits()&Membrane)?2:7));}
        food=f.food;plants=f.plants;kills=f.kills;deaths=f.deaths;lastHealth=f.hp;
        ready=ready || f.finalSize || f.food>=90 || harvested>=75;
        burstWait=remaining(burstWait,ms);burstTime=remaining(burstTime,ms);
        nextSpawn=remaining(nextSpawn,ms);
    }
    void pulse(Book& b,const Frame& f,Host& game){
        if(!started || !f.alive || f.editor)return;
        int activity=moving;moving=0;
        energyIn=energyOut=0;
        bool photosynthesis=source==Photo && bright>=55;
        bool chemosynthesis=source==Thermal && currentHeat>=65;
        int work=bitCount(body.linked);
        if(photosynthesis || chemosynthesis){
            energyIn=activity>12?6+(traits()&Collector?2:0):1;
            if(activity>18 && (area==Light || area==Vent || (traits()&Collector))){
                cap(nutrients,6+work+(actualMutation()==Thrifty?2:0),200);
                if(nutrients>=30 && !ready && game.grow(1,photosynthesis)){
                    nutrients-=30;cap(stock,3,120);cap(harvested,1,10000000);
                    // Do not count this award as ordinary eaten food as well.
                    ++food;if(photosynthesis)++plants;
                }
            }
        }
        bool hazard=area==Vent && source!=Thermal && !(traits()&Membrane);
        energyOut=1+int(activity>=30)+int(hazard)+work/2+int(actualMutation()==Heavy)-int(actualMutation()==Thrifty);
        if((body.linked&Motor) && activity>=30)--energyOut;
        energyOut=high(0,energyOut);cap(charge,energyIn-energyOut);
        auto& region=sites[area];
        int total=0;
        for(int j=0;j<4;++j){
            int n=limit(f.count[j],0,500);total+=n;
            cap(region.observed[j],low(7,n),10000);
            if(n<previous[j])cap(region.loss[j],low(4,previous[j]-n),10000);
            previous[j]=n;
        }
        if(++samples>=30){samples=0;region.change(source);}
        if(!nextSpawn && total>0 && total<16 && activity>22){
            auto kind=region.choose(b,Area(area));
            bool added=game.neighbour(kind);
            nextSpawn=added?15000:4500;
        }
        game.sense((traits()&Sensor)?f.threats:0);
    }
    Passage exportTo(Id game)const{
        Passage out{};
        if(!started)return out;
        out.who=game;out.place=world;out.body=current;out.sea=shoreline;
        out.traits=(body.traits()&15)|((body.linked&15)<<4)|((source&3)<<8)|((actualMutation()&7)<<10);
        out.ideas=bitCount(body.linked)+bitCount(visits);
        out.peace=source!=Predation?low(12,plants+harvested/6):0;
        out.force=low(12,kills);
        out.choice=source==Predation?Origin::Force:source==Photo || source==Thermal?Origin::Invention:Origin::Nurture;
        return out;
    }
};
struct Workshop {
    BodyPlan plan{},undo{};
    int slot=0;
    bool editing=false;
    void start(State& s){plan=undo=s.body;editing=true;}
    void cancel(){editing=false;}
    bool handle(int a,State& s,Nav& n){
        if(!editing)start(s);
        int index=options[slot].role;
        switch(a){
        case Prior:case Forward:slot=wrap(slot,PartCount,a==Prior?-1:1);break;
        case BindPart:
            if(!s.open(slot)){n.say(L"Найди деталь или развей клетку",L"Find this part or develop the cell");return false;}
            undo=plan;plan.parts[index]=slot;break;
        case FreePart:
            undo=plan;plan.parts[index]=-1;plan.linked&=plan.traits();
            if(bitCount(plan.linked)<2)plan.linked=0;
            break;
        case Link:
            if(!s.ready && s.food<25 && s.harvested<14){n.say(L"Сначала подрасти",L"Grow a little first");return false;}
            if(bitCount(plan.traits())<2){n.say(L"Выбери две разные функции",L"Choose two different functions");return false;}
            undo=plan;plan.linked=plan.traits();break;
        case Unlink:undo=plan;plan.linked=0;break;
        case Undo:{auto tmp=plan;plan=undo;undo=tmp;break;}
        case Reset:plan=s.body;break;
        case Commit:{
            if(!plan.valid()){n.failed();return false;}
            int cost=0,known=s.known;
            for(int i:plan.parts)if(i>=0 && !(known&(1<<i))){
                if(!s.open(i)){n.failed();return false;}
                cost+=options[i].cost;known|=1<<i;
            }
            if(!pay(s.stock,cost)){n.say(L"Не хватает питательных веществ",L"Collect more nutrients");return false;}
            s.known=known;s.body=plan;editing=false;n.say(L"Строение закреплено",L"Body plan saved");return true;
        }
        default:return false;
        }
        return true;
    }
};
inline void act(State& s,Book& b,Nav& n,Workshop& bench,Host& game,int code){
    switch(code){
    case Diet:s.source=wrap(s.source,4);return;
    case Burst:{
        int cost=(s.traits()&Motor)?9:15;
        if(s.burstWait){n.busy();return;}
        if(s.charge<cost){n.say(L"Поплыви к свету или найди еду",L"Swim toward light or food");return;}
        float speed=(s.traits()&Motor?6.f:4.f)+(s.actualMutation()==Quick?2.f:0)-(s.actualMutation()==Heavy?1.f:0);
        if(!game.dash(speed,((s.traits()&Membrane) || s.actualMutation()==Strong)?1:0)){n.failed();return;}
        s.charge-=cost;s.burstWait=s.actualMutation()==Quick?2100:3400;s.burstTime=470;return;
    }
    case Buffer:
        if(s.buffered || s.mutation==Ordinary){n.failed();return;}
        if(!pay(s.stock,5)){n.say(L"Собери 5 питательных веществ",L"Gather 5 nutrients");return;}
        s.buffered=1;n.ok();return;
    case Develop:
        if(s.stock<10){n.say(L"Собери 10 питательных веществ",L"Gather 10 nutrients");return;}
        if(s.generation>=1000000){n.fit();return;}
        s.stock-=10;s.parent=s.current;++s.generation;s.mutate(b);n.ok();return;
    case Spawn:
        if(s.nextSpawn){n.busy();return;}
        if(!game.neighbour(s.sites[s.area].choose(b,Area(s.area)))){n.say(L"Рядом нет подходящих клеток",L"No compatible cells nearby");return;}
        s.nextSpawn=20000;n.ok();return;
    case Stay:s.decision=1;s.shoreline=0;n.say(L"Можешь продолжать жить в воде",L"Keep swimming for as long as you like");return;
    case Go:
        if(!s.ready){n.say(L"Заполни шкалу роста",L"Fill the growth bar");return;}
        s.shoreline=1;s.decision=2;
        n.say(L"Нажми штатную кнопку эволюции",L"Use the standard evolve button",7500);return;
    case OpenParts:n.page=1;bench.start(s);return;
    default:if(bench.handle(code,s,n) && code==Commit)b.record(Cause::Research,s.current.instance,None,s.traits());return;
    }
}
}
