#include "Session.h"
#include <Spore/Resource/Paths.h>
#include <Spore/ModAPI.h>

// Development probe only. Never put this in the normal game's mod directory.
namespace {
continuum::Session session{};
using Resource::PathID;
using continuum::Area;

static_detour(ChooseProfileDirectory, void(PathID, const char16_t*)) {
    void detoured(PathID id, const char16_t* requested) {
        auto area=Area::Other;
        if(id==PathID::AppData) area=Area::Data;
        if(id==PathID::Creations) area=Area::Creations;
        if(id==PathID::Temp) area=Area::Temp;
        const auto* path=session.route(area,reinterpret_cast<const wchar_t*>(requested));
        original_function(id,reinterpret_cast<const char16_t*>(path));
    }
};

void report() {
    // Registration is evidence of routing, not proof about earlier I/O.
    ModAPI::Log("Continuum profile probe: registration mask = %d",int(session.seen));
}
}
BOOL APIENTRY DllMain(HMODULE module,DWORD reason,LPVOID) {
    if(reason==DLL_PROCESS_ATTACH) {
        wchar_t mode[32]{};
        if(GetEnvironmentVariableW(L"CONTINUUM_PROBE",mode,32)!=_countof(L"isolated-lab-v1")-1 ||
           wcscmp(mode,L"isolated-lab-v1") || !session.open(false)) return FALSE;
        PrepareDetours(module);
        const auto result=ChooseProfileDirectory::attach(GetAddress(Resource::Paths,RegisterDirectory));
        if(result!=NO_ERROR) {
            DetourTransactionAbort();
            session.close();
            return FALSE;
        }
        if(CommitDetours()!=NO_ERROR) {session.close();return FALSE;}
        ModAPI::AddPostInitFunction(report);
    }
    if(reason==DLL_PROCESS_DETACH && session.lock && session.lock!=INVALID_HANDLE_VALUE) session.close();
    return TRUE;
}
