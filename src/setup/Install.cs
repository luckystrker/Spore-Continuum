using System;
using System.IO;
using System.Text;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.Linq;
using System.Reflection;
using System.Security.Cryptography;
using System.Security.Principal;
using System.Windows.Forms;

// A package lists only private, replaceable program files. User data is never
// a legal installation target, even if a damaged transaction names it.
internal static class Install {
    internal const string Game=@"C:\SteamLibrary\steamapps\common\spore";
    internal const string Root=Game+@"\SporeContinuum";
    const string State=Root+@"\.local\install";
    const string Current=State+@"\current.list",Pending=State+@"\pending";
    static string Source {get{return Path.GetDirectoryName(Assembly.GetExecutingAssembly().Location);}}
    internal static bool English;
    internal static string T(string ru,string en){return English?en:ru;}
    internal static void Safe(string path){
        if(path==null || !path.StartsWith(@"C:\",StringComparison.OrdinalIgnoreCase) || path.IndexOf(':',2)!=-1 ||
           path!=Path.GetFullPath(path) || path.Contains("/"))throw new IOException(T("Нужен путь на C.","Use a path on C."));
        string at=@"C:\";
        foreach(string part in path.Substring(3).Split('\\')){
            if(part.Length==0 || part.EndsWith(" ") || part.EndsWith("."))throw new IOException("Path");
            at=Path.Combine(at,part);
            try{
                if((File.GetAttributes(at)&FileAttributes.ReparsePoint)!=0)throw new IOException(T("Обнаружена ссылка.","Redirected file or folder."));
            }catch(FileNotFoundException){break;}catch(DirectoryNotFoundException){break;}
        }
    }
    static string Dest(string key){
        if(!Catalog.Files.ContainsKey(key))throw new IOException("File list");
        string path=Root+@"\"+key;Safe(path);return path;
    }
    internal static string From(string key){
        if(!Catalog.Files.ContainsKey(key))throw new IOException();
        bool local=key.StartsWith(@"play\SporebinEP1\",StringComparison.Ordinal);
        string file=local?Game+@"\"+key.Substring(5):Source+@"\files\"+key;
        Safe(file);return file;
    }
    static string Hash(string file){
        Safe(file);
        using(var s=File.Open(file,FileMode.Open,FileAccess.Read,FileShare.Read))
        using(var alg=SHA256.Create())return BitConverter.ToString(alg.ComputeHash(s)).Replace("-","");
    }
    static string HashOrEmpty(string file){
        Safe(file);return File.Exists(file)?Hash(file):"-";
    }
    static void Mk(string path){
        Safe(path);
        if(!path.StartsWith(Root+@"\",StringComparison.Ordinal))throw new IOException();
        Directory.CreateDirectory(path);Safe(path);
    }
    static string[] Lines(string file){
        Safe(file);
        if(!File.Exists(file))return new string[0];
        if(new FileInfo(file).Length>262144)throw new IOException("List size");
        return File.ReadAllLines(file,Encoding.UTF8);
    }
    static void Replace(string temporary,string file){
        Safe(temporary);Safe(file);
        if(File.Exists(file))File.Replace(temporary,file,null);
        else File.Move(temporary,file);
    }
    static void Publish(string file,IEnumerable<string> lines){
        string temp=file+"-"+Guid.NewGuid().ToString("N");Safe(temp);Safe(file);
        using(var stream=new FileStream(temp,FileMode.CreateNew,FileAccess.Write,FileShare.None)){
            var raw=Encoding.UTF8.GetBytes(string.Join("\r\n",lines)+"\r\n");
            stream.Write(raw,0,raw.Length);stream.Flush(true);
        }
        Replace(temp,file);
    }
    static void Copy(string file,string target,string digest){
        Safe(file);Safe(target);
        Mk(Path.GetDirectoryName(target));
        string temp=target+".sc-"+Guid.NewGuid().ToString("N");
        Safe(temp);File.Copy(file,temp,false);
        if(Hash(temp)!=digest)throw new IOException(T("Копия изменилась. ","Copy changed. ")+Path.GetFileName(target));
        Replace(temp,target);
    }
    static void EnsureIdle(){
        foreach(var name in new[]{"SporeApp","Spore ModAPI Launcher","Spore-Continuum"}){
            var procs=Process.GetProcessesByName(name);
            foreach(var p in procs)p.Dispose();
            if(procs.Length!=0)throw new IOException(T("Сначала закрой игру и менеджер.","Close the game and manager first."));
        }
    }
    static string Tx(string name){
        Guid id;
        if(!Guid.TryParseExact(name,"N",out id))throw new IOException("Transaction");
        string path=State+@"\"+name;Safe(path);return path;
    }
    static bool Digest(string s){return s=="-" || (s.Length==64 && s.All(c=>Uri.IsHexDigit(c)));}
    static Dictionary<string,string> Read(string[] lines,out string revision){
        revision="-";
        var items=new Dictionary<string,string>();
        if(lines.Length==0)return items;
        if(lines.Length<2 || lines[0]!="SC-install-1")throw new IOException("List");
        revision=lines[1];if(revision!="-")Tx(revision);
        foreach(var line in lines.Skip(2)){
            var pair=line.Split('|');
            if(pair.Length!=2 || !Digest(pair[1]) || pair[1]=="-")throw new IOException("Hash");
            Dest(pair[0]);items.Add(pair[0],pair[1]);
        }
        return items;
    }
    static IEnumerable<string> List(string id,Dictionary<string,string> items){
        yield return "SC-install-1";yield return id;
        foreach(var row in items)yield return row.Key+"|"+row.Value;
    }
    static string[] ReadUndo(string dir){
        string prev;var lines=Lines(dir+@"\previous.list");Read(lines,out prev);
        if(lines.Length<2)throw new IOException("Rollback");
        return lines;
    }
    static string[][] Changes(string dir){
        var rows=Lines(dir+@"\change.list").Select(x=>x.Split('|')).ToArray();
        var seen=new HashSet<string>();
        foreach(var x in rows){
            if(x.Length!=3 || !seen.Add(x[0]) || !Digest(x[1]) || !Digest(x[2]))throw new IOException("Transaction");
            string now=HashOrEmpty(Dest(x[0]));
            if(now!=x[1] && now!=x[2])throw new IOException(T("Постороннее изменение. ","External change. ")+x[0]);
            if(x[1]!="-" && Hash(dir+@"\old\"+x[0])!=x[1])throw new IOException("Backup");
        }
        return rows;
    }
    static void Restore(string name){
        string dir=Tx(name);
        string[] old=ReadUndo(dir);
        var rows=Changes(dir);
        foreach(var x in rows.Reverse()){
            string file=Dest(x[0]),now=HashOrEmpty(file);
            if(now==x[1])continue;
            if(now!=x[2])throw new IOException("Modified during rollback");
            if(x[1]=="-")File.Delete(file);
            else Copy(dir+@"\old\"+x[0],file,x[1]);
        }
        Publish(Current,old);
        Publish(Pending,new[]{"-"});
    }
    internal enum Action {Install,Undo,Remove}
    internal static void Apply(Action op){
        Safe(Assembly.GetExecutingAssembly().Location);Safe(Root);
        using(var user=WindowsIdentity.GetCurrent())if(new WindowsPrincipal(user).IsInRole(WindowsBuiltInRole.Administrator))
            throw new IOException(T("Запусти без прав администратора.","Run as a standard user."));
        EnsureIdle();Mk(State);
        string guard=State+@"\installer.lock";Safe(guard);
        var managerLock=Root+@"\profiles\launcher.lock";
        Mk(Path.GetDirectoryName(managerLock));Safe(managerLock);
        using(var l=File.Open(guard,FileMode.OpenOrCreate,FileAccess.ReadWrite,FileShare.None))
        using(var m=File.Open(managerLock,FileMode.OpenOrCreate,FileAccess.ReadWrite,FileShare.None)){
            EnsureIdle();
            var pending=Lines(Pending);
            if(pending.Length!=0 && pending[0]!="-"){Restore(pending[0]);return;}
            string last;
            var old=Read(Lines(Current),out last);
            if(op==Action.Undo){
                if(last=="-")throw new IOException(T("Нет предыдущей операции.","No previous operation."));
                string dir=Tx(last);ReadUndo(dir);Changes(dir);
                Publish(Pending,new[]{last});Restore(last);return;
            }
            if(op==Action.Remove && old.Count==0)throw new IOException(T("Нет установленных компонентов.","No managed components."));
            string name=Guid.NewGuid().ToString("N");
            string folder=Tx(name);Mk(folder);
            var expected=new Dictionary<string,string>();
            var plan=new List<string>();
            foreach(var file in Catalog.Files){
                string key=file.Key,dest=Dest(key),next=op==Action.Remove?"-":file.Value;
                string current=HashOrEmpty(dest);
                if(!old.ContainsKey(key) && current!="-")throw new IOException(T("Файл не принадлежит установщику. ","Unmanaged file. ")+key);
                if(old.ContainsKey(key) && old[key]!=current)throw new IOException(T("Установленный файл изменён. ","Managed file changed. ")+key);
                if(next!="-")expected.Add(key,next);
                if(next==current)continue;
                if(current!="-")Copy(dest,folder+@"\old\"+key,current);
                if(next!="-")Copy(From(key),folder+@"\new\"+key,next);
                plan.Add(key+"|"+current+"|"+next);
            }
            if(plan.Count==0)return;
            Publish(folder+@"\previous.list",List(last,old));
            Publish(folder+@"\change.list",plan);
            EnsureIdle();Publish(Pending,new[]{name});
            try{
                foreach(var x in Changes(folder)){
                    string dest=Dest(x[0]);
                    if(HashOrEmpty(dest)!=x[1])throw new IOException("Modified during install");
                    if(x[2]=="-")File.Delete(dest);else Copy(folder+@"\new\"+x[0],dest,x[2]);
                    if(HashOrEmpty(dest)!=x[2])throw new IOException("Verification");
                }
                Publish(Current,List(name,expected));Publish(Pending,new[]{"-"});
            }catch{Restore(name);throw;}
        }
    }
    [STAThread] static int Main(){
        Application.EnableVisualStyles();
        Application.SetCompatibleTextRenderingDefault(false);
        English=System.Globalization.CultureInfo.CurrentUICulture.TwoLetterISOLanguageName!="ru";
        using(var form=new Form{Text="Spore Continuum  "+Catalog.Version,ClientSize=new Size(780,480),
            StartPosition=FormStartPosition.CenterScreen,Font=new Font("Segoe UI",10),MaximizeBox=false,FormBorderStyle=FormBorderStyle.FixedDialog}){
            var caption=new Label{Bounds=new Rectangle(16,12,641,58),Text=Root};
            var language=new Button{Bounds=new Rectangle(668,15,96,33)};
            var files=new ListView{View=View.Details,FullRowSelect=true,Bounds=new Rectangle(16,73,748,261)};
            files.Columns.Add("",477);files.Columns.Add("",235);
            var info=new Label{Bounds=new Rectangle(16,344,748,61)};
            var buttons=new[]{new Button(),new Button(),new Button()};
            bool running=false;
            form.Controls.AddRange(new Control[]{caption,language,files,info});
            void Localize(){
                language.Text=English?"Русский":"English";
                caption.Text=T("Состав и место установки","Files and installation folder")+Environment.NewLine+Root;
                files.Columns[0].Text=T("Файл","File");files.Columns[1].Text=T("Источник","Source");
                files.Items.Clear();
                foreach(var key in Catalog.Files.Keys)files.Items.Add(new ListViewItem(new[]{key,key.StartsWith(@"play\SporebinEP1\")?
                    T("Копия с этого ПК","Local game copy"):T("Из дистрибутива","From release")}));
                info.Text=T("Сохранения и творения сохраняются при удалении. Если предыдущая операция прервалась, первый щелчок завершит её откат.",
                    "Removal keeps your profile and creations. If an operation was interrupted, the first click will recover it.");
                buttons[0].Text=T("Установить или обновить","Install or update");
                buttons[1].Text=T("Отменить операцию","Undo last change");buttons[2].Text=T("Удалить мод…","Uninstall…");
            }
            language.Click+=(s,e)=>{English=!English;Localize();};
            form.FormClosing+=(s,e)=>{if(running)e.Cancel=true;};
            for(int i=0;i<3;i++){
                var op=(Action)i;
                var b=buttons[i];b.Bounds=new Rectangle(16+i*250,415,238,43);
                b.Click+=async(s,e)=>{
                    if(running)return;
                    if(op!=Action.Install && MessageBox.Show(form,T("Применить изменение? Профиль останется на месте.","Apply this change? The profile will be kept."),
                        form.Text,MessageBoxButtons.YesNo,MessageBoxIcon.Question,MessageBoxDefaultButton.Button2)!=DialogResult.Yes)return;
                    running=true;form.Enabled=false;info.Text=T("Проверяю файлы…","Checking files…");
                    try{
                        bool recover=Lines(Pending).FirstOrDefault() is string previous && previous!="-";
                        await System.Threading.Tasks.Task.Run(()=>Apply(op));
                        info.Text=recover?T("Прерванная операция отменена. Действие можно повторить.","Interrupted operation undone. Retry your action."):
                            T("Операция завершена. Профиль сохранён.","Operation complete. Profile retained.");
                    }catch(Exception ex){info.Text=ex.Message;}
                    finally{form.Enabled=true;running=false;}
                };
                form.Controls.Add(b);
            }
            form.AcceptButton=buttons[0];Localize();Application.Run(form);return 0;
        }
    }
}
