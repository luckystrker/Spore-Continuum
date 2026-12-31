#pragma once
#include "Atlas.h"

namespace galaxy {
enum class Niche:int {Plains,Reef,Desert,Polar,Ash};
enum class Feeding:int {Plant,Grazer,Hunter};
enum class Bloom:int {Microbes,Animals,Tribes,Cities,Ships};
constexpr int Zones=8,FoodWeb=9;
struct ClimatePair {
    float heat=.5f,air=.5f;
    bool valid()const{return range(heat,0.f,1.f) && range(air,0.f,1.f);}
    bool near(const ClimatePair& c,float threshold=.003f)const{
        return fabsf(heat-c.heat)<threshold && fabsf(air-c.air)<threshold;
    }
};
inline ClimatePair climate(const World& w){return {w.heat,w.air};}
inline ClimatePair preferred(Niche k){
    const ClimatePair t[]={{.50f,.50f},{.48f,.64f},{.70f,.38f},{.29f,.54f},{.86f,.13f}};
    return t[limit(int(k),0,4)];
}
inline int comfort(const World& w,Niche k){
    ClimatePair aim=preferred(k);
    float d=fabsf(aim.heat-w.heat)+fabsf(aim.air-w.air)*.82f;
    if(k==Niche::Reef)d+=high(0.f,.44f-w.water);
    if(k==Niche::Desert)d+=high(0.f,w.water-.52f);
    if(k==Niche::Ash)return w.habitat==0?3:0;
    if(k==Niche::Plains)return w.habitat;
    return d<=.14f?3:d<=.30f?2:d<=.47f?1:0;
}
struct Sculpt {
    Id effect=None;
    V ray{};
    float radius=1;
    Niche niche=Niche::Plains;
    bool valid()const{return ray.good() && range(ray.len(),.995f,1.005f) && effect!=None && effect &&
        range(radius,.25f,3.f) && in(int(niche),0,3);}
};
struct Pattern {
    Sculpt zones[Zones]{};
    ClimatePair aim{};
    int color[3]{-1,-1,-1},used=0;
    bool valid()const{
        if(!aim.valid() || !in(used,0,Zones) || !in(color[0],-1,63) || !in(color[1],-1,13) || !in(color[2],-1,13))return false;
        for(int i=0;i<used;++i)if(!zones[i].valid())return false;
        return true;
    }
};
struct Biome {
    Id id=None,world=None;
    Pattern style{},previous{};
    Id stamps[Zones]{};
    int reversible=0,original[3]{-1,-1,-1},painted=0;
    int priorClimate=0;
    bool valid()const{return world!=None && style.valid() && previous.valid() && bit(painted) && bit(reversible) &&
        bit(priorClimate) && in(original[0],-1,63) && in(original[1],-1,13) && in(original[2],-1,13);}
};
struct Weather {
    Id id=None,world=None,owner=None,authority=None,receipt=None;
    ClimatePair target{},last{};
    uint32_t first=0,checked=0;
    int paid=0,running=0,complete=0,hand=0,stable=0,reported=0;
    bool valid()const{return world!=None && target.valid() && last.valid() && balance(paid) && bit(running) &&
        bit(complete) && bit(reported) && bit(hand) && in(stable,0,4) && !(running && complete);}
};
struct Kind {
    Id id=None,parent=None,world=None,author=None;
    Key asset{};
    wchar_t label[36]{};
    Niche niche=Niche::Plains;
    Feeding diet=Feeding::Plant;
    int roles=0,size=1,restored=0,owned=0,marine=0,lost=0;
    uint32_t born=0;
    bool can(Feeding k)const{return (roles&(1<<int(k)))!=0;}
    bool valid()const{return asset.ok() && parent!=id && !label[35] && in(int(niche),0,3) && in(int(diet),0,2) &&
        in(roles,1,7) && can(diet) && in(size,0,2) && bit(restored) && bit(owned) && bit(marine) && bit(lost);}
};
struct Herd {
    Id id=None,world=None,kind=None,parent=None;
    int count=0,fitness=0,aged=0,split=0,intelligent=0,extinct=0,planted=0,observed=0;
    uint32_t created=0,changed=0,sapient=0;
    V focus{};
    bool valid()const{return world!=None && kind!=None && focus.good() && in(count,0,2000) && in(fitness,0,100) &&
        in(aged,0,100000000) && bit(split) && bit(intelligent) && bit(extinct) && bit(planted) &&
        in(observed,0,10000) && !(extinct && count);}
};
struct Culture {
    Id id=None,world=None,kind=None,founder=None,empire=None;
    Bloom level=Bloom::Microbes;
    uint32_t advanced=0,record[5]{};
    int monolith=0,progress=0,ready=0,stopped=0,contact=0;
    bool valid()const{return world!=None && kind!=None && in(int(level),0,4) && bit(monolith) &&
        bit(stopped) && bit(contact) && bit(ready) && in(progress,0,100) && (level!=Bloom::Ships || empire!=None);}
};
struct Zoo {
    Id id=None,world=None,owner=None;
    int active=1;
    bool valid()const{return bit(active) && world!=None && owner!=None;}
};
struct Biosphere {
    List<Biome,96> edits{};
    List<Weather,128> projects{};
    List<Kind,512> catalog{};
    List<Herd,1024> herds{};
    List<Culture,80> civilizations{};
    List<Zoo,96> parks{};
    Pattern stencil{};
    Id roster[FoodWeb]{},choice=None,scanned=None,holder=None;
    Key star[4]{};
    Id fossil=None,lastVariant=None,lastOp=None,surveyed=None;
    uint32_t nextCensus=0;
    int reusable=0,group=0,cursor=0,skipped=0,issued=0,abandoned=0;
    template<class T>static T* local(T* start,T* end,Id w){
        for(;start!=end;++start)if(start->world==w)return start;
        return nullptr;
    }
    Biome* scene(Id world){return local(edits.begin(),edits.end(),world);}
    Weather* work(Id world){return local(projects.begin(),projects.end(),world);}
    Culture* society(Id world){return local(civilizations.begin(),civilizations.end(),world);}
    Zoo* park(Id world){auto* p=local(parks.begin(),parks.end(),world);return p && p->active?p:nullptr;}
    Kind* selected(){return catalog.get(choice);}
    Herd* population(Id world,Id kind){
        for(auto& h:herds)if(h.world==world && h.kind==kind)return &h;
        return nullptr;
    }
    int present(Id world,Feeding diet,Id except=None){
        int n=0;
        for(auto& h:herds)if(h.world==world && h.count && h.kind!=except){
            auto* k=catalog.get(h.kind);if(k && k->diet==diet)n+=h.count;
        }
        return n;
    }
    bool valid()const{
        if(!edits.valid() || !projects.valid() || !catalog.valid() || !herds.valid() || !civilizations.valid() ||
           !parks.valid() || !stencil.valid() || !bit(reusable) || !in(group,0,FoodWeb) || !in(cursor,0,1023) ||
           !in(skipped,0,Zones) || !counter(issued) || !counter(abandoned))return false;
        for(int i=0;i<group;++i){
            if(!catalog.get(roster[i]))return false;
            for(int j=0;j<i;++j)if(roster[i]==roster[j])return false;
        }
        for(auto& k:catalog)if(k.parent!=None && (!catalog.get(k.parent) || catalog.get(k.parent)>=&k))return false;
        for(auto& h:herds)if(!catalog.get(h.kind))return false;
        for(auto& c:civilizations)if(!catalog.get(c.kind))return false;
        return (choice==None || catalog.get(choice)) && (fossil==None || catalog.get(fossil));
    }
};
}
