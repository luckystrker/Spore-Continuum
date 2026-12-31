#pragma once
#include <Spore/Movie/MovieSystem.h>
#include <Spore/Simulator/SubSystem/SpacePlayerData.h>
#include <Spore/Simulator/SubSystem/GamePersistenceManager.h>
#include <Spore/Simulator/SubSystem/GameNounManager.h>
#include <Spore/Simulator/cPlanetRecord.h>

namespace practice {
inline constexpr wchar_t names[][12]={L"cell",L"creature",L"tribe",L"civ",L"space"};
inline constexpr uint32_t modes[]={kGameCell,kGameCreature,kGameTribe,kGameCiv,kGameSpace};
inline constexpr const char* labels[]={"stage-cell","stage-creature","stage-tribe","stage-civ","stage-space"};
inline bool option(const wchar_t* name){
    wchar_t s[4]{};
    return GetEnvironmentVariableW(name,s,4)==1 && s[0]==L'1';
}
inline int ordinal(Simulator::TechLevel level){
    switch(level){
        case Simulator::TechLevel::None:return 0;
        case Simulator::TechLevel::Creature:return 1;
        case Simulator::TechLevel::Tribe:return 2;
        case Simulator::TechLevel::City:case Simulator::TechLevel::Civilization:return 3;
        case Simulator::TechLevel::Empire:return 4;
        default:return -1;
    }
}
inline bool nameOK(const wchar_t* s){
    auto len=wcslen(s);
    if(!len || len>=96 || !_wcsicmp(s,L"snapshot") || s[len-1]==L' ' || s[len-1]==L'.')return false;
    for(auto p=s;*p;++p)if(*p<32 || wcschr(L"\\/:?*\"<>|",*p))return false;
    return true;
}
inline bool fileExists(const wchar_t* name){
    if(!nameOK(name) || !profile::session.practice)return false;
    wchar_t dir[MAX_PATH]{},file[MAX_PATH]{};
    if(swprintf_s(dir,L"%s\\Games\\Game0",profile::session.data)<0 || !continuum::localDirectory(dir))return false;
    if(swprintf_s(file,L"%s\\%s.spo",dir,name)<0)return false;
    DWORD attrs=GetFileAttributesW(file);
    return attrs!=INVALID_FILE_ATTRIBUTES && !(attrs&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY));
}
struct Request {
    DWORD start=0,waiting=0,checked=0,lastMovie=0;
    int target=-1,skipped=0;
    uint32_t star=0xffffffffu;
    bool running=false,choosing=false,finished=false,accepted=false,skip=false,intro=true,seenMenu=false;
    wchar_t world[96]{};
    const wchar_t* label=nullptr;
    void finish(const char* code,const wchar_t* ru,const wchar_t* en){
        if(finished)return;
        finished=true;profile::mark(code);
        label=crgame::english()?en:ru;
    }
    void begin(){
        if(!profile::session.practice || running)return;
        running=true;start=GetTickCount();skip=option(L"CONTINUUM_SKIP");
        wchar_t value[24]{};
        DWORD n=GetEnvironmentVariableW(L"CONTINUUM_STAGE",value,24);
        if(n && n<24)for(int i=0;i<5;++i)if(!wcscmp(value,names[i]))target=i;
        choosing=option(L"CONTINUUM_PREPARE");
        n=GetEnvironmentVariableW(L"CONTINUUM_SAVE",world,96);
        if(target<0 || (!choosing && (!n || n>=96 || !fileExists(world)))){
            finish("test-file-missing",L"Проверка    Нет сохранения",L"Test    Save missing");return;
        }
        profile::mark(choosing?"test-prepare":"test-queued");
        label=crgame::english()?L"Test    Private copy":L"Проверка    Отдельная копия";
    }
    void load(Simulator::cStarRecord& found){
        // No changes to the tech level, filename or star record are made to
        // force a load. Use the same entry point as the galaxy screen.
        if(!fileExists(world)){
            finish("test-file-missing",L"Проверка    Файл недоступен",L"Test    Save unavailable");return;
        }
        Simulator::GameLoadParameters p{};
        p.mGameName.assign(reinterpret_cast<const char16_t*>(world));
        p.mStarName=found.mName;
        p.mStarID=found.GetID();
        p.mGameMode=found.GetTechLevel();
        p.mpCreatureSpecies=found.mpSpeciesProfile;
        p.mCreatureKey=found.mCitizenSpeciesKey;
        p.mDifficulty=kDifficultyMedium;
        star=p.mStarID.internalValue;
        accepted=true;
        label=crgame::english()?L"Test    Loading…":L"Проверка    Загрузка…";
        profile::mark("test-loading");
        GameNounManager.EnsurePlayer();
        if(!GameNounManager.GetPlayer() || !GamePersistenceManager.LoadGame(p))
            finish("test-load-refused",L"Проверка    GA отказала",L"Test    GA refused load");
    }
    void frame(bool menu,bool ready){
        if(!running || finished)return;
        DWORD t=GetTickCount();
        if(t-start>150000u && !choosing){
            finish("test-timeout",L"Проверка    Время вышло",L"Test    Load timed out");return;
        }
        if(!menu){
            auto mode=Simulator::GetGameModeID();
            for(auto id:modes)if(mode==id)intro=false;
            if(skip && intro && !seenMenu && skipped<3 && t-start<40000u && t-lastMovie>400u){
                auto* player=Movie::MovieSystem::Get();
                if(player && player->MovieIsPlaying() && !player->MovieIsRecording()){
                    lastMovie=t;
                    if(player->StopMovie()){++skipped;profile::mark("test-intro-skipped");}
                }
            }
            if(seenMenu && !choosing && !accepted)
                finish("test-interrupted",L"Проверка    Вход отменён",L"Test    Cancelled");
            return;
        }
        if(!ready || accepted)return;
        if(!seenMenu){
            seenMenu=true;waiting=t;
            if(choosing)label=crgame::english()?L"Test    Choose a planet":L"Проверка    Выбери планету";
        }
        if(choosing || t-waiting<650u || t-checked<350u)return;
        checked=t;
        if(!Simulator::cGamePersistenceManager::Get() || !Simulator::cGameNounManager::Get() ||
           !Simulator::cStarManager::Get())return;
        Simulator::cStarRecord* selected=nullptr;
        const auto* name=reinterpret_cast<const char16_t*>(world);
        for(auto& ptr:StarManager.mSavedGameStarRecords){
            if(!ptr || !(ptr->mFlags&Simulator::kStarFlagSaveGame))continue;
            bool same=ptr->mName==name;
            if(!same)for(const auto& planet:ptr->GetPlanetRecords()){
                if(planet && planet->mbHomeWorld && planet->mName==name){same=true;break;}
            }
            if(!same)continue;
            if(selected && selected!=ptr.get()){
                finish("test-ambiguous",L"Проверка    Два мира",L"Test    Ambiguous world");return;
            }
            selected=ptr.get();
        }
        if(!selected){
            if(t-waiting>8500u)finish("test-no-star",L"Проверка    Нет звезды",L"Test    No matching star");
            return;
        }
        if(ordinal(selected->GetTechLevel())!=target){
            finish("test-wrong-stage",L"Проверка    Другой этап",L"Test    Stage mismatch");return;
        }
        load(*selected);
    }
    void observed(uint32_t mode){
        int actual=-1;
        for(int i=0;i<5;++i)if(mode==modes[i])actual=i;
        if(actual<0)return;
        profile::mark(labels[actual]);
        if(!running || finished)return;
        if(actual!=target || (!choosing && !accepted)){
            finish("test-mismatch",L"Проверка    Другой этап",L"Test    Wrong stage");return;
        }
        if(!choosing && actual!=4){
            auto* active=Simulator::GetActivePlanetRecord();
            if(!active || active->GetStarID().internalValue!=star){
                finish("test-world-mismatch",L"Проверка    Другой мир",L"Test    Wrong world");return;
            }
        }
        finish(choosing?"test-setup-entered":"test-stage-match",L"Проверка    Этап открыт",L"Test    Stage entered");
    }
};
inline Request launch;
inline void report(){
    const wchar_t* flags[]={L"CONTINUUM_CELL",L"CONTINUUM_CREATURE",L"CONTINUUM_TRIBE",L"CONTINUUM_CIV",
        L"CONTINUUM_SPACE",L"CONTINUUM_LEGACY",L"CONTINUUM_STORY",L"CONTINUUM_UNLOCK",L"CONTINUUM_PILOT"};
    unsigned mask=0;for(int i=0;i<9;++i)if(crgame::enabled(flags[i]))mask|=1u<<i;
    char tag[32]{};sprintf_s(tag,"modules-%u",mask);profile::mark(tag);
    wchar_t text[26]{};
    if(GetEnvironmentVariableW(L"CONTINUUM_PART",text,26)==24 && Resource::IResourceManager::Get()){
        unsigned id=0,type=0,group=0;
        if(swscanf_s(text,L"%8x%8x%8x",&id,&type,&group)==3 && id && group==0x40606000 &&
           (type==0x00b1b104 || type==0x2f4e681b) && ResourceManager.FindRecord(ResourceKey(id,type,group)))
            profile::mark("parts-active");
    }
    if(GetModuleHandleW(L"SporeCrashFix.dll"))profile::mark("comparison-active");
    launch.begin();
}
}
