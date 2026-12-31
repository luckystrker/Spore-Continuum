using System;
using System.IO;
using Microsoft.Win32;
using System.Collections.Generic;

internal static class GamePaths {
    const string EA=@"SOFTWARE\WOW6432Node\Electronic Arts\";
    const string Backup=@"SOFTWARE\SporeContinuum\Steam24720\DataDir-v1";
    internal sealed class Item {
        internal readonly string Key, Goal, Current;
        internal string Baseline;
        internal Item(string key,string target,string now){
            Key=key;Goal=target;Current=now;Baseline=now;
        }
        internal bool Matches {get{return Same(Current,Goal);}}
    }
    static bool Same(string a,string b){return string.Equals(a,b,StringComparison.OrdinalIgnoreCase);}
    static string Read(RegistryKey key,string name) {
        object item=key.GetValue(name,null,RegistryValueOptions.DoNotExpandEnvironmentNames);
        if(item==null)return null;
        if(key.GetValueKind(name)!=RegistryValueKind.String || !(item is string))
            throw new Exception("Параметр Spore имеет неизвестный формат.");
        return (string)item;
    }
    static void Add(List<Item> items,string name,string path,bool optional) {
        using(var key=Registry.LocalMachine.OpenSubKey(EA+name)){
            string current=key==null?null:Read(key,"DataDir");
            if(current==null && optional)return;
            if(string.IsNullOrEmpty(current))throw new Exception("Не найден параметр Spore в Windows. "+name);
            // Old paths remain strings. Never stat or enumerate them.
            items.Add(new Item(name,Local.Game+@"\"+path+@"\",current));
        }
    }
    internal static List<Item> Inspect(){
        var items=new List<Item>();
        Add(items,"SPORE","Data",false);
        Add(items,"SPORE_EP1","DataEP1",false);
        Add(items,"SPORE Creepy and Cute Parts Pack","bp1content",true);
        Add(items,"SPORE(TM) Creepy & Cute Parts Pack","bp1content",true);
        return items;
    }
    internal static int Pending(){
        int count=0;
        foreach(var i in Inspect())if(!i.Matches)++count;
        return count;
    }
    internal static bool CanRestore(){
        using(var backup=Registry.LocalMachine.OpenSubKey(Backup)){
            if(backup==null)return false;
            foreach(var i in Inspect()){
                var prev=Read(backup,i.Key);
                if(prev!=null && i.Matches && !Same(prev,i.Current))return true;
            }
        }
        return false;
    }
    internal static string Destination(Item i,string before,bool restore){
        if(before!=null){
            if(!Same(before,i.Current) && !i.Matches)
                throw new Exception("После настройки путь снова изменился. Он останется без изменений.");
            i.Baseline=before;
        }
        if(restore && before==null)return i.Current;
        return restore?i.Baseline:i.Goal;
    }
    // Called only by the explicit UAC action. Operations and destinations are fixed.
    internal static void Change(bool restore){
        Local.ConfirmLocation();
        Local.NoGame();
        if(!Local.Admin)throw new Exception("Для изменения путей требуется подтверждение Windows.");
        if(!restore)Local.CheckInstall();
        List<Item> items=Inspect();
        var opened=new Dictionary<Item,RegistryKey>();
        var replaced=new List<Item>();
        var target=new Dictionary<Item,string>();
        try {
            using(var backup=restore?Registry.LocalMachine.OpenSubKey(Backup):Registry.LocalMachine.CreateSubKey(Backup)){
                if(backup==null)throw new Exception("Нет исходных значений для возврата.");
                foreach(var i in items){
                    string previous=Read(backup,i.Key);
                    target[i]=Destination(i,previous,restore);
                    if(Same(target[i],i.Current))continue;
                    var key=Registry.LocalMachine.OpenSubKey(EA+i.Key,true);
                    if(key==null)throw new Exception("Не удалось открыть настройки Spore.");
                    opened.Add(i,key);
                    if(Read(key,"DataDir")!=i.Current)throw new Exception("Настройки изменились.");
                    if(previous==null && !restore){
                        backup.SetValue(i.Key,i.Current,RegistryValueKind.String);
                        if(Read(backup,i.Key)!=i.Current)throw new Exception("Не удалось сохранить прежние настройки.");
                    }
                }
                if(!restore)backup.Flush();
            }
            Local.NoGame();
            foreach(var pair in opened){
                var i=pair.Key;
                if(Read(pair.Value,"DataDir")!=i.Current)throw new Exception("Настройки изменились.");
                pair.Value.SetValue("DataDir",target[i],RegistryValueKind.String);
                replaced.Add(i);
                if(Read(pair.Value,"DataDir")!=target[i])throw new Exception("Не удалось проверить результат.");
            }
        } catch {
            foreach(var i in replaced){
                try {if(Read(opened[i],"DataDir")==target[i])opened[i].SetValue("DataDir",i.Current,RegistryValueKind.String);}
                catch { /* Leave the original HKLM snapshot available for recovery. */ }
            }
            throw;
        } finally {foreach(var key in opened.Values)key.Dispose();}
    }
}
