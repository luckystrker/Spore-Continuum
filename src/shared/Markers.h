#pragma once
#include "Native.h"
namespace sheets {
// A marker is an ordinary non-clickable UTFWin caption. Project via the
// viewer used for the current stage, hiding points behind the camera.
struct Markers {
    IWindowPtr labels[8]{};
    village::Projection view{};
    village::Labels occupied{};
    int index=0;
    bool valid=false;
    void hide(){
        for(auto& q:labels)if(q)q->SetVisible(false);
        index=0;valid=false;
    }
    void close(){hide();for(auto& q:labels)skin::detach(q);}
    void begin(Native& panel){
        hide();
        auto* camera=App::GetViewer();
        if(!panel.active || !panel.parent || !panel.root || !camera)return;
        auto& area=panel.parent->GetArea();auto& p=view;
        p.width=area.GetWidth();p.height=area.GetHeight();
        Math::Vector3 eye,front,temp,right,lower;
        if(!camera->GetCameraToPoint(.5f*p.width,.5f*p.height,eye,front) ||
           !camera->GetCameraToPoint(.75f*p.width,.5f*p.height,temp,right) ||
           !camera->GetCameraToPoint(.5f*p.width,.75f*p.height,temp,lower))return;
        p.origin=live::point(eye);p.forward=live::point(front);
        p.east=live::point(right);p.south=live::point(lower);
        const auto& menu=panel.root->GetArea();
        occupied.reset(p.width,p.height,{menu.left,menu.top,menu.right,menu.bottom});
        valid=true;
    }
    void label(Native& panel,creature::V pos,const wchar_t* caption,Color ink=accent){
        if(!valid || !pos.pos() || !caption || index>=int(_countof(labels)))return;
        float x,y;
        village::Labels::Box region;
        if(!view.screen({pos.x,pos.y,pos.z},x,y) || !occupied.place(x,y,188,region))return;
        wchar_t shortLabel[56]{};
        Sheet::shortName(shortLabel,caption,180);
        auto& obj=labels[index];
        if(obj && obj->GetParent()!=panel.parent.get())skin::detach(obj);
        if(!obj && !panel.style.add(obj,panel.parent.get(),false,0xc0750000+unsigned(index),true))return;
        ++index;obj->SetArea(Math::Rectangle(region.left,region.top,region.right,region.bottom));
        obj->SetShadeColor(Math::Color(ink));skin::name(obj.get(),shortLabel);
        obj->SetVisible(true);obj->Invalidate();
    }
};
}
