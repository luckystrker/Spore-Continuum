using System;
using System.IO;
using System.Reflection;
using System.Text;
using System.Collections.Generic;
using System.Security.Cryptography;
using System.Security.Principal;
using System.Diagnostics;
using System.Drawing;
using System.Threading;
using System.Threading.Tasks;
using System.Windows.Forms;
using Microsoft.Win32;

[assembly: AssemblyTitle("Spore Continuum")]
[assembly: AssemblyVersion("0.2.0.0")]

internal static class Local {
#if CONTINUUM_PROFILE_SANDBOX
    internal const string Game=QualityPaths.Game;
#else
    internal const string Game=@"C:\SteamLibrary\steamapps\common\spore";
#endif
    internal const string Project=Game+@"\SporeContinuum";
    internal const string Play=Project+@"\play";
    internal const string Kit=Play+@"\Kit";
    internal const string Saves=Project+@"\profiles";
    internal const string Profile=Saves+@"\Continuum";
    internal const string Data=Profile+@"\AppData";
    internal const string Creations=Profile+@"\Creations";
    internal const string Temp=Profile+@"\Temp";
    internal const string Launcher=Kit+@"\Spore ModAPI Launcher.exe";
    internal const string Marker=Temp+@"\start.log";
    internal const string LocalData=Project+@"\.local";
    internal static readonly string Exe=Assembly.GetEntryAssembly().Location;
    internal static bool Admin {
        get {using(var id=WindowsIdentity.GetCurrent())return new WindowsPrincipal(id).IsInRole(WindowsBuiltInRole.Administrator);}
    }
    internal static bool Active(string name){
#if CONTINUUM_PROFILE_SANDBOX
        return QualityPaths.Busy;
#else
        var items=Process.GetProcessesByName(name);
        foreach(var p in items)p.Dispose();
        return items.Length>0;
#endif
    }
    internal static void NoGame(){
        if(Active("SporeApp") || Active("Spore ModAPI Launcher"))
            throw new Exception("Сначала выйди из Spore и закрой ModAPI Launcher.");
    }
    internal static void Safe(string path) {
        if(string.IsNullOrEmpty(path) || !path.StartsWith(@"C:\",StringComparison.OrdinalIgnoreCase) ||
           path.Substring(3).IndexOf(':')>=0 || path.IndexOf('/')>=0 || !String.Equals(path,Path.GetFullPath(path),StringComparison.OrdinalIgnoreCase))
            throw new Exception("Путь должен находиться на C.");
        string at=@"C:\";
        foreach(string part in path.Substring(3).Split('\\')) {
            if(part.Length==0 || part.EndsWith(".") || part.EndsWith(" "))throw new Exception("Неверное имя папки.");
            at=Path.Combine(at,part);
            try {
                if((File.GetAttributes(at)&FileAttributes.ReparsePoint)!=0)
                    throw new Exception("Перенаправленная папка или файл. Запуск остановлен.\n"+at);
            } catch(FileNotFoundException) {break;} catch(DirectoryNotFoundException) {break;}
        }
    }
    internal static void Make(string path){
        Safe(path);
        if(!path.StartsWith(Project+@"\",StringComparison.OrdinalIgnoreCase))throw new Exception("Запись вне Continuum.");
        Directory.CreateDirectory(path);Safe(path);
    }
    internal static void Log(string message){
        try {
            Make(LocalData);
            string file=LocalData+@"\launch.log"; Safe(file);
            File.AppendAllText(file,DateTime.Now.ToString("s")+"  "+message+Environment.NewLine,new UTF8Encoding(false));
        } catch { }
    }
    internal static string Hash(string path) {
        Safe(path);
        using(var s=File.Open(path,FileMode.Open,FileAccess.Read,FileShare.Read))
        using(var alg=SHA256.Create())return BitConverter.ToString(alg.ComputeHash(s)).Replace("-","");
    }
    internal static void ConfirmLocation(){
        Safe(Exe);
        if(!String.Equals(Exe,Project+@"\Spore-Continuum.exe",StringComparison.OrdinalIgnoreCase))
            throw new Exception("Этот экземпляр запускается из SporeContinuum в папке Steam на C.");
        if(!Environment.Is64BitProcess)throw new Exception("Нужна 64-разрядная Windows.");
    }
    internal static void CheckInstall(){
        ConfirmLocation();
        foreach(string part in new[]{@"Data\Spore_Game.package",@"Data\PatchData.package",@"DataEP1\Spore_EP1_Data.package"}) {
            string file=Game+@"\"+part;Safe(file);
            if(!File.Exists(file))throw new Exception("Не найден файл игры "+part);
        }
        if(Installation.Version!="3.1.0.29" || Hash(Game+@"\SporebinEP1\SporeApp.exe")!=Inventory.Items[@"SporebinEP1\SporeApp.exe"])
            throw new Exception("Steam обновил Galactic Adventures. Требуется проверка совместимости.");
        foreach(var file in Inventory.Items) {
            var path=Play+@"\"+file.Key;
            if(Hash(path)!=file.Value)throw new Exception("Изменился компонент "+file.Key);
        }
        foreach(string dir in new[]{Kit,Kit+@"\mLibs",Kit+@"\coreLibs",Play+@"\SporebinEP1"}){
            Safe(dir);
            foreach(string sub in Directory.GetDirectories(dir))Safe(sub);
            foreach(string path in Directory.GetFiles(dir)){
                Safe(path);
                string relative=path.Substring(Play.Length+1);
                string ext=Path.GetExtension(path).ToLowerInvariant();
                if(ext!=".dll" && ext!=".exe" && ext!=".asi" && ext!=".config")continue;
                if(String.Equals(relative,@"Kit\mLibs\SporeModAPI.dll",StringComparison.OrdinalIgnoreCase) &&
                   Hash(path)==Inventory.Items[@"Kit\coreLibs\SporeModAPI.march2017.dll"])continue;
                if(!Inventory.Items.ContainsKey(relative))throw new Exception("В папке запуска найден лишний компонент "+relative);
            }
        }
        Safe(@"C:\Windows\SysWOW64\d3dx9_27.dll");
        if(!File.Exists(@"C:\Windows\SysWOW64\d3dx9_27.dll"))throw new Exception("Отсутствует компонент DirectX 9 для Spore.");
        foreach(string part in new[]{@"C:\Windows\SysWOW64\vcruntime140.dll",@"C:\Windows\SysWOW64\msvcp140.dll"}) {
            Safe(part);
            if(!File.Exists(part))throw new Exception("Нужен Microsoft Visual C++ Redistributable x86.");
        }
    }
    internal static void PrepareProfile(){
        foreach(string dir in new[]{Data,Creations,Temp})Make(dir);
        foreach(string path in new[]{Marker,Profile+@"\session.lock",Saves+@"\launcher.lock"})Safe(path);
    }
    internal static void CheckIdle(){
        NoGame();
        string file=Profile+@"\session.lock";Safe(file);
        if(File.Exists(file))using(File.Open(file,FileMode.Open,FileAccess.ReadWrite,FileShare.None)){}
    }
    internal static void SteamCheck(){
        if(!Active("steam"))throw new Exception("Открой Steam и войди в аккаунт с Galactic Adventures. Затем нажми «Играть» ещё раз.");
        using(var key=Registry.CurrentUser.OpenSubKey(@"Software\Valve\Steam\Apps\24720")){
            if(key==null || Convert.ToInt32(key.GetValue("Installed",0))!=1)
                throw new Exception("Steam не подтвердил установку Galactic Adventures (24720). Проверь установку в библиотеке.");
        }
    }
}
