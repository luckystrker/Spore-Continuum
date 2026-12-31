#pragma once
// A deliberately non-graphical UTFWin test double. No engine object is
// instantiated. These objects model parenting, captions, visibility,
// enabling and message routing, not textures, fonts or the engine renderer.
#include "../src/shared/Mission.h"
#include "../src/tribe/Hud.h"
namespace Math {
struct Rectangle {
    union { float x=0,left; };
    union { float y=0,top; };
    float right=0,bottom=0;
    Rectangle()=default;
    Rectangle(float a,float b,float c,float d):x(a),y(b),right(c),bottom(d){}
    float GetHeight()const{return bottom-y;}
    float GetWidth()const{return right-x;}
};
using Color=uint32_t;
}
namespace creature {
inline int high(int a,int b){return std::max(a,b);}
inline int low(int a,int b){return std::min(a,b);}
}
namespace UTFWin {
enum Event {kMsgPaint,kMsgButtonClick,kMsgMouseDown,kMsgMouseUp,kMsgMouseMove,kMsgMouseWheel};
enum Flag {kWinFlagAlwaysInFront=1,kWinFlagIgnoreMouse=2,kWinFlagIgnoreMouseChildren=4};
enum Listener {kEventFlagBasicInput=1,kEventFlagAdvanced=2,kEventFlagPaint=4,kEventFlagElement=8};
enum StateIndices:int {};
enum ButtonState {kBtnStateSelected=4};
enum class ButtonTypes {Standard};
enum class AlignmentH {Left,Center};
struct IWindow;
struct Message {
    Event kind;
    IWindow* source=nullptr;
    struct {uint32_t commandID=0;} ButtonClick;
    bool IsType(Event n)const{return kind==n;}
};
using HandleUILambda_t=bool (*)(IWindow*,const Message&);
struct Object {virtual ~Object()=default;};
inline std::vector<std::unique_ptr<Object>> arena;
template<class T> T* make(){
    auto item=std::make_unique<T>();auto* obj=item.get();
    arena.push_back(std::move(item));return obj;
}
template<class T>struct Handle{
    T* pointer=nullptr;
    Handle(T* ptr=nullptr):pointer(ptr){}
    T* operator->()const{return pointer;}
    T* get()const{return pointer;}
    explicit operator bool()const{return pointer!=nullptr;}
};
struct Process: Object{HandleUILambda_t receive=nullptr;};
struct Image {int key;};
inline Image plate{11},face{12},rollover{13};
struct IWindow:Object{
    bool shown=true,enabled=true;
    uint32_t id=0,command=0,flags=0,font=0,shade=0,fill=0,cursor=0;
    int writes=0,invalidated=0;
    Image* image=nullptr;
    std::u16string text;
    Math::Rectangle bounds;
    IWindow* parent=nullptr;
    std::vector<IWindow*> children;
    std::vector<Process*> listeners;
    bool IsVisible()const{return shown;}
    void SetVisible(bool state){shown=state;}
    void SetEnabled(bool state){enabled=state;}
    bool IsEnabled()const{return enabled;}
    void SetFlag(Flag f,bool state){if(state)flags|=f;else flags&=~f;}
    void SetArea(Math::Rectangle r){bounds=r;}
    void SetLayoutArea(Math::Rectangle r){bounds=r;}
    const Math::Rectangle& GetArea()const{return bounds;}
    void Invalidate(){++invalidated;}
    void SetControlID(uint32_t n){id=n;}
    void SetCommandID(uint32_t n){command=n;}
    uint32_t GetControlID()const{return id;}
    void SetCaption(const char16_t* msg){text=msg;++writes;}
    const char16_t* GetCaption()const{return text.c_str();}
    void SetDrawable(Image* v){image=v;}
    Image* GetDrawable(){return image;}
    void SetTextFontID(uint32_t n){font=n;}
    uint32_t GetTextFontID()const{return font;}
    void SetFillColor(uint32_t n){fill=n;}
    void SetShadeColor(uint32_t n){shade=n;}
    void SetCursorID(uint32_t n){cursor=n;}
    uint32_t GetCursorID()const{return cursor;}
    IWindow* GetParent(){return parent;}
    void AddWindow(IWindow* w){
        EXPECT(w && !w->parent && w!=this);
        if(!w || w->parent)return;
        w->parent=this;children.push_back(w);
    }
    void RemoveWindow(IWindow* w){
        auto it=std::find(children.begin(),children.end(),w);
        EXPECT(it!=children.end() && w->parent==this);
        if(it!=children.end()){children.erase(it);w->parent=nullptr;}
    }
    static IWindow* CreatePanel(IWindow* parent){
        auto* child=make<IWindow>();if(parent)parent->AddWindow(child);return child;
    }
    void BringToFront(IWindow* w){
        auto it=std::find(children.begin(),children.end(),w);EXPECT(it!=children.end());
        if(it!=children.end())std::rotate(it,it+1,children.end());
    }
    void SendToBack(IWindow* w){
        auto it=std::find(children.begin(),children.end(),w);EXPECT(it!=children.end());
        if(it!=children.end())std::rotate(children.begin(),it,it+1);
    }
    struct Iter{
        std::vector<IWindow*>::iterator cur;
        IWindow& operator*()const{return **cur;}
        Iter& operator++(){++cur;return *this;}
        bool operator!=(const Iter& other)const{return cur!=other.cur;}
    };
    Iter GetChildrenBegin(){return {children.begin()};}
    Iter GetChildrenEnd(){return {children.end()};}
    Process* AddWinProc(HandleUILambda_t action,int,int){
        auto* item=make<Process>();item->receive=action;listeners.push_back(item);return item;
    }
    void RemoveWinProc(Process* w){
        auto it=std::find(listeners.begin(),listeners.end(),w);EXPECT(it!=listeners.end());
        if(it!=listeners.end())listeners.erase(it);
    }
    bool emit(Event kind,IWindow* child=nullptr,uint32_t argument=0){
        Message msg{kind,child,{argument}};
        for(auto* h:listeners)if(h->receive(this,msg))return true;
        return false;
    }
};
struct IText:IWindow{};
struct IButton:IWindow{
    bool selected=false;
    Image* hot=nullptr;
    AlignmentH align=AlignmentH::Center;
    uint32_t colors[8]{},outline=0;
    Math::Rectangle borders;
    IWindow* ToWindow(){return this;}
    static IButton* Create(){return make<IButton>();}
    void SetButtonType(ButtonTypes){}
    void SetButtonFlags(int){}
    void SetAlignment(AlignmentH v){align=v;}
    void GetCaptionBorders(Math::Rectangle& value){value=borders;}
    void SetCaptionBorders(Math::Rectangle value){borders=value;}
    void SetTextOutline(uint32_t n){outline=n;}
    uint32_t GetTextOutline(){return outline;}
    void SetCaptionColor(StateIndices s,uint32_t value){colors[int(s)]=value;}
    uint32_t GetCaptionColor(StateIndices s){return colors[int(s)];}
    Image* GetButtonDrawable(){return hot;}
    void SetButtonDrawable(Image* img){hot=img;}
    void SetButtonStateFlag(ButtonState,bool v){selected=v;}
};
struct UILayout:IWindow {
    static inline bool skipDefault=false,omitDetail=false,omitDialog=false;
    static inline int loads=0;
    uint32_t file=0;
    bool LoadByID(uint32_t key,uint32_t group=0x40464100,uint32_t type=0x0510a95b){
        ++loads;
        if(group==0x40464100 && type==0x0510a95b){if(skipDefault)return false;}
        else if(group!=0x40464200 || type!=0x250fe9a2)return false;
        file=key;
        if(key==0x06b5d940){
            if(omitDialog)return false;
            auto* dialog=CreatePanel(this);dialog->id=0x065cf488;
            for(int i=0;i<19;++i)CreatePanel(dialog)->image=&plate;
            for(auto k:{0xfffffff1u,0xfffffff2u,0x065cf570u}){
                auto* sample=make<IButton>();dialog->AddWindow(sample);
                sample->id=k;sample->font=0xaf14b67e;sample->hot=&rollover;sample->image=&face;
                sample->cursor=56;sample->outline=57;sample->borders=Math::Rectangle(2,1,2,1);
                for(int i=0;i<8;i++)sample->colors[i]=321+i;
            }
            auto* text=make<IText>();text->font=0xaf14b67f;dialog->AddWindow(text);CreatePanel(dialog);
            return true;
        }
        for(const auto& item:mission::cards)if(item.layout==key){
            auto* title=make<IButton>();title->id=mission::Head;title->image=&face;AddWindow(title);
            auto* back=CreatePanel(this);back->id=mission::Plate;back->image=&plate;
            for(auto k:{mission::Caption,mission::Detail}){
                if(omitDetail && k==mission::Detail)continue;
                auto* field=make<IText>();field->id=k;field->font=0x05e8f5eb;AddWindow(field);
            }
            return true;
        }
        return false;
    }
    IWindow* FindWindowByID(uint32_t key){
        for(auto* obj:children){
            if(obj->id==key)return obj;
            for(auto* sub:obj->children)if(sub->id==key)return sub;
        }
        return nullptr;
    }
};
}
using IWindowPtr=UTFWin::Handle<UTFWin::IWindow>;
using IButtonPtr=UTFWin::Handle<UTFWin::IButton>;
using IWinProcPtr=UTFWin::Handle<UTFWin::Process>;
struct UILayoutPtr:std::unique_ptr<UTFWin::UILayout>{
    void operator=(UTFWin::UILayout* tree){reset(tree);}
};
template<class T> T* object_cast(UTFWin::IWindow* value){return dynamic_cast<T*>(value);}
namespace live {
inline bool menuPainted=false;
struct FakeDisplay{
    village::Village village{};
    ::village::Scene scene{};
    ::village::Hud hud{};
    wchar_t resident[60]=L"Resident",other[60]=L"Neighbour";
    ::village::Action pressed=::village::Action::None;
    bool enabled=false,painted=false;
    void queue(::village::Action a){pressed=a;}
};
inline FakeDisplay display;
#include "../src/tribe/Native.h"
#include "../src/shared/SaveNotice.h"
}
#include "../src/shared/Native.h"
