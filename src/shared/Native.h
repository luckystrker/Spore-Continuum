#pragma once
#include "Sheet.h"

// Only the host's UTFWin widgets participate in input and rendering. There is
// no secondary window, texture atlas or desktop overlay. The shared style
// references a layout already installed in GA.
namespace sheets {
using Win=UTFWin::IWindow;
namespace skin=live::controls;
constexpr uint32_t first=0xc0730000u;
struct Native {
    skin::Skin style;
    skin::MissionCard summary;
    IWindowPtr root,parent;
    IWindowPtr controls[Sheet::maxEntries]{};
    IWinProcPtr input;
    int codes[Sheet::maxEntries]{};
    int pending=0;
    bool active=false,painted=false;
    static inline Native* visible=nullptr;
    static bool click(Win* host,const UTFWin::Message& msg){
        auto* panel=visible;
        if(!host || !panel || !panel->active || host!=panel->root.get() || !host->IsVisible())return false;
        if(msg.IsType(UTFWin::kMsgPaint)){panel->painted=true;return false;}
        if(msg.IsType(UTFWin::kMsgButtonClick)){
            auto id=msg.ButtonClick.commandID;
            if((id<=first || id>first+65534) && msg.source)id=msg.source->GetControlID();
            if(id<=first || id>first+65534)return false;
            // The compact and expanded buttons share the same command.
            // A queued release must come from the live control, not a
            // previously hidden instance that happened to have its ID.
            auto sender=[&](Win* w){
                return w && (!msg.source || msg.source==w) && w->GetParent()==host &&
                    w->IsVisible() && w->GetControlID()==id;
            };
            if(sender(panel->summary.head.get()) && panel->summary.head->IsEnabled()){
                if(!panel->pending)panel->pending=int(id-first);
                return true;
            }
            for(int i=0;i<Sheet::maxEntries;++i){
                auto& slot=panel->controls[i];
                if(panel->codes[i]!=int(id-first) || !sender(slot.get()))continue;
                if(!panel->pending && slot->IsEnabled())panel->pending=int(id-first);
                return true;
            }
        }
        return msg.IsType(UTFWin::kMsgMouseDown) || msg.IsType(UTFWin::kMsgMouseUp) ||
               msg.IsType(UTFWin::kMsgMouseMove) || msg.IsType(UTFWin::kMsgMouseWheel);
    }
    int take(){int id=pending;pending=0;return id;}
    void hide(){
        if(visible==this)visible=nullptr;
        active=false;pending=0;
        if(root)root->SetVisible(false);
    }
    void close(){
        hide();
        if(input && parent)parent->RemoveWinProc(input.get());
        input=nullptr;
        for(auto& w:controls)skin::detach(w);
        summary.close();style.close();skin::detach(root);
        parent=nullptr;painted=false;
    }
    bool open(Win* main,UTFWin::HandleUILambda_t keys){
        if(!main)return false;
        if(root && root->GetParent()!=main)close();
        if(root)return true;
        parent=main;root=Win::CreatePanel(main);
        if(!root || !style.open()){close();return false;}
        root->SetVisible(false);root->SetControlID(first);
        root->SetFlag(UTFWin::kWinFlagAlwaysInFront,true);
        root->AddWinProc(click,UTFWin::kEventFlagBasicInput|UTFWin::kEventFlagAdvanced|
                         UTFWin::kEventFlagPaint|UTFWin::kEventFlagElement,10);
        if(!style.backing(root.get())){close();return false;}
        style.frame->SetControlID(first+65535);
        if(keys)input=main->AddWinProc(keys,UTFWin::kEventFlagBasicInput|UTFWin::kEventFlagAdvanced,10);
        main->BringToFront(root.get());
        return true;
    }
    bool render(const Sheet& s,const mission::Status& status={},int offsetX=56,int offsetY=14){
        if(s.overflow || !root || !parent || !style.frame)return false;
        auto& a=parent->GetArea();
        if(status.valid()){
            int x=creature::high(4,int(a.GetWidth())-status.width()-offsetX);
            int y=creature::high(4,creature::low(offsetY,int(a.GetHeight())-status.height()-8));
            root->SetArea(skin::area(x,y,status.width(),status.height()));
        }
        if(status.valid() && summary.show(root.get(),status,first+status.command)){
            for(auto& c:controls)if(c)c->SetVisible(false);
            style.frame->SetVisible(false);
            if(visible && visible!=this)visible->hide();
            visible=this;active=true;root->SetVisible(true);root->Invalidate();
            return true;
        }
        summary.visible(false);
        style.frame->SetVisible(true);
        int height=creature::high(100,s.height());
        int left=creature::high(4,int(a.GetWidth())-Sheet::width-offsetX);
        int top=creature::high(4,creature::low(offsetY,int(a.GetHeight())-height-8));
        root->SetArea(skin::area(left,top,Sheet::width,height));
        auto rect=skin::area(0,0,Sheet::width,height);
        style.frame->SetArea(rect);style.frame->SetLayoutArea(rect);
        for(int i=0;i<Sheet::maxEntries;++i){
            auto& w=controls[i];
            if(i>=s.used){if(w)w->SetVisible(false);continue;}
            auto& e=s.parts[i];
            bool action=e.command>0;
            // Keep each button's native pressed/rollover state between paints.
            // A previous page's release must not trigger the next page's command.
            if(w && codes[i]!=e.command)skin::detach(w);
            codes[i]=e.command;
            uint32_t id=action?first+e.command:first+0x10000+i;
            if(!w && !style.add(w,root.get(),action,id,e.centre))return false;
            w->SetArea(skin::area(e.x,e.y,e.width,e.height));
            w->SetEnabled(e.enabled);
            if(action){
                auto* button=object_cast<UTFWin::IButton>(w.get());
                if(button)button->SetButtonStateFlag(UTFWin::kBtnStateSelected,e.chosen);
            }
            if(!action)if(auto* label=object_cast<UTFWin::IButton>(w.get()))
                label->SetAlignment(e.centre?UTFWin::AlignmentH::Center:UTFWin::AlignmentH::Left);
            w->SetShadeColor(Math::Color(e.ink));skin::name(w.get(),e.text);
            w->SetVisible(true);
        }
        if(visible && visible!=this)visible->hide();
        visible=this;active=true;root->SetVisible(true);root->Invalidate();
        return true;
    }
};
}
