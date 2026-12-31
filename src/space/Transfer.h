#pragma once
#include "Ecology.h"
#include "../shared/Record.h"
namespace galaxy {
struct KinshipFile {
    history::Heading header{};
    Kinship value{};
    bool good(Id key)const{return header.tag==0x53434c4bu && header.version==1 && header.bytes==sizeof(value) &&
        value.valid() && value.group==key && header.digest==history::stamp(value);}
};
enum class LinkRead {Absent,Valid,Broken};
inline bool linkFile(wchar_t (&path)[MAX_PATH],Id key,bool spare){
    if(!profile::session.practice || !profile::ready() || key==None || !continuum::localDirectory(profile::session.data))return false;
    return swprintf_s(path,L"%ls\\Continuum-%08X.%ls",profile::session.data,key,spare?L"pending":L"kin")>0;
}
inline LinkRead fetchKinship(Id key,Kinship& value){
    wchar_t file[MAX_PATH]{};
    if(!linkFile(file,key,false))return LinkRead::Broken;
    HANDLE h=CreateFileW(file,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    if(h==INVALID_HANDLE_VALUE)return GetLastError()==ERROR_FILE_NOT_FOUND?LinkRead::Absent:LinkRead::Broken;
    KinshipFile data{};DWORD bytes=0;
    BY_HANDLE_FILE_INFORMATION info{};
    bool ok=GetFileInformationByHandle(h,&info) && !info.nFileSizeHigh && info.nFileSizeLow==sizeof(data) &&
        info.nNumberOfLinks==1 && !(info.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY)) &&
        ReadFile(h,&data,sizeof(data),&bytes,nullptr) && bytes==sizeof(data) && data.good(key);
    CloseHandle(h);if(!ok)return LinkRead::Broken;
    value=data.value;return LinkRead::Valid;
}
inline bool storeKinship(const Kinship& link){
    wchar_t dest[MAX_PATH]{},next[MAX_PATH]{};
    if(!link.valid() || !linkFile(dest,link.group,false) || !linkFile(next,link.group,true))return false;
    Kinship current{};
    auto before=fetchKinship(link.group,current);
    if(before==LinkRead::Broken)return false;
    if(before==LinkRead::Valid){
        uint32_t step0=link.version[0]-current.version[0],step1=link.version[1]-current.version[1];
        if(step0>1 || step1>1 || step0+step1!=1)return false;
        Kinship same=link;
        int i=step0?0:1;--same.version[i];
        if(!same.merge(current,i))return false;
    }else if(link.version[0]!=1 || link.version[1])return false;
    HANDLE h=CreateFileW(next,GENERIC_WRITE,0,nullptr,CREATE_NEW,
        FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_WRITE_THROUGH,nullptr);
    if(h==INVALID_HANDLE_VALUE)return false;
    KinshipFile data{};data.value=link;
    data.header={0x53434c4bu,1,sizeof(data.value),history::stamp(data.value)};
    DWORD bytes=0;bool ok=WriteFile(h,&data,sizeof(data),&bytes,nullptr) && bytes==sizeof(data) && FlushFileBuffers(h);
    CloseHandle(h);
    if(!ok || !MoveFileExW(next,dest,MOVEFILE_WRITE_THROUGH|(before==LinkRead::Valid?MOVEFILE_REPLACE_EXISTING:0))){
        DeleteFileW(next);return false;
    }
    return true;
}
inline bool childPath(Id group,wchar_t (&name)[32]){
    wchar_t dir[MAX_PATH]{},candidate[MAX_PATH]{};
    if(swprintf_s(name,L"SC-%08X",group)<=0 || !practice::nameOK(name) ||
       swprintf_s(dir,L"%ls\\Games\\Game0",profile::session.data)<=0 || !continuum::localDirectory(dir) ||
       swprintf_s(candidate,L"%ls\\%ls.spo",dir,name)<=0)return false;
    return GetFileAttributesW(candidate)==INVALID_FILE_ATTRIBUTES && GetLastError()==ERROR_FILE_NOT_FOUND;
}
struct FamilyTravel {
    Kinship order{};
    DWORD since=0;
    bool waiting=false,opening=false;
    void stop(){waiting=opening=false;since=0;order=Kinship{};}
    void refresh(State& s,Book& b){
        auto& t=s.ties;
        if(t.link.group==None || t.stale)return;
        if(t.link.game[t.child]!=b.game){t.stale=1;return;}
        Kinship found{};auto result=fetchKinship(t.link.group,found);
        if(result==LinkRead::Broken || (result==LinkRead::Absent && t.link.version[0]) ||
           (result==LinkRead::Valid && !t.link.merge(found,t.child))){
            t.stale=1;profile::mark("link-conflict");return;
        }
        if(t.link.game[1]!=None)t.request=0;
        auto& link=t.link;
        int other=1-t.child;
        if(auto* w=s.mapped(link.planet[other])){
            w->protectedBy=link.game[other]!=None?link.game[other]:b.game;
            if(auto* star=s.host(w))star->protectedSite=1;
        }
        if(link.met && !t.shared){
            b.record(Cause::Contact,link.game[t.child],link.game[other],1,Scope::Private,link.group);
            t.shared=1;
        }
    }
    void note(State& s,Book& b){
        auto& t=s.ties;auto& pair=t.link;
        if(pair.group==None || t.stale || !s.spaceReady || !player() || t.link.game[t.child]!=b.game)return;
        auto* home=s.worlds.get(s.home);auto* owner=s.powers.get(s.origin);
        if(!home || !owner || pair.planet[t.child]!=home->key){t.stale=1;return;}
        pair.empire[t.child]=owner->native;
        Id other=pair.empire[1-t.child];
        if(other==None || other==owner->native || pair.met)return;
        if(player()->PlayerContactedEmpire(other)){
            pair.met=1;t.shared=1;
            b.record(Cause::Contact,b.game,pair.game[1-t.child],1,Scope::Private,pair.group);
        }
    }
    void request(State& s,World* p,Book& b,Nav& n,Helm& helm){
        if(!profile::session.practice){n.say(L"Сначала нужен тестовый профиль",L"Use the test profile first");return;}
        if(!crgame::creatureOn()){
            n.say(L"Для нового вида включи «Существо»",L"Enable Creature for the new species");return;
        }
        auto* k=s.life.selected();auto* home=s.worlds.get(s.home);
        auto* origin=s.powers.get(s.origin);
        auto& t=s.ties;
        if(t.stale || !home || !origin || t.child || t.link.game[1]!=None){n.failed();return;}
        if(t.link.group!=None && !t.request){
            if(t.link.version[0] && t.link.game[1]==None){t.request=1;n.say(L"Сохрани игру и выйди в галактику",L"Save and return to the galaxy");}
            return;
        }
        if(!p || !k || !k->owned || k->lost || k->diet==Feeding::Plant || !workshop::available(k->asset) ||
            !aliveHere(s,*p,*k) || !fitFor(s,*p,*k) || !p->habitat || !mutableWorld(s,*p) || !freeSite(s,*p) ||
            p->star==home->star || p->tech>1 || s.life.society(p->id) || t.request){
            n.say(L"Засели авторский вид на диком мире",L"Seed your own species on a wild world");return;
        }
        auto* star=s.host(p);auto* raw=native(star);
        if(!raw || !star || !origin->species.ok() || protectedStar(raw)){n.failed();return;}
        Id key=mix(b.game,p->key^k->asset.instance);
        wchar_t target[32]{};
        Kinship old{};
        if(!key || key==None || fetchKinship(key,old)!=LinkRead::Absent || !childPath(key,target)){
            n.say(L"Имя занято. Другой мир безопаснее",L"Name taken. Choose another world");return;
        }
        if(!helm.ask(LStart,p->id,n))return;
        auto& link=t.link;
        link.group=key;link.game[0]=b.game;link.planet[0]=home->key;link.planet[1]=p->key;
        link.empire[0]=origin->native;link.form[0]=origin->species;link.form[1]=k->asset;
        t.request=1;p->protectedBy=b.game;star->protectedSite=1;
        b.record(Cause::Campaign,b.game,p->id,1,Scope::Private,key);
        n.say(L"Сохрани игру и выйди в галактику",L"Save and return to the galaxy");
    }
    void cancel(State& s,Book& b,Nav& n){
        auto& t=s.ties;auto& pair=t.link;
        if((!t.request && !(waiting && order.group==pair.group)) || t.child || pair.game[1]!=None || t.stale){n.failed();return;}
        stop();t.request=0;
        if(!pair.version[0]){
            if(auto* p=s.mapped(pair.planet[1])){
                if(p->protectedBy==b.game)p->protectedBy=None;
                if(auto* sys=s.host(p))sys->protectedSite=protectedStar(native(sys));
            }
            t=Ties{};
        }
        n.say(L"Переход отменён",L"Transfer cancelled");
    }
    template<class Write>bool save(State& s,Book& b,Write write){
        auto& t=s.ties;
        if(t.link.group==None)return write();
        refresh(s,b);
        if(t.stale){stop();return write();}
        auto& gen=t.link.version[t.child];
        ++gen;
        bool send=t.request && !t.child && t.link.game[1]==None;
        if(send)t.request=0;
        if(!write()){--gen;if(send)t.request=1;stop();return false;}
        if(!storeKinship(t.link)){t.stale=1;stop();profile::mark("link-commit-failed");return true;}
        if(send){order=t.link;waiting=true;since=0;opening=false;profile::mark("link-ready");}
        else if(waiting && !t.child && order.group==t.link.group)order=t.link;
        return true;
    }
    void frame(){
        if(!waiting || !profile::session.practice || !profile::ready())return;
        if(!crgame::creatureOn()){stop();return;}
        auto* manager=App::IGameModeManager::Get();
        if(!manager || manager->GetActiveModeID()!=kGGEMode || !live::badge || !live::menuPainted){
            since=0;return;
        }
        if(!since){since=GetTickCount();return;}
        if(GetTickCount()-since<1400u)return;
        waiting=false;
        auto reject=[&](){
            profile::mark("link-start-refused");
            practice::launch.label=crgame::english()?L"Kinship    Cannot start":L"Родство    Старт недоступен";stop();
        };
        Kinship actual{};
        wchar_t target[32]{};
        if(fetchKinship(order.group,actual)!=LinkRead::Valid || !order.merge(actual,0) || order.game[1]!=None ||
            !childPath(order.group,target) || !Simulator::cGamePersistenceManager::Get() ||
            !Simulator::cGameNounManager::Get() || !Simulator::cStarManager::Get()){reject();return;}
        System source{},dest{};source.key=order.planet[0]&0x00ffffffu;dest.key=order.planet[1]&0x00ffffffu;
        auto* a=native(&source);auto* g=native(&dest);
        if(!a || !g || !(a->mFlags&Simulator::kStarFlagSaveGame) || a->mEmpireID!=order.empire[0] ||
           protectedStar(g) || g->mEmpireID!=None || (g->mFlags&Simulator::kStarFlagIsOwned)){reject();return;}
        auto* p=StarManager.GetPlanetRecord(Simulator::PlanetID(order.planet[1]));
        auto* species=profileOf(order.form[1]);
        if(!p || p->GetStarRecord()!=g || occupied(p) || p->IsDestroyed() || !species || species->mIsPlant ||
            int(p->mType)<int(Simulator::PlanetType::T1) || int(p->mType)>int(Simulator::PlanetType::T3)){
            reject();return;
        }
        for(const auto& item:StarManager.mSavedGameStarRecords)
            if(item && (item->GetID()==g->GetID() || item->mName==reinterpret_cast<const char16_t*>(target))){reject();return;}
        // GA builds the header and the new game ID. Never copy a .spo file,
        // rewrite an existing header, or change the home star of the creator.
        Simulator::GameLoadParameters setup{};
        setup.mGameName.assign(reinterpret_cast<const char16_t*>(target));
        setup.mStarName=g->mName;setup.mStarID=g->GetID();
        setup.mpCreatureSpecies=species;setup.mCreatureKey=workshop::resource(order.form[1]);
        setup.mDifficulty=kDifficultyMedium;setup.mGameMode=Level::Creature;
        GameNounManager.EnsurePlayer();if(!GameNounManager.GetPlayer()){reject();return;}
        Id old=g->mStarterWorldID;
        g->mStarterWorldID=order.planet[1];opening=true;
        if(!GamePersistenceManager.LoadGame(setup)){
            if(auto* same=native(&dest))if(same==g && !(same->mFlags&Simulator::kStarFlagSaveGame))same->mStarterWorldID=old;
            reject();return;
        }
        practice::launch.label=crgame::english()?L"Kinship    Creature":L"Родство    Существо";
        profile::mark("link-start-requested");
    }
    void enter(State& s,Book& b,Key body){
        if(!opening){refresh(s,b);return;}
        auto* planet=Simulator::GetActivePlanetRecord();
        if(!planet || planet->mKey.internalValue!=order.planet[1] || b.mode!=Stage::Creature ||
           b.game==order.game[0] || b.game==None || s.ties.link.group!=None || body!=order.form[1]){
            profile::mark("link-world-mismatch");stop();return;
        }
        auto& t=s.ties;t.link=order;t.child=1;t.link.game[1]=b.game;
        b.record(Cause::Campaign,b.game,t.link.game[0],2,Scope::Private,t.link.group);
        b.archive.record(b.family.head(),t.link.form[0],None,Type::Species,false);refresh(s,b);
        profile::mark("link-child");stop();
    }
    void draw(State& s,Nav& n,Sheet& q){
        auto& t=s.ties;
        if(t.stale){
            q.text(n.t(L"Версии записей расходятся",L"Save generations conflict"),accent);
            q.text(n.t(L"Связь остановлена. Обе игры целы",L"Link paused. Both saves retained"));return;
        }
        if(!profile::session.practice){
            q.text(n.t(L"Опыт доступен в тестовом профиле",L"Available in the test profile"),muted);return;
        }
        if(t.link.game[1]!=None){
            q.text(t.child?n.t(L"Создатели живут в этой галактике",L"Creators share this galaxy"):
                n.t(L"У потомков своя история",L"The new species has a campaign"),accent);
            q.text(t.shared?n.t(L"Контакт подтверждён",L"Contact confirmed"):n.t(L"Первая встреча ещё впереди",L"First contact still ahead"));
            q.format(muted,L"A · %u     B · %u",t.link.version[0],t.link.version[1]);return;
        }
        if(!crgame::creatureOn()){
            q.text(n.t(L"Нужны «Космос» и «Существо»",L"Enable both Space and Creature"),accent);
            q.text(n.t(L"В быстром запуске сними галочку «Только выбранный этап»",L"Uncheck the selected stage only option in Quick start"));
            q.text(n.t(L"Включи «Существо» и повтори запуск",L"Select Creature and start again"),muted);
            return;
        }
        if(t.request || (waiting && order.group==t.link.group)){
            q.text(t.request?n.t(L"Сохрани игру и выйди в галактику",L"Save and return to the galaxy"):
                n.t(L"Теперь выйди в галактику",L"Return to the galaxy"),accent);
            q.row({{LAbort,n.t(L"Отменить переход",L"Cancel transfer")}});
        }else{
            q.text(n.t(L"Сначала засели созданный вид",L"Release your own species first"));
            q.text(n.t(L"Старт с этапа «Существо»",L"Start at the Creature stage"),muted);
            q.row({{LStart,n.t(L"Начать в этой галактике",L"Start in this galaxy")}});
        }
    }
};
inline FamilyTravel crossing;
}
