#pragma once
#include "Markers.h"
#include "UI.h"
#include "../cell/Panel.h"
#include <Spore/Editors/Editor.h>
#include <Spore/Editors/EditorRequest.h>
#include <Spore/Editors/EditorModel.h>
#include <Spore/Editors/EditorRigblock.h>
#include <Spore/Palettes/PaletteMain.h>
#include <Spore/Palettes/PaletteUI.h>
#include <Spore/Palettes/PalettePage.h>
#include <Spore/Palettes/PaletteItem.h>
#include <Spore/Resource/IResourceManager.h>

namespace workshop {
using namespace history;
inline ResourceKey resource(Key k){return ResourceKey(k.instance,k.type,k.group);}
inline bool available(Key k){
#ifdef CONTINUUM_OFFLINE
    return k.ok();
#else
    return k.ok() && Resource::IResourceManager::Get() && ResourceManager.FindRecord(resource(k));
#endif
}
inline Id base(Type type){
    switch(type){
    case Type::Cell:return kCell;
    case Type::Body:case Type::Species:return kCreature;
    case Type::Outfit:return kTribeCreature;
    case Type::Building:case Type::Station:return kBuildingHouse;
    case Type::Ship:return kVehicleUFO;
    case Type::Vehicle:return kVehicleMilitaryLand;
    case Type::Plant:return kPlantMedium;
    default:return None;
    }
}
inline Type kind(Id asset){
    switch(asset){
    case kCell:return Type::Cell;
    case kCreature:return Type::Body;
    case kTribeCreature:case kCivCreature:case kSpaceCreature:case kAdventurerCreature:return Type::Outfit;
    case kPlantSmall:case kPlantMedium:case kPlantLarge:return Type::Plant;
    case kBuildingHouse:case kBuildingEntertainment:case kBuildingIndustry:case kBuildingCityHall:case kBuildingFarm:return Type::Building;
    case kVehicleUFO:return Type::Ship;
    case kVehicleHarvester:case kVehicleMilitaryLand:case kVehicleMilitaryWater:case kVehicleMilitaryAir:
    case kVehicleCulturalLand:case kVehicleCulturalWater:case kVehicleCulturalAir:case kVehicleEconomicLand:
    case kVehicleEconomicWater:case kVehicleEconomicAir:case kVehicleColonyLand:case kVehicleColonyWater:
    case kVehicleColonyAir:return Type::Vehicle;
    default:return Type::Count;
    }
}
inline bool inEditor(){
    auto* app=App::IGameModeManager::Get();
    return app && (app->GetActiveModeID()==kEditorMode || app->GetActiveModeID()==kGameEditMode ||
                    Simulator::IsEditorMode()) && Editors::GetEditor();
}
struct Request {
    Type type=Type::Count;
    Key original{},answer{};
    Id editor=None;
    bool pending=false,entered=false;
    void clear(){*this=Request{};}
    bool ask(Type purpose,Key model={},Id editorId=None,Id assetType=None){
        if(pending || inEditor() || (model.ok() && !available(model)))return false;
        Id mode=Simulator::GetGameModeID();
        if(mode!=kGameSpace && mode!=kGameCiv && mode!=kGameTribe && mode!=kGameCreature && mode!=kGameCell)return false;
        if(assetType==None)assetType=base(purpose);
        if(assetType==None)return false;
        Id target=editorId==None?Editors::cEditor::GetEditorForAssetType(assetType):editorId;
        if(!target || target==None || !available({target,0x00b1b104,0x40600100}))return false;
        EditorRequestPtr q=new Editors::EditorRequest();
        q->SetDefaultValidation();q->mEditorName=target;q->mCallingGameModeID=mode;
        if(model.ok())q->mModelKey=resource(model);
        q->mbIsFirstTimeInEditor=true;q->field_6C=true;
        q->mbAllowSporepedia=true;q->mbSporepediaCanSwitch=false;
        q->mShowSaveButton=true;q->mShowNewButton=true;
        q->mShowExitButton=true;q->mShowCancelButton=true;q->mShowPublishButton=false;
        type=purpose;editor=target;original=model;answer={};pending=true;entered=false;
        if(!Editors::EditorRequest::Submit(q.get())){clear();return false;}
        return true;
    }
};
struct Capture {
    Type type=Type::Count;
    Key key{};
    Id editor=None;
    Id needs[12]{};
    int used=0,missing=0;
    bool apply(Book& book,const Request& call){
        if(!key.ok() || key==call.original || !available(key) || missing || type==Type::Count || !stage(book.mode))return false;
        auto& current=book.visits[int(book.mode)];
        auto* saved=book.archive.record(current.lineage,key,editor,type,true,needs,used);
        if(!saved)return false;
        book.record(Cause::Lineage,current.lineage,saved->id,int(type));
        return true;
    }
};
enum Buttons:int {PrevCat=181,NextCat,ActivateCat,GoBack,Expand,ShowParts};
struct Session {
    Request call{};
    Capture draft{},saved{};
    sheets::Native panel;
    plankton::Workshop parts;
    plankton::State proposed{};
    bool on=false,folded=true,cellPage=false,observed=false;
    int tab=0,ticks=0,previousTab=-1,dwell=0;
    wchar_t result[70]{};
    // Resource notifications can arrive on the saving thread. Only collect
    // immutable keys here. Engine objects are always read on the UI thread.
    SRWLOCK lock=SRWLOCK_INIT;
    Key changes[16]{};int changed=0;
    static void changedResource(Resource::Database*,const ResourceKey& k,void* context){
        if(!context)return;
        switch(k.typeID){
        case 0x2B978C46:case 0x2399BE55:case 0x24682294:case 0x476A98C7:case 0x438F6347:case 0x1A99B06B:break;
        default:return;
        }
        auto& self=*static_cast<Session*>(context);
        AcquireSRWLockExclusive(&self.lock);
        if(self.changed<16)self.changes[self.changed++]=crgame::key(k);
        ReleaseSRWLockExclusive(&self.lock);
    }
    void observe(bool begin){
        if(!Resource::IResourceManager::Get() || begin==observed)return;
        bool ok=ResourceManager.RegisterChangeNotification(begin,changedResource,this,nullptr,0);
        if(ok)observed=begin;
    }
    void checkSaved(){
        Key batch[16]{};int count=0;
        AcquireSRWLockExclusive(&lock);
        count=changed;memcpy(batch,changes,count*sizeof(Key));changed=0;
        ReleaseSRWLockExclusive(&lock);
        for(int i=0;i<count;++i){
            auto& key=batch[i];if(!key.ok() || key==call.original || !available(key))continue;
            bool same=draft.key.ok() && draft.key.instance==key.instance;
            bool typeFits=(key.type==0x2B978C46 && (draft.type==Type::Body || draft.type==Type::Outfit || draft.type==Type::Cell || draft.type==Type::Species)) ||
                (key.type==0x438F6347 && draft.type==Type::Plant) ||
                (key.type==0x2399BE55 && (draft.type==Type::Building || draft.type==Type::Station)) ||
                (key.type==0x24682294 && draft.type==Type::Vehicle) ||
                (key.type==0x476A98C7 && draft.type==Type::Ship);
            if(typeFits || (same && key.type==0x1a99b06b && !saved.key.ok())){saved=draft;saved.key=key;}
        }
    }
    void capture(Editors::cEditor* edit,Editors::EditorModel* model){
        draft={};draft.editor=edit->mEditorName;draft.type=kind(model->mModelType);
        if(call.pending && (call.type==Type::Species && draft.type==Type::Body ||
                           call.type==Type::Station && draft.type==Type::Building))draft.type=call.type;
        draft.key=crgame::key(model->mKey);
        for(int i=0;i<model->GetRigblocksCount();++i){
            auto* p=model->GetRigblock(i);
            if(!p){++draft.missing;continue;}
            if(p->mGroupID!=0x40606000 || !p->mInstanceID || p->mInstanceID==None)continue;
            if(!p->mpPropList || !available({p->mInstanceID,0x00b1b104,p->mGroupID})){++draft.missing;continue;}
            bool duplicate=false;for(int j=0;j<draft.used;++j)if(draft.needs[j]==p->mInstanceID)duplicate=true;
            if(!duplicate && draft.used<12)draft.needs[draft.used++]=p->mInstanceID;
        }
        if(call.pending && draft.key.ok() && draft.key!=call.original && available(draft.key) && dwell>1 &&
           edit->mEditorRequest && crgame::key(edit->mEditorRequest->mModelKey)!=draft.key)saved=draft;
    }
    void cancel(){
        observe(false);panel.close();parts.cancel();call.clear();on=false;tab=0;
        draft=saved=Capture{};folded=true;cellPage=false;previousTab=-1;dwell=0;
    }
    void finish(Book& book,plankton::State& cell){
        checkSaved();observe(false);
        bool applied=saved.apply(book,call);
        if(applied && saved.type==Type::Cell && proposed.started){
            cell.body=proposed.body;cell.known=proposed.known;cell.stock=proposed.stock;
        }
        // A cancelled or unsaved model cannot mutate the archive or lineage.
        if(applied)profile::mark("design-copy");
        cancel();
    }
    void frame(Book& b,plankton::State& cell,Nav& n){
        if(!inEditor()){if(on)finish(b,cell);return;}
        auto* edit=Editors::GetEditor();
        auto* model=edit->GetEditorModel();
        auto* windows=UTFWin::IWindowManager::Get();
        auto* main=windows?windows->GetMainWindow():nullptr;
        if(!model || !main || !stage(b.mode))return;
        if(!on){
            on=true;call.entered=true;proposed=cell;dwell=0;saved={};previousTab=-1;
            observe(true);
            if(call.pending)edit->mbModelForceSaveOver=false;
        }
        if(++ticks%5 && panel.active && !panel.pending)return;
        ++dwell;capture(edit,model);checkSaved();
        if(draft.type==Type::Count){panel.hide();return;}
        if(!panel.open(main,nullptr))return;
        auto* catalog=edit->mpPartsPalette.get();auto* palette=edit->mpPartsPaletteUI.get();
        int count=catalog?int(catalog->mCategories.size()):0;
        int code=panel.take();
        if(code==Expand)folded=!folded;
        if(code==NextCat || code==PrevCat)tab=wrap(tab,count,code==NextCat?1:-1);
        tab=limit(tab,0,high(0,count-1));
        if(code==ShowParts && draft.type==Type::Cell){cellPage=true;parts.start(proposed);}
        if(code==GoBack)cellPage=false;
        if(code==ActivateCat && palette && in(tab,0,count-1) && tab<int(palette->mCategories.size())){
            previousTab=tab;palette->SetActiveCategory(tab);
        }
        if(cellPage && code>0 && code<PrevCat)parts.handle(code,proposed,n);
        Sheet q(n.en);
        if(folded)q.row({{Expand,n.t(L"Наследие вида",L"Design history")}});
        else if(cellPage){
            plankton::parts(q,n,parts,proposed);
            q.text(n.ttl?n.result:n.t(L"Закрепи изменения сохранением тела",L"Save the body to commit changes"),muted);
            q.row({{GoBack,n.t(L"В палитру",L"Palette")},{Expand,n.t(L"Свернуть",L"Fold")}});
        }else{
            q.format(accent,n.t(L"%ls    Деталей %d",L"%ls    Parts %d"),designName(draft.type,n.en),model->GetRigblocksCount());
            if(draft.missing)q.text(n.t(L"Нет части деталей. Сохрани копию",L"Missing parts. Save as a copy"),accent);
            else if(call.pending)q.text(n.t(L"Изменения сохранятся отдельно",L"Changes go to a copy"),positive);
            if(count){
                q.format(clearText,n.t(L"Категория %d / %d",L"Category %d / %d"),tab+1,count);
                q.row({{PrevCat,L"<"},{ActivateCat,n.t(L"Открыть",L"Open"),tab==previousTab},{NextCat,L">"}});
            }
            if(draft.type==Type::Cell && cell.started)
                q.row({{ShowParts,n.t(L"Адаптации клетки",L"Cell adaptations")}});
            q.row({{Expand,n.t(L"Свернуть",L"Fold")}});
        }
        panel.render(q,{},24,75);
    }
};
inline bool pick(Book& b,Nav& n,Session& editor,int action){
    if(n.section!=Section::Archive || (action!=Choose && action!=EditCopy))return false;
    if(!in(n.item,0,b.archive.used-1)){n.missing();return true;}
    auto& d=b.archive.items[n.item];
    Id before=b.archive.chosen[int(d.type)];
    if(!b.archive.select(d.id,d.type,available)){
        n.say(L"Модель или деталь недоступна",L"Model or part unavailable");return true;
    }
    if(action==EditCopy){
        b.archive.chosen[int(d.type)]=before;
        if(!editor.call.ask(d.type,d.asset,d.editor))n.say(L"Редактор не открылся",L"Editor unavailable");
    }else n.say(L"Образ выбран для следующей постройки",L"Selected for the next design");
    return true;
}
}
