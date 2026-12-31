#pragma once
#include "Climate.h"
#include <Spore/Terrain/ITerrain.h>

namespace galaxy {
inline bool colorValid(int* color){return in(color[0],0,63) && in(color[1],0,13) && in(color[2],0,13);}
inline bool colored(const Pattern& o){return o.color[0]>=0 || o.color[1]>=0 || o.color[2]>=0;}
inline bool equalZone(const Sculpt& a,const Sculpt& b){
    return a.effect==b.effect && a.radius==b.radius && a.niche==b.niche && dist(a.ray,b.ray)<.00001f;
}
inline bool clearAround(State& s,World& w,V center,float radius){
    if(!center.pos())return false;
    auto clear=[&](V at){return !at.pos() || dist(at.unit()*center.len(),center)>28.f+24.f*radius;};
    auto* home=s.journey.base(w.id);
    if(home && !clear(home->pos))return false;
    if(s.journey.visit.world==w.id && (!clear(s.journey.visit.start) || !clear(s.journey.visit.pos)))return false;
    for(V p:w.colony.position)if(!clear(p))return false;
    for(auto& site:s.journey.sites)if(site.world==w.id && !clear(site.pos))return false;
    return true;
}
inline bool regionOpen(State& s,World& w,V center,float radius){
    if(!clearAround(s,w,center,radius))return false;
    auto* raw=native(s,&w);if(!raw)return false;
    for(auto* civ:raw->mCivData)if(civ)for(auto* p:civ->mCities)if(p && dist(center,crgame::v(p->mPosition))<80.f*radius)return false;
    for(auto* p:raw->mTribeData)if(p && dist(center,crgame::v(p->mPosition))<55.f*radius)return false;
    return true;
}
inline V localPoint(V ray){
    auto h=crgame::sample(ray.unit()*550.f);
    return h.valid()?ray.unit()*(h.floor+.05f):V{};
}
inline bool brushKnown(Id effect){
    auto* inv=inventory();if(!inv)return false;
    for(auto& e:inv->mInventoryItems){
        if(!e || e->GetType()!=Tool::TYPE)continue;
        auto& t=*static_cast<Tool*>(e.get());
        if(t.GetPanelID().instanceID==id("SculptingPanel") && t.mHitGroundEffectID==effect &&
           !(t.mFlags&Tool::kFlagUsesAmmo) && t.mItemCount)return true;
    }
    return false;
}
template<class Check>inline Pattern fitted(const Pattern& input,Check can){
    Pattern out=input;out.used=0;
    for(int i=0;i<input.used;++i)if(can(input.zones[i]))out.zones[out.used++]=input.zones[i];
    for(int i=out.used;i<Zones;++i)out.zones[i]={};
    return out;
}
inline Terrain::ITerrain* visibleTerrain(State& s,World* p){
    if(!p || !presentWorld(s,*p) || !Simulator::cPlanetModel::Get() || !PlanetModel.mpTerrain ||
       PlanetModel.mpTerrain->IsLoading())return nullptr;
    return PlanetModel.mpTerrain.get();
}
inline bool applyTint(Terrain::ITerrain& ground,const Pattern& which,int original[3]){
    if(!colorValid(original))return false;
    int c[3]{},actual[3]{};
    for(int i=0;i<3;++i)c[i]=which.color[i]>=0?which.color[i]:original[i];
    if(!colorValid(c))return false;
    ground.SetPlanetInfo(c[0],c[1],c[2]);
    ground.GetPlanetInfo(actual,actual+1,actual+2);
    return actual[0]==c[0] && actual[1]==c[1] && actual[2]==c[2];
}
inline Id sculptPlanet(Terrain::ITerrain& ground,const Sculpt& zone){
    if(!zone.valid())return None;
    V p=localPoint(zone.ray);if(!p.pos())return None;
    Transform transform;
    auto at=crgame::vectorOf(p);
    transform.SetOffset(at).SetRotation(ground.GetOrientation(crgame::vectorOf(zone.ray))).SetScale(zone.radius);
    auto id=ground.AddPlayerModification(transform,zone.effect);
    return id!=None && ground.HasPlayerModification(id)?id:None;
}
struct Sculptor {
    Id at=None,previewWorld=None;
    Niche niche=Niche::Plains;
    int selected=0,shade[3]{-1,-1,-1},scale=1,skipped=0,turn=0;
    Pattern preview{};
    bool pasted=false,staged=false;
    void reset(){*this=Sculptor{};}
    void invalidate(){staged=pasted=false;previewWorld=None;skipped=0;}
    void observe(State& s){
        auto* p=s.here();
        if(!p || s.context!=0){at=None;invalidate();return;}
        if(at==p->id)return;
        auto* ground=visibleTerrain(s,p);if(!ground)return;
        reset();at=p->id;
        auto* e=s.life.scene(at);
        if(e && mutableWorld(s,*p)){
            if(e->painted)applyTint(*ground,e->style,e->original);
            // Restore stamps only if GA did not retain the owned handle.
            for(int i=0;i<e->style.used;++i){
                auto& z=e->style.zones[i];auto& stamp=e->stamps[i];
                if(stamp!=None && ground->HasPlayerModification(stamp))continue;
                if(regionOpen(s,*p,localPoint(z.ray),z.radius) && brushKnown(z.effect))stamp=sculptPlanet(*ground,z);
            }
        }
        ground->GetPlanetInfo(shade,shade+1,shade+2);
    }
    V point(State& s){
        V pos=position(avatar());
        if(!pos.pos())return {};
        V up=pos.unit();
        if(turn)up=(up+creature::turn(creature::tangent(up,{1,.5f,-.2f}),up,turn*creature::Pi/4)*.12f).unit();
        return localPoint(up);
    }
    void prepare(State& s,World& p,Nav& n,Toolbox& items,bool pattern,bool paintOnly){
        invalidate();
        auto* ground=visibleTerrain(s,&p);
        if(!ground || !mutableWorld(s,p)){n.say(L"Нужна обычная планета под тобой",L"Enter an editable planet");return;}
        if(pattern){
            if(!s.life.reusable){n.missing();return;}
            preview=fitted(s.life.stencil,[&](const Sculpt& z){
                return brushKnown(z.effect) && regionOpen(s,p,localPoint(z.ray),z.radius);
            });
            skipped=s.life.stencil.used-preview.used;
            if(skipped && !preview.used && !colored(preview) && preview.aim.near(climate(p))){n.missing();return;}
            pasted=true;
        }else{
            auto* old=s.life.scene(p.id);preview=old?old->style:Pattern{};preview.aim=climate(p);
            if(paintOnly)preview.color[selected]=shade[selected];
            else{
                auto* t=items.sculpt(s);
                if(!t || !brushKnown(t->mHitGroundEffectID)){n.say(L"Выбери многоразовую кисть в списке",L"Select a reusable sculpting tool");return;}
                auto pos=point(s);float radius=.5f+.5f*scale;
                if(preview.used>=Zones || !regionOpen(s,p,pos,radius)){n.say(L"Мало места или рядом жильё",L"No room or settlement nearby");return;}
                preview.zones[preview.used++]={t->mHitGroundEffectID,pos.unit(),radius,niche};
            }
        }
        if(!preview.valid()){n.failed();return;}
        previewWorld=p.id;staged=true;n.say(L"Предпросмотр. Проверь метки",L"Preview. Check the markers");
    }
    bool commit(State& s,World& p,Book& b,bool undo){
        auto* g=visibleTerrain(s,&p);if(!g || !mutableWorld(s,p))return false;
        auto& d=s.life;auto* old=d.scene(p.id);
        if(undo?(!old || !old->reversible):(!staged || previewWorld!=p.id))return false;
        if(!old && (d.edits.full() || s.nextId>=0xeffffffcu))return false;
        Biome save=old?*old:Biome{};
        if(!old){save.world=p.id;g->GetPlanetInfo(save.original,save.original+1,save.original+2);}
        auto before=save.style;before.aim=climate(p);
        auto after=undo?save.previous:preview;
        bool climateEdit=undo?save.priorClimate:pasted;
        if(!climateEdit)after.aim=before.aim;
        if(!colorValid(save.original) || !after.valid())return false;
        int common=0;
        while(common<low(before.used,after.used) && equalZone(before.zones[common],after.zones[common]))++common;
        for(int i=common;i<after.used;++i){
            auto& z=after.zones[i];
            if(!brushKnown(z.effect) || !regionOpen(s,p,localPoint(z.ray),z.radius))return false;
        }
        Id added[Zones]{};int count=0;
        auto restore=[&](){
            for(int j=0;j<count;++j)g->RemovePlayerModification(added[j]);
            for(int j=common;old && j<before.used;++j){
                auto& handle=old->stamps[j];
                if(handle==None || !g->HasPlayerModification(handle))handle=sculptPlanet(*g,before.zones[j]);
            }
            applyTint(*g,before,save.original);return false;
        };
        for(int j=common;j<after.used;++j){
            Id marker=sculptPlanet(*g,after.zones[j]);if(marker==None)return restore();
            added[count++]=marker;
        }
        for(int j=common;j<before.used;++j){
            Id marker=save.stamps[j];
            if(marker!=None && g->HasPlayerModification(marker) && !g->RemovePlayerModification(marker))return restore();
        }
        if((colored(before) || colored(after)) && !applyTint(*g,after,save.original))return restore();
        if(climateEdit && !before.aim.near(after.aim)){
            if(!publishClimate(s,p,after.aim))return restore();
            if(auto* t=d.work(p.id)){t->running=0;t->hand=1;}
        }
        if(!old)save.id=s.next();
        for(int j=common;j<Zones;++j)save.stamps[j]=j<after.used?added[j-common]:None;
        save.previous=before;save.style=after;save.reversible=!undo;save.painted=colored(after);
        save.priorClimate=climateEdit;
        if(!old)old=d.edits.add(save.id);
        *old=save;
        d.skipped=skipped;g->GetPlanetInfo(shade,shade+1,shade+2);
        Id operation=s.next();
        witness(s,p,b,undo?2:8,operation);
        b.record(Cause::Climate,s.player,p.id,undo?-1:after.used,Scope::Local,operation);
        invalidate();return true;
    }
    void act(State& s,Book& b,World* p,Nav& n,int k,Toolbox& items,Consent& c){
        if(!p){n.missing();return;}
        if(k!=LApply && k!=LUndo)invalidate();
        if(k==LSelect){selected=wrap(selected,3);return;}
        if(k==LIncrease || k==LReduce){shade[selected]=wrap(high(0,shade[selected]),selected?14:64,k==LIncrease?1:-1);return;}
        if(k==LScale){scale=wrap(scale,4);return;}
        if(k==LZone){niche=Niche(wrap(int(niche),4));return;}
        if(k==LMove){turn=wrap(turn,9);return;}
        if(k==LStencil){
            if(!presentWorld(s,*p)){n.missing();return;}
            auto* old=s.life.scene(p->id);
            auto copy=old?old->style:Pattern{};copy.aim=climate(*p);
            if(auto* g=visibleTerrain(s,p))g->GetPlanetInfo(copy.color,copy.color+1,copy.color+2);
            if(!copy.valid()){n.failed();return;}
            s.life.stencil=copy;s.life.reusable=1;n.say(L"Сохранено без жителей и баз",L"Saved without settlers or bases");return;
        }
        if(k==LSculpt || k==LPaste || k==LLook){prepare(s,*p,n,items,k==LPaste,k==LLook);return;}
        if(k!=LApply && k!=LUndo)return;
        if(!c.allow(s,p,b,n,k,k==LUndo?2:8))return;
        if(commit(s,*p,b,k==LUndo))n.ok();else n.say(L"Не удалось применить правку",L"Edit could not be applied");
    }
    void panel(State& s,World* p,Nav& n,Sheet& q){
        auto* e=p?s.life.scene(p->id):nullptr;
        bool active=staged && p && p->id==previewWorld;
        const wchar_t* channels[]={n.t(L"Суша",L"Ground"),n.t(L"Небо",L"Sky"),n.t(L"Вода",L"Water")};
        if(n.page==2){
            q.format(clearText,n.t(L"%ls   %d    Кисть ×%.1f    Зон %d/%d",L"%ls   %d    Brush ×%.1f   Zones %d/%d"),
                channels[selected],high(0,shade[selected]),.5f+.5f*scale,e?e->style.used:0,Zones);
            q.row({{LSelect,channels[selected]},{LReduce,L"−"},{LIncrease,L"+"},{LLook,n.t(L"Цвет",L"Color")}});
            q.row({{LZone,habitatName(niche,n)},{LScale,n.t(L"Радиус",L"Size")},{LMove,n.t(L"Точка",L"Point")}});
            q.row({{LFromShelf,n.t(L"Выбор кисти",L"Pick tool")},{LSculpt,n.t(L"Примерить",L"Preview")}});
        }else{
            if(s.life.reusable)q.format(accent,n.t(L"Зоны %d    Тепло %d    Воздух %d",L"Zones %d    Heat %d    Air %d"),
                s.life.stencil.used,int(100*s.life.stencil.aim.heat),int(100*s.life.stencil.aim.air));
            else q.text(n.t(L"Запомни облик текущего мира",L"Store a planet design first"),muted);
            q.text(n.t(L"Растения и постройки останутся",L"Flora and buildings stay put"));
            q.row({{LStencil,n.t(L"Запомнить",L"Store")},{LPaste,n.t(L"Примерить",L"Preview"),false,s.life.reusable!=0}});
        }
        if(active)q.format(accent,n.t(L"Примерка    Зон %d    Пропущено %d",L"Preview    %d zones    %d skipped"),preview.used,skipped);
        q.row({{LApply,n.t(L"Применить",L"Confirm"),false,active},{LDismiss,n.t(L"Сброс",L"Clear"),false,active},
            {LUndo,n.t(L"Отменить",L"Undo"),false,e && e->reversible}});
    }
    void pin(State& s,sheets::Native& root,sheets::Markers& pins,Nav& n){
        if(n.area!=Climate || !in(n.page,2,3) || !s.here() || !visibleTerrain(s,s.here()))return;
        if(staged && s.planet==previewWorld){
            for(int i=0;i<preview.used;++i){
                auto& z=preview.zones[i];auto p=localPoint(z.ray);
                if(p.pos())pins.label(root,p,habitatName(z.niche,n),accent);
            }
        }else if(n.page==2){
            auto p=point(s);if(p.pos())pins.label(root,p,habitatName(niche,n),accent);
        }
    }
};
}
