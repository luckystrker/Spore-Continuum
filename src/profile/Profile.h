#pragma once
#include "Session.h"
namespace live { void install(); }
namespace profile {
using continuum::Area;
static continuum::Session session{};
static bool verified=false;
static bool ready(){return verified;}
static void mark(const char* label) {
    wchar_t file[MAX_PATH]{};
    swprintf_s(file,L"%s\\Temp\\start.log",session.root);
    auto h=CreateFileW(file,FILE_APPEND_DATA,FILE_SHARE_READ,nullptr,OPEN_ALWAYS,FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    if(h==INVALID_HANDLE_VALUE)return;
    BY_HANDLE_FILE_INFORMATION info{};
    if(GetFileInformationByHandle(h,&info) && info.nNumberOfLinks==1 && !(info.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)){
        char line[160]{};
        int n=sprintf_s(line,"%lu %lu %s %ld\r\n",GetCurrentProcessId(),GetTickCount(),label,session.seen);
        DWORD written=0;
        if(n>0)WriteFile(h,line,n,&written,nullptr);
    }
    CloseHandle(h);
}
static_detour(ProfileDirectory,void(Resource::PathID,const char16_t*)) {
    void detoured(Resource::PathID id,const char16_t* name) {
        using Resource::PathID;
        Area which=Area::Other;
        if(id==PathID::AppData)which=Area::Data;
        else if(id==PathID::Creations)which=Area::Creations;
        else if(id==PathID::Temp)which=Area::Temp;
        const auto* path=session.route(which,reinterpret_cast<const wchar_t*>(name));
        original_function(id,reinterpret_cast<const char16_t*>(path));
        if(which!=Area::Other)mark(which==Area::Data?"data":which==Area::Creations?"creations":"temp");
    }
};
static bool matches(Resource::PathID id,const wchar_t* expected) {
    const auto* name=reinterpret_cast<const wchar_t*>(Resource::Paths::GetDirFromID(id));
    if(!name)return false;
    const auto n=wcslen(expected);
    if(wcslen(name)<n)return false;
    for(size_t i=0;i<n;++i){
        auto a=name[i]==L'/'?L'\\':name[i];
        if(towlower(a)!=towlower(expected[i]))return false;
    }
    return name[n]==0 || ((name[n]==L'/' || name[n]==L'\\') && name[n+1]==0);
}
static void onInit(){
    verified=(session.seen&3)==3 && matches(Resource::PathID::AppData,session.data) &&
             matches(Resource::PathID::Creations,session.creations) &&
             (!(session.seen&4) || matches(Resource::PathID::Temp,session.temp));
    mark(verified?"profile-ready":"profile-error");
    if(!verified){
        // No campaign has started. Do not let an unverified profile continue into the menu.
        PostQuitMessage(42);
        return;
    }
    mark(session.practice?"practice-profile":"campaign-profile");
    live::install();
}
static bool attach(HMODULE module) {
    wchar_t path[MAX_PATH]{};
    constexpr wchar_t expected[]=L"C:\\SteamLibrary\\steamapps\\common\\spore\\SporeContinuum\\play\\SporebinEP1\\SporeApp.exe";
    if(!GetModuleFileNameW(nullptr,path,MAX_PATH) || _wcsicmp(path,expected))return false;
    if(!continuum::hasToken())return false;
    if(!session.openGame())return false;
    mark("opening");
    PrepareDetours(module);
    if(ProfileDirectory::attach(GetAddress(Resource::Paths,RegisterDirectory))!=NO_ERROR){
        DetourTransactionAbort();mark("path-error");session.close();return false;
    }
    if(CommitDetours()!=NO_ERROR){mark("path-error");session.close();return false;}
    ModAPI::AddPostInitFunction(onInit);
    return true;
}
}
BOOL APIENTRY DllMain(HMODULE h,DWORD reason,LPVOID) {
    if(reason==DLL_PROCESS_ATTACH)return profile::attach(h)?TRUE:FALSE;
    if(reason==DLL_PROCESS_DETACH && profile::session.lock && profile::session.lock!=INVALID_HANDLE_VALUE)profile::session.close();
    return TRUE;
}
