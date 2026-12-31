#pragma once
#include "Field.h"

namespace galaxy {
inline Key homeDesign(State& s,Book& b){
    auto asset=availableDesign(b,Type::Building);
    if(asset.ok())return asset;
    if(workshop::available(s.journey.house))return s.journey.house;
    return legacyModel(s,kBuildingHouse);
}
inline bool friendlySite(State& s,const World* w){
    if(!w || !s.local(w) || w->protectedWorld() || w->wildlife || inhabited(*w) || w->owner!=None)return false;
    auto* star=s.host(w);
    return star && !star->protectedSite && (!s.faction(star->empire) || s.rules(star->empire));
}
inline bool inCamp(State& s,const Camp* home){
    auto& v=s.journey.visit;
    return home && home->owner==s.player && v.ground() && home->world==s.planet &&
        v.world==home->world && dist(v.pos,home->pos)<=15 && v.vehicle==Mount::None && surface(s);
}
inline V padAt(V center,V heading){
    auto back=level(center+creature::tangent(center.unit(),heading)*4.5f,false);
    if(!back.pos())return {};
    for(int k=0;k<8;++k){
        auto at=level(back+creature::turn(creature::tangent(back.unit(),heading),back.unit(),k*creature::Pi*.25f)*3.95f,false);
        if(!at.pos() || fabsf(back.len()-at.len())>1.3f)return {};
    }
    return back;
}
inline V galleryPosition(const Camp& home,int i){
    auto up=home.pos.unit(),front=creature::tangent(up,home.heading);
    auto& local=home.offsets[i];
    auto place=level(home.pos+front*local.x+front.cross(up)*local.y,false);
    return place.pos()?place+place.unit()*local.z:V{};
}
inline Id makeExhibit(const Camp& home,int i){
    V at=galleryPosition(home,i);
    if(!at.pos())return None;
    return marker(at,home.pos-at,home.assets[i],.56f,avatar(),home.use==Purpose::Gallery);
}
struct Camps {
    Id rendered=None,region=None;
    int cooldown=0;
    Purpose next=Purpose::Home;
    int type=0,index=0;
    static constexpr int price=1600;
    void remove(Camp& home){
        dismiss<Ornament>(home.building,home.builder);
        for(auto& obj:home.objects)dismiss<Ornament>(obj,home.builder);
        home.builder=None;
    }
    void leave(State& s){
        auto& j=s.journey;
        if(auto* home=j.bases.get(rendered))remove(*home);
        for(auto& p:j.sites)if(p.attachment!=None && p.world==region){
            dismiss<Ornament>(p.artifact,p.attachment);p.attachment=None;
        }
        region=rendered=None;cooldown=0;
    }
    void scene(State& s,Book& b,int dt){
        if(!surface(s) || s.planet!=region)leave(s);
        auto* ship=avatar();if(!ship || !surface(s))return;
        region=s.planet;
        cooldown=remaining(cooldown,dt);if(cooldown)return;
        cooldown=1300;
        auto& j=s.journey;
        auto* home=j.base(s.planet);
        if(home && home->owner==s.player && home->active){
            rendered=home->id;
            if(home->builder!=None && home->builder!=ship->mID)remove(*home);
            home->builder=ship->mID;
            V at=level(home->pos,false);
            if(!at.pos())remove(*home);
            else{
                home->pos=at;
                if(auto* building=member<Ornament>(home->building,home->builder))building->SetPosition(crgame::vectorOf(at));
                else home->building=marker(at,home->heading,home->house,1.f,ship,false);
                for(int i=0;i<home->shown;++i){
                    auto pt=galleryPosition(*home,i);
                    if(!pt.pos()){dismiss<Ornament>(home->objects[i],home->builder);continue;}
                    if(auto* obj=member<Ornament>(home->objects[i],home->builder))obj->SetPosition(crgame::vectorOf(pt));
                    else home->objects[i]=makeExhibit(*home,i);
                }
            }
        }
        if(!j.visit.landed() || j.visit.world!=s.planet)return;
        V center=j.visit.pos;
        if(auto* w=s.here())mapSites(s,b,*w,center);
        for(auto& p:j.sites){
            if(p.world!=s.planet || !p.ready || p.story==0 || dist(p.pos,center)>85)continue;
            if(p.attachment!=ship->mID){
                dismiss<Ornament>(p.artifact,p.attachment);p.attachment=ship->mID;
            }
            if(member<Ornament>(p.artifact,ship->mID))continue;
            // Culture buildings are runtime references only. The site and
            // bearings survive a missing visual or a changed collection.
            Key model=legacyModel(s,p.type==Place::Ruins?kBuildingCityHall:kBuildingIndustry);
            auto direction=creature::tangent(p.pos.unit(),{.25f,1,0});
            p.artifact=marker(p.pos,direction,model,p.type==Place::Ruins?.75f:.36f,ship,true);
        }
    }
    void found(State& s,Book& b,Nav& n){
        auto& j=s.journey;auto& walk=j.visit;auto* w=s.here();
        if(!surface(s) || !friendlySite(s,w) || !walk.ground() || walk.vehicle!=Mount::None ||
            walk.world!=s.planet || !avatar() || j.base(s.planet)){
            n.say(L"Нужна свободная планета и суша",L"Find dry land on a free world");return;
        }
        auto foundation=padAt(walk.pos,walk.heading);
        if(!foundation.pos()){n.say(L"Нужна ровная площадка впереди",L"Find flat land ahead");return;}
        auto design=homeDesign(s,b);
        if(!workshop::available(design)){n.say(L"Сначала создай проект постройки",L"Design a building first");return;}
        if(s.accounts.personal<price){n.funds();return;}
        if(j.sites.full() || j.bases.full()){n.fit();return;}
        auto* home=j.bases.add(s.next());if(!home){n.fit();return;}
        home->world=walk.world;home->owner=s.player;home->ship=walk.ship;home->house=design;
        home->pos=foundation;home->heading=creature::tangent(foundation.unit(),walk.heading*-1.f);
        home->builder=avatar()->mID;home->use=next;home->visits=1;home->supplied=b.second;home->stock=1;
        home->building=marker(foundation,home->heading,design,1.f,avatar(),false);
        if(home->building==None || !s.post(b,s.player,None,price,Bill::Construction,home->id)){
            remove(*home);j.bases.undo(home);n.failed();return;
        }
        rendered=home->id;region=s.planet;
        walk.camp=home->id;j.house=design;j.lastVisit=walk.id;
        mapSites(s,b,*w,foundation);
        b.record(Cause::Structure,s.player,s.planet,int(next),Scope::Private,home->id);
        n.say(L"База принадлежит капитану",L"Base registered to the captain");
    }
    static Type exhibitType(int kind){
        const Type options[]={Type::Species,Type::Body,Type::Outfit,Type::Plant,Type::Building,Type::Vehicle,Type::Ship};
        return options[limit(kind,0,6)];
    }
    const Design* choice(Book& b){
        auto k=exhibitType(type);
        return b.archive.find(b.archive.chosen[int(k)]);
    }
    void exhibit(State& s,Book& b,Nav& n){
        auto* home=s.journey.base(s.planet);
        auto* design=choice(b);
        if(!inCamp(s,home) || !design || !design->compatible || !workshop::available(design->asset)){n.missing();return;}
        if(home->use!=Purpose::Gallery && home->use!=Purpose::Preserve){n.failed();return;}
        if(home->use==Purpose::Preserve && design->type!=Type::Species && design->type!=Type::Plant && design->type!=Type::Body){
            n.say(L"Здесь принимают только виды",L"Reserve accepts life forms only");return;
        }
        for(int i=0;i<home->shown;i++)if(home->display[i]==design->id || home->assets[i]==design->asset){
            n.say(L"Экспонат уже здесь",L"Already on display");return;
        }
        if(home->shown==8){n.fit();return;}
        int slot=home->shown;float angle=(slot+1)*creature::Pi/4.f;
        home->offsets[slot]={cosf(angle)*6.f,sinf(angle)*6.f,.05f};
        home->assets[slot]=design->asset;home->display[slot]=design->id;
        home->objects[slot]=makeExhibit(*home,slot);
        if(home->objects[slot]==None){home->assets[slot]={};home->display[slot]=0;n.failed();return;}
        ++home->shown;index=slot;
        b.record(Cause::Structure,s.player,home->id,slot+1,Scope::Private,design->id);n.ok();
    }
    void service(State& s,Book& b,Field& field,Nav& n){
        auto* home=s.journey.base(s.planet);
        if(!inCamp(s,home)){n.say(L"Подойди к базе пешком",L"Approach the base on foot");return;}
        auto& j=s.journey;
        if(home->use==Purpose::Home){
            field.heal(s,100);j.visit.oxygen=100;j.suit=100;
            for(auto& c:j.team)c.fatigue=0;
            n.say(L"Отряд отдохнул. Костюм восстановлен",L"Crew rested and suit restored");
        }else if(home->use==Purpose::Laboratory){
            if(j.relics.pattern==7 && !j.relics.learned && decode(s,b)){n.say(L"Раскрыт язык хранителей",L"Keeper language decoded");return;}
            if(!home->stock){n.say(L"Ожидается поставка материалов",L"Supplies will be delivered soon");return;}
            if(j.suit>=100 && j.visit.health>=100){n.say(L"Костюм и отряд в норме",L"Crew and suit at full strength");return;}
            --home->stock;field.heal(s,100);j.suit=100;n.ok();
        }else exhibit(s,b,n);
    }
    void tick(State& s,Book& b){
        for(auto& c:s.journey.bases)if(c.active && c.use==Purpose::Laboratory && b.second>=c.supplied+60){
            c.stock=low(4,c.stock+1);c.supplied=b.second;
        }
        auto& j=s.journey;
        auto* home=j.base(s.planet);
        if(inCamp(s,home) && j.lastVisit!=j.visit.id){
            ++home->visits;j.visit.camp=home->id;j.lastVisit=j.visit.id;
            b.record(Cause::Return,s.player,home->id,home->visits,Scope::Private,j.lastVisit);
        }
    }
};
}
