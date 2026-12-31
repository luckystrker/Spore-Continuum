#define NOMINMAX
#include <windows.h>
#include "Hud.h"
#include "Campaign.h"
#include "Pointer.h"
#include "Stock.h"
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <string>
using namespace village;
int assertions=0;
void expect(bool v,const char* name,int line){
    if(!v){printf("FAIL line %d: %s\n",line,name);exit(1);}
    ++assertions;
}
#define CHECK(v) expect(bool(v),#v,__LINE__)
struct Fake:Orders{
    int food=28,foreign=22;
    int hunted=0,walked=0,returned=0,assigned=0,transfers=0,events=0;
    bool reject=false;
    Point target{};
    bool walk(Id,Point v)override{target=v;++walked;return true;}
    bool home(Id)override{++returned;return true;}
    bool pursue(Id,Id,bool hunting)override{if(hunting)++hunted;else ++assigned;return true;}
    bool exchange(Id,int df)override{
        if(reject || food+df<0 || foreign<df)return false;
        food+=df;foreign-=df;++transfers;return true;
    }
    bool changeFood(int n)override{if(reject || food+n<0)return false;food+=n;return true;}
    void goodwill(Id)override{++events;}

};
struct Case {
    Village v{};Scene w{};Fake g{};
    Case(){
        w.tribe=50;w.home={100,0,0};w.count=2;w.population=3;w.food=g.food;
        for(int i=0;i<2;++i){w.adults[i].id=70+i;w.adults[i].pos=w.home;w.adults[i].adult=true;}
        w.forest[0]={100,20,0};w.forestCount=1;
        w.animalCount=1;w.animals[0]={11,{100,25,0}};
        w.plantCount=1;w.plants[0]={12,{100,18,0}};
        w.neighbours[0]={52,22,false};w.partnerCount=1;
        v.sync(w);
    }
    void tick(int dt=240){
        while(dt>0){
            w.food=g.food;w.neighbours[0].food=g.foreign;
            v.step(w,g,smaller(250,dt));dt-=250;
        }
    }
    void doIt(Action a){v.command(a,w,g);}
    Person& person(){return *v.worker(70);}
    void select(int i){v.ui.choice=w.adults[i].id;}
    void goForest(){doIt(Action::PickWood);w.adults[0].pos=w.forest[0];tick(5800);}
    void returnWood(){w.adults[0].pos=w.home;tick(300);}
};
void inventory(){
    struct Balance {int total,limit=500;int GetTotalFood(){return total;}};
    auto change=[](Balance* b,int delta){b->total+=clamp(delta,-b->limit,b->limit);};
    Balance a{19},b{0};
    CHECK(transfer(&a,&b,8,change)==StockResult::Applied && a.total==11 && b.total==8);
    CHECK(transfer(&a,&a,2,change)==StockResult::Refused && a.total==11);
    b.limit=0;
    CHECK(transfer(&a,&b,4,change)==StockResult::Refused && a.total==11 && b.total==8);
    b.limit=2;
    CHECK(transfer(&a,&b,6,change)==StockResult::Refused && a.total==11 && b.total==8);
    a.limit=1;
    CHECK(transfer(&a,&b,6,change)==StockResult::Refused && a.total==11 && b.total==8);
    b.total=MaxFood-1;a.limit=50;
    CHECK(transfer(&a,&b,7,change)==StockResult::Refused && a.total==11 && b.total==MaxFood-1);
    auto broken=[](Balance* value,int delta){if(delta>0)value->total+=1;};
    CHECK(adjust(&a,7,broken)==StockResult::CheckFailed);
    CHECK(adjust(&a,-19,change)==StockResult::Refused);
}
void gameRules(){
    inventory();
    {
        Case c;CHECK(c.w.population==3 && c.w.count==2);
        c.doIt(Action::PickWood);
        CHECK(c.person().task==Task::Outbound && !c.v.s.wood);
        c.tick(4000);CHECK(!c.person().wood && !c.v.s.wood);
        c.w.adults[0].pos=c.w.forest[0];c.tick(5600);
        CHECK(c.person().wood==3 && c.person().task==Task::Home && c.g.returned==1);
        CHECK(c.v.s.wood==0 && c.g.food==28);
        State data=c.v.s;
        SaveHeader h{};h.sum=checksum(data);
        CHECK(acceptable(h,data));
        Village reopened;reopened.s=data;c.v=reopened;c.tick();
        CHECK(c.person().wood==3 && c.v.s.wood==0);
        c.returnWood();CHECK(c.v.s.wood==3 && c.person().logging==1);
        c.tick(700);CHECK(c.v.s.wood==3);
        data.wood++;CHECK(!acceptable(h,data));data.wood--;
        h.version=600;CHECK(!acceptable(h,data));h.version=1;
        data.people[0].wood=80;h.sum=checksum(data);CHECK(!acceptable(h,data));
        c.tick(2000);CHECK(c.person().task==Task::Outbound);
    }
    {
        Case c;c.goForest();
        c.doIt(Action::Pilot);CHECK(c.v.ui.pilot==70);
        c.tick(12000);
        CHECK(c.person().timer<1000 && c.person().wood==3);
        c.returnWood();c.tick(6000);CHECK(c.v.s.wood==3 && c.person().logging==1);
        c.doIt(Action::Pilot);CHECK(c.v.ui.pilot==Invalid);
        c.tick(1500);CHECK(c.person().task==Task::Outbound);
        c.doIt(Action::Pilot);
        c.w.adults[0]=c.w.adults[1];c.w.count=1;c.tick();
        CHECK(c.v.ui.pilot==Invalid && c.v.ui.choice==71 && !c.v.worker(70));
        c.w.count=0;c.tick();c.doIt(Action::PickWood);CHECK(c.v.ui.toast.note==Note::NoAdult);
    }
    {
        Case c;c.w.nativeGather=true;c.w.plantCount=0;c.doIt(Action::Gather);
        CHECK(c.g.assigned==1 && c.person().task==Task::Foraging);
        c.w.adults[0].carryingFood=true;c.tick();
        c.w.adults[0].carryingFood=false;c.g.food+=6;c.tick();
        CHECK(c.v.s.meals==6 && c.person().gathering==1);
    }
    {
        Case c;c.w.animals[0].strength=140.f;c.doIt(Action::Hunt);
        CHECK(!c.g.hunted && c.v.ui.toast.note==Note::NoTarget);
        c.w.aim=c.w.animals[0].id;c.doIt(Action::Hunt);
        CHECK(c.g.hunted==1);
        c.w.adults[0].hurt=true;c.tick();
        CHECK(c.g.returned==1 && c.person().role==Role::Free);
    }
    {
        Case c;c.doIt(Action::Hunt);CHECK(c.g.hunted==1);
        c.select(1);c.doIt(Action::Hunt);
        CHECK(c.g.hunted==1 && c.v.ui.toast.note==Note::NoTarget);
        c.doIt(Action::Gather);CHECK(c.g.assigned==1);
        c.w.adults[0].carryingFood=true;c.tick();
        CHECK(c.v.s.meals==0);
        c.w.adults[0].carryingFood=false;c.g.food+=11;c.tick();
        CHECK(c.v.s.meals==11 && c.person().hunting==1);
        c.tick(2600);CHECK(c.g.hunted==2);
        c.select(0);c.doIt(Action::Stop);CHECK(c.person().role==Role::Free);
    }
    {
        Case c;c.g.food=12;c.tick();c.doIt(Action::SellFood);
        CHECK(c.v.ui.toast.note==Note::Reserve && c.g.transfers==0);
        c.doIt(Action::ReserveDown);c.doIt(Action::ReserveDown);c.doIt(Action::SellFood);
        CHECK(c.g.events==1 && c.g.food==4 && c.v.s.wood==4 && c.g.foreign==30 && c.v.partner(52)->wood==4);
        c.doIt(Action::SellFood);CHECK(c.g.transfers==1 && c.v.ui.toast.note==Note::Busy);
        c.tick(36000);
        c.g.reject=true;c.doIt(Action::BuyFood);
        CHECK(c.g.transfers==1 && c.v.s.wood==4 && c.v.ui.toast.note==Note::NoTrade);
        c.g.reject=false;c.doIt(Action::BuyFood);
        CHECK(c.g.food+c.g.foreign==34 && c.v.s.wood+c.v.partner(52)->wood==8);
        CHECK(c.v.s.trades==2 && c.v.partner(52)->deals==2 && c.v.ui.toast.note==Note::GoodDeal);
        c.tick();CHECK(c.v.s.meals==0);
        c.w.neighbours[0].hostile=true;c.doIt(Action::SellFood);
        CHECK(c.g.transfers==2 && c.v.ui.toast.note==Note::Attack);
        c.w.partnerCount=0;c.doIt(Action::BuyFood);CHECK(c.g.transfers==2 && c.v.ui.toast.note==Note::NoNeighbour);
    }
    {
        Case c;c.v.s.wood=5;c.doIt(Action::Workshop);c.doIt(Action::Workshop);
        CHECK(c.g.food==28 && c.v.s.wood==1 && c.v.s.has(Build::Workshop));
        c.doIt(Action::Store);CHECK(c.v.s.wood==1 && c.v.ui.toast.note==Note::NoWood);
        c.goForest();CHECK(c.person().wood==4);
        c.returnWood();CHECK(c.v.s.wood==5);
        int trained=c.person().logging;
        c.v.worker(71)->hunting=7;
        c.doIt(Action::Picnic);c.doIt(Action::Picnic);
        CHECK(c.v.s.wood==0 && c.g.food==20 && c.v.s.feasts==1);
        CHECK(c.person().logging==trained+3 && c.person().hunting==3 && c.person().gathering==3);
        CHECK(c.v.worker(71)->hunting==8 && c.v.worker(71)->gathering==3);
        c.v.s.wood=9;c.doIt(Action::Dryer);CHECK(c.v.s.wood==3);
        c.g.food+=10;c.tick();CHECK(c.g.food==32);
        c.tick();CHECK(c.g.food==32 && c.v.s.meals==10);
    }
    {
        Case c;c.v.s.wood=7;
        c.v.s.season=1;c.v.s.clock=SeasonMs-100;c.tick();
        CHECK(c.v.s.rain() && c.v.s.wood==3);c.tick(1000);CHECK(c.v.s.wood==3);
        c.v.s.wood=15;c.doIt(Action::Store);c.v.s.season=4;c.v.s.clock=SeasonMs-50;c.tick();
        CHECK(c.v.s.wood==7 && c.v.ui.toast.note==Note::Protected);
        c.w.tribe=838;c.tick();
        CHECK(c.v.s.wood==0 && c.v.s.works==0 && c.v.s.season==0);
    }
    {
        Case c;c.goForest();c.returnWood();
        c.goForest();c.returnWood();
        c.doIt(Action::Workshop);c.g.food+=10;c.tick();
        CHECK(c.v.s.completed==0);
        c.doIt(Action::SellFood);c.tick();
        CHECK(c.v.s.completed==1 && c.v.s.wood==11);
        c.tick(8900);CHECK(c.v.s.completed==1 && c.v.s.wood==11);
    }
    {
        Case c;c.g.food=6;c.tick();
        CHECK(c.g.assigned==1);
        c.tick(18000);CHECK(c.g.assigned==1);
        c.doIt(Action::Auto);c.tick(70000);
        CHECK(c.g.assigned==1);
        c.w.adults[0].hungry=true;c.doIt(Action::Hunt);
        CHECK(c.g.hunted==0);
        c.w.adults[0].hungry=false;c.doIt(Action::PickWood);
        c.tick(110000);CHECK(c.person().role==Role::Free && c.g.walked<30);
    }
    {
        Case c;
        c.select(1);c.doIt(Action::PickWood);c.w.adults[1].pos=c.w.forest[0];
        c.select(0);c.doIt(Action::Pilot);c.doIt(Action::PickWood);
        CHECK(c.v.ui.pilot==70 && c.v.ui.manualChop && c.g.walked==1);
        c.tick(6400);CHECK(!c.person().wood && c.v.worker(71)->wood==3 && c.g.walked==1);
        c.doIt(Action::PickWood);CHECK(c.g.walked==2 && c.v.ui.manualChop && distance(c.g.target,c.w.forest[0])<.01f);
        c.w.adults[0].pos=c.w.forest[0];c.tick(3200);
        auto cut=c.v.ui.chopMs;
        c.doIt(Action::PickWood);CHECK(c.v.ui.chopMs==cut);
        c.w.adults[0].pos=c.w.home;c.tick(6000);CHECK(c.v.ui.chopMs==cut && c.v.s.wood==0);
        c.w.adults[0].pos=c.w.forest[0];c.tick(2600);CHECK(c.person().wood==3 && !c.v.ui.manualChop);
        c.w.adults[1].pos=c.w.home;c.tick();CHECK(c.v.s.wood==3);
        c.returnWood();c.tick(500);CHECK(c.v.s.wood==6 && c.person().logging==1 && c.v.ui.pilot==70);
        c.doIt(Action::Pilot);c.tick(1000);CHECK(c.v.s.wood==6 && c.v.ui.pilot==Invalid);
    }
    {
        Case c;
        c.w.count=MaxPeople;c.w.population=MaxPeople;c.w.partnerCount=5;
        for(int i=0;i<MaxPeople;++i)c.w.adults[i]={Id(100+i),c.w.home,true};
        for(int j=0;j<c.w.partnerCount;++j)c.w.neighbours[j]={Id(200+j),24,false};
        c.tick();CHECK(c.v.ui.choice==100);
        for(int i=0;i<MaxPeople;++i){
            CHECK(c.v.ui.choice==Id(100+i) && c.v.worker(c.v.ui.choice)!=nullptr);
            c.doIt(Action::Next);
        }
        CHECK(c.v.ui.choice==100);
        c.w.adults[19].selected=true;c.tick();CHECK(c.v.ui.choice==119);
        c.doIt(Action::Pilot);c.w.adults[19].id=230;c.tick();
        CHECK(c.v.ui.pilot==Invalid && c.v.worker(119)==nullptr && c.v.worker(230));
        for(int i=0;i<5;++i){
            CHECK(c.v.partner(Id(200+i)) && c.v.ui.neighbour==i);
            c.doIt(Action::NextNeighbour);
        }
        CHECK(c.v.ui.neighbour==0);
    }
    {
        Case c;c.w.animals[1]={26,{100,70,0}};c.w.animalCount=2;c.w.aim=26;
        c.doIt(Action::Hunt);
        CHECK(c.person().target==26);
        c.select(1);c.doIt(Action::Hunt);CHECK(c.v.worker(71)->target==11);
        c.w.adults[1].carryingFood=true;c.tick();
        c.doIt(Action::Pilot);c.doIt(Action::Pilot);
        CHECK(c.v.worker(71)->task==Task::Hunting && c.v.worker(71)->hadMeal);
        c.w.adults[1].carryingFood=false;c.tick();CHECK(c.v.worker(71)->hunting==1);
        c.select(0);c.doIt(Action::PickWood);c.w.adults[0].pos=c.w.forest[0];c.tick(3500);
        auto effort=c.person().effort;c.doIt(Action::Pilot);c.tick(5000);c.doIt(Action::Pilot);
        CHECK(c.person().effort==effort && c.person().task==Task::Cutting);
        c.tick(2300);CHECK(c.person().wood==3);
    }
}
struct Capture final:Canvas{
    FILE* out;
    int height=0;
    Capture(FILE* f,int h):out(f),height(h){}
    void button(const Zone& z,const wchar_t* t,bool chosen,bool dim)override{
        const int x=z.x,y=z.y,w=z.w,h=z.h;
        CHECK(x>=0 && y>=0 && x+w<=Hud::width && y+h<=height && w>=24 && h>=22);
        CHECK(z.action!=Action::None && t && t[0]);
        if(out)fprintf(out,"B\t%d\t%d\t%d\t%d\t%d\t%d\n",x,y,w,h,int(chosen),int(dim));
        text(x+6,y+(h-16)/2,snow,t);
    }
    void text(int x,int y,Ink c,const wchar_t* t)override{
        CHECK(x>=0 && y>=0 && x<Hud::width && y+15<=height);
        char buf[500]{};CHECK(WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,t,-1,buf,sizeof(buf),nullptr,nullptr)>0);
        if(out)fprintf(out,"T\t%d\t%d\t%08x\t%s\n",x,y,c,buf);
    }
};
void projectionTests(){
    Projection p{{10,10,10},{0,1,0},{.4f,1,0},{0,1,-.2f},1280,720};
    float x=0,y=0;
    CHECK(p.screen({10,60,10},x,y) && fabsf(x-640)<.01f && fabsf(y-360)<.01f);
    CHECK(p.screen({30,60,10},x,y) && fabsf(x-960)<.01f && fabsf(y-360)<.01f);
    CHECK(p.screen({10,60,0},x,y) && fabsf(x-640)<.01f && fabsf(y-540)<.01f);
    CHECK(!p.screen({10,2,10},x,y) && !p.screen({88,50,5},x,y));
    p.south=p.east;CHECK(!p.screen({10,60,10},x,y));
}
void layoutTests(){
    projectionTests();
    Case c;Hud panel;
    c.v.s.wood=12;c.v.s.works=1;c.v.s.season=1;c.v.s.clock=110000;c.v.s.delivered=8;c.v.s.meals=10;
    c.v.s.neighbours[0].deals=2;
    for(int lng=0;lng<2;lng++){
        c.v.ui.english=lng;
        for(int i=0;i<5;++i){
            c.v.ui.page=i;c.v.ui.folded=i==4;
            char name[70];sprintf_s(name,"panel-%d-%d.txt",lng,i);
            FILE* f=nullptr;CHECK(!fopen_s(&f,name,"wb") && f);
            Capture ctx(f,panel.height(c.v));
            panel.paint(ctx,c.v,c.w,lng?L"Chief Stump":L"Вождь Шурш",lng?L"Golden village":L"Золотое племя");
            fclose(f);
            for(int j=0;j<panel.used;++j){
                auto& b=panel.list[j];
                CHECK(panel.at(b.x+b.w/2,b.y+b.h/2)==b.action);
                for(int k=j+1;k<panel.used;++k){
                    auto& q=panel.list[k];
                    CHECK(b.x+b.w<=q.x || q.x+q.w<=b.x || b.y+b.h<=q.y || q.y+q.h<=b.y);
                }
            }
        }
        c.v.ui.folded=false;c.v.ui.page=0;
        for(int i=0;i<=int(Note::FinishedFull);++i){
            Capture ctx(nullptr,panel.height(c.v));c.v.ui.toast.show(Note(i),22);
            panel.paint(ctx,c.v,c.w,L"Длинное имя для проверки",L"Соседи");
        }
    }
}
struct RealFile {
    FILE* file=nullptr;
    int limit=10000;
    explicit RealFile(const char* mode){CHECK(!fopen_s(&file,"campaign.test",mode) && file);}
    ~RealFile(){fclose(file);}
    int GetPosition(){return ftell(file);}
    int Write(const void* ptr,size_t n){return int(fwrite(ptr,1,smaller(limit,int(n)),file));}
    int Read(void* ptr,size_t n){return int(fread(ptr,1,smaller(limit,int(n)),file));}
};
void files(){
    Case c;c.tick();c.goForest();c.doIt(Action::SellFood);
    const auto saved=c.v.s;
    {RealFile file("wb");CHECK(storeCampaign(&file,saved));}
    State copy{};
    {RealFile file("rb");CHECK(loadCampaign(&file,copy));}
    CHECK(copy.people[0].wood==3 && copy.trades==1 && copy.neighbours[0].wait==35000);
    CHECK(!memcmp(&copy,&saved,sizeof(State)));
    {RealFile file("wb");file.limit=11;CHECK(!storeCampaign(&file,saved));}
    copy.wood=55;
    {RealFile file("rb");CHECK(!loadCampaign(&file,copy) && copy.wood==55);}
    {RealFile file("wb");file.limit=120;CHECK(!storeCampaign(&file,saved));}
    {RealFile file("rb");CHECK(!loadCampaign(&file,copy) && copy.wood==55);}
    {RealFile file("wb");CHECK(storeCampaign(&file,saved));fseek(file.file,65,SEEK_SET);fputc(117,file.file);}
    {RealFile file("rb");CHECK(!loadCampaign(&file,copy) && copy.wood==55);}
    {RealFile file("wb");CHECK(storeCampaign(&file,saved));fseek(file.file,4,SEEK_SET);fputc(2,file.file);}
    {RealFile file("rb");CHECK(!loadCampaign(&file,copy) && copy.wood==55);}
    {RealFile file("wb");CHECK(file.Write("header",6)==6);CHECK(storeCampaign(&file,saved));CHECK(file.Write("next",4)==4);}
    {RealFile file("rb");CHECK(!fseek(file.file,6,SEEK_SET));CHECK(loadCampaign(&file,copy));CHECK(fgetc(file.file)=='n');}
    c.v=Village{};c.v.s=copy;c.tick();c.returnWood();c.tick(1000);
    CHECK(c.v.s.wood==7 && c.v.s.trades==1 && c.v.partner(52)->wait>32000);
}
void longPlay(){
    Case c;
    unsigned random=37;
    auto roll=[&random](int n){random=1664525u*random+1013904223u;return (random>>12)%n;};
    for(int t=0;t<24000;++t){
        if(t%7==0)c.doIt(Action(roll(int(Action::Language)+1)));
        for(int j=0;j<c.w.count;++j){
            auto& m=c.w.adults[j];
            if(!roll(13))m.pos=roll(2)?c.w.home:c.w.forest[0];
            m.hungry=roll(75)==1;m.carryingFood=roll(18)==1;
        }
        if(!roll(12))c.g.food=clamp(c.g.food+roll(16)-8,0,180);
        c.tick(250);
        CHECK(c.g.food>=0 && c.g.foreign>=0 && c.v.s.wood<=MaxWood && c.v.s.wood>=0);
        if(!(t%97)){
            SaveHeader h;h.sum=checksum(c.v.s);CHECK(acceptable(h,c.v.s));
            {RealFile file("wb");CHECK(storeCampaign(&file,c.v.s));}
            c.v=Village{};
            {RealFile file("rb");CHECK(loadCampaign(&file,c.v.s));}
            CHECK(checksum(c.v.s)==h.sum);c.v.sync(c.w);
            CHECK(c.v.ui.pilot==Invalid);
        }
    }
}
int main(){
    gameRules();puts("ok - jobs, direct control, stocks, trade, settlement, seasons and restoration");
    layoutTests();puts("ok - RU and EN hit regions and panel bounds");
    files();puts("ok - real file, truncation, corrupt data, wrong version and stream position");
    longPlay();puts("ok - 100 simulated minutes with 248 file save/restore cycles");
    printf("PASS %d checks\n",assertions);
}
