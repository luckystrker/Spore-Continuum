#pragma once
#include <cstdint>
#include <cwchar>
#include <cstdarg>
#include <initializer_list>

namespace sheets {
using Color=uint32_t;
constexpr Color clearText=0xffffffff,accent=0xffffd66a,muted=0xffc5e0fa,positive=0xffa4efcf;
struct Entry {
    int command=0,x=0,y=0,width=0,height=0;
    Color ink=clearText;
    bool chosen=false,enabled=true,centre=false;
    wchar_t text[108]{};
};
struct Key {
    int id;
    const wchar_t* caption;
    bool selected=false,enabled=true;
    template<class A>Key(A action,const wchar_t* name,bool chosen=false,bool active=true):
        id(int(action)),caption(name),selected(chosen),enabled(active){}
};
struct Sheet {
    static constexpr int width=368,pad=16,span=width-2*pad,maxEntries=34;
    Entry parts[maxEntries]{};
    int used=0,cursor=pad;
    bool overflow=false,english=false;
    explicit Sheet(bool en):english(en){}
    const wchar_t* tr(const wchar_t* ru,const wchar_t* en)const{return english?en:ru;}
    int height()const{return cursor+pad;}
    void gap(int h=5){cursor+=h;}
    void add(int x,int y,int w,int h,Key key,Color ink=clearText,bool centre=false){
        if(used>=maxEntries || !key.caption || key.id<0 || key.id>65534 || w<12 || x<0 || x+w>width){overflow=true;return;}
        auto& e=parts[used++];
        e.command=key.id;e.chosen=key.selected;e.enabled=key.enabled;e.ink=ink;e.centre=centre;
        e.x=x;e.y=y;e.width=w;e.height=h;
        wcsncpy_s(e.text,key.caption,_TRUNCATE);
    }
    // UTFWin's native button skin has a single caption line. Flow descriptions
    // into neighbouring labels before mounting buttons, including user names.
    // The skin's actual font is chosen by GA, so reserve a little extra room.
    static int advance(wchar_t c){
        if(c==L' ')return 4;
        if(wcschr(L"ilI!.,:;|\'",c))return 4;
        if(wcschr(L"ft()[]-/",c))return 6;
        if(wcschr(L"MWШЩЖЮДФЫЪШщшж©%…—@",c))return 15;
        if(c>=0x2000)return 15;
        if((c>=L'A' && c<=L'Z') || (c>=L'А' && c<=L'Я') || wcschr(L"mwюыфдъ",c))return 11;
        return 9;
    }
    // A name can come from an existing GA save. Keep a single readable line
    // and reserve room for the ellipsis, including when a UTF-16 pair is cut.
    template<size_t N>static void shortName(wchar_t (&out)[N],const wchar_t* input,int room){
        static_assert(N>=3,"Room for an ellipsis and terminator");
        size_t used=0,fit=0;
        int pixels=0;
        if(!input){out[0]=0;return;}
        for(size_t i=0;input[i];){
            wchar_t c=input[i++];
            bool pair=c>=0xd800 && c<=0xdbff && input[i]>=0xdc00 && input[i]<=0xdfff;
            if((!pair && c>=0xd800 && c<=0xdfff) || c==L'<' || c==L'>')c=L'…';
            if(c<32 || c==0x2028 || c==0x2029)c=L' ';
            pixels+=pair?18:advance(c);
            if(pixels>room || used+1+size_t(pair)>=N){
                used=fit;
                while(used && out[used-1]==L' ')--used;
                out[used++]=L'…';break;
            }
            out[used++]=c;
            if(pair)out[used++]=input[i++];
            if(pixels+advance(L'…')<=room && used+1<N)fit=used;
        }
        out[used]=0;
    }
    void text(const wchar_t* caption,Color ink=clearText){
        if(!caption){overflow=true;return;}
        do{
            int upto=0,space=0,pixels=0;
            while(caption[upto] && upto<107){
                const auto c=caption[upto];
                if(c==L' ')space=upto;
                pixels+=advance(c);
                if(pixels>span-24)break;
                ++upto;
            }
            if(caption[upto] && space)upto=space;
            if(upto && caption[upto-1]>=0xd800 && caption[upto-1]<=0xdbff && caption[upto]>=0xdc00 && caption[upto]<=0xdfff)--upto;
            wchar_t line[108]{};
            for(int j=0;j<upto;++j){
                auto c=caption[j];
                if(c>=0xd800 && c<=0xdbff && (j+1==upto || caption[j+1]<0xdc00 || caption[j+1]>0xdfff))c=L'…';
                if(c>=0xdc00 && c<=0xdfff && (!j || caption[j-1]<0xd800 || caption[j-1]>0xdbff))c=L'…';
                line[j]=c<32?L' ':c;
            }
            for(int j=upto;j>0 && line[j-1]==L' ';--j)line[j-1]=0;
            add(pad+4,cursor,span-8,23,{0,line},ink);cursor+=23;
            caption+=upto;while(*caption==L' ')++caption;
        }while(*caption && !overflow);
    }
    void format(Color ink,const wchar_t* fmt,...){
        wchar_t buf[108]{};
        va_list args;va_start(args,fmt);_vsnwprintf_s(buf,_countof(buf),_TRUNCATE,fmt,args);va_end(args);
        text(buf,ink);
    }
    void row(std::initializer_list<Key> keys){
        int count=int(keys.size());if(!count || count>4){overflow=true;return;}
        const int room=(span+4)/count;
        int x=pad;
        for(auto& k:keys){add(x,cursor,room-4,29,k);x+=room;}
        cursor+=33;
    }
    template<class A>
    bool heading(const wchar_t* title,A prev,A next,A help,A fold,bool closed){
        if(closed){
            add(pad,cursor,span,29,{fold,title},clearText,true);cursor+=29;return false;
        }
        add(pad,cursor,33,28,{prev,L"<"});
        add(pad+36,cursor,span-146,28,{0,title},accent,true);
        add(width-pad-108,cursor,33,28,{next,L">"});
        add(width-pad-72,cursor,33,28,{help,L"?"});
        add(width-pad-36,cursor,36,28,{fold,L"F6"});
        cursor+=34;return true;
    }
    const Entry* action(int value)const{
        for(int i=0;i<used;++i)if(parts[i].command==value)return &parts[i];
        return nullptr;
    }
};
}
