#pragma once
// UTFWin controls belong to GA. Only the installed game's templates are
// referenced, no packed graphics, external fonts or raster buffers.
namespace controls {
using Window= UTFWin::IWindow;
using Rect= Math::Rectangle;
constexpr uint32_t Base=0xc0723000;
constexpr uint32_t Dialog=0x06B5D940;
constexpr uint32_t Frame=0x065CF488;
constexpr uint32_t Example=0xfffffff1;
using namespace village;

inline bool loadLayout(UILayoutPtr& out,uint32_t id){
    // Let GA resolve its default resource first. Some installations only
    // expose the compiled SPUI entry under the binary resource identifiers.
    out=new UTFWin::UILayout();
    if(out && out->LoadByID(id))return true;
    out=new UTFWin::UILayout();
    if(out && out->LoadByID(id,0x40464200,0x250fe9a2))return true;
    out=nullptr;
    return false;
}
inline void detach(IWindowPtr& child){
    if(!child)return;
    child->SetVisible(false);
    if(auto* parent=child->GetParent())parent->RemoveWindow(child.get());
    child=nullptr;
}
inline Rect area(int x,int y,int w,int h){
    return Rect(float(x),float(y),float(x+w),float(y+h));
}
inline void name(Window* w,const wchar_t* caption){
    const auto* old=reinterpret_cast<const wchar_t*>(w->GetCaption());
    if(!old || wcscmp(old,caption))w->SetCaption(reinterpret_cast<const char16_t*>(caption));
}
inline bool consume(Window* host,const UTFWin::Message& msg){
    if(!display.enabled || !host || !host->IsVisible())return false;
    if(msg.IsType(UTFWin::kMsgPaint)){display.painted=true;return false;}
    if(msg.IsType(UTFWin::kMsgButtonClick)){
        uint32_t id=msg.ButtonClick.commandID;
        if((id<=Base || id>Base+unsigned(Action::Language)) && msg.source)id=msg.source->GetControlID();
        if(id<=Base || id>Base+unsigned(Action::Language))return false;
        // The expanded action list remains allocated while the card is
        // folded. A notification from an old page cannot queue a job.
        auto* sender=msg.source;
        if(!sender || sender->GetControlID()!=id || sender->GetParent()!=host ||
           !sender->IsVisible() || !sender->IsEnabled())return false;
        display.queue(Action(id-Base));
        return true;
    }
    return msg.IsType(UTFWin::kMsgMouseDown) || msg.IsType(UTFWin::kMsgMouseUp) ||
        msg.IsType(UTFWin::kMsgMouseMove) || msg.IsType(UTFWin::kMsgMouseWheel);
}
inline bool paintedMenu(Window*,const UTFWin::Message& msg){
    if(msg.IsType(UTFWin::kMsgPaint))menuPainted=true;
    return false;
}
// A fresh instance, never the active objectives panel. Only these four
// stock controls are reparented. Their original fonts, drawables, button
// states, text margins and caption layout are retained.
struct MissionCard {
    UILayoutPtr source;
    IWindowPtr head,plate,caption,detail;
    int stage=-1;
    bool attempted=false;
    void visible(bool show){
        for(auto* w:{plate.get(),head.get(),caption.get(),detail.get()})if(w)w->SetVisible(show);
    }
    void close(){
        detach(detail);detach(caption);detach(head);detach(plate);
        source=nullptr;stage=-1;attempted=false;
    }
    bool open(Window* root,const mission::Status& state,uint32_t command){
        if(!root || !state.valid())return false;
        if(stage!=state.stage)close();
        if(attempted)return head && plate && caption && detail;
        stage=state.stage;attempted=true;
        const auto& spec=mission::cards[stage];
        if(!loadLayout(source,spec.layout))return false;
        source->SetVisible(false);
        auto* h=source->FindWindowByID(mission::Head);
        auto* b=source->FindWindowByID(mission::Plate);
        auto* c=source->FindWindowByID(mission::Caption);
        auto* t=source->FindWindowByID(mission::Detail);
        if(!h || !b || !c || !t || !b->GetDrawable() || !h->GetDrawable() ||
           !object_cast<UTFWin::IButton>(h) || !object_cast<UTFWin::IText>(c) || !object_cast<UTFWin::IText>(t)){
            source=nullptr;return false;
        }
        head=h;plate=b;caption=c;detail=t;
        auto move=[&](Window* w,bool click){
            w->SetVisible(false);
            if(auto* host=w->GetParent())host->RemoveWindow(w);
            root->AddWindow(w);
            w->SetFlag(UTFWin::kWinFlagIgnoreMouse,!click);
            w->SetFlag(UTFWin::kWinFlagIgnoreMouseChildren,true);
            w->SetEnabled(true);root->BringToFront(w);
        };
        move(b,false);move(h,true);move(c,false);move(t,false);
        h->SetControlID(command);h->SetCommandID(command);
        return true;
    }
    bool show(Window* root,const mission::Status& state,uint32_t command){
        if(!open(root,state,command))return false;
        // The parent switches between a full dialog and a card. Respect its
        // new size even for controls that have an attached anchor style.
        const auto& spec=mission::cards[stage];
        auto place=[&](Window* w,mission::Rect r){
            w->SetLayoutArea(area(r.x-spec.head.x,r.y-spec.head.y,r.w,r.h));
        };
        place(plate.get(),spec.plate);place(head.get(),spec.head);
        place(caption.get(),spec.caption);place(detail.get(),spec.detail);
        name(caption.get(),state.title);name(detail.get(),state.body);
        visible(true);return true;
    }
};
struct Skin {
    UILayoutPtr source;
    IWindowPtr example,frame;
    UTFWin::IButton* style=nullptr;
    bool open(){
        if(!loadLayout(source,Dialog))return false;
        source->SetVisible(false);
        example=source->FindWindowByID(Example);
        if(!example)return false;
        style=object_cast<UTFWin::IButton>(example.get());
        return style!=nullptr;
    }
    bool backing(Window* parent){
        frame=source->FindWindowByID(Frame);
        if(!frame)return false;
        // The layout is a fresh, private instance. Hide its default actions.
        for(auto id:{Example,0xfffffff2u,0x065CF570u}){
            if(auto* part=source->FindWindowByID(id))part->SetVisible(false);
        }
        for(auto it=frame->GetChildrenBegin(),end=frame->GetChildrenEnd();it!=end;++it){
            auto* child=static_cast<Window*>(&*it);
            // The dialog also contains an unnumbered hyperlink. Only
            // decorative glass and border windows belong on this copy.
            if(!child->GetDrawable() || object_cast<UTFWin::IText>(child) || object_cast<UTFWin::IButton>(child))
                child->SetVisible(false);
        }
        if(auto* old=frame->GetParent())old->RemoveWindow(frame.get());
        parent->AddWindow(frame.get());
        frame->SetControlID(Base+310);
        frame->SetFlag(UTFWin::kWinFlagIgnoreMouse,true);
        frame->SetFlag(UTFWin::kWinFlagIgnoreMouseChildren,true);
        frame->SetVisible(true);
        return true;
    }
    void close(){
        detach(frame);
        example=nullptr;
        style=nullptr;
        source=nullptr;
    }
    bool add(IWindowPtr& slot,Window* parent,bool button,uint32_t id,bool center=false){
        if(!style || !parent)return false;
        IButtonPtr native=UTFWin::IButton::Create();
        if(!native)return false;
        slot=native->ToWindow();
        if(!slot)return false;
        slot->SetControlID(id);
        slot->SetCommandID(button?id:0);
        slot->SetVisible(false);
        slot->SetEnabled(true);
        slot->SetFlag(UTFWin::kWinFlagIgnoreMouse,!button);
        slot->SetFillColor(Math::Color(0x00ffffff));
        slot->SetShadeColor(Math::Color(0xffffffff));
        slot->SetTextFontID(example->GetTextFontID());
        native->SetButtonType(UTFWin::ButtonTypes::Standard);
        native->SetButtonFlags(0);
        native->SetAlignment(button || center?UTFWin::AlignmentH::Center:UTFWin::AlignmentH::Left);
        Rect borders(0,0,0,0);
        if(button)style->GetCaptionBorders(borders);
        native->SetCaptionBorders(borders);
        native->SetTextOutline(style->GetTextOutline());
        if(button){
            if(auto* image=style->GetButtonDrawable())native->SetButtonDrawable(image);
            if(auto* back=example->GetDrawable())slot->SetDrawable(back);
            slot->SetCursorID(example->GetCursorID());
        }
        for(int i=0;i<8;i++){
            auto s=UTFWin::StateIndices(i);
            native->SetCaptionColor(s,Math::Color(button?style->GetCaptionColor(s):snow));
        }
        parent->AddWindow(slot.get());
        parent->BringToFront(slot.get());
        return true;
    }
};
struct Card:public Canvas {
    static constexpr int pad=14;
    Skin skin;
    MissionCard summary;
    IWindowPtr root;
    IWindowPtr actions[unsigned(Action::Language)+1]{},lines[18]{};
    bool shown[unsigned(Action::Language)+1]{};
    int used=0;
    bool failed=false;
    static constexpr int width=Hud::width+2*pad;
    int height(){return display.village.ui.folded?100:display.hud.height(display.village)+2*pad;}
    bool open(Window* main){
        root=Window::CreatePanel(main);
        if(!root || !skin.open())return false;
        root->SetVisible(false);
        root->SetControlID(Base);
        root->SetFlag(UTFWin::kWinFlagAlwaysInFront,true);
        root->AddWinProc(consume,UTFWin::kEventFlagBasicInput|UTFWin::kEventFlagAdvanced|UTFWin::kEventFlagPaint|UTFWin::kEventFlagElement,10);
        if(!skin.backing(root.get()))return false;
        root->SendToBack(skin.frame.get());
        main->BringToFront(root.get());
        return true;
    }
    void close(){
        summary.close();
        for(auto& slot:actions)detach(slot);
        for(auto& slot:lines)detach(slot);
        skin.close();
        detach(root);
        failed=false;
    }
    void text(int x,int y,Ink c,const wchar_t* t)override{
        if(used>=int(_countof(lines))){failed=true;return;}
        auto& slot=lines[used++];
        if(!slot && !skin.add(slot,root.get(),false,Base+100+used)){failed=true;return;}
        slot->SetArea(area(pad+x,pad+y-2,Hud::width-x-5,20));
        slot->SetShadeColor(Math::Color(c));
        name(slot.get(),t);
        slot->SetVisible(true);
    }
    void button(const Zone& z,const wchar_t* label,bool chosen,bool dim)override{
        const int id=int(z.action);
        auto& slot=actions[id];
        shown[id]=true;
        if(!slot && !skin.add(slot,root.get(),true,Base+id)){failed=true;return;}
        slot->SetArea(area(pad+z.x,pad+z.y,z.w,z.h));
        slot->SetEnabled(!dim);
        if(auto* native=object_cast<UTFWin::IButton>(slot.get()))
            native->SetButtonStateFlag(UTFWin::kBtnStateSelected,chosen);
        name(slot.get(),label);
        slot->SetVisible(true);
    }
    // A label's area ends at the next column or button on the same row.
    // Leaving every label as wide as the panel made names cover the arrows.
    void columns(){
        for(int i=0;i<used;++i){
            if(!lines[i])continue;
            auto edge=lines[i]->GetArea();
            auto limit=[&](Window* next){
                if(!next || !next->IsVisible())return;
                const auto& b=next->GetArea();
                if(b.left>edge.left && b.left<edge.right && b.top<edge.bottom && b.bottom>edge.top)
                    edge.right=b.left-4.f;
            };
            for(int j=0;j<used;++j)if(i!=j)limit(lines[j].get());
            for(int j=1;j<int(_countof(actions));++j)if(shown[j])limit(actions[j].get());
            if(edge.GetWidth()<12){failed=true;return;}
            lines[i]->SetArea(edge);
        }
    }
    void render(int x,int y){
        if(display.village.ui.folded){
            auto& m=display.village;
            auto status=mission::village(int(Action::Fold),m.ui.english,display.scene.food,m.availableWood(),display.scene.population);
            root->SetArea(area(x+width-status.width(),y,status.width(),status.height()));
            if(summary.show(root.get(),status,Base+unsigned(Action::Fold))){
                for(auto& slot:actions)if(slot)slot->SetVisible(false);
                for(auto& slot:lines)if(slot)slot->SetVisible(false);
                skin.frame->SetVisible(false);display.hud.used=0;
                root->SetVisible(true);root->Invalidate();return;
            }
        }
        summary.visible(false);skin.frame->SetVisible(true);
        root->SetArea(area(x,y,width,height()));
        auto rect=area(0,0,width,height());
        skin.frame->SetArea(rect);
        skin.frame->SetLayoutArea(rect);
        used=0;
        for(auto& flag:shown)flag=false;
        display.hud.paint(*this,display.village,display.scene,display.resident,display.other);
        columns();
        for(int i=used;i<int(_countof(lines));++i)if(lines[i])lines[i]->SetVisible(false);
        for(int i=1;i<int(_countof(actions));++i)if(actions[i] && !shown[i])actions[i]->SetVisible(false);
        root->SetVisible(!failed);
        root->Invalidate();
    }
};
}
