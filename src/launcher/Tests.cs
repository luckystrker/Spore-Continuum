using System;
using System.IO;
using System.Drawing;
using System.Diagnostics;
using System.Drawing.Imaging;
using System.Collections.Generic;
using System.Windows.Forms;

internal static class Tests {
    static int checks;
    static void Is(bool ok,string name){
        if(!ok)throw new Exception("Test failed "+name);
        ++checks;
    }
    static void Reject(Action action,string name){
        try{action();}catch{++checks;return;}
        throw new Exception("Did not reject "+name);
    }
    static void Render(bool en){
        string dir=Local.Project+@"\.lab\capture";Local.Make(dir);
        using(var form=new Dashboard(false,en,true))
        using(var pic=new Bitmap(form.ClientSize.Width,form.ClientSize.Height)){
            var handle=form.Handle;
            using(var g=Graphics.FromImage(pic))g.Clear(form.BackColor);
            foreach(Control c in form.Controls){
                if(c.Text!=""){
                    var size=TextRenderer.MeasureText(c.Text,c.Font,new Size(2000,2000),TextFormatFlags.NoPadding|TextFormatFlags.SingleLine);
                    Is(size.Width+4<=c.Width && size.Height<=c.Height,"UI "+c.Text+" "+size+" "+c.Size);
                }
                c.DrawToBitmap(pic,c.Bounds);
            }
            string file=dir+(en?@"\launcher-en.png":@"\launcher.png");Local.Safe(file);
            pic.Save(file,ImageFormat.Png);
        }
    }
    static int ProfileProbe(bool token){
        var info=Run.Game(false);
        info.FileName=Local.Project+@"\out\ProfileHost.exe";
        Local.Safe(info.FileName);
        if(!File.Exists(info.FileName))throw new Exception("Build the x86 test host first.");
        info.Arguments="check-private";info.CreateNoWindow=true;
        if(!token)info.EnvironmentVariables.Remove("CONTINUUM_SESSION");
        using(var host=Process.Start(info)){
            if(!host.WaitForExit(8000))throw new Exception("Profile test host did not finish.");
            return host.ExitCode;
        }
    }
    internal static int StageCases(){
        int before=checks;
        var choice=new Options{Mask=Modules.Recommended,En=true,Stage=1};
        var restored=Options.Decode(choice.Encode());
        Is(restored.En && restored.Mask==choice.Mask && restored.Stage==1,"preference round trip");
        Is(Modules.Change(0,8,true)==(Modules.Driving|8),"driving requires cities");
        Is(!Modules.Has(Modules.Change(Modules.All,4,false),6),"story follows space");
        Reject(()=>Modules.Validate(Modules.Legacy|1),"legacy without pair");
        Reject(()=>Modules.Validate(Modules.Story),"story without space");
        var now=new Fixture(1,"Северный берег","copy-20000101-000000-000-abcdef",new string('F',64));
        Is(now.Same(Fixture.Decode(now.Encode())),"point identity");
        Reject(()=>new Fixture(1,"snapshot",now.Copy,now.Hash),"snapshot is not a world");
        Reject(()=>new Fixture(1,@"..\A",now.Copy,now.Hash),"save path");
        Reject(()=>new Fixture(1,"A",@"..\copy",now.Hash),"point path");
        for(int i=0;i<5;i++){
            var p=choice.Copy();p.Stage=i;
            var point=new Fixture(i,now.World,now.Copy,now.Hash);
            var run=new Launch(p,true,false,point);
            Is(run.Mask==(1<<i),"minimum mask "+i);
            Is(run.Marker.StartsWith(Fixtures.Work+@"\"),"separate marker");
            Is(new Launch(p,true,true).Mask==((1<<i)|Modules.Unlock),"single setup");
            Is(new Launch(p).Root==Local.Profile && new Launch(p).Mask==p.Mask,"ordinary run");
        }
        string head="77 1 opening 0\n77 2 profile-ready 7\n77 3 practice-profile 7\n77 4 strategy-ready 7\n77 5 modules-2 7\n";
        Is(!Receipt.Parse(head+"77 6 test-queued 7\n77 7 test-loading 7\n").Entered,"request is not entry");
        var r=Receipt.Parse(head+"77 111 stage-creature 7\n77 112 test-stage-match 7\n");
        Is(r.Practice && r.Selected && r.Entered && r.EntryTick-r.StartTick==111 && r.Stage==1 && r.ModulesSeen==2,"measured quick entry");
        Is(!Receipt.Parse(head+"77 6 test-wrong-stage 7\n77 7 test-stage-match 7\n").Entered,"first failure wins");
        return checks-before;
    }
    internal static void All(List<string> report){
        checks=0;
        Reject(()=>Local.Safe(@"C:\a\..\b"),"traversal");
        Reject(()=>Local.Safe(@"\unc"),"relative");
        Reject(()=>Local.Safe(Local.Data+":alternate"),"stream");
        Reject(()=>Local.Make(Local.Game),"retail write");
        using(Run.Lock())Reject(()=>{using(Run.Lock()){}}, "second launcher");
        Local.NoGame();
        using(Run.Lock()){
            Is(ProfileProbe(false)==9,"x86 rejects missing session token");
            Is(ProfileProbe(true)==0,"x64 launcher to x86 profile");
            using(File.Open(Local.Profile+@"\session.lock",FileMode.Open,FileAccess.ReadWrite,FileShare.None))
                Is(ProfileProbe(true)==3,"live profile is mutually exclusive");
            Is(ProfileProbe(true)==0,"fresh process can reuse closed profile");
        }
        var expected=Local.Game+@"\Data\";
        var old=@"C:\old\Data\";
        var item=new GamePaths.Item("SPORE",expected,old);
        Is(GamePaths.Destination(item,null,false)==expected,"setup");
        Is(GamePaths.Destination(item,old,true)==old,"idempotence");
        var changed=new GamePaths.Item("SPORE",expected,expected);
        Is(GamePaths.Destination(changed,old,true)==old,"restore");
        Reject(()=>GamePaths.Destination(item,@"C:\different\",true),"stale backup");
        var run=Run.Game(false);
        var id=run.EnvironmentVariables["CONTINUUM_SESSION"];
        Guid token;
        Is(Guid.TryParseExact(id,"N",out token) && id==token.ToString("N"),"session");
        Is(run.WorkingDirectory==Local.Kit && run.FileName==Local.Launcher && !run.UseShellExecute,"kit");
        Is(run.EnvironmentVariables["TEMP"]==Local.Temp && run.EnvironmentVariables["TMP"]==Local.Temp,"private temp");
        Is(run.Arguments.Contains("ru-ru") && Run.Game(true).Arguments.Contains("en-us"),"language");
        StageCases();
        int pid;
        const string ready="137 4 opening 0\r\n137 26 data 1\r\n137 50 creations 3\r\n137 80 profile-ready 7\r\n137 92 strategy-ready 7\r\n";
        Is(Run.MarkerOK(ready,out pid) && pid==137,"ready");
        Is(!Receipt.Parse(ready).Tribe && !Receipt.Parse(ready).Panel,"boot not gameplay");
        var village=Receipt.Parse(ready+"137 93 tribe-start 7\n137 95 panel-drawn 7\n137 115 saved 7\n137 117 wood-at-home 7\n138 119 loaded 7\n");
        Is(village.Tribe && village.Panel && village.Wood && village.Saved && !village.Loaded,"stage and actual reload separated");
        Is(!Receipt.Parse(ready+"135 14 opening 0\n").Ready,"previous session");
        Is(Receipt.Parse(ready+"137 155 load-error 7\n").Failure=="load-error","save error");
        Is(!Run.MarkerOK(ready.Replace("137 92","138 92"),out pid),"wrong process");
        Is(!Run.MarkerOK(ready.Replace("ready 7","ready 1"),out pid),"incomplete");
        Reject(()=>Run.MarkerOK(ready.Replace("profile-ready","profile-error"),out pid),"profile error");
        string scratch=Local.Project+@"\.lab\launcher-tests\"+Snapshots.Unique("run-");
        Local.Make(scratch);
        string log=scratch+@"\test.log";
        File.WriteAllText(log,ready);
        long end=new FileInfo(log).Length;
        Is(!Run.MarkerOK(Run.Added(log,end),out pid),"stale report");
        File.AppendAllText(log,ready);Is(Run.MarkerOK(Run.Added(log,end),out pid),"new report");
        string dir=scratch+@"\Continuum",saves=dir+@"\AppData\Games\Game0",art=dir+@"\Creations\Существа";
        var store=new Snapshots(dir,scratch+@"\Snapshots");
        Local.Make(saves);Local.Make(art);
        string file=saves+@"\planet.dat",picture=art+@"\имя.txt";
        Is(store.Backup()==null,"empty profile");
        File.WriteAllText(file,"one");
        File.WriteAllText(picture,"first creation");
        File.WriteAllText(dir+@"\AppData\GraphicsCache.package","ignored");
        var stamp=store.Fingerprint();
        var copy=store.Backup();
        Is(copy==store.Latest() && store.Backup()==copy,"duplicate");
        Is(!File.Exists(copy+@"\AppData\GraphicsCache.package"),"skip cache");
        File.WriteAllText(file,"two");
        File.WriteAllText(picture,"second creation");
        Is(stamp!=store.Fingerprint(),"detect changes");
        string newer=store.Backup();
        Is(newer!=copy,"new generation");
        Is(store.History().Length==2 && store.Latest()==newer,"two dated backups");
        File.AppendAllText(newer+@"\AppData\Games\Game0\planet.dat","corrupt");
        Reject(()=>store.Restore(newer),"damaged backup");
        Reject(()=>store.Restore(scratch),"wrong restore root");
        Is(File.ReadAllText(file)=="two","current untouched");
        string undo=store.Restore(copy);
        Is(File.ReadAllText(file)=="one" && File.ReadAllText(picture)=="first creation" && store.Fingerprint()==stamp,"restored");
        Is(File.ReadAllText(undo+@"\AppData\Games\Game0\planet.dat")=="two","can undo");
        Render(false);Render(true);
        report.Add("Passed "+checks+" checks. No real save writes, setup or Steam launch.");
    }
}
