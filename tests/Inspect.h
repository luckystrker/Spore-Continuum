#pragma once
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <string>
#include <vector>
#include <set>
#include <algorithm>
#include <memory>
#include "../src/shared/Sheet.h"
#include "../src/shared/Mission.h"
namespace checks {
inline int cases=0,problems=0;
inline void expect(bool ok,const char* expr,int line,const char* file){
    ++cases;
    if(!ok){++problems;printf("FAIL %s:%d %s\n",file,line,expr);}
}
#define EXPECT(x) ::checks::expect(bool(x),#x,__LINE__,__FILE__)
struct Memory {
    std::vector<unsigned char> bytes;
    size_t cursor=0;
    int GetPosition(){return int(cursor);}
    void Write(const void* ptr,unsigned count){
        if(cursor+count>bytes.size())bytes.resize(cursor+count);
        memcpy(bytes.data()+cursor,ptr,count);cursor+=count;
    }
    int Read(void* dst,unsigned count){
        if(bytes.size()-cursor<count)return 0;
        memcpy(dst,bytes.data()+cursor,count);cursor+=count;return int(count);
    }
};
inline std::string utf8(const wchar_t* text){
    int len=WideCharToMultiByte(CP_UTF8,0,text,-1,nullptr,0,nullptr,nullptr);
    if(!len)return {};
    std::string line(len,0);
    WideCharToMultiByte(CP_UTF8,0,text,-1,line.data(),len,nullptr,nullptr);line.pop_back();
    return line;
}
struct Inspector {
    HDC context=nullptr;
    HFONT font=nullptr;
    HGDIOBJ original=nullptr;
    FILE* report=nullptr;
    FILE* cardReport=nullptr;
    int panels=0,buttons=0,labels=0,maxY=0;
    std::set<std::string> seen;
    explicit Inspector(const char* path){
        context=CreateCompatibleDC(nullptr);
        font=CreateFontW(-14,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,
                         DEFAULT_QUALITY,DEFAULT_PITCH,L"Arial");
        if(context && font)original=SelectObject(context,font);
        fopen_s(&report,path,"wb");
        fopen_s(&cardReport,(std::string(path)+".cards").c_str(),"wb");
        EXPECT(report && cardReport && font && context);
    }
    ~Inspector(){if(cardReport)fclose(cardReport);if(report)fclose(report);if(context){if(original)SelectObject(context,original);DeleteDC(context);}if(font)DeleteObject(font);}
    int width(const wchar_t* caption){
        SIZE size{};if(!GetTextExtentPoint32W(context,caption,int(wcslen(caption)),&size))return 10000;
        return size.cx;
    }
    void problem(const std::string& id,const char* cause,const sheets::Entry& e,int extra=0){
        auto t=utf8(e.text);
        auto key=std::string(cause)+" "+t;
        if(!seen.insert(key).second)return;
        ++problems;printf("FAIL %s %s [%s] id=%d width=%d delta=%d\n",id.c_str(),cause,t.c_str(),e.command,e.width,extra);
    }
    int cards=0;
    void compact(const mission::Status& state){
        EXPECT(state.valid());if(!state.valid())return;
        ++cards;
        auto& spec=mission::cards[state.stage];
        for(auto& r:{spec.head,spec.plate,spec.caption,spec.detail}){
            EXPECT(r.x>=spec.head.x && r.y>=spec.head.y && r.w>0 && r.h>0);
            EXPECT(r.x-spec.head.x+r.w<=state.width() && r.y-spec.head.y+r.h<=state.height());
        }
        auto check=[&](const std::wstring& line,int available){
            int px=width(line.c_str());
            if(px>available)printf("FAIL card %d [%s] width %d > %d\n",state.stage,utf8(line.c_str()).c_str(),px,available);
            EXPECT(!line.empty() && px<=available);
        };
        check(state.title,spec.caption.w-4);
        std::wstring body=state.body;
        auto split=body.find(L'\n');
        EXPECT(split!=std::wstring::npos && body.rfind(L'\n')==split);
        if(split==std::wstring::npos)return;
        if(cardReport)fprintf(cardReport,"%d\t%s\t%s\t%s\n",state.stage,utf8(state.title).c_str(),
            utf8(body.substr(0,split).c_str()).c_str(),utf8(body.substr(split+1).c_str()).c_str());
        check(body.substr(0,split),spec.detail.w-4);
        check(body.substr(split+1),spec.detail.w-4);
        EXPECT(spec.caption.h>=12 && spec.detail.h>=32 && spec.caption.y+spec.caption.h<=spec.detail.y);
    }
    void panel(const sheets::Sheet& q,const std::string& group,int section,int page,int variant){
        std::string id=(q.english?"EN/":"RU/")+group+"/"+std::to_string(section)+"/"+std::to_string(page)+"/"+std::to_string(variant);
        ++panels;maxY=std::max(maxY,q.height());
        if(!q.used || q.overflow || q.height()>580){printf("FAIL %s entries=%d overflow=%d height=%d\n",id.c_str(),q.used,q.overflow,q.height());++problems;}
        if(!report)return;
        fprintf(report,"#\t%s\t%d\t%d\t%d\n",id.c_str(),q.width,q.height(),q.used);
        for(int i=0;i<q.used;++i){
            auto& e=q.parts[i];int w=width(e.text);
            if(e.command)++buttons;else ++labels;
            int space=e.width-(e.command?14:4);
            if(w>space)problem(id,"too-wide",e,w-space);
            if(e.command && (!*e.text || !q.action(e.command)))problem(id,"unnamed",e);
            if(e.x<0 || e.y<0 || e.x+e.width>q.width || e.y+e.height>q.height() || e.height<16 || e.width<16)
                problem(id,"bounds",e);
            for(int j=0;j<i;++j){
                auto& a=q.parts[j];
                if(a.x+a.width>e.x && e.x+e.width>a.x && a.y+a.height>e.y && e.y+e.height>a.y)
                    problem(id,"overlap",e);
                if(a.command && a.command==e.command && a.enabled!=e.enabled)problem(id,"conflicting-action",e);
            }
            fprintf(report,"%d\t%d\t%d\t%d\t%d\t%d\t%d\t%08x\t%d\t%s\t%d\n",e.command,e.x,e.y,e.width,e.height,
                int(e.enabled),int(e.chosen),e.ink,w,utf8(e.text).c_str(),int(e.centre));
        }
    }
    int result(){
        printf("Compact stage cards: %d\n",cards);
        printf("Layout: %d panels, %d controls, %d labels, tallest %d px. Text estimate: Arial 14 px.\n",panels,buttons,labels,maxY);
        printf("Assertions: %d; issues: %d\n",cases,problems);return problems?1:0;
    }
};
}
