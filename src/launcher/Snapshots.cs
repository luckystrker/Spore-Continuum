using System;
using System.IO;
using Microsoft.Win32;
using System.Linq;
using System.Collections.Generic;
using System.Text;
using System.Security.Cryptography;

internal sealed class Snapshots {
    internal const string Primary=Local.LocalData+@"\Original";
    internal const string Copies=Local.Saves+@"\Snapshots";
    const string Manifest="files.sha256";
    internal readonly string Source,Store;
    readonly string data,creations;
    internal Snapshots(string source,string store) {
        Source=source;Store=store;
        Local.Safe(source);Local.Safe(store);
        data=source+@"\AppData";creations=source+@"\Creations";
    }
    Snapshots(string app,string docs,string store){
        Local.Safe(app);Local.Safe(docs);
        Source=null;Store=store;data=app;creations=docs;
    }
    internal static Snapshots Original(){
        using(var user=Registry.CurrentUser.OpenSubKey(@"Software\Microsoft\Windows\CurrentVersion\Explorer\Shell Folders"))
        using(var game=Registry.LocalMachine.OpenSubKey(@"SOFTWARE\WOW6432Node\Electronic Arts\SPORE")) {
            if(user==null || game==null)throw new Exception("Папки обычной Spore недоступны.");
            string app=user.GetValue("AppData") as string;
            string doc=user.GetValue("Personal") as string;
            Local.Safe(app);Local.Safe(doc);
            string dir=game.GetValue("AppDir") as string;
            string art=game.GetValue("PlayerDir") as string;
            if(!string.Equals(dir,"Spore",StringComparison.OrdinalIgnoreCase) || string.IsNullOrEmpty(art) ||
                art.Length>90 || art.IndexOfAny(Path.GetInvalidFileNameChars())>=0 || art=="." || art=="..")
                throw new Exception("Неизвестный профиль Spore.");
            return new Snapshots(app+@"\"+dir,doc+@"\"+art,Primary);
        }
    }
    internal static Snapshots Continuum(){return new Snapshots(Local.Profile,Copies);}
    internal static void Scan(string dir,Action<string> visit,int depth=0){
        if(depth>32)throw new Exception("Слишком глубокая вложенность папок.");
        Local.Safe(dir);
        if(!Directory.Exists(dir))return;
        foreach(var file in Directory.EnumerateFiles(dir)){
            Local.Safe(file);
            visit(file);
        }
        foreach(var sub in Directory.EnumerateDirectories(dir))Scan(sub,visit,depth+1);
    }
    internal static void ValidateProfile(){
        Scan(Local.Profile,(file)=>{});
    }
    internal static SortedDictionary<string,string> ListFiles(string app,string docs){
        var result=new SortedDictionary<string,string>(StringComparer.OrdinalIgnoreCase);
        foreach(string root in new[]{app,docs}){
            Scan(root,(file)=>{
                string name=file.Substring(root.Length+1);
                // Reconstructed by the engine. A single graphics cache can be over a gigabyte.
                if(root==app && (name.StartsWith(@"Temp\",StringComparison.OrdinalIgnoreCase) ||
                   name.StartsWith(@"MVJCache\",StringComparison.OrdinalIgnoreCase) ||
                   name.Equals("GraphicsCache.package",StringComparison.OrdinalIgnoreCase)))return;
                result.Add((root==app?@"AppData\":@"Creations\")+name,file);
            });
        }
        return result;
    }
    internal static string Describe(SortedDictionary<string,string> files){
        var result=new StringBuilder();
        foreach(var item in files)result.Append(Local.Hash(item.Value)).Append("  ").AppendLine(item.Key);
        return result.ToString();
    }
    internal string Fingerprint(){
        string description=Describe(ListFiles(data,creations));
        using(var alg=SHA256.Create())return BitConverter.ToString(alg.ComputeHash(Encoding.UTF8.GetBytes(description))).Replace("-","");
    }
    internal static void CopyFiles(SortedDictionary<string,string> files,string dst) {
        long required=files.Values.Sum(p=>new FileInfo(p).Length);
        if(new DriveInfo("C").AvailableFreeSpace<required+268435456L)throw new Exception("Недостаточно места на C для резервной копии.");
        foreach(string folder in new[]{"AppData","Creations"})Local.Make(dst+@"\"+folder);
        foreach(var item in files){
            var path=dst+@"\"+item.Key;
            Local.Make(Path.GetDirectoryName(path));
            Local.Safe(path);
            File.Copy(item.Value,path,false);
        }
    }
    internal static string Unique(string prefix){
        return prefix+DateTime.UtcNow.ToString("yyyyMMdd-HHmmss-fff")+"-"+Guid.NewGuid().ToString("N").Substring(0,6);
    }
    internal string[] History(){
        Local.Safe(Store);
        if(!Directory.Exists(Store))return new string[0];
        var copies=Directory.GetDirectories(Store,"copy-*").OrderByDescending(x=>x,StringComparer.Ordinal).ToArray();
        foreach(var dir in copies)Local.Safe(dir);
        return copies;
    }
    internal string Latest(){return History().FirstOrDefault();}
    internal static DateTime Time(string dir){
        Local.Safe(dir);return Directory.GetLastWriteTime(dir);
    }
    internal static string Inspect(string path){
        Local.Safe(path);
        string file=path+@"\"+Manifest;
        Local.Safe(file);
        string text=File.ReadAllText(file,Encoding.UTF8);
        var files=ListFiles(path+@"\AppData",path+@"\Creations");
        if(text.Length==0 || text!=Describe(files))throw new Exception("Копия сохранения повреждена. Текущий профиль оставлен на месте.");
        return text;
    }
    internal string Backup(){
        Local.Make(Store);
        var files=ListFiles(data,creations);
        if(files.Count==0)return null;
        string meta=Describe(files);
        var latest=Latest();
        if(latest!=null){
            try {if(meta==Inspect(latest))return latest;}
            catch(IOException){Local.Log("A previous backup could not be read.");}
            catch(Exception){Local.Log("A previous backup failed validation.");}
        }
        string temp=Store+@"\"+Unique("writing-");
        Local.Make(temp);
        CopyFiles(files,temp);
        if(meta!=Describe(ListFiles(temp+@"\AppData",temp+@"\Creations")))
            throw new Exception("Файлы изменились во время копирования. Попробуй снова после закрытия игры.");
        string file=temp+@"\"+Manifest;
        using(var stream=new FileStream(file,FileMode.CreateNew,FileAccess.Write,FileShare.None)){
            var raw=Encoding.UTF8.GetBytes(meta);
            stream.Write(raw,0,raw.Length);stream.Flush(true);
        }
        string final=Store+@"\"+Unique("copy-");
        Local.Safe(final);
        Directory.Move(temp,final);
        Local.Log((Source==null?"Original":Source==Local.Profile?"Profile":"Test")+" backup: "+files.Count+" files, "+Path.GetFileName(final));
        return final;
    }
    internal string Restore(string copy){
        if(Source==null || !Source.StartsWith(Local.Project+@"\",StringComparison.OrdinalIgnoreCase) ||
           copy==null || !String.Equals(Path.GetDirectoryName(copy),Store,StringComparison.OrdinalIgnoreCase) ||
           !Path.GetFileName(copy).StartsWith("copy-",StringComparison.Ordinal))throw new Exception("Нельзя восстановить эту папку.");
        Local.Safe(Source);Local.Safe(copy);
        var expected=Inspect(copy);
        var files=ListFiles(copy+@"\AppData",copy+@"\Creations");
        var root=Path.GetDirectoryName(Source);
        string pending=root+@"\"+Unique("restoring-"),undo=root+@"\"+Unique("before-restore-");
        Local.Make(pending);
        CopyFiles(files,pending);Local.Make(pending+@"\Temp");
        if(expected!=Describe(ListFiles(pending+@"\AppData",pending+@"\Creations")))throw new Exception("Не удалось проверить сохранение.");
        Local.NoGame();
        Scan(Source,path=>{});
        Local.Safe(undo);
        if(Source==Local.Profile)Local.CheckIdle();
        Directory.Move(Source,undo);
        try{Directory.Move(pending,Source);}
        catch {Directory.Move(undo,Source);throw;}
        return undo;
    }
}
