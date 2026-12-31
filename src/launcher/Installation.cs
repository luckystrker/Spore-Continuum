using System;
using System.IO;
using System.IO.Compression;
using System.Diagnostics;
using System.Linq;
using System.Text;
using System.Security.Cryptography;
using System.Globalization;
using System.Collections.Generic;

internal static class Installation {
    internal const string Executable=@"SporebinEP1\SporeApp.exe";
    internal static string Version {
        get{var file=Local.Game+@"\"+Executable;Local.Safe(file);return File.Exists(file)?FileVersionInfo.GetVersionInfo(file).FileVersion:"—";}
    }
    internal static void Language(bool en){
        string path=Local.Game+@"\Data\Locale\"+(en?"en-us":"ru-ru")+@"\Text.package";Local.Safe(path);
        if(!File.Exists(path))throw new IOException(Run.Msg(en,"Не найден русский пакет игры.","English locale data is missing."));
    }
    // A DBPF index is sufficient to find a sample part. No package is extracted.
    internal static string Sample(string file){
        Local.Safe(file);
        using(var input=new BinaryReader(File.Open(file,FileMode.Open,FileAccess.Read,FileShare.Read))){
            var s=input.BaseStream;
            if(s.Length<96 || input.ReadUInt32()!=0x46504244 || input.ReadUInt32()!=3)return null;
            s.Position=36;
            uint n=input.ReadUInt32(),old=input.ReadUInt32(),bytes=input.ReadUInt32();
            s.Position=64;
            uint pos=input.ReadUInt32();if(pos==0)pos=old;
            if(pos<96 || n==0 || n>1000000 || bytes<4 || (long)pos+bytes>s.Length)return null;
            s.Position=pos;uint mask=input.ReadUInt32();
            if(mask>7)return null;
            var fixedFields=new uint[3];
            int words=8;
            for(int bit=0;bit<3;++bit)if((mask&(1u<<bit))!=0){fixedFields[bit]=input.ReadUInt32();words--;}
            if((long)words*4*n+s.Position>(long)pos+bytes)return null;
            for(uint i=0;i<n;++i){
                uint type=(mask&1)!=0?fixedFields[0]:input.ReadUInt32();
                uint group=(mask&2)!=0?fixedFields[1]:input.ReadUInt32();
                uint high=(mask&4)!=0?fixedFields[2]:input.ReadUInt32();
                uint id=input.ReadUInt32(),off=input.ReadUInt32(),length=input.ReadUInt32()&0x7fffffffu;
                s.Position+=8;
                if(high==0 && id!=0 && (long)off+length<=s.Length && length>0 &&
                   group==0x40606000 && (type==0x00b1b104 || type==0x2f4e681b))
                    return id.ToString("X8")+type.ToString("X8")+group.ToString("X8");
            }
        }
        return null;
    }
    internal static string Parts(){
        string folder=Local.Game+@"\bp1content";Local.Safe(folder);
        if(!Directory.Exists(folder))return null;
        if(!GamePaths.Inspect().Any(item=>item.Key.IndexOf("Creepy",StringComparison.OrdinalIgnoreCase)>=0 && item.Matches))return null;
        foreach(var file in Directory.GetFiles(folder,"*.package")){
            if(!Path.GetFileName(file).StartsWith("bp1",StringComparison.OrdinalIgnoreCase) &&
               !Path.GetFileName(file).StartsWith("Spore_Pack_01",StringComparison.OrdinalIgnoreCase))continue;
            try{var key=Sample(file);if(key!=null)return key;}catch(IOException){continue;}
        }
        return null;
    }
    internal static string Summary(bool en){
        var packages=new List<string>();
        foreach(string area in new[]{"Data","DataEP1","bp1content"}){
            string dir=Local.Game+@"\"+area;Local.Safe(dir);
            int count=0;
            if(Directory.Exists(dir))foreach(string file in Directory.GetFiles(dir,"*.package")){Local.Safe(file);++count;}
            packages.Add(area+"  "+count);
        }
        var result="Steam GA  "+Version+"     "+string.Join("    ",packages);
        string key=Parts();
        return result+Environment.NewLine+"Creepy & Cute    "+(key==null?
            Run.Msg(en,"Детали не подтверждены. Игра доступна без них.","Parts unconfirmed. Optional."):
            Run.Msg(en,"В пакете найден образец. Загрузка проверяется в игре.","Sample found. In-game availability will be recorded."));
    }
}

internal static class Generations {
    // All strategies are stored inside the same .spo. The ledger publishes the whole
    // profile only after Spore exits and the verified backup directory has been renamed.
    const string Ledger=Local.Saves+@"\generation.v2";
    internal static void Check(string current){
        var lines=Files.Lines(Ledger);if(lines.Length==0)return;
        if(lines.Length!=5 || lines[0]!="SC2" || lines[1]!="committed" || lines[2]!=current)
            throw new InvalidDataException("Сеанс прерван или данные изменены. Восстанови проверенную копию в «Сохранениях». / Session interrupted or changed. Restore a verified copy in Saves.");
    }
    internal static void Pending(string previous){
        Files.Put(Ledger,"SC2","pending",previous,"-","-");
    }
    internal static void Publish(Snapshots store){
        string before=store.Fingerprint(),copy=store.Backup();
        if(copy!=null)Snapshots.Inspect(copy);
        if(before!=store.Fingerprint())throw new IOException("Сеанс изменён / Changed during backup");
        Files.Put(Ledger,"SC2","committed",before,copy==null?"-":Path.GetFileName(copy),Inventory.Items[@"Kit\mLibs\Continuum.Tribe.dll"]);
    }
    internal static void Close(Snapshots store,string previous,Receipt receipt,int? exitCode){
        bool failed=exitCode!=0 || receipt.Failure!=null;
        if(failed && store.Fingerprint()!=previous){Pending(previous);return;}
        Publish(store);
    }
    internal static string State(bool en){
        var lines=Files.Lines(Ledger);
        if(lines.Length==0)return Run.Msg(en,"Пока нет записей этой версии.","No session recorded yet.");
        if(lines.Length!=5 || lines[0]!="SC2" || lines[1]!="committed")
            return Run.Msg(en,"Предыдущий сеанс не подтверждён. Доступно восстановление.","Previous session unconfirmed. Recovery available.");
        return Run.Msg(en,"Последняя связанная копия    ","Latest linked backup    ")+lines[3];
    }
}

// Strictly local optional comparison in a disposable profile. Neither third-party
// releases nor executable code are fetched, modified or distributed.
internal sealed class Comparison:IDisposable {
    internal const string Archive=Local.Project+@"\optional\SporeCrashFix.sporemod";
    const string Expected="2ADAD294FE5A547C2D8A9390FA37EA0C1A9B4F6A0632C7B31004617908392A53";
    const string Target=Local.Kit+@"\mLibs\SporeCrashFix.dll";
    const string Control=Local.LocalData+@"\comparison.v1";
    internal static bool Available(){
        Local.Safe(Archive);return File.Exists(Archive) && Local.Hash(Archive)==Expected;
    }
    static byte[] Load(){
        Local.Safe(Archive);
        using(var f=File.Open(Archive,FileMode.Open,FileAccess.Read,FileShare.Read))
        using(var alg=SHA256.Create()){
            if(BitConverter.ToString(alg.ComputeHash(f)).Replace("-","")!=Expected)throw new IOException("SporeCrashFix v1.0.0 · SHA-256");
            f.Position=0;
            using(var zip=new ZipArchive(f,ZipArchiveMode.Read)){
                var entries=zip.Entries.Where(x=>string.Equals(x.Name,"SporeCrashFix.dll",StringComparison.OrdinalIgnoreCase)).ToArray();
                if(entries.Length!=1 || entries[0].Length<512 || entries[0].Length>8388608)
                    throw new InvalidDataException("SporeCrashFix · DLL");
                using(var data=new MemoryStream())using(var part=entries[0].Open()){
                    part.CopyTo(data);return data.ToArray();
                }
            }
        }
    }
    internal static void Recover(){
        Local.NoGame();
        var info=Files.Lines(Control);if(info.Length!=2 || info[0]!="active" || !Files.IsHash(info[1]))return;
        Local.Safe(Target);
        if(File.Exists(Target)){
            if(Local.Hash(Target)!=info[1])throw new IOException("SporeCrashFix · different DLL");
            File.Delete(Target);
        }
        Files.Put(Control,"inactive","-");
    }
    readonly bool active;
    internal Comparison(Launch run){
        if(!run.Test || !run.Pref.Compare)return;
        Local.NoGame();Local.Safe(Target);
        if(File.Exists(Target))throw new IOException("IsAllied · duplicate");
        var data=Load();string sha;
        using(var alg=SHA256.Create())sha=BitConverter.ToString(alg.ComputeHash(data)).Replace("-","");
        Files.Put(Control,"active",sha);
        using(var file=new FileStream(Target,FileMode.CreateNew,FileAccess.Write,FileShare.None)){
            file.Write(data,0,data.Length);file.Flush(true);
        }
        if(Local.Hash(Target)!=sha)throw new IOException("SporeCrashFix · copy");
        active=true;
    }
    public void Dispose(){
        if(active && !Local.Active("SporeApp") && !Local.Active("Spore ModAPI Launcher"))Recover();
    }
}
