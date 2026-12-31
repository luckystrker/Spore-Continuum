using System;
using System.IO;
using System.Linq;
using System.Collections.Generic;
using System.Globalization;
using System.Diagnostics;
using System.Text;

internal static class Journal {
    internal const string Root=Local.LocalData+@"\Runs";
    internal static string LastResult;
    internal static void Record(Launch run,string key,Receipt r,int? exitCode,string original,string profile,long ms,bool finished){
        // No absolute paths, account identifiers or user content in the report.
        string status=!finished?"running":r.Failure!=null?r.Failure:
            !r.Ready?"no-profile":exitCode!=0?"abnormal-exit":
            original!="unchanged" || profile!="unchanged"?"profile-mismatch":
            r.ModulesSeen!=run.Mask?"module-mismatch":r.TestResult??(r.Galaxy?"closed-at-menu":"closed-before-menu");
        uint elapsed=r.Entered?unchecked(r.EntryTick-r.StartTick):0;
        var info=new[]{
            "SC-run-1",DateTime.Now.ToString("yyyy-MM-dd HH:mm:ss",CultureInfo.InvariantCulture),Modules.Id[run.Stage],
            run.Prepare?"prepare":"point",run.Point==null?"-":run.Point.Hash,Files.Number(run.Mask),Files.Number(r.ModulesSeen),
            run.Pref.Skip?"1":"0",Files.Number(r.Skipped),Files.Number(r.Pid),status,
            r.Stage<0?"-":Modules.Id[r.Stage],r.Entered?elapsed.ToString(CultureInfo.InvariantCulture):"-",
            ms.ToString(CultureInfo.InvariantCulture),exitCode.HasValue?exitCode.Value.ToString(CultureInfo.InvariantCulture):"-",
            original,profile,Inventory.Items[@"Kit\mLibs\Continuum.Tribe.dll"],run.Pref.Encode(),
            r.Loaded?"1":"0",r.Saved?"1":"0","Steam GA 3.1.0.29","Launcher Kit 1.5.14",run.Pref.Compare?"1":"0",r.Fix?"1":"0"
        };
        Files.Put(Root+@"\"+key+".run",info);
        if(finished)LastResult=Explain(info,run.Pref.En);
    }
    internal static string Explain(string[] info,bool en){
        string result=info[10];
        if(result=="test-stage-match")return Run.Msg(en,"Этап открыт за ","Stage entered in ")+info[12]+Run.Msg(en," мс"," ms");
        if(result=="test-setup-entered")return info[20]=="1"?Run.Msg(en,"Можно выбрать мир из тестовой копии.","Choose the saved world in the test copy."):
            Run.Msg(en,"Вход был, сохранение не подтверждено.","Entered, no save confirmation.");
        if(result=="running")return Run.Msg(en,"Запуск без записи о выходе","No exit record yet");
        if(result.StartsWith("test-",StringComparison.Ordinal))return new Receipt{Practice=true,TestResult=result}.Status(en);
        if(result.StartsWith("closed-",StringComparison.Ordinal))return Run.Msg(en,"Вход на этап не подтверждён","No stage entry observed");
        if(result=="no-profile")return Run.Msg(en,"Профиль не подтверждён","Profile not confirmed");
        if(result=="module-mismatch")return Run.Msg(en,"Состав модулей отличается","Different module set");
        if(result=="profile-mismatch")return Run.Msg(en,"Проверь сохранения","Inspect the saves");
        if(result=="abnormal-exit")return Run.Msg(en,"Нештатный выход","Abnormal exit");
        return result;
    }
    internal static IEnumerable<string[]> Recent(){
        Local.Safe(Root);
        if(!Directory.Exists(Root))yield break;
        foreach(var file in Directory.GetFiles(Root,"run-*.run").OrderByDescending(x=>x,StringComparer.Ordinal).Take(100)){
            string[] row=Files.Lines(file);
            if(row.Length==25 && row[0]=="SC-run-1")yield return row;
        }
    }
    internal static string Pairs(string[] selected,bool en){
        if(selected[3]!="point" || !Files.IsHash(selected[4]))return "";
        int[] counts=new int[2],failures=new int[2],entered=new int[2];
        foreach(var run in Recent()){
            if(run[4]!=selected[4] || run[2]!=selected[2] || run[17]!=selected[17] || run[5]!=selected[5] ||
               run[6]!=selected[5] || run[14]=="-" || run[23]!=run[24] || run[10]=="running")continue;
            int side=run[24]=="1"?1:0;
            ++counts[side];if(run[14]!="0")++failures[side];
            if(run[10]=="test-stage-match")++entered[side];
        }
        Func<int,string> summary=i=>counts[i]+" / "+entered[i]+" / "+failures[i];
        return Run.Msg(en,"Запуски, входы, сбои на той же точке. Без исправления   ","Runs, entries, crashes at this point. Baseline   ")+summary(0)+
            "    SporeCrashFix   "+summary(1);
    }
    internal static string Detail(string[] row,bool en){
        int bits;
        if(!int.TryParse(row[5],out bits))bits=0;
        return string.Join(Environment.NewLine,new[]{
            Run.Msg(en,"Исходная точка   ","Starting point   ")+row[4],
            Run.Msg(en,"Запрошено   ","Requested   ")+Modules.Summary(bits,en),
            Run.Msg(en,"Набор запрошен / получен   ","Set requested / observed   ")+row[5]+" / "+row[6]+
                Run.Msg(en,"     Пропуск заставок   ","     Skip intros   ")+row[7]+" / "+row[8],
            Run.Msg(en,"Этап   ","Stage   ")+row[11]+Run.Msg(en,"     Время до входа с подключения мода, мс   ","     Time from mod startup to stage, ms   ")+row[12],
            "PID   "+row[9]+Run.Msg(en,"     Код выхода   ","     Exit   ")+row[14]+Run.Msg(en,"     Весь запуск, мс   ","     Entire run, ms   ")+row[13],
            Run.Msg(en,"Исходные файлы   ","Original files   ")+row[15]+"     Continuum   "+row[16],
            "SporeCrashFix 1.0.0   "+row[23]+" / "+row[24],Pairs(row,en),
            row[21]+"    "+row[22]+"    "+row[10],"SHA256   "+row[17]
        });
    }
}
