#pragma once
// Included next to the stock widget helpers inside namespace live.
// Save callbacks can run outside the UI tick. Queue flags only. The app
// callback mounts the game's own dialog, text and OK button on the UI thread.
namespace controls {
struct SaveNotice {
    static constexpr uint32_t Accept=0xc0723301,Panel=0xc0723302;
    static constexpr LONG ReadError=1,WriteError=2;
    volatile LONG pending=0;
    LONG showing=0;
    bool accepted=false;
    UILayoutPtr source;
    IWindowPtr frame,body,ok;
    IWinProcPtr input;
    static inline SaveNotice* current=nullptr;
    void report(bool writing){InterlockedOr(&pending,writing?WriteError:ReadError);}
    static bool click(Window* host,const UTFWin::Message& msg){
        auto* self=current;
        if(!self || host!=self->frame.get() || !host->IsVisible())return false;
        if(msg.IsType(UTFWin::kMsgButtonClick)){
            if(msg.source!=self->ok.get() || msg.source->GetParent()!=host ||
                msg.source->GetControlID()!=Accept || !msg.source->IsVisible() || !msg.source->IsEnabled())return false;
            self->accepted=true;
            return true;
        }
        return msg.IsType(UTFWin::kMsgMouseDown) || msg.IsType(UTFWin::kMsgMouseUp) ||
               msg.IsType(UTFWin::kMsgMouseMove) || msg.IsType(UTFWin::kMsgMouseWheel);
    }
    void close(){
        if(current==this)current=nullptr;
        if(frame && input)frame->RemoveWinProc(input.get());
        input=nullptr;ok=nullptr;body=nullptr;
        detach(frame);source=nullptr;accepted=false;showing=0;
    }
    bool open(Window* root){
        if(!root || !loadLayout(source,Dialog))return false;
        source->SetVisible(false);
        auto* f=source->FindWindowByID(Frame);
        auto* button=source->FindWindowByID(Example);
        if(!f || !button || button->GetParent()!=f || !object_cast<UTFWin::IButton>(button))return false;
        Window* field=nullptr;
        for(auto it=f->GetChildrenBegin(),end=f->GetChildrenEnd();it!=end;++it){
            auto* w=static_cast<Window*>(&*it);
            if(w==button)continue;
            if(object_cast<UTFWin::IText>(w) && !object_cast<UTFWin::IButton>(w) &&
               w->GetTextFontID()==0xaf14b67f){field=w;continue;}
            if(!w->GetDrawable() || object_cast<UTFWin::IText>(w) || object_cast<UTFWin::IButton>(w))w->SetVisible(false);
        }
        if(!field)return false;
        frame=f;body=field;ok=button;
        frame->SetVisible(false);
        if(auto* parent=f->GetParent())parent->RemoveWindow(f);
        root->AddWindow(f);
        frame->SetControlID(Panel);frame->SetFlag(UTFWin::kWinFlagAlwaysInFront,true);
        ok->SetControlID(Accept);ok->SetCommandID(Accept);
        ok->SetEnabled(true);ok->SetVisible(true);body->SetVisible(true);
        input=f->AddWinProc(click,UTFWin::kEventFlagBasicInput|UTFWin::kEventFlagAdvanced|UTFWin::kEventFlagElement,20);
        if(!input)return false;
        current=this;
        return true;
    }
    static const wchar_t* message(bool reading,bool en){
        if(reading)return en?
            L"Continuum could not load this save.\nQuit without saving. Restore a backup in the manager.":
            L"Continuum не удалось загрузить сохранение.\nВыйди без сохранения и восстанови копию в менеджере.";
        return en?
            L"Continuum could not save your progress.\nKeep your previous backup. Check free disk space.":
            L"Continuum не удалось записать игру.\nСохрани прежнюю копию и проверь свободное место.";
    }
    bool step(Window* main,bool en){
        if(accepted)close();
        if(!main)return true;
        LONG next=showing|InterlockedExchange(&pending,0);
        if(!next)return true;
        if(frame && frame->GetParent()!=main)close();
        if(!frame && !open(main)){close();return false;}
        if(next!=showing){
            name(body.get(),message((next&ReadError)!=0,en));
            name(ok.get(),en?L"OK":L"Понятно");showing=next;
        }
        // Keep the dialog's authored area and its child anchors. A stock
        // text field wraps and aligns the message without a simulated skin.
        const auto& bounds=main->GetArea();
        int w=smaller(547,int(bounds.GetWidth())-8),h=160;
        if(w<360 || bounds.GetHeight()<h+8){frame->SetVisible(false);return true;}
        auto rect=area((int(bounds.GetWidth())-w)/2,(int(bounds.GetHeight())-h)/2,w,h);
        frame->SetArea(rect);frame->SetLayoutArea(rect);frame->SetVisible(true);
        main->BringToFront(frame.get());
        return true;
    }
};
inline SaveNotice notice;
}
