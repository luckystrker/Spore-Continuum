#pragma once
#include "District.h"
#include <Spore/Simulator/cTribeTool.h>
#include <Spore/Simulator/cCommunityLayout.h>
#include <Spore/Simulator/cOrnament.h>
#include <Spore/UTFWin/ImageDrawable.h>

namespace district {
using Tribe=live::SimTribe;
using Worker=live::Citizen;
using Animal=live::Animal;
using Town=village::Village;
using Scene=village::Scene;
using JobAction=village::Action;
inline Town& base(){return live::display.village;}
inline Scene& scene(){return live::display.scene;}
inline V location(Worker* c){return c?crgame::v(c->mPosition):V{};}
inline V land(V p){
    auto info=crgame::sample(p);
    if(!info.valid() || info.wet())return {};
    return p.unit()*info.floor;
}
inline V heading(Worker* c){
    if(!c)return {};
    return creature::tangent(location(c).unit(),crgame::v(c->mOrientation.ToMatrix()*Math::Vector3(0,1,0)));
}
inline V offset(V at,V front,float amount){
    return land((at+creature::tangent(at.unit(),front)*amount).unit()*at.len());
}
inline bool passable(V a,V b){
    if(!a.pos() || !b.pos() || dist(a,b)>168.f)return false;
    int count=limit(int(dist(a,b)/2.5f)+1,2,70);
    V last=land(a);if(!last.pos())return false;
    for(int i=1;i<=count;++i){
        V point=land(a+(b-a)*(float(i)/count));
        if(!point.pos() || fabsf(point.len()-last.len())>2.6f)return false;
        last=point;
    }
    return true;
}
inline Worker* resident(Tribe* t,Id id){
    if(t)for(auto& it:t->mTribeMembers){
        auto* p=it.get();
        if(live::alive(p) && !p->mbDead && p->mpOwnerTribe.get()==t && p->mID==id)return p;
    }
    return nullptr;
}
inline int census(Tribe* t,Id* dst=nullptr){
    int n=0;
    for(auto& c:t->GetTribeMembers()){
        if(!live::alive(c.get()) || c->mbDead || c->mpOwnerTribe.get()!=t || c->mID==None)continue;
        if(dst && n<Workers)dst[n]=c->mID;
        ++n;
    }
    return n;
}
inline void reconcile(Tribe* t,State& s){
    s.adults=s.small=s.selectable=0;
    auto& m=base();
    for(auto& ptr:t->GetTribeMembers()){
        auto* c=ptr.get();
        if(!live::alive(c) || c->mbDead || c->mpOwnerTribe.get()!=t)continue;
        if(!s.form.ok())s.form=crgame::key(c->mSpeciesKey);
        if(c->mAge==1)++s.adults;else ++s.small;
    }
    for(auto& ptr:t->GetSelectableMembers()){
        auto* c=ptr?object_cast<Worker>(ptr.get()):nullptr;
        if(live::able(c,t))++s.selectable;
    }
    m.ui.managedCount=0;
    for(auto& trip:s.people){
        if(trip.worker==None)continue;
        if(!live::citizen(t,trip.worker)){trip=Trip{};continue;}
        m.ui.managed[m.ui.managedCount++]=trip.worker;
    }
    int out=0;
    for(int i=0;i<s.preferred;++i)if(live::citizen(t,s.priority[i]))s.priority[out++]=s.priority[i];
    m.ui.preferredCount=s.preferred=out;
    for(int i=0;i<out;++i)m.ui.preferred[i]=s.priority[i];
    m.ui.lockedWood=s.hold;
}
inline void updateFood(Tribe* me){
    base().ui.lastFood=scene().food=me->GetTotalFood();
}
inline bool allow(Tribe* me,int cost,Nav& n){
    if(me->GetTotalFood()<cost){n.say(L"Не хватает еды",L"Not enough food");return false;}
    if(!base().canSpend(me->GetTotalFood(),cost)){
        n.say(L"Нужен резерв. Разреши расход один раз",L"Reserve protected. Allow one use");return false;
    }
    return true;
}
inline bool charge(Tribe* me,int cost){
    live::Commands game(me);
    if(cost<=0 || !base().canSpend(me->GetTotalFood(),cost) || !game.changeFood(-cost))return false;
    base().ui.overrideMs=0;updateFood(me);return true;
}
inline bool give(Tribe* me,int delta){
    if(!delta)return true;
    live::Commands game(me);
    if(!game.changeFood(delta))return false;
    updateFood(me);return true;
}
inline void recruit(State& s,Book& b,Nav& n,Tribe* t){
    if(census(t)>=Workers){n.say(L"В деревне уже 20 жителей",L"Village at capacity");return;}
    if(s.readyDelay){n.busy();return;}
    constexpr int ration=6;
    if(!allow(t,ration,n))return;
    if(s.marine && !s.coastReady){n.say(L"Сначала обеспечь путь к берегу",L"Secure a route to the shore first");return;}
    int total=census(t),food=t->GetTotalFood();
    if(!charge(t,ration)){n.failed();return;}
    // Count children immediately. The native spawning method builds the citizen
    // and registers it with the original household and reproduction system.
    auto* child=t->SpawnMember(0);
    int now=census(t);
    if(!live::alive(child) && now==total){
        if(!give(t,food-t->GetTotalFood()))profile::mark("stock-error");
        n.say(L"Рождение недоступно",L"Birth unavailable");return;
    }
    int refund=food-ration-t->GetTotalFood();
    if(refund && !give(t,refund))profile::mark("stock-error");
    s.readyDelay=5;s.households++;reconcile(t,s);
    b.record(Cause::Population,s.tribe,live::alive(child)?child->mID:None,1,Scope::Local);
    n.say(L"В семье родился детёныш",L"A child joined the village");
}
struct Residents {
    int index=0,count=0;
    Id member[Workers]{},chosen=None,face=None;
    IWindowPtr icon;
    crgame::CameraSwitch follow;
    bool tracking=false;
    void close(){
        if(tracking)follow.show(nullptr);
        tracking=false;
        live::controls::detach(icon);face=None;chosen=None;index=count=0;
    }
    Worker* get(Tribe* t)const{return resident(t,chosen);}
    Worker* adult(Tribe* t)const{return live::citizen(t,chosen);}
    void select(Tribe* t,int direction=0){
        Id old=chosen;
        count=low(Workers,census(t,member));index=0;
        if(!count){chosen=None;return;}
        if(!direction && base().ui.choice!=None && chosen==None)old=base().ui.choice;
        for(int i=0;i<count;i++)if(member[i]==old)index=i;
        if(direction)index=wrap(index,count,direction);
        chosen=member[index];
        if(direction && adult(t) && base().ui.pilot==None)base().ui.choice=chosen;
    }
    void camera(Tribe* t){
        auto* c=live::citizen(t,base().ui.pilot);
        if(!c || continuity::more){
            if(tracking)follow.show(nullptr);
            tracking=false;return;
        }
        creature::Actor a{};
        a.id=c->mID;a.pos=location(c);a.forward=heading(c);a.radius=1.5f;
        V front=creature::turn(a.forward,a.pos.unit(),crgame::lens.orbit);
        crgame::Ocean ocean;crgame::Game env(ocean,follow);
        auto view=creature::compose(a,front,crgame::lens.zoom*1.25f,crgame::lens.pitch,nullptr,env);
        tracking=follow.show(&view);
    }
    void portrait(Tribe* t,sheets::Native& board){
        if(icon)icon->SetVisible(false);
        auto* p=get(t);
        if(!p || !board.root)return;
        if(icon && icon->GetParent()!=board.root.get()){live::controls::detach(icon);face=None;}
        if(!icon){icon=UTFWin::IWindow::CreatePanel(board.root.get());if(!icon)return;}
        if(face!=p->mID){
            Key form=crgame::key(p->mSpeciesKey);
            if(!form.ok() || !Resource::IResourceManager::Get())return;
            ResourceKey image(form.instance,0x2f7d0004,form.group);
            if(!ResourceManager.FindRecord(image)){
                image=ResourceKey(form.instance,0x2f7d0004,0x40626201);
                if(!ResourceManager.FindRecord(image))return;
            }
            UTFWin::IImageDrawable::SetImageForWindow(icon.get(),image);
            face=p->mID;
        }
        icon->SetControlID(0xc0727715);icon->SetArea(Math::Rectangle(305,52,349,96));
        icon->SetVisible(true);icon->Invalidate();
    }
};
inline bool blocked(Tribe* t,State& s,V p,int ignore,float margin){
    if(!p.pos() || dist(p,s.home)<margin+2 || dist(p,crgame::v(t->mpHut->mPosition))<margin+3)return true;
    for(auto& obj:t->mTools)if(live::alive(obj.get()) && obj->mToolType!=ignore && dist(crgame::v(obj->mPosition),p)<margin+2.f)return true;
    for(const auto& built:s.sites)if(built.placed && built.type!=ignore && (dist(built.entry,p)<margin || dist(built.at,p)<margin+2.f))return true;
    for(auto& camp:s.camps)if(camp.serial && !camp.closed && dist(camp.at,p)<margin+1.f)return true;
    if(s.beach.pos() && dist(s.beach,p)<margin)return true;
    return false;
}
inline bool room(Tribe* t,State& s,House& h){
    if(!in(h.type,1,Sheds) || !h.at.pos())return false;
    h.at=land(h.at);
    if(!h.at.pos() || dist(s.home,h.at)>high(38.f,t->mZoningRadius+9.f) || blocked(t,s,h.at,h.type,4))return false;
    const V up=h.at.unit(),front=creature::tangent(up,s.home-h.at);
    h.entry=offset(h.at,front,4.7f);
    if(!h.entry.pos() || blocked(t,s,h.entry,h.type,1.3f) || !passable(s.home,h.entry))return false;
    for(int i=0;i<8;i++){
        V sample=offset(h.at,creature::turn(front,up,creature::Pi*.25f*i),3.1f);
        if(!sample.pos() || fabsf(sample.len()-h.at.len())>1.45f)return false;
    }
    // A proposed footprint cannot occupy the approach to a different workshop.
    auto pinches=[&](V end){
        V line=end-s.home;
        float len=line.len2();if(!end.pos() || len<.1f)return false;
        float along=limit((h.at-s.home).dot(line)/len,0.f,1.f);
        return dist(h.at,s.home+line*along)<3.15f;
    };
    for(auto& old:s.sites)if(old.placed && old.type!=h.type && pinches(old.entry))return false;
    if(s.coast() && pinches(s.beach))return false;
    return true;
}
inline bool place(Tribe* t,Simulator::cTribeTool* object,House& h){
    if(!live::alive(object) || object->mToolType!=h.type || !h.at.pos())return false;
    Simulator::cLayoutSlot* slot=nullptr;
    for(auto& spot:t->mTribeLayout.mSlots){
        if(spot.mpObject.get()==object){slot=&spot;break;}
        if(!slot && !spot.mIsOccupied && !spot.mpObject)slot=&spot;
    }
    if(!slot)return false;
    auto old=object->mPosition;
    auto target=crgame::vectorOf(h.at);
    object->SetPosition(target);
    if(dist(crgame::v(object->GetPosition()),h.at)>1.5f){object->SetPosition(old);return false;}
    object->SetOrientation(object->GetOrientationYawTowards(crgame::vectorOf(h.entry)));
    slot->mPosition=target;
    if(slot->mpObject.get()!=object)slot->SetObject(object);
    h.object=object->mID;
    return true;
}
inline void reopen(Tribe* t,State& s){
    for(auto& h:s.sites)if(h.placed){
        auto* tool=t->GetToolByType(h.type);
        if(!live::alive(tool))continue;
        if((h.object!=tool->mID || dist(crgame::v(tool->mPosition),h.at)>1.5f) && room(t,s,h))place(t,tool,h);
    }
}
inline void unhold(State& s){s.proposal=House{};s.hold=0;base().ui.lockedWood=0;}
inline int price(State& s,Tribe* t,int type){
    if(t->GetToolByType(type))return 1;
    return high(2,4-int(s.culture.learned(Knowledge::Joinery))-int(s.culture.way==Way::Builders));
}
inline void preview(State& s,Nav& n,Tribe* me,Worker* who,int type,V cursor){
    if(!who || !in(type,1,Sheds)){n.missing();return;}
    int cost=price(s,me,type);
    if(base().s.wood<cost){n.say(L"Не хватает стройматериалов",L"Insufficient timber");return;}
    House h{};h.type=type;h.placed=1;
    h.at=cursor.pos()?cursor:offset(location(who),heading(who),5);
    if(!room(me,s,h)){n.say(L"Нужны ровное место и проход",L"Level ground and clear access needed");return;}
    s.proposal=h;s.hold=base().ui.lockedWood=cost;
    n.say(L"Место выбрано. Материал отложен",L"Site selected. Timber reserved");
}
inline void build(State& s,Nav& n,Book& b,Tribe* me){
    House h=s.proposal;
    if(!s.hold || !h.placed || s.hold!=price(s,me,h.type) || s.hold>base().s.wood || !room(me,s,h)){
        unhold(s);n.say(L"Место изменилось. Резерв снят",L"Site changed. Timber released");return;
    }
    auto* tool=me->GetToolByType(h.type);bool created=false;
    int food=me->GetTotalFood();
    if(!tool){tool=me->CreateTool(h.type);created=live::alive(tool);}
    if(!live::alive(tool) || !place(me,tool,h)){
        if(created)me->RemoveTool(tool);
        if(!give(me,food-me->GetTotalFood()))profile::mark("stock-error");
        unhold(s);n.failed();return;
    }
    if(!give(me,food-me->GetTotalFood())){
        if(created)me->RemoveTool(tool);
        unhold(s);profile::mark("stock-error");n.failed();return;
    }
    base().s.wood-=s.hold;
    s.sites[h.type-1]=h;unhold(s);s.recheck=0;
    if(created){s.culture.learn(b,Knowledge::Joinery);s.culture.count(Way::Builders);}
    b.record(Cause::Structure,s.tribe,h.object,h.type,Scope::Local);
    n.ok();
}
}
