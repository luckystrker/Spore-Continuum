using System;
using System.IO;
using System.Linq;
using System.Text;
using System.Collections.Generic;
using System.Security.Cryptography;

internal sealed class Fixture {
    internal readonly int Stage;
    internal readonly string World,Copy,Hash;
    internal string FilesRoot {get{return Fixtures.Store(Stage)+@"\"+Copy;}}
    internal Fixture(int stage,string world,string copy,string hash){
        if(!Fixtures.ValidWorld(world) || !Files.IsHash(hash) || stage<0 || stage>=5 ||
            !System.Text.RegularExpressions.Regex.IsMatch(copy,@"\Acopy-[0-9]{8}-[0-9]{6}-[0-9]{3}-[0-9a-f]{6}\z"))
            throw new InvalidDataException("Неверная стартовая точка / Invalid starting point");
        Stage=stage;World=world;Copy=copy;Hash=hash;
    }
    internal string[] Encode(){return new[]{"SC-point-1",Files.Number(Stage),World,Copy,Hash};}
    internal static Fixture Decode(string[] lines){
        if(lines.Length!=5 || lines[0]!="SC-point-1")throw new InvalidDataException("Формат точки / Point format");
        return new Fixture(Files.Parse(lines[1],0,4),lines[2],lines[3],lines[4]);
    }
    internal bool Same(Fixture other){
        return other!=null && Stage==other.Stage && Copy==other.Copy && Hash==other.Hash && World==other.World;
    }
}
internal static class Fixtures {
    internal const string Work=Local.Saves+@"\Practice";
    internal const string Library=Local.Saves+@"\StartingPoints";
    const string Previous=Local.Saves+@"\Practice.previous";
    const string Token=@"\practice.owner";
    const string Worlds=@"\AppData\Games\Game0";
    const string Last=Local.LocalData+@"\last-test.v1";
    internal static string Store(int stage){
        if(stage<0 || stage>=5)throw new ArgumentOutOfRangeException();
        return Library+@"\"+Modules.Id[stage];
    }
    internal static bool ValidWorld(string text){
        return !string.IsNullOrEmpty(text) && text.Length<96 && text.IndexOfAny(Path.GetInvalidFileNameChars())<0 &&
            !text.EndsWith(".") && !text.EndsWith(" ") && !text.Equals("snapshot",StringComparison.OrdinalIgnoreCase);
    }
    internal static string[] Names(bool practice){
        string path=(practice?Work:Local.Profile)+Worlds;
        Local.Safe(path);
        if(!Directory.Exists(path))return new string[0];
        var names=new List<string>();
        foreach(string file in Directory.GetFiles(path,"*.spo")){
            Local.Safe(file);
            string key=Path.GetFileNameWithoutExtension(file);
            if(string.Equals(Path.GetExtension(file),".spo",StringComparison.OrdinalIgnoreCase) && ValidWorld(key) && new FileInfo(file).Length>0)names.Add(key);
        }
        return names.OrderBy(s=>s,StringComparer.CurrentCultureIgnoreCase).ToArray();
    }
    internal static Fixture Selected(int stage){
        var info=Files.Lines(Store(stage)+@"\active.point");
        if(info.Length==0)return null;
        var pt=Fixture.Decode(info);
        if(pt.Stage!=stage)throw new InvalidDataException("Указан другой этап / Point belongs to another stage");
        return pt;
    }
    static string Digest(string dir,int stage,string world){
        Local.Safe(dir);var save=dir+Worlds+@"\"+world+".spo";Local.Safe(save);
        if(!File.Exists(save) || new FileInfo(save).Length==0)
            throw new InvalidDataException("Сохранение не найдено / Save missing");
        var description=Snapshots.Inspect(dir);
        var sizes=new StringBuilder();
        var files=Snapshots.ListFiles(dir+@"\AppData",dir+@"\Creations");
        foreach(var pair in files)sizes.Append(new FileInfo(pair.Value).Length.ToString(System.Globalization.CultureInfo.InvariantCulture)).Append("  ").AppendLine(pair.Key);
        var lengths=dir+@"\sizes.txt";Local.Safe(lengths);
        if(!File.Exists(lengths))Files.Put(lengths,sizes.ToString().TrimEnd('\r','\n'));
        if(File.ReadAllText(lengths,Encoding.UTF8)!=sizes.ToString())throw new InvalidDataException("Размеры не совпали / Size mismatch");
        using(var sha=SHA256.Create()){
            byte[] data=Encoding.UTF8.GetBytes(Modules.Id[stage]+"\n"+world+"\n"+description+sizes.ToString());
            return BitConverter.ToString(sha.ComputeHash(data)).Replace("-","");
        }
    }
    internal static Fixture Capture(int stage,bool practice,string name){
        using(Run.Lock()){
            Local.CheckIdle();
            if(practice)Owned(Work);
            if(!ValidWorld(name) || !Names(practice).Contains(name,StringComparer.Ordinal))
                throw new InvalidDataException("Сначала выбери сохранённый мир / Choose a saved world");
            string source=practice?Work:Local.Profile;
            var store=new Snapshots(source,Store(stage));
            string copy=store.Backup();
            if(copy==null)throw new InvalidDataException("Нет сохранения / Empty save");
            var point=new Fixture(stage,name,Path.GetFileName(copy),Digest(copy,stage,name));
            Local.CheckIdle();
            // The previous published point survives failed capture and interrupted writes.
            Files.Put(Store(stage)+@"\active.point",point.Encode());
            return point;
        }
    }
    internal static void Record(Launch run){
        if(!run.Test || run.Prepare)return;
        Files.Put(Last,new[]{run.Pref.Encode(),Files.Number(run.Mask),Inventory.Items[@"Kit\mLibs\Continuum.Tribe.dll"]}.Concat(run.Point.Encode()).ToArray());
    }
    internal static Launch Repeat(){
        var values=Files.Lines(Last);
        if(values.Length!=8)throw new InvalidOperationException("Пока нет запуска из точки / No previous point run");
        Options p=Options.Decode(values[0]);
        Fixture then=Fixture.Decode(values.Skip(3).ToArray());
        var here=Selected(p.Stage);
        if(!then.Same(here))throw new InvalidDataException(Run.Msg(p.En,"Точка изменилась. Выбери новый запуск.","Starting point changed. Start a new run."));
        var run=new Launch(p,true,false,here);
        if(Files.Number(run.Mask)!=values[1] || Inventory.Items[@"Kit\mLibs\Continuum.Tribe.dll"]!=values[2])
            throw new InvalidDataException(Run.Msg(p.En,"Изменилась сборка или набор модулей. Нужен новый запуск.","The build or modules changed. Start a new run."));
        return run;
    }
    static void Owned(string root){
        if(root!=Work && root!=Previous)throw new IOException();
        Local.Safe(root);
        var data=Files.Lines(root+Token);
        Guid token;
        if(data.Length!=2 || data[0]!="Continuum-Practice-1" || !Guid.TryParseExact(data[1],"N",out token))
            throw new IOException("Неизвестный владелец папки / Unrecognized test folder");
        var mutex=root+@"\session.lock";
        Local.Safe(mutex);
        if(File.Exists(mutex))using(File.Open(mutex,FileMode.Open,FileAccess.ReadWrite,FileShare.None)){}
        Snapshots.Scan(root,file=>{});
    }
    static void Retire(){
        Local.Safe(Previous);
        if(!Directory.Exists(Previous))return;
        Owned(Previous);
        // Only the managed, second-to-last scratch run can expire. Never remove a point,
        // a real campaign, or a directory containing a separately placed top-level item.
        string[] allowed={"AppData","Creations","Temp","session.lock",Token.Substring(1)};
        foreach(var path in Directory.GetFileSystemEntries(Previous))
            if(!allowed.Contains(Path.GetFileName(path),StringComparer.OrdinalIgnoreCase))
                throw new IOException("Посторонние файлы в предыдущей проверке / Unknown test files");
        Directory.Delete(Previous,true);
    }
    // Called with launcher.lock held. Create fresh working files every time.
    internal static void Reset(Launch run){
        if(!run.Test)throw new InvalidOperationException();
        Local.CheckIdle();Local.Make(Local.Saves);
        string pending=Local.Saves+@"\"+Snapshots.Unique("preparing-");
        Fixture pt=run.Point;
        if(!run.Prepare){
            if(pt==null || !pt.Same(Selected(run.Stage)) || pt.Hash!=Digest(pt.FilesRoot,run.Stage,pt.World))
                throw new InvalidDataException("Стартовая точка повреждена или изменена / Changed starting point");
            var input=Snapshots.ListFiles(pt.FilesRoot+@"\AppData",pt.FilesRoot+@"\Creations");
            string expected=Snapshots.Describe(input);
            Snapshots.CopyFiles(input,pending);
            if(Snapshots.Describe(Snapshots.ListFiles(pending+@"\AppData",pending+@"\Creations"))!=expected || pt.Hash!=Digest(pt.FilesRoot,pt.Stage,pt.World))
                throw new InvalidDataException("Исходные файлы изменились / Source changed during copy");
        }else{
            Local.Make(pending+Worlds);Local.Make(pending+@"\Creations");
        }
        Local.Make(pending+@"\Temp");Files.Put(pending+Token,"Continuum-Practice-1",Guid.NewGuid().ToString("N"));
        Local.CheckIdle();Local.Safe(Work);
        bool hasPrevious=Directory.Exists(Work);
        if(hasPrevious){
            Owned(Work);Retire();Directory.Move(Work,Previous);
        }
        try{Directory.Move(pending,Work);}
        catch{if(hasPrevious)Directory.Move(Previous,Work);throw;}
        if(hasPrevious && run.Pref.Skip){
            // Carry only the expensive GPU cache, never any gameplay or preferences.
            string a=Previous+@"\AppData\GraphicsCache.package",b=Work+@"\AppData\GraphicsCache.package";
            Local.Safe(a);Local.Safe(b);
            try{if(File.Exists(a) && !File.Exists(b))File.Move(a,b);}
            catch(IOException){Local.Log("Private graphics cache will be rebuilt.");}
        }
        Owned(Work);
    }
}
