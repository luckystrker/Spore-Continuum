#pragma once
#include "Atlas.h"
namespace galaxy {
// Persistent keys here are GA IDs. Atlas IDs are scoped to a single
// campaign and cannot identify the same object in another save.
struct Kinship {
    Id group=None,game[2]{None,None},planet[2]{None,None},empire[2]{None,None};
    Key form[2]{};
    uint32_t version[2]{};
    int met=0;
    bool valid()const{
        if(group==None)return game[0]==None && game[1]==None;
        return group && game[0]!=None && game[0]!=game[1] && planet[0]!=None && planet[1]!=None &&
            (planet[0]&0xffffffu)!=(planet[1]&0xffffffu) && form[0].ok() && form[1].ok() &&
            version[0]<0x7fffffffu && version[1]<0x7fffffffu && bit(met) &&
            (!met || (game[1]!=None && empire[0]!=None && empire[1]!=None && empire[0]!=empire[1]));
    }
    bool merge(const Kinship& other,int side){
        if(!in(side,0,1) || !valid() || !other.valid() || other.group!=group || group==None ||
           version[side]!=other.version[side] || version[1-side]>other.version[1-side])return false;
        for(int i=0;i<2;++i){
            if(planet[i]!=other.planet[i] || form[i]!=other.form[i])return false;
            if(game[i]!=None && other.game[i]!=None && game[i]!=other.game[i])return false;
            if(empire[i]!=None && other.empire[i]!=None && empire[i]!=other.empire[i])return false;
        }
        int j=1-side;
        // A newly created side may know its own game before the shared
        // record does. Never forget an already known peer or commit half a link.
        if((game[j]!=None && other.game[j]==None) || (empire[j]!=None && other.empire[j]==None))return false;
        Kinship merged=*this;
        merged.game[j]=other.game[j];merged.version[j]=other.version[j];
        merged.empire[j]=other.empire[j];merged.met|=other.met;
        if(!merged.valid())return false;
        *this=merged;return true;
    }
};
struct Ties {
    Kinship link{};
    int child=0,request=0,shared=0,stale=0;
    bool valid()const{return link.valid() && bit(child) && bit(request) && bit(shared) && bit(stale) &&
        (!child || link.game[1]!=None) && (!request || (!child && link.group!=None && link.game[1]==None));}
};
}
