#pragma once
#include <windows.h>
#include <cwchar>
#include <cstdint>

// The only recognized destinations in this lab are fixed, pre-created roots.
// No user path, registry path or environment value supplies a destination.
namespace continuum {
#ifdef CONTINUUM_PROFILE_SANDBOX
#include "QualityPaths.h"
#else
constexpr wchar_t lab[] = L"C:\\SteamLibrary\\steamapps\\common\\spore\\SporeContinuum\\.lab\\profiles\\";
constexpr wchar_t saves[] = L"C:\\SteamLibrary\\steamapps\\common\\spore\\SporeContinuum\\profiles\\";
#endif
enum class Area { Other, Data, Creations, Temp };
inline bool hasToken(){
    wchar_t value[48]{};
    return GetEnvironmentVariableW(L"CONTINUUM_SESSION",value,48)==32 &&
        wcsspn(value,L"0123456789abcdef")==32;
}
inline bool localDirectory(const wchar_t* name) {
    wchar_t path[MAX_PATH]{};
    if (wcsncmp(name, L"C:\\", 3) || wcscpy_s(path,name)) return false;
    for (auto p=path+3; ; ++p) {
        if (*p && *p!=L'\\') continue;
        auto ch=*p;
        *p=0;
        DWORD a=GetFileAttributesW(path);
        if (a==INVALID_FILE_ATTRIBUTES || !(a&FILE_ATTRIBUTE_DIRECTORY) || (a&FILE_ATTRIBUTE_REPARSE_POINT)) return false;
        *p=ch;
        if(!ch) return true;
    }
}
struct Session {
    wchar_t root[MAX_PATH],data[MAX_PATH],creations[MAX_PATH],temp[MAX_PATH];
    HANDLE lock;
    LONG seen;
    bool practice;
    bool open(bool testControl) {
        return openAt(lab,testControl ? L"control":L"continuum");
    }
    bool openGame() {
        wchar_t flag[4]{};
        DWORD n=GetEnvironmentVariableW(L"CONTINUUM_LAB",flag,4);
        if(n && (n!=1 || (flag[0]!=L'0' && flag[0]!=L'1')))return false;
        practice=n==1 && flag[0]==L'1';
        return openAt(saves,practice?L"Practice":L"Continuum");
    }
private:
    bool openAt(const wchar_t* parent,const wchar_t* name) {
        if (swprintf_s(root,L"%s%s",parent,name)<0) return false;
        swprintf_s(data,L"%s\\AppData",root);
        swprintf_s(creations,L"%s\\Creations",root);
        swprintf_s(temp,L"%s\\Temp",root);
        if (!localDirectory(data)||!localDirectory(creations)||!localDirectory(temp)) return false;
        wchar_t file[MAX_PATH];
        swprintf_s(file,L"%s\\session.lock",root);
        lock=CreateFileW(file,GENERIC_READ|GENERIC_WRITE,0,nullptr,OPEN_ALWAYS,
                         FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
        if (lock==INVALID_HANDLE_VALUE) return false;
        BY_HANDLE_FILE_INFORMATION info{};
        if (!GetFileInformationByHandle(lock,&info) || info.nNumberOfLinks!=1 ||
            (info.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)) {
            CloseHandle(lock);
            lock=nullptr;
            return false;
        }
        seen=0;
        return true;
    }
public:
    const wchar_t* route(Area id,const wchar_t* original) {
        switch(id) {
        case Area::Data: InterlockedOr(&seen,1); return data;
        case Area::Creations: InterlockedOr(&seen,2); return creations;
        case Area::Temp: InterlockedOr(&seen,4); return temp;
        default: return original;
        }
    }
    void close() {if(lock && lock!=INVALID_HANDLE_VALUE)CloseHandle(lock);lock=nullptr;}
};
}
