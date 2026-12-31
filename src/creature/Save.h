#pragma once
#include "World.h"

namespace creature {
// R01-R18 share one strategy stream. It lives inside the current GA campaign.
// A missing stream means a pre-Continuum save. A damaged stream cannot be
// treated as a fresh game and must not overwrite the last good record.
constexpr Id CampaignId=0xc0727602u;
struct Header {
    Id magic=0x31524353u;
    Id version=1,bytes=sizeof(State),sum=0;
};
static_assert(sizeof(Header)==16 && sizeof(State)%4==0,"GA x86 campaign layout");
inline Id checksum(const State& s){
    auto* a=reinterpret_cast<const unsigned char*>(&s);
    Id sum=2166136261u;
    for(unsigned i=0;i<sizeof(s);++i)sum=(sum^a[i])*16777619u;
    return sum;
}
inline bool between(int value,int lo,int hi){return lo<=value && value<=hi;}
inline bool bit(int v){return v==0 || v==1;}
inline bool validPart(const Component& c){
    return c.offset.good() && between(int(c.part),0,int(Part::Shell)) && bit(c.loose) &&
        ((c.part==Part::Empty && c.id==None && !c.loose) || (c.part!=Part::Empty && c.id!=None));
}
inline bool validSnapshot(const State& s){
    if(!between(s.patchesUsed,0,Sites) || !between(s.linesUsed,0,Species) || !between(s.groupsUsed,0,Groups) ||
        !between(s.linksUsed,0,Relationships) || !between(s.villagesUsed,0,Neighbours) ||
        !between(s.homeCount,0,Homes) || !between(s.children,0,Family) || !between(s.reefCount,0,Fields) ||
        !between(s.memoryCount,0,Memory) || !between(s.cursor,0,Memory-1) ||
        !between(s.legacy.count,0,Neighbours))return false;
    if(s.game==None){
        // Exactly the canonical empty record, never a partial reset.
        State empty{};
        return memcmp(&s,&empty,sizeof(State))==0;
    }
    const auto lineAt=[&](Id id)->int{
        if(id!=None)for(int j=0;j<s.linesUsed;++j)if(s.lines[j].id==id)return j;
        return -1;
    };
    if(s.hero==None || !s.form.ok() || lineAt(s.origin)<0 || s.lines[lineAt(s.origin)].form!=s.form ||
        !s.anchor.pos() || !s.lastSafe.good() || !s.position.good() || !s.heading.good() ||
        !between(int(s.medium),0,3) || (s.medium!=Medium::Land && (!s.position.pos() ||
        s.heading.len2()<.85f || s.heading.len2()>1.15f)) || !finite(s.growth) || !finite(s.baseScale) ||
        !finite(s.stamina) || s.growth<1 || s.growth>4 || s.baseScale<=.001f || s.baseScale>1000.f ||
        s.stamina<0 || s.stamina>100 || !bit(s.camera) || !between(s.ecology,0,11999) ||
        !between(s.season,0,1000000) || !between(s.flightRest,0,3400))return false;
    if(!between(s.active,0,high(0,s.homeCount-1)) || !between(s.build,0,high(0,s.homeCount-1)) ||
        !validPart(s.hand) || !bit(s.maturity) || !bit(s.technique) || !between(int(s.inherited),0,2) ||
        !between(int(s.next),0,2) || !between(int(s.preference),0,2) || !between(s.insight,0,MindMax) ||
        !between(s.bonds,0,MindMax) || !between(s.skills,0,255) || (s.lessons & ~s.skills) ||
        !between(s.stageAwards,0,4) || !between(s.lastBrain,-1,3))return false;
    for(int t:{s.waterTime,s.airTime,s.nurseryWait,s.gatherWait,s.shareWait,s.childMs,
               s.recovered,s.meals,s.care,s.landings,s.toolUses})if(!between(t,0,1000000000))return false;
    for(int n:s.practice)if(!between(n,0,9999))return false;
    for(int i=0;i<s.linesUsed;++i){
        auto& l=s.lines[i];int parent=lineAt(l.parent);
        if(!l.form.ok() || lineAt(l.id)!=i || !bit(l.extinct) || !between(l.trait,0,3) ||
           !between(l.depth,0,Species) || !between(l.years,0,10000000) ||
           (l.parent!=None && (parent<0 || parent>=i || l.depth!=s.lines[parent].depth+1)) ||
           (l.parent==None && l.depth!=0))return false;
    }
    for(int i=0;i<s.patchesUsed;++i){
        auto& p=s.patches[i];
        if(!p.at.pos() || !bit(p.sea) || !between(p.capacity,48,120) || !between(p.vegetation,0,p.capacity) ||
            !between(p.prey,0,p.capacity) || !between(p.visits,0,1000000))return false;
    }
    for(int i=0;i<s.groupsUsed;++i){
        auto& g=s.groups[i];
        if(g.id==None || lineAt(g.line)<0 || !g.center.pos() || !g.dest.good() ||
            !between(g.site,0,s.patchesUsed-1) || !between(g.moving,-1,s.patchesUsed-1) ||
            (g.moving>=0 && (!g.dest.pos() || s.patches[g.moving].sea!=s.patches[g.site].sea)) ||
            !between(g.population,0,256) || !between(g.knowledge,0,100) || !between(g.evidence,0,31) ||
            !between(g.forage,0,1000000) || !between(g.crisis,0,500) || !bit(g.owned) || !bit(g.extinct) ||
            !between(g.travelTime,0,84000) || !between(g.initiative,1,100))return false;
        for(int j=0;j<i;++j)if(s.groups[j].id==g.id)return false;
    }
    for(int i=0;i<s.linksUsed;++i){
        auto& r=s.links[i];
        if(lineAt(r.observer)<0 || lineAt(r.subject)<0 || r.observer==r.subject ||
           !between(r.trust,-100,100) || !between(r.fear,0,100) || !between(r.intrusions,0,9999) ||
           !between(r.help,0,9999) || !between(r.cooldown,0,30000))return false;
        for(int j=0;j<i;++j)if(s.links[j].observer==r.observer && s.links[j].subject==r.subject)return false;
    }
    for(int i=0;i<Buddies;++i){
        auto& c=s.friends[i];if(c.id==None)continue;
        if(!c.form.ok() || !between(int(c.role),0,3) || !between(int(c.command),0,3) ||
           !c.anchor.good() || !c.dest.good() || !c.post.good() || !bit(c.guest) || !bit(c.departed) ||
           !between(c.bravery,0,2) || !between(c.lessons,0,255) || !between(c.witness,0,255) || !between(c.ms,0,999999) ||
           !between(c.wait,0,12000) || !between(c.lessonWait,0,9000))return false;
        for(int xp:c.xp)if(!between(xp,0,999))return false;
        for(int j=0;j<i;++j)if(s.friends[j].id==c.id)return false;
    }
    for(int i=0;i<s.homeCount;++i){
        auto& h=s.homes[i];
        if(!h.at.pos() || !between(h.count,0,Pieces) || !between(h.founderCount,0,6) ||
           !between(h.pantry,0,8) || !bit(h.coast) || !bit(h.loft))return false;
        for(int j=0;j<h.founderCount;++j){
            if(h.founders[j]==None)return false;
            for(int k=0;k<=i;++k)for(int n=0;n<(k==i?j:s.homes[k].founderCount);++n)
                if(h.founders[j]==s.homes[k].founders[n])return false;
        }
        for(int j=0;j<h.count;++j){
            auto& c=h.parts[j];
            if(!validPart(c) || c.part==Part::Empty || c.offset.len()>9 || c.id==s.hand.id)return false;
            for(int k=0;k<=i;++k)for(int n=0;n<(k==i?j:s.homes[k].count);++n)
                if(s.homes[k].parts[n].id==c.id)return false;
        }
    }
    for(auto& c:s.picked)if(!c.at.good() || !between(c.cooldown,0,120000))return false;
    for(int i=0;i<s.reefCount;++i){
        auto& z=s.reefs[i];
        if(!z.at.pos() || !between(z.kelp,0,5) || !between(z.shoal,0,5) ||
           !finite(z.originalSize) || z.originalSize<=0 || z.originalSize>1000 || (z.elder!=None && !z.giantForm.ok()) ||
           !between(z.refill,0,25999) || !between(z.retry,0,24000) || !bit(z.discovered))return false;
    }
    for(int i=0;i<s.children;++i){
        auto& d=s.young[i];
        if(!d.form.ok() || d.id==None || d.parent==None || d.id==d.parent || !bit(d.mature) ||
           !between(d.home,0,s.homeCount-1) || !between(int(d.trait),0,2) || !between(d.age,0,400000))return false;
        for(int j=0;j<i;++j)if(d.id==s.young[j].id)return false;
    }
    for(auto& f:s.flyers)if(f.id!=None && (!f.form.ok() || !f.perch.pos() || !f.aim.pos() ||
        !between(f.ms,0,60000) || !bit(f.returning)))return false;
    for(auto& e:s.events)if(!between(int(e.what),0,int(Event::Spawn)))return false;
    auto& h=s.legacy;
    if(!bit(h.ready) || (h.ready && (h.game!=s.game || lineAt(h.line)<0 || !h.form.ok() || !h.at.pos())) ||
       (!h.ready && (h.claimed!=None || h.count)) || !between(int(h.trait),0,2) || !between(int(h.path),0,2) ||
       !between(h.members,0,Buddies) || !bit(h.sea) || !between(h.knowledge,0,MindMax) ||
       !between(h.cooperation,0,MindMax) || !between(h.lessons,0,255))return false;
    for(int n=0;n<2;++n){
        auto* list=n?h.rivals:s.villages;
        int count=n?h.count:s.villagesUsed;
        for(int i=0;i<count;++i){
            auto& camp=list[i];
            if(!camp.at.pos() || !camp.form.ok() || camp.id==None || camp.group==None || lineAt(camp.line)<0 ||
               !bit(camp.sea) || !between(camp.trust,-100,100) || !between(camp.fear,0,100))return false;
            bool known=false;
            for(int j=0;j<s.groupsUsed;++j)if(s.groups[j].id==camp.group)known=true;
            if(!known)return false;
            for(int j=0;j<i;++j)if(list[j].id==camp.id || list[j].group==camp.group ||
                (camp.village!=None && list[j].village==camp.village))return false;
        }
    }
    return true;
}
template<class File>
bool storeCampaign(File* file,const State& s){
    if(!file || !validSnapshot(s))return false;
    Header h{};h.sum=checksum(s);
    int start=file->GetPosition();if(start<0)return false;
    file->Write(&h,sizeof(h));
    if(file->GetPosition()-start!=int(sizeof(h)))return false;
    file->Write(&s,sizeof(s));
    return file->GetPosition()-start==int(sizeof(h)+sizeof(s));
}
template<class File>
bool loadCampaign(File* file,State& state){
    if(!file)return false;
    Header h{};
    if(file->Read(&h,sizeof(h))!=int(sizeof(h)) || h.magic!=Header{}.magic ||
       h.version!=Header{}.version || h.bytes!=sizeof(State))return false;
    State next{};
    if(file->Read(&next,sizeof(next))!=int(sizeof(next)) || h.sum!=checksum(next) || !validSnapshot(next))return false;
    state=next;
    return true;
}
}
