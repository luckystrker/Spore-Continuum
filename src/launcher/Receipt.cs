using System;
using System.IO;
using System.Text;
using System.Collections.Generic;

// Events are produced by the plugin itself. A boot marker does not imply
// a working campaign, and a save event does not imply a successful reload.
internal sealed class Receipt {
    internal int Pid;
    internal int ModulesSeen=-1,Stage=-1,Skipped;
    internal bool Practice,Campaign,Entered,Preparing,AutoLoad,Parts,Fix;
    internal uint StartTick,EntryTick;
    internal string TestResult;
    internal bool Selected {get{return TestResult=="test-stage-match";}}
    internal bool Profile,Registered,Galaxy,Stages,Tribe,Panel,Manual,Logging,Hunting,Wood,Food,Trade,Upgrade,Saved,Loaded;
    internal string Failure;
    internal bool Ready { get{return Pid>0 && Profile && Registered;} }
    internal static Receipt Parse(string report){
        Receipt r=new Receipt();
        foreach(var line in report.Split(new[]{'\n'},StringSplitOptions.RemoveEmptyEntries)){
            string[] fields=line.Trim().Split(' ');
            int p,mask;uint tick;
            if(fields.Length!=4 || !int.TryParse(fields[0],out p) || p<=0 || !uint.TryParse(fields[1],out tick) || !int.TryParse(fields[3],out mask))continue;
            if(fields[2]=="opening"){r=new Receipt{Pid=p,StartTick=tick};continue;}
            if(p!=r.Pid)continue;
            if(fields[2].EndsWith("-error",StringComparison.Ordinal) || fields[2]=="no-simulator"){
                r.Failure=fields[2];continue;
            }
            if(fields[2]=="profile-ready" && (mask&3)==3)r.Profile=true;
            if(fields[2]=="strategy-ready" && r.Profile && (mask&3)==3)r.Registered=true;
            if(fields[2]=="practice-profile" && r.Profile)r.Practice=true;
            if(fields[2]=="campaign-profile" && r.Profile)r.Campaign=true;
            if(!r.Ready)continue;
            string code=fields[2];
            if(code.StartsWith("modules-",StringComparison.Ordinal)){
                int bits;
                if(int.TryParse(code.Substring(8),out bits))r.ModulesSeen=bits;
            }
            if(code.StartsWith("stage-",StringComparison.Ordinal)){
                var id=Array.IndexOf(Modules.Id,code.Substring(6));
                if(id>=0 && id<5)r.Stage=id;
            }
            if(code.StartsWith("test-",StringComparison.Ordinal)){
                if(code=="test-prepare")r.Preparing=true;
                else if(code=="test-loading")r.AutoLoad=true;
                else if(code=="test-intro-skipped")++r.Skipped;
                else if(code!="test-queued" && r.TestResult==null){
                    r.TestResult=code;
                    r.Entered=code=="test-stage-match" || code=="test-setup-entered";
                    if(r.Entered)r.EntryTick=tick;
                }
            }
            switch(fields[2]){
                case "parts-active":r.Parts=true;break;
                case "comparison-active":r.Fix=true;break;
                case "campaign-saved":r.Saved=true;break;
                case "campaign-loaded":r.Loaded=true;break;
                case "galaxy-drawn": r.Galaxy=true;break;
                case "stages-unlocked": r.Stages=true;break;
                case "tribe-start": r.Tribe=true;break;
                case "panel-drawn": r.Panel=r.Tribe;break;
                case "manual": r.Manual=true;break;
                case "logging-order": r.Logging=true;break;
                case "hunt-order": r.Hunting=true;break;
                case "wood-at-home": r.Wood=true;break;
                case "food-increase": r.Food=true;break;
                case "trade-done": r.Trade=true;break;
                case "village-upgrade": r.Upgrade=true;break;
                case "saved": r.Saved=true;break;
                case "loaded": r.Loaded=true;break;
            }
        }
        return r;
    }
    internal string Status(bool en){
        if(Failure!=null)return Run.Msg(en,"Ошибка модуля. Выйди без сохранения. Код ","Module failure. Exit without saving. Code ")+Failure;
        if(Practice && TestResult!=null){
            switch(TestResult){
                case "test-stage-match":return Run.Msg(en,"Запрошенный этап открыт в копии.","Requested stage entered in the test copy.");
                case "test-setup-entered":return Run.Msg(en,"Сохрани игру и выйди для записи точки.","Save and exit to capture a starting point.");
                case "test-ambiguous":return Run.Msg(en,"Имена миров совпадают. Вход отменён.","Ambiguous world name. Loading cancelled.");
                case "test-wrong-stage":case "test-mismatch":return Run.Msg(en,"В сохранении другой этап. Выбери подходящую точку.","Stage mismatch. Choose a matching save.");
                case "test-file-missing":case "test-no-star":return Run.Msg(en,"Сохранение не найдено в галактике.","Save not found in the galaxy.");
                case "test-world-mismatch":return Run.Msg(en,"Не удалось подтвердить мир. Останови проверку.","Could not confirm the planet. Stop this run.");
                case "test-timeout":return Run.Msg(en,"За отведённое время вход не подтверждён.","No stage confirmation before timeout.");
                default:return Run.Msg(en,"Быстрый вход прерван. Код ","Quick entry stopped. Code ")+TestResult;
            }
        }
        if(Practice && AutoLoad)return Run.Msg(en,"Загружаю стартовую точку…","Loading the starting point…");
        if(Stage>=0)return Modules.Title(Stage,en)+" · "+Run.Msg(en,"Этап открыт","Stage entered");
        if(Panel)return Run.Msg(en,"Панель Племени открыта. F6 сворачивает её.","Tribe panel visible. F6 folds it.");
        if(Tribe)return Run.Msg(en,"Загружаю поселение…","Loading the village…");
        if(Galaxy)return Run.Msg(en,"Галактика открыта. Выбери мир.","Galaxy ready. Choose a world.");
        return Run.Msg(en,"Модуль подключён. Ожидаю меню галактики…","Module registered. Waiting for the galaxy…");
    }
    internal void Record(string original,int? exitCode){
        string path=Local.LocalData+@"\last-play.txt";Local.Make(Local.LocalData);Local.Safe(path);
        string[] lines={
            DateTime.Now.ToString("s"),"Game = Steam GA 3.1.0.29",
            "Module = "+Inventory.Items[@"Kit\mLibs\Continuum.Tribe.dll"],
            "Profile paths confirmed = "+Profile,"Strategy registered = "+Registered,
            "Session = "+(Practice?"practice":Campaign?"continuum":"unknown"),"Modules = "+ModulesSeen,
            "Stage = "+(Stage<0?"unknown":Modules.Id[Stage]),"Test = "+(TestResult??"none"),"Intros stopped = "+Skipped,
            "Creepy & Cute record = "+Parts,"SporeCrashFix v1.0.0 observed = "+Fix,
            "Galaxy badge painted = "+Galaxy,"Level command accepted = "+Stages,
            "Tribal village observed = "+Tribe,"Tribe HUD paint call = "+Panel,
            "Manual control selected = "+Manual,"Wood order = "+Logging,"Hunt order = "+Hunting,
            "Wood delivered = "+Wood,"Native stock increased = "+Food,"Trade = "+Trade,
            "Upgrade = "+Upgrade,"Save callback = "+Saved,"Load callback = "+Loaded,
            "Reported error = "+(Failure??"none"),"Original saves = "+original,
            "Process exit = "+(exitCode.HasValue?exitCode.ToString():"unknown")
        };
        File.WriteAllLines(path,lines,Encoding.UTF8);
    }
}
