#pragma once
#include "UI.h"
#include <Spore/UTFWin/ITextEdit.h>
namespace continuity {
using namespace history;
inline bool more=false,requested=false;
inline void toggle(){requested=true;}
struct InputBus {
    bool held[256]{},tap[256]{};
    bool visible=false,pilot=false,canOpen=false,helm=false;
    int queue=0;
    static constexpr int SpaceLock=65070,SpaceShield=65071,SpaceWeapon=65072;
    Stage mode=Stage::None;
    void clear(){memset(held,0,sizeof(held));memset(tap,0,sizeof(tap));queue=0;pilot=helm=false;}
    void ship(bool on){
        if(helm && !on){
            for(int k=VK_F7;k<=VK_F9;++k)held[k]=false;
            if(queue>=SpaceLock && queue<=SpaceWeapon)queue=0;
        }
        helm=on;
    }
    bool on(int k)const{return held[k] || tap[k];}
    Controls movement(){
        Controls out{};
        out.x=float(int(on('D'))-int(on('A')));
        out.y=float(int(on('W'))-int(on('S')));
        out.z=float(int(on('E'))-int(on('Q')));
        out.sprint=on(VK_SHIFT);out.fire=on(VK_SPACE);out.alt=on('R');
        memset(tap,0,sizeof(tap));return out;
    }
    bool receive(const UTFWin::Message& msg){
        if(!canOpen)return false;
        bool down=msg.IsType(UTFWin::kMsgKeyDown) || msg.IsType(UTFWin::kMsgKeyDown2);
        if(!down && !msg.IsType(UTFWin::kMsgKeyUp) && !msg.IsType(UTFWin::kMsgKeyUp2))return false;
        int depth=0;
        for(auto* source=msg.source;source && depth++<16;source=source->GetParent()){
            if(source->Cast(UTFWin::ITextEdit::TYPE)){clear();return false;}
        }
        return press(msg.Key.vkey,down,msg.Key.modifiers);
    }
    bool press(int code,bool down,int modifiers=0){
        if(!canOpen || !in(code,1,255) || (down && (modifiers&6)))return false;
        if(code==VK_F5){
            if(down && !held[code])toggle();
            held[code]=down;return true;
        }
        if(!visible)return false;
        if(helm && mode==Stage::Space && code>=VK_F7 && code<=VK_F9){
            if(down && !held[code] && !queue)queue=SpaceLock+(code-VK_F7);
            held[code]=down;return true;
        }
        if(code==VK_F6 || code==VK_F7 && mode==Stage::Cell || code==VK_F10){
            if(down && !held[code] && !queue)queue=code==VK_F6?Fold:code==VK_F10?Overview:2;
            held[code]=down;return true;
        }
        if(!pilot && !held[code])return false;
        switch(code){
        case 'W':case 'A':case 'S':case 'D':case 'Q':case 'E':case 'R':case VK_SPACE:case VK_SHIFT:
            if(down && !held[code])tap[code]=true;
            held[code]=down;
            return true;
        default:return false;
        }
    }
};
inline InputBus keyboard;
inline bool key(UTFWin::IWindow*,const UTFWin::Message& m){return keyboard.receive(m);}
struct Service {
    IWindowPtr root;
    IWinProcPtr input;
    void attach(UTFWin::IWindow* current){
        if(current && current!=root.get()){
            release();root=current;
            input=current->AddWinProc(key,UTFWin::kEventFlagBasicInput|UTFWin::kEventFlagAdvanced,12);
        }
    }
    void release(){
        if(input && root)root->RemoveWinProc(input.get());
        input=nullptr;root=nullptr;
        keyboard=InputBus{};requested=more=false;
    }
};
}
