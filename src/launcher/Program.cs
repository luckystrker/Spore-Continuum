using System;
using System.IO;
using System.Text;
using System.Diagnostics;
using System.Threading;
using System.Windows.Forms;
using System.Collections.Generic;

internal static class Run {
    internal static FileStream Lock(){
        Local.Make(Local.Saves);
        string file=Local.Saves+@"\launcher.lock";
        Local.Safe(file);
        try{return File.Open(file,FileMode.OpenOrCreate,FileAccess.ReadWrite,FileShare.None);}
        catch(IOException){throw new Exception("Сеанс Continuum уже открыт. Дождись закрытия игры.");}
    }
    internal static string Msg(bool english,string ru,string en){return english?en:ru;}
    internal static ProcessStartInfo Game(bool english){
        string locale=english?"en-us":"ru-ru";
        var start=new ProcessStartInfo(Local.Launcher,"-w -r:1280x720 -locale:"+locale){
            UseShellExecute=false,WorkingDirectory=Local.Kit
        };
        start.EnvironmentVariables["CONTINUUM_SESSION"]=Guid.NewGuid().ToString("N");
        start.EnvironmentVariables["CONTINUUM_LANG"]=locale;
        start.EnvironmentVariables["CONTINUUM_LAB"]="0";
        start.EnvironmentVariables["CONTINUUM_LANGUAGE"]=english?"en":"ru";
        start.EnvironmentVariables["PATH"]=@"C:\Windows\System32;C:\Windows;C:\Windows\SysWOW64";
        start.EnvironmentVariables["TMP"]=Local.Temp;
        start.EnvironmentVariables["TEMP"]=Local.Temp;
        return start;
    }
    internal static string Added(string path,long offset){
        Local.Safe(path);
        if(!File.Exists(path))return "";
        using(var file=File.Open(path,FileMode.Open,FileAccess.Read,FileShare.ReadWrite)){
            if(file.Length<=offset)return "";
            file.Position=offset;
            using(var sr=new StreamReader(file,Encoding.ASCII))return sr.ReadToEnd();
        }
    }
    internal static bool MarkerOK(string report,out int pid){
        var receipt=Receipt.Parse(report);
        pid=receipt.Pid;
        if(receipt.Failure!=null)throw new Exception(receipt.Status(false));
        return receipt.Ready;
    }
    internal static void Start(Launch run,Action<string> status,Action ready){
        bool english=run.Pref.En;
        if(Local.Admin)throw new Exception(Msg(english,"Запусти без прав администратора.","Run as a standard user."));
        using(Lock()){
            var clock=Stopwatch.StartNew();
            string key=Snapshots.Unique("run-");
            status(Msg(english,"Проверяю игру и состав модулей…","Checking the game and selected modules…"));
            Local.CheckIdle();Comparison.Recover();Local.CheckInstall();Local.SteamCheck();Installation.Language(english);
            Modules.Validate(run.Mask);
            if(GamePaths.Pending()!=0)throw new Exception(Msg(english,"Сначала настрой пути Spore в Windows.","Set up the game paths in Windows first."));
            Local.CheckIdle();Local.PrepareProfile();Snapshots.ValidateProfile();
            status(Msg(english,"Защищаю сохранения…","Protecting saves…"));
            var original=Snapshots.Original();
            var before=original.Fingerprint();
            var mod=Snapshots.Continuum();
            var previous=mod.Fingerprint();
            if(new DriveInfo("C").AvailableFreeSpace<1610612736L)throw new IOException(Msg(english,"Освободи 1,5 ГБ на C для игрового кэша.","The game cache needs 1.5 GB free on C."));
            if(run.Test){
                status(Msg(english,"Готовлю отдельную копию…","Preparing an isolated copy…"));
                Fixtures.Reset(run);
            }else{
                original.Backup();
                Generations.Check(previous);
                mod.Backup();
            }
            var info=run.Game();
            string marker=run.Marker;Local.Safe(marker);
            long offset=File.Exists(marker)?new FileInfo(marker).Length:0;
            Local.CheckIdle();
            Local.Log("Starting "+(run.Test?Modules.Id[run.Stage]:"campaign")+" [modules "+run.Mask+"]");
            status(Msg(english,"Запускаю Galactic Adventures…","Starting Galactic Adventures…"));
            bool verified=false;
            int? code=null;
            if(run.Test){
                Journal.Record(run,key,new Receipt(),null,"pending","pending",clock.ElapsedMilliseconds,false);
                Fixtures.Record(run);
            }
            try {
                using(var comparison=new Comparison(run))
                using(var kit=Process.Start(info)){
                    var wait=Stopwatch.StartNew();
                    while(wait.Elapsed.TotalSeconds<150){
                        var begin=Receipt.Parse(Added(marker,offset));
                        if(begin.Failure!=null)throw new Exception(begin.Status(english));
                        if(begin.Ready){
                            if(run.Test?!begin.Practice:!begin.Campaign)
                                throw new Exception(Msg(english,"Игра не подтвердила профиль. Выйди без сохранения.","Unexpected profile. Exit without saving."));
                            using(Process game=Process.GetProcessById(begin.Pid)){
                                if(!String.Equals(game.ProcessName,"SporeApp",StringComparison.OrdinalIgnoreCase))
                                    throw new Exception(Msg(english,"Spore завершилась во время загрузки.","Spore closed during startup."));
                                var processHandle=game.Handle;
                                verified=true;
                                if(!run.Test)Generations.Pending(previous);
                                Local.Log("Profile and campaign registered. PID "+begin.Pid);
                                ready();
                                string state="";
                                while(!game.WaitForExit(run.Test?550:1400)){
                                    var receipt=Receipt.Parse(Added(marker,offset));
                                    if(receipt.Pid!=begin.Pid)throw new IOException("Session changed");
                                    string current=receipt.Status(english);
                                    if(state==current)continue;
                                    status(current);state=current;
                                    Local.Log("State "+current);
                                    receipt.Record("pending",null);
                                    if(run.Test)Journal.Record(run,key,receipt,null,"pending","pending",clock.ElapsedMilliseconds,false);
                                }
                                try {code=game.ExitCode;}catch(InvalidOperationException){code=null;}
                                Local.Log("Game exit code "+(code.HasValue?code.ToString():"unknown"));
                                if(code!=0)throw new Exception(Msg(english,
                                    "Игра завершилась с ошибкой. Предыдущие копии доступны в «Сохранениях».",
                                    "The game closed unexpectedly. Check the Saves tab for a previous copy."));
                            }
                            break;
                        }
                        if(wait.Elapsed.TotalSeconds>10 && kit.HasExited && !Local.Active("SporeApp"))break;
                        Thread.Sleep(260);
                    }
                    if(!verified)throw new Exception(Msg(english,
                        "Continuum не подтвердила запуск. Если игра открыта, выйди без сохранения.",
                        "The mod did not confirm startup. Quit the game without saving if open."));
                }
            } finally {
                var final=Receipt.Parse(Added(marker,offset));
                bool idle=!Local.Active("SporeApp");
                string result=idle?(before==original.Fingerprint()?"unchanged":"changed"):"unverified";
                string campaign=idle && run.Test?(previous==mod.Fingerprint()?"unchanged":"changed"):"unverified";
                if(run.Test)Journal.Record(run,key,final,code,result,campaign,clock.ElapsedMilliseconds,true);
                final.Record(result,code);
                if(result=="changed" || campaign=="changed"){
                    Local.Log("Protected save data changed.");
                    throw new Exception(Msg(english,"Защищённые файлы изменились. Проверь сохранения перед следующим запуском.","Protected saves changed. Inspect backups before continuing."));
                }
                if(!run.Test && idle && verified)Generations.Close(mod,previous,final,code);
                if(verified && final.Failure!=null)throw new Exception(final.Status(english));
                if(verified && final.ModulesSeen!=run.Mask)throw new Exception(Msg(english,"Состав модулей не подтверждён.","The requested module set was not confirmed."));
            }
        }
    }
    internal static void Settings(bool restore){
        if(Local.Admin)throw new Exception("Перезапусти Continuum обычным двойным щелчком.");
        Local.NoGame();
        var info=new ProcessStartInfo(Local.Exe,restore?"--restore-paths":"--setup"){
            UseShellExecute=true,Verb="runas",WorkingDirectory=Local.Project,WindowStyle=ProcessWindowStyle.Hidden
        };
        using(var helper=Process.Start(info)){
            helper.WaitForExit();
            if(helper.ExitCode!=0)throw new Exception("Windows не подтвердила изменение настроек.");
        }
        if(!restore && GamePaths.Pending()!=0)throw new Exception("Проверка путей Spore не пройдена.");
        Local.Log(restore?"Restored game paths.":"Verified game paths.");
    }
    internal static int Protect(){
        Local.CheckInstall();Local.CheckIdle();
        using(Lock()){
            var old=Snapshots.Original();
            var before=old.Fingerprint();
            var dir=old.Backup();
            Local.CheckIdle();
            if(before!=old.Fingerprint())throw new Exception("Сохранения изменились во время копирования.");
            string file=Local.LocalData+@"\protection.txt";Local.Make(Local.LocalData);Local.Safe(file);
            File.WriteAllLines(file,new[]{"Original data unchanged", "Original fingerprint = "+before,
                "Backup = "+(dir==null?"empty":Path.GetFileName(dir)),"No registry change or game launch."});
        }
        return 0;
    }
    internal static int Check(bool full){
        Local.ConfirmLocation();Local.Make(Local.LocalData);
        var report=new List<string>();
        int result=0;
        Action<string,Action> check=(name,action)=>{
            try {action();report.Add("OK  "+name);}
            catch(Exception e){report.Add("BLOCK  "+name+"  "+e.Message);result=2;}
        };
        check("Normal user",()=>{if(Local.Admin)throw new Exception("Administrator");});
        check("Game + "+Inventory.Items.Count+" fixed components",Local.CheckInstall);
        check("Profile and lock",()=>{
            using(Lock()){Local.PrepareProfile();Local.CheckIdle();Snapshots.ValidateProfile();}
        });
        check("Original profile paths",()=>{Snapshots.Original();});
        check("DLC",()=>report.Add(Installation.Summary(true)));
        check("Module set",()=>Modules.Validate(Options.Read().Mask));
        check("Steam GA 24720",Local.SteamCheck);
        check("Spore DataDir",()=>{
            foreach(var item in GamePaths.Inspect())report.Add(item.Key+" = "+(item.Matches?"ready":"setup needed"));
            if(GamePaths.Pending()!=0)throw new Exception("Requires Windows confirmation in launcher.");
        });
        if(full)check("Launcher tests",()=>Tests.All(report));
        report.Add("No game started. No registry changes.");
        string file=Local.LocalData+(full?@"\selftest.txt":@"\check.txt");Local.Safe(file);
        File.WriteAllLines(file,report,Encoding.UTF8);
        return result;
    }
}

internal static class Program {
    [STAThread]
    static int Main(string[] args){
        string mode=args.Length==0?"":args[0];
        bool inspect=mode=="--check" || mode=="--selftest" || mode=="--protect";
        try {
            Local.ConfirmLocation();
            if(args.Length>1)return 3;
            if(mode=="--setup" || mode=="--restore-paths"){
                GamePaths.Change(mode=="--restore-paths");return 0;
            }
            if(Local.Admin)throw new Exception("Запусти Spore Continuum без прав администратора. Windows попросит подтверждение отдельно при настройке.");
            if(mode=="--protect")return Run.Protect();
            Application.EnableVisualStyles();
            Application.SetCompatibleTextRenderingDefault(false);
            if(inspect)return Run.Check(mode=="--selftest");
            if(mode!="" && mode!="--play")return 3;
            Application.Run(new Dashboard(mode=="--play"));
            return 0;
        }catch(Exception e){
            if(!Local.Admin)Local.Log(e.ToString());
            bool en=false;
            if(!Local.Admin)try{en=Options.Read().En;}catch{}
            if(!inspect)MessageBox.Show(Messages.For(e,en),"Spore Continuum",MessageBoxButtons.OK,MessageBoxIcon.Error);
            return 1;
        }
    }
}
