#pragma once
#include "Habitat.h"
namespace creature {
// Mark resident ecotypes before resolving a target, not after a grab. A giant
// is an individual; the other two residents of a reef stay at their own size.
inline void flagResidents(const State& s,Frame& f){
    for(int i=0;i<f.count;++i){
        auto& a=f.local[i];
        for(int j=0;j<s.reefCount;++j){
            auto& reef=s.reefs[j];
            if(reef.herd==a.herd && reef.elder==a.id && a.species==reef.giantForm){
                a.giant=true;
                a.mass=high(a.mass,500.f);
                a.radius=high(a.radius,2.2f);
                if(auto* h=const_cast<Herd*>(f.herd(a.herd)))h->giant=true;
            }
        }
        for(auto& flight:s.flyers)if(flight.id==a.id && flight.form==a.species)a.flying=true;
    }
}
inline void visitReef(World& w,Frame& f,Host& host){
    auto& s=w.s;
    if(!s.aquatic())return;
    for(int j=0;j<s.reefCount;++j){
        auto& r=s.reefs[j];
        if(r.herd==None || dist(f.hero.pos,r.at)>65)continue;
        for(int i=0;i<f.count;++i){
            auto& a=f.local[i];
            if(!a.live() || a.herd!=r.herd || !a.age || a.owned || f.inPack(a.id) ||
               w.ui.held==a.id || a.id==w.ui.attack)continue;
            if(r.elder==None){
                // First member of an established shoal becomes its elder.
                auto* g=s.groupById(a.herd);if(!g || g->forage<2 || a.giant || g->population<2)continue;
                if(host.scale(a.id,3.8f*a.scale)){
                    r.elder=a.id;r.giantForm=a.species;r.originalSize=a.scale;
                    s.log(Event::Adapt,a.id,g->line,4);
                }
            }else if(a.id==r.elder && a.species==r.giantForm && fabsf(a.scale-r.originalSize)<.02f)
                host.scale(a.id,r.originalSize*3.8f);
        }
    }
}
// Wild winged adults seek a real higher landing site. Do not recruit an
// owned animal, a giant or a companion into the patrol. A returning flyer
// uses its starting perch if the destination ceased to be safe.
inline bool perch(V p,V facing,Host& host,V& out){
    V up=p.unit();float best=-1.e6f;
    for(int k=0;k<8;++k){
        V q=p+turn(tangent(up,facing),up,.78539816f*k)*(18.f+4.f*(k%4));
        auto at=host.surface(q);
        if(!at.valid() || at.wet() || at.floor<=best || fabsf(at.floor-p.len())>16)continue;
        best=at.floor;out=q.unit()*at.floor;
    }
    return out.pos();
}
inline void wildlife(World& w,Frame& f,Host& host,int dt){
    auto& s=w.s;auto& u=w.ui;
    if(!u.wildDelay){
        visitReef(w,f,host);
        u.wildDelay=5200;
        if(!s.aquatic()){
            for(int i=0;i<f.count;++i){
                auto& a=f.local[i];
                if(!rival(f,a) || !a.wings || a.giant || a.flying || a.id==w.ui.held ||
                   a.attacker!=None || dist(a.pos,f.hero.pos)>65 || dist(a.pos,f.hero.pos)<9)continue;
                bool known=false;Flyer* slot=nullptr;
                for(auto& q:s.flyers){if(q.id==a.id)known=true;if(!slot && q.id==None)slot=&q;}
                auto here=host.surface(a.pos);
                if(known || !slot || !here.valid() || here.wet() || fabsf(here.floor-a.pos.len())>1.8f)continue;
                V end{};if(!perch(a.pos,a.forward,host,end))continue;
                *slot={a.id,a.species,a.pos,end,0,0};
                if(!u.timer && s.airborne())u.say(Hint::Sky);
                break;
            }
        }
    }
    for(auto& q:s.flyers){
        if(q.id==None)continue;
        auto* a=f.unit(q.id);
        if(!a || !a->live() || a->species!=q.form || a->owned || f.inPack(q.id) || u.held==q.id){
            if(q.id!=u.held)host.release(q.id);
            q=Flyer{};continue;
        }
        q.ms+=dt;
        if(!a->wings || q.ms>11500 || dist(a->pos,f.hero.pos)>90 || s.aquatic())q.returning=1;
        V end=q.returning?q.perch:q.aim;
        auto at=host.surface(end);
        if(!at.valid() || at.wet()){q.returning=1;end=q.perch;}
        auto current=host.surface(a->pos);
        float gap=dist(a->pos.unit()*end.len(),end);
        if(q.ms>27000 || gap<1.6f && fabsf(a->pos.len()-end.len())<.7f && (q.returning || q.ms>3500)){
            host.release(q.id);q=Flyer{};continue;
        }
        if(gap>3 && current.valid()){
            float rise=low(9.f,gap*.52f);
            float altitude=high(current.floor,current.sea)+rise;
            if(a->pos.len()<altitude-2)end=a->pos.unit()*altitude;
            else end=end.unit()*high(altitude,end.len()+rise);
        }
        if(!accompany(host,*a,end,dt,false,true))q.returning=1;
    }
}
}
