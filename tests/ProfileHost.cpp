#include "Session.h"
#include <cstdio>
#include <initializer_list>

int wmain(int argc, wchar_t** argv) {
    if (argc!=2) return 2;
    if(!wcscmp(argv[1],L"check-private")){
        // No campaign or marker files. Verify the same x86 path routing and lock
        // used by the DLL, using the launcher's production environment.
        if(!continuum::hasToken())return 9;
        continuum::Session check{};
        if(!check.openGame())return 3;
        wchar_t temp[MAX_PATH]{};
        if(!GetEnvironmentVariableW(L"TEMP",temp,MAX_PATH))return 10;
        if(_wcsicmp(check.route(continuum::Area::Temp,nullptr),temp))return 11;
        wchar_t expected[MAX_PATH]{};
        auto* folder=check.practice?L"Practice":L"Continuum";
        swprintf_s(expected,L"%s%s\\AppData",continuum::saves,folder);
        if(_wcsicmp(check.route(continuum::Area::Data,nullptr),expected))return 12;
        swprintf_s(expected,L"%s%s\\Creations",continuum::saves,folder);
        if(_wcsicmp(check.route(continuum::Area::Creations,nullptr),expected))return 13;
        continuum::Session duplicate{};
        if(duplicate.openGame()){duplicate.close();return 15;}
        if(check.seen!=7)return 14;
        check.close();
        if(!duplicate.openGame())return 16;
        duplicate.close();
        return 0;
    }
    bool control=!wcscmp(argv[1],L"control");
    if (!control && wcscmp(argv[1],L"continuum")) return 2;
    continuum::Session session{};
    if (!session.open(control)) return 3;
    using continuum::Area;
    const auto* original=L"read-only-resource";
    if(session.route(Area::Other,original)!=original) return 4;
    for(auto area : {Area::Data,Area::Creations,Area::Temp}) {
        auto dir=session.route(area,nullptr);
        wchar_t path[MAX_PATH];
        swprintf_s(path,L"%s\\test-only.marker",dir);
        const auto* tag=control?"control":"continuum";
        auto handle=CreateFileW(path,GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(handle==INVALID_HANDLE_VALUE) {
            if(GetLastError()!=ERROR_FILE_EXISTS) return 5;
            handle=CreateFileW(path,GENERIC_READ,0,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
            char test[32]{};
            DWORD count=0;
            if(handle==INVALID_HANDLE_VALUE || !ReadFile(handle,test,31,&count,nullptr) ||
               count!=strlen(tag) || strcmp(test,tag)) return 6;
        } else {
            DWORD count=0;
            if(!WriteFile(handle,tag,DWORD(strlen(tag)),&count,nullptr) || count!=strlen(tag)) return 7;
        }
        CloseHandle(handle);
    }
    if(session.seen!=7) return 8;
    session.close();
    printf("test host | %s | paths=3\n",control?"control":"continuum");
    return 0;
}
