using System;
using System.IO;
using System.Text;
using System.Linq;
using System.Diagnostics;
using System.Collections.Generic;
using System.Globalization;

internal static class Files {
    // All manager metadata is private and replaced as a complete record.
    internal static void Put(string file,params string[] lines){
        if(!file.StartsWith(Local.Project+@"\",StringComparison.OrdinalIgnoreCase))throw new IOException();
        Local.Make(Path.GetDirectoryName(file));Local.Safe(file);
        string temporary=file+"."+Guid.NewGuid().ToString("N").Substring(0,8);
        Local.Safe(temporary);
        using(var s=new FileStream(temporary,FileMode.CreateNew,FileAccess.Write,FileShare.None)){
            byte[] data=Encoding.UTF8.GetBytes(string.Join("\r\n",lines)+"\r\n");
            s.Write(data,0,data.Length);s.Flush(true);
        }
        Local.Safe(file);
        if(File.Exists(file))File.Replace(temporary,file,null);
        else File.Move(temporary,file);
    }
    internal static string[] Lines(string file,int limit=32768){
        Local.Safe(file);
        if(!File.Exists(file))return new string[0];
        if(new FileInfo(file).Length>limit)throw new IOException("Size limit · "+Path.GetFileName(file));
        return File.ReadAllLines(file,new UTF8Encoding(false,true));
    }
    internal static bool IsHash(string s){
        return s!=null && s.Length==64 && s.All(c=>Uri.IsHexDigit(c));
    }
    internal static string Number(int n){return n.ToString(CultureInfo.InvariantCulture);}
    internal static int Parse(string s,int min,int max){
        int n;
        if(!int.TryParse(s,NumberStyles.None,CultureInfo.InvariantCulture,out n) || n<min || n>max)
            throw new InvalidDataException("Параметр вне диапазона / Invalid selection");
        return n;
    }
}

internal static class Modules {
    // Index is the wire bit in profile/Practice.h. Core + save readers are always resident.
    internal const int Stages=31,Legacy=32,Story=64,Unlock=128,Driving=256,All=511,Recommended=Stages|Legacy|Story;
    internal static readonly string[] Id={"cell","creature","tribe","civ","space","legacy","story","unlock","pilot"};
    static readonly string[] Ru={"Клетка","Существо","Племя","Цивилизация","Космос","Наследие","Сюжет","Все этапы сразу","Пилотирование"};
    static readonly string[] En={"Cell","Creature","Tribe","Civilization","Space","Legacy","Story","Early access to stages","Vehicle control"};
    static readonly string[] HintRu={
        "Организм, питание, изменение среды и выход на мелководье.",
        "Стая, гнездо, соседние виды и исследование берега. Море входит в этап Существа.",
        "Одна деревня, запасы, охота, ремёсла и управление отдельным жителем.",
        "Города и отношения держав. Торговые, военные и культурные решения можно сочетать.",
        "Капитан, флот, империи, экспедиции, колонии и создание жизни.",
        "Сохраняет последствия решений на переходе между двумя соседними этапами.",
        "На ранних этапах можно найти следы древних. Продолжение истории доступно в Космосе.",
        "Открывает выбор этапа в галактике через команду GA. Разблокировка может сохраниться в этом профиле.",
        "Позволяет взять машину под прямое управление и вернуть в распоряжение отряда."
    };
    static readonly string[] HintEn={
        "Adapt your body and diet, respond to changes in the water and reach the shallows.",
        "Manage a pack, meet other species and explore the coast. The ocean is part of Creature.",
        "Manage food and materials, organize hunts and take control of one villager.",
        "Shape a country through trade, military action and culture, in any combination.",
        "Run an empire, lead expeditions, manage fleets, settle planets and create new life.",
        "Carry decisions across the transition between two consecutive stages.",
        "Collect traces of the ancients in earlier stages and follow their story in Space.",
        "Unlock stage selection with the GA command. Unlocks may persist in this profile.",
        "Take over a vehicle and return it to its squad."
    };
    internal static string Title(int i,bool en){return (en?En:Ru)[i];}
    internal static string Tip(int i,bool en){return (en?HintEn:HintRu)[i];}
    internal static bool Has(int mask,int i){return (mask&(1<<i))!=0;}
    internal static bool Adjacent(int mask){return (mask&(mask>>1)&15)!=0;}
    internal static int Needs(int i){return i==6?16:i==8?8:0;}
    internal static string Dependency(int i,bool en){
        if(i==5)return Run.Msg(en,"Два соседних этапа","Two consecutive stages");
        if(i==6)return Title(4,en);
        if(i==8)return Title(3,en);
        return Run.Msg(en,"Основной модуль","Core");
    }
    internal static int Change(int mask,int i,bool on){
        if(i<0 || i>=Id.Length)throw new ArgumentOutOfRangeException();
        int bit=1<<i;
        if(on){
            mask|=bit|Needs(i);
            if(i==5 && !Adjacent(mask)){
                int k=Enumerable.Range(0,5).FirstOrDefault(j=>Has(mask,j));
                mask|=3<<Math.Min(k,3);
            }
        }else{
            mask&=~bit;
            for(int j=0;j<Id.Length;j++)if((Needs(j)&mask)!=Needs(j))mask&=~(1<<j);
            if(!Adjacent(mask))mask&=~Legacy;
        }
        Validate(mask);
        return mask;
    }
    internal static void Validate(int mask){
        if((mask&~All)!=0 || ((mask&Legacy)!=0 && !Adjacent(mask)))throw new InvalidDataException("Неверный набор модулей / Incompatible modules");
        for(int i=0;i<Id.Length;i++)if(Has(mask,i) && (mask&Needs(i))!=Needs(i))throw new InvalidDataException(Id[i]+" · "+Dependency(i,true));
    }
    internal static int Minimal(int stage,bool prepare){
        if(stage<0 || stage>=5)throw new ArgumentOutOfRangeException();
        return Change(prepare?Unlock:0,stage,true);
    }
    internal static string Summary(int mask,bool en){
        var items=Enumerable.Range(0,Id.Length).Where(i=>Has(mask,i)).Select(i=>Title(i,en)).ToList();
        items.Insert(0,Run.Msg(en,"Основа","Core"));return string.Join(" · ",items);
    }
    internal static void Apply(ProcessStartInfo start,int mask){
        Validate(mask);
        for(int i=0;i<Id.Length;i++)start.EnvironmentVariables["CONTINUUM_"+Id[i].ToUpperInvariant()]=Has(mask,i)?"1":"0";
    }
}
internal sealed class Options {
    internal const string FileName=Local.LocalData+@"\preferences.v2";
    internal static readonly string[] Sizes={"1280x720","1366x768","1600x900","1920x1080","2560x1440"};
    internal bool En,Windowed=true,Skip=true,Minimal=true,Compare;
    internal int Size,Mask=Modules.Recommended,Stage=1;
    internal Options Copy(){return (Options)MemberwiseClone();}
    internal string Encode(){return string.Join(" ",new[]{"2",En?"1":"0",Windowed?"1":"0",Skip?"1":"0",Minimal?"1":"0",Files.Number(Size),Files.Number(Mask),Files.Number(Stage),Compare?"1":"0"});}
    internal static Options Decode(string text){
        var v=text.Split(' ');
        if(v.Length!=9 || v[0]!="2")throw new InvalidDataException("Настройки / Preferences");
        var p=new Options{En=Files.Parse(v[1],0,1)==1,Windowed=Files.Parse(v[2],0,1)==1,
            Skip=Files.Parse(v[3],0,1)==1,Minimal=Files.Parse(v[4],0,1)==1,
            Size=Files.Parse(v[5],0,Sizes.Length-1),Mask=Files.Parse(v[6],0,Modules.All),Stage=Files.Parse(v[7],0,4),Compare=Files.Parse(v[8],0,1)==1};
        Modules.Validate(p.Mask);return p;
    }
    internal static Options Read(){
        var v=Files.Lines(FileName);
        if(v.Length==0)return new Options();
        return Decode(v[0]);
    }
    internal void Write(){Modules.Validate(Mask);Files.Put(FileName,Encode());}
}
internal sealed class Launch {
    internal readonly Options Pref;
    internal readonly bool Test,Prepare;
    internal readonly int Mask;
    internal readonly Fixture Point;
    internal int Stage { get{return Pref.Stage;} }
    internal string Root {get{return Test?Fixtures.Work:Local.Profile;}}
    internal string Marker {get{return Root+@"\Temp\start.log";}}
    internal Launch(Options p,bool test=false,bool prepare=false,Fixture point=null){
        Pref=p.Copy();Test=test;Prepare=prepare;Point=point;
        if(test && !prepare && (point==null || point.Stage!=Stage))throw new InvalidDataException(Run.Msg(p.En,"Сначала сохрани стартовую точку для этого этапа.","Save a starting point for this stage first."));
        if(!test && (point!=null || prepare))throw new InvalidOperationException();
        Mask=!Test?p.Mask:p.Minimal?Modules.Minimal(Stage,Prepare):Modules.Change(p.Mask|(prepare?Modules.Unlock:0),Stage,true);
        Modules.Validate(Mask);
    }
    internal ProcessStartInfo Game(){
        var start=Run.Game(Pref.En);
        start.Arguments=(Pref.Windowed?"-w ":"-f ")+"-r:"+Options.Sizes[Pref.Size]+" -locale:"+(Pref.En?"en-us":"ru-ru");
        var env=start.EnvironmentVariables;
        env["CONTINUUM_LANGUAGE"]=Pref.En?"en":"ru";
        env["CONTINUUM_LAB"]=Test?"1":"0";
        env["CONTINUUM_SKIP"]=Test && Pref.Skip?"1":"0";
        env["CONTINUUM_STAGE"]=Test?Modules.Id[Stage]:"";
        env["CONTINUUM_SAVE"]=Point==null?"":Point.World;
        env["CONTINUUM_PREPARE"]=Prepare?"1":"0";
        env["CONTINUUM_PART"]=Installation.Parts()??"";
        env["CONTINUUM_COMPARE"]=Test && Pref.Compare?"1":"0";
        env["TEMP"]=env["TMP"]=Root+@"\Temp";
        Modules.Apply(start,Mask);
        return start;
    }
}
