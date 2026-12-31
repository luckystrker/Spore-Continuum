#pragma once
#include <cstdint>
#include <cwchar>
#include <cstdarg>

// IDs and geometry in the installed GA layouts. No images, skin approximations
// or font resources. Tests/NativeUI.cjs checks the private source controls.
namespace mission {
using Id=uint32_t;
struct Rect {int x,y,w,h;};
struct Spec {Id layout;Rect head,plate,caption,detail;};
constexpr Id Head=0x05397388,Plate=0x54bf5692,Caption=0x052350c8,Detail=0x05235140;
constexpr Spec cards[]={
    {0x424d2501,{-11,-10,186,46},{1,17,160,58},{22,5,130,13},{9,28,147,35}},
    {0x4e154313,{-13,-17,190,54},{0,9,162,58},{22,1,127,13},{9,22,143,43}},
    {0x8a4b2306,{-6,-11,171,35},{0,10,162,58},{22,1,126,13},{9,22,143,43}},
    {0x8bfcc8b7,{-1,-10,163,34},{0,10,163,58},{23,1,122,13},{12,22,140,43}},
    {0x9e779f55,{-2,-9,167,31},{0,11,164,58},{23,2,123,13},{12,22,140,43}}
};
struct Status {
    int stage=-1;
    int command=0;
    wchar_t title[32]{},body[72]{};
    bool valid()const{return stage>=0 && stage<5 && command>0 && command<65535 && title[0] && body[0];}
    int width()const{
        auto& a=cards[stage];
        int right=a.plate.x+a.plate.w-a.head.x;
        return right>a.head.w?right:a.head.w;
    }
    int height()const{auto& a=cards[stage];return a.plate.y+a.plate.h-a.head.y;}
    void set(int index,int id,const wchar_t* name,const wchar_t* fmt,...){
        stage=index;command=id;
        swprintf_s(title,L"%ls   F6",name);
        va_list args;va_start(args,fmt);_vsnwprintf_s(body,_countof(body),_TRUNCATE,fmt,args);va_end(args);
    }
};
// The same compact copy is used by the game and by the offline size checks.
inline Status overview(int stage,int command,bool en,int count=0,int value=0){
    Status out;
    switch(stage){
    case 0:
        if(value>0)out.set(0,command,en?L"Cell":L"Клетка",en?L"Energy %d\nDart in %.1f s":L"Энергия %d\nРывок %.1f с",count,value*.001);
        else out.set(0,command,en?L"Cell":L"Клетка",en?L"Energy %d\nDart F7":L"Энергия %d\nРывок F7",count);
        break;
    case 1:out.set(1,command,en?L"History":L"История",en?L"Journal\nCreature F5":L"Журнал\nСущество F5");break;
    case 2:out.set(2,command,en?L"Tribe":L"Племя",en?L"Residents %d\nVillage F5":L"Жители %d\nДеревня F5",count);break;
    case 3:out.set(3,command,en?L"Cities":L"Города",en?L"Cities %d\n§ %d":L"Города %d\n§ %d",count,value);break;
    case 4:
        if(count>=0)out.set(4,command,en?L"Captain":L"Капитан",en?L"Hull %d%%\nSections F5":L"Корпус %d%%\nРазделы F5",count);
        else out.set(4,command,en?L"Space":L"Космос",en?L"Sections F5\nOpen F6":L"Разделы F5\nОткрыть F6");
        break;
    }
    return out;
}
inline Status village(int command,bool en,int food,int wood,int people){
    Status out;
    out.set(2,command,en?L"Village":L"Деревня",en?L"Food %d  Wood %d\nPeople %d / 20":L"Еда %d  Лес %d\nЖители %d / 20",food,wood,people);
    return out;
}
struct Flight {
    int target=-1,energy=0,shield=-1,cooldown=0;
    bool rocket=false,armed=false,aligned=false,inRange=false;
    Status card(int command,bool en)const{
        Status out;
        auto* label=en?L"Flight":L"Полёт";
        wchar_t top[36]{},bottom[32]{};
        if(target<0)swprintf_s(top,en?L"Lock F7  Exit R":L"Цель F7  Выход R");
        else if(shield>=0)swprintf_s(top,en?L"%d%%  Shield %d":L"%d%%  Щит %d",target,shield);
        else swprintf_s(top,en?L"Target %d%%":L"Цель %d%%",target);
        auto* weapon=rocket?(en?L"Missile":L"Ракета"):(en?L"Beam":L"Луч");
        if(!armed)swprintf_s(bottom,en?L"No weapon":L"Нет оружия");
        else if(cooldown>0)swprintf_s(bottom,en?L"%ls %.1f s":L"%ls %.1f с",weapon,cooldown*.001);
        else if(energy<(rocket?17:4))swprintf_s(bottom,en?L"Energy %d / %d":L"Заряд %d / %d",energy,rocket?17:4);
        else if(target>=0 && !inRange)swprintf_s(bottom,en?L"Too far":L"Слишком далеко");
        else if(target>=0 && !rocket && !aligned)swprintf_s(bottom,en?L"Face target":L"Повернись к цели");
        else swprintf_s(bottom,en?L"%ls  Energy %d":L"%ls  Заряд %d",weapon,energy);
        out.set(4,command,label,L"%ls\n%ls",top,bottom);
        return out;
    }
};
}
