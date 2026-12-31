#if !CONTINUUM_PROFILE_SANDBOX
#error Profile scenarios may run only with a generated isolated test root.
#endif
using System;
using System.IO;
using System.Diagnostics;
using System.Linq;
using System.Text;

internal static class OfflineProfiles {
    const string Worlds=@"\AppData\Games\Game0\";
    const string Title="Равнина Дождей";
    static int checks;
    static void Check(bool success,string item){
        if(!success)throw new Exception("Failed: "+item);
        ++checks;
    }
    static void Deny(Action op,string name){
        try{op();}catch(Exception){++checks;return;}
        throw new Exception("Unexpected success: "+name);
    }
    static void Write(string file,string contents){Files.Put(file,contents);}
    static string Read(string file){return File.ReadAllText(file,Encoding.UTF8).TrimEnd('\r','\n');}
    static void Reset(Launch run){using(Run.Lock()){Fixtures.Reset(run);}}
    static int Host(Launch plan,string mode="check-private",string fault=""){
        // There is no invocation of Run.Start. Build a fresh start declaration
        // for the x86 test program and transfer only the proposed environment.
        var launch=plan.Game();
        string dir=Path.GetDirectoryName(Local.Exe);
        string file=dir+@"\QualityHost.exe";Local.Safe(file);
        var probe=new ProcessStartInfo(file,mode){
            UseShellExecute=false,CreateNoWindow=true,WorkingDirectory=dir
        };
        foreach(string name in launch.EnvironmentVariables.Keys)
            if(name.StartsWith("CONTINUUM_",StringComparison.Ordinal) || name=="PATH" || name=="TEMP" || name=="TMP")
                probe.EnvironmentVariables[name]=launch.EnvironmentVariables[name];
        if(fault=="token")probe.EnvironmentVariables.Remove("CONTINUUM_SESSION");
        if(fault=="flag")probe.EnvironmentVariables["CONTINUUM_LAB"]="broken";
        if(fault=="temp")probe.EnvironmentVariables["TEMP"]=Local.Temp;
        using(var test=Process.Start(probe)){
            if(!test.WaitForExit(10000))throw new Exception("Profile test host did not finish");
            return test.ExitCode;
        }
    }
    static void Setup(){
        string owner=Path.GetDirectoryName(Local.Exe);
        Check(Path.GetDirectoryName(Local.Game)==owner && Path.GetFileName(owner)=="quality","quality folder");
        Check(!Directory.Exists(Local.Game),"scratch folder must be fresh");
        Local.Safe(Local.Game);Local.PrepareProfile();
        foreach(string folder in new[]{"control","continuum"})
            foreach(string part in new[]{"AppData","Creations","Temp"})
                Local.Make(Local.Project+@"\.lab\profiles\"+folder+@"\"+part);
        var normal=new Launch(new Options());
        foreach(string target in new[]{"control","continuum","continuum","control"})
            Check(Host(normal,target)==0,"test-only markers "+target);
        Check(Host(normal)==0,"main profile x86");
        Check(Host(normal,"check-private","token")==9,"no token");
        Check(Host(normal,"check-private","flag")==3,"invalid profile");
        Check(!File.Exists(Local.Data+@"\test-only.marker"),"profiles disjoint");
        using(Run.Lock())Deny(()=>{using(Run.Lock()){}}, "concurrent manager");
        using(File.Open(Local.Profile+@"\session.lock",FileMode.Open,FileAccess.ReadWrite,FileShare.None)){
            Check(Host(normal)==3,"profile already in use");
            Deny(Local.CheckIdle,"exclusive lock");
        }
        QualityPaths.Busy=true;
        Deny(Local.CheckIdle,"simulated active game");
        QualityPaths.Busy=false;
        Local.CheckIdle();
        Check(!Fixtures.ValidWorld(@"..\x") && !Fixtures.ValidWorld("snapshot") && !Fixtures.ValidWorld(" \t"),"invalid names");
        Check(!Fixtures.Names(false).Any(),"empty profile");
        Deny(()=>Fixtures.Repeat(),"repeat without a point");
        Deny(()=>Fixtures.Capture(2,false,Title),"missing point");
        Deny(()=>Reset(normal),"normal run may not be reset");
    }
    static void Profiles(){
        var source=Snapshots.Continuum();
        Check(source.Backup()==null,"empty profile backup");
        string world=Local.Profile+Worlds+Title+".spo";
        Write(world,"roots");Write(Local.Profile+Worlds+"snapshot.spo","meta");
        Write(Local.Data+@"\Preferences\language","ru");
        Write(Local.Creations+@"\Species\Reef.test","family");
        Write(Local.Data+@"\GraphicsCache.package","unrelated");
        Write(Local.Data+@"\MVJCache\ignored","ignored");
        Write(Local.Data+@"\Temp\ignored","ignored");
        Check(Fixtures.Names(false).SequenceEqual(new[]{Title}),"exclude snapshot");
        var snapshot=source.Backup();
        Check(snapshot==source.Backup(),"repeat backup");
        Check(!File.Exists(snapshot+@"\AppData\GraphicsCache.package") && !Directory.Exists(snapshot+@"\AppData\MVJCache"),"exclude caches");
        string before=source.Fingerprint();
        Generations.Publish(source);Generations.Check(before);
        Generations.Pending(before);Deny(()=>Generations.Check(before),"interrupted run");
        Write(world,"changed");Generations.Close(source,before,new Receipt(),1);
        Deny(()=>Generations.Check(source.Fingerprint()),"nonzero exit and changed save");
        var previous=source.Restore(snapshot);
        Check(source.Fingerprint()==before && Read(previous+Worlds+Title+".spo")=="changed","reversible restore");
        Generations.Publish(source);Generations.Check(source.Fingerprint());
        Deny(()=>source.Restore(previous),"restore outside snapshot store");
        Write(snapshot+Worlds+Title+".spo","tampered");
        Deny(()=>source.Restore(snapshot),"bad copy");
        Check(source.Fingerprint()==before,"unchanged after failed restore");
        Check(Snapshots.Inspect(source.Backup()).Length>0,"new good backup");
    }
    static void Stages(){
        string before=Snapshots.Continuum().Fingerprint();
        for(int i=0;i<5;i++){
            var choice=new Options{Stage=i,En=(i%2==1),Skip=true,Size=i};
            choice.Write();Check(Options.Read().Encode()==choice.Encode(),"preferences");
            var creation=new Launch(choice,true,true);
            Check(Fixtures.Selected(i)==null,"no default point");
            Reset(creation);Check(!Fixtures.Names(true).Any(),"empty practice copy");
            string trial=Fixtures.Work+Worlds+Title+".spo";
            string cache=Fixtures.Work+@"\AppData\GraphicsCache.package";
            string stageTitle=Modules.Id[i];
            Write(trial,stageTitle);Write(Fixtures.Work+Worlds+"snapshot.spo","meta");
            Write(Fixtures.Work+@"\Creations\Species\Reef.test","stage-"+i);
            Write(cache,"cache-"+i);
            var point=Fixtures.Capture(i,true,Title);
            Check(point.Same(Fixtures.Selected(i)) && point.Same(Fixtures.Capture(i,true,Title)),"immutable start");
            Write(trial,"mutated");
            var launch=new Launch(choice,true,false,point);
            Reset(launch);
            Check(Host(launch)==0 && Host(launch,"check-private","temp")==11,"separate practice routing "+i);
            Check(Read(trial)==stageTitle && Read(cache)=="cache-"+i,"fresh practice and preserved cache");
            Check(Read(Fixtures.Work+@"\Creations\Species\Reef.test")=="stage-"+i,"creations restored");
            var settings=launch.Game();var env=settings.EnvironmentVariables;
            Check(env["CONTINUUM_STAGE"]==stageTitle && env["CONTINUUM_SAVE"]==Title && env["CONTINUUM_LAB"]=="1","stage environment");
            Check(env["CONTINUUM_PREPARE"]=="0" && env["CONTINUUM_SKIP"]=="1","fast entry");
            Check(settings.Arguments.Contains(Options.Sizes[i]) && settings.Arguments.Contains(choice.En?"en-us":"ru-ru"),"resolution and language");
            for(int bit=0;bit<Modules.Id.Length;bit++)
                Check(env["CONTINUUM_"+Modules.Id[bit].ToUpperInvariant()]==(bit==i?"1":"0"),"minimal selection");
            Fixtures.Record(launch);
            var repeat=Fixtures.Repeat();Check(repeat.Mask==launch.Mask && point.Same(repeat.Point),"repeat");
            Write(trial,"more changes");
            Reset(repeat);Check(Read(trial)==stageTitle,"repeat starts clean");
            string head="77 1 opening 0\n77 2 profile-ready 7\n77 3 practice-profile 7\n77 4 strategy-ready 7\n77 5 modules-"+launch.Mask+" 7\n";
            var receipt=Receipt.Parse(head+"77 111 stage-"+stageTitle+" 7\n77 112 test-stage-match 7\n");
            Check(receipt.Entered && receipt.Stage==i && receipt.Practice,"entry receipt "+stageTitle);
            string key=Snapshots.Unique("run-");
            Journal.Record(launch,key,receipt,0,"unchanged","unchanged",525,true);
            var record=Files.Lines(Journal.Root+@"\"+key+".run");
            Check(record[10]=="test-stage-match" && record[12]=="111" && !record.Any(x=>x.Contains(Title) || x.Contains(Local.Game)),"test result");
            using(File.Open(Fixtures.Work+@"\session.lock",FileMode.OpenOrCreate,FileAccess.ReadWrite,FileShare.None))
                Deny(()=>Reset(launch),"running trial");
            Check(Read(trial)==stageTitle,"busy profile retained");
            string sourceFile=point.FilesRoot+Worlds+Title+".spo";
            Write(sourceFile,"broken");
            Deny(()=>Reset(launch),"corrupt point");
            Check(Read(trial)==stageTitle,"trial retained after bad point");
            Write(sourceFile,stageTitle);Write(trial,"replacement");
            var changed=Fixtures.Capture(i,true,Title);
            Check(!changed.Same(point),"new point");
            Deny(()=>Fixtures.Repeat(),"changed point cannot be repeated");
            Deny(()=>Reset(launch),"old point is stale");
            Check(Snapshots.Continuum().Fingerprint()==before,"main save disjoint "+stageTitle);
            choice.Minimal=false;choice.Skip=false;
            var full=new Launch(choice,true,false,changed);Reset(full);
            Check(Read(trial)=="replacement" && full.Mask==choice.Mask && !File.Exists(cache),"run with all configured modules");
            Check(new Launch(choice).Game().EnvironmentVariables["CONTINUUM_STAGE"]=="","ordinary game");
            Console.WriteLine("OK "+stageTitle+" profile, repeat, invalid input and main isolation");
        }
        Write(Fixtures.Work+@"\practice.owner","unrelated");
        Deny(()=>Reset(new Launch(new Options(),true,true)),"unrecognized owner");
        Check(Fixtures.Names(true).Single()==Title && Snapshots.Continuum().Fingerprint()==before,"refused replacement");
        Check(Journal.Recent().Count()==5,"journal count");
    }
    public static int Main(){
        try{
            checks=Tests.StageCases();
            Setup();Profiles();Stages();
            Console.WriteLine("PASS {0} checks, synthetic saves only, no game process",checks);
            return 0;
        }catch(Exception error){Console.Error.WriteLine(error);return 1;}
    }
}
