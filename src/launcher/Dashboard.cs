using System;
using System.IO;
using System.Linq;
using System.Drawing;
using System.Windows.Forms;
using System.Threading.Tasks;
using System.ComponentModel;
using System.Collections.Generic;

internal sealed partial class Dashboard:Form {
    Options pref;
    readonly bool preview;
    bool busy,initializing,inGame,pending,ready;
    TabControl pages;
    TabPage modules,test,saves,history,settings;
    ListView list,copies,eventsList;
    Label count,description,dependency,source,slotInfo,launchSet,status,profile,settingsStatus,displayName,experiment,backState,compatibility;
    TextBox details;
    Button lang,play,paths,switchModule,recommended,repeat,freeze,prepare,restore,backup,diagnose,refresh,backToGame;
    ComboBox stage,provider,saveName,resolution;
    CheckBox minimal,skip,windowed,compare;
    string T(string ru,string en){return Run.Msg(pref.En,ru,en);}
    bool Practice {get{return pages.SelectedTab==test;}}
    string[] copyPaths=new string[0];
    readonly ToolTip help=new ToolTip{AutoPopDelay=10000,InitialDelay=380,ReshowDelay=100};
    readonly Font heading,heavy;
    protected override void Dispose(bool disposing){
        base.Dispose(disposing);
        if(disposing){help.Dispose();if(heading!=null)heading.Dispose();if(heavy!=null)heavy.Dispose();}
    }
    static readonly AnchorStyles LeftRight=AnchorStyles.Left|AnchorStyles.Right|AnchorStyles.Top;
    TControl Add<TControl>(Control parent,TControl c,int x,int y,int w,int h,AnchorStyles anchor=AnchorStyles.Left|AnchorStyles.Top) where TControl:Control {
        c.SetBounds(x,y,w,h);parent.Controls.Add(c);c.Anchor=anchor;return c;
    }
    Label Note(Control parent,int x,int y,int w,int h,Font font=null,bool stretch=false){
        return Add(parent,new Label{AutoSize=false,UseMnemonic=false,Font=font??Font,
            AutoEllipsis=true,TextAlign=ContentAlignment.MiddleLeft},x,y,w,h,stretch?LeftRight:AnchorStyles.Left|AnchorStyles.Top);
    }
    Button Btn(Control parent,int x,int y,int w,int h,EventHandler action){
        var b=Add(parent,new Button{UseVisualStyleBackColor=true,FlatStyle=FlatStyle.System},x,y,w,h);
        b.Click+=action;return b;
    }
    ComboBox Pick(Control parent,int x,int y,int w){
        return Add(parent,new ComboBox{DropDownStyle=ComboBoxStyle.DropDownList,IntegralHeight=true},x,y,w,28);
    }
    CheckBox Box(Control parent,int x,int y,int width){
        return Add(parent,new CheckBox{UseVisualStyleBackColor=true,AutoEllipsis=true},x,y,width,28);
    }
    ListView Table(Control parent,int x,int y,int width,int h,params int[] sizes){
        var v=Add(parent,new ListView{View=View.Details,FullRowSelect=true,HideSelection=false,MultiSelect=false,
            HeaderStyle=ColumnHeaderStyle.Nonclickable,ShowItemToolTips=true,UseCompatibleStateImageBehavior=false,LabelWrap=false},
            x,y,width,h,LeftRight|AnchorStyles.Bottom);
        foreach(int w in sizes)v.Columns.Add("",w);
        v.Resize+=(s,e)=>FitColumns(v);
        return v;
    }
    static void FitColumns(ListView v){
        int available=v.ClientSize.Width-SystemInformation.VerticalScrollBarWidth-4;
        for(int i=1;i<v.Columns.Count;i++)available-=v.Columns[i].Width;
        if(v.Columns.Count!=0)v.Columns[0].Width=Math.Max(126,available);
    }
    TabPage Page(){
        var p=new TabPage{UseVisualStyleBackColor=true,AutoScroll=true};
        pages.TabPages.Add(p);p.CreateControl();p.Size=new Size(850,426);return p;
    }
    void Lower(params Control[] group){
        foreach(var c in group)c.Anchor=(c.Anchor&~AnchorStyles.Top)|AnchorStyles.Bottom;
    }
    void AnchorRight(params Control[] group){
        foreach(var c in group)c.Anchor=(c.Anchor&~AnchorStyles.Left)|AnchorStyles.Right;
    }
    internal Dashboard(bool autoplay=false,bool en=false,bool render=false){
        preview=render;initializing=true;
        try{pref=preview?new Options{En=en}:Options.Read();}
        catch(Exception ex){Local.Log(ex.Message);pref=new Options{En=en};}
        AutoScaleDimensions=new SizeF(96,96);AutoScaleMode=AutoScaleMode.Dpi;
        Font=new Font("Segoe UI",10f);heading=new Font(Font.FontFamily,15,FontStyle.Bold);heavy=new Font(Font,FontStyle.Bold);
        StartPosition=FormStartPosition.CenterScreen;
        Text="Spore Continuum";ShowIcon=false;
        ClientSize=new Size(900,620);MinimumSize=new Size(906,650);
        SuspendLayout();
        var title=Note(this,20,10,248,40,heading);title.Text="Spore Continuum";
        profile=Note(this,270,14,500,34,null,true);
        lang=Btn(this,798,14,82,32,(s,e)=>Language());AnchorRight(lang);
        pages=Add(this,new TabControl{Padding=new Point(16,6)},20,62,860,458,LeftRight|AnchorStyles.Bottom);
        modules=Page();test=Page();history=Page();saves=Page();settings=Page();
        list=Table(modules,14,14,822,269,210,120,204,190);
        list.SelectedIndexChanged+=(s,e)=>Selected();
        list.DoubleClick+=(s,e)=>Toggle();
        list.KeyDown+=(s,e)=>{if(e.KeyCode==Keys.Space){Toggle();e.SuppressKeyPress=true;}};
        count=Note(modules,14,290,450,28,heavy,true);
        switchModule=Btn(modules,650,293,186,34,(s,e)=>Toggle());
        recommended=Btn(modules,469,293,171,34,(s,e)=>{pref.Mask=Modules.Recommended;Change();});
        description=Note(modules,14,329,822,42,null,true);
        dependency=Note(modules,14,374,822,32,null,true);
        Lower(count,switchModule,recommended,description,dependency);
        AnchorRight(switchModule,recommended);
        var stageLabel=Note(test,18,14,210,24,heavy);
        stage=Pick(test,18,42,198);
        var sourceLabel=Note(test,236,14,217,24,heavy);
        provider=Pick(test,236,42,206);
        var worldLabel=Note(test,462,14,225,24,heavy);
        saveName=Pick(test,462,42,190);saveName.DropDownWidth=360;
        freeze=Btn(test,668,38,166,35,async(s,e)=>await SaveStartingPoint());
        slotInfo=Note(test,18,86,816,31,heavy,true);
        source=Note(test,18,117,816,47,null,true);
        minimal=Box(test,18,171,790);skip=Box(test,18,205,790);compare=Box(test,18,239,790);
        launchSet=Note(test,18,275,812,50,null,true);
        prepare=Btn(test,18,342,216,36,async(s,e)=>await BeginPlay(new Launch(pref,true,true)));
        repeat=Btn(test,245,342,183,36,(s,e)=>RunAgain());
        backToGame=Btn(test,439,342,172,36,(s,e)=>pages.SelectedTab=modules);
        experiment=Note(test,18,382,817,32,null,true);
        eventsList=Table(history,14,14,822,194,163,148,125,302);
        eventsList.SelectedIndexChanged+=(s,e)=>ShowRun();
        details=Add(history,new TextBox{ReadOnly=true,Multiline=true,WordWrap=false,ScrollBars=ScrollBars.Both,BackColor=SystemColors.Window},
            14,223,822,177,LeftRight);Lower(details);
        copies=Table(saves,14,14,822,245,278,145,320);
        copies.SelectedIndexChanged+=(s,e)=>restore.Enabled=!busy && copies.SelectedIndices.Count==1;
        backState=Note(saves,14,271,822,45,null,true);
        backup=Btn(saves,14,326,222,39,async(s,e)=>await SaveBackup());
        restore=Btn(saves,248,326,202,39,async(s,e)=>await Restore());
        var restoreHelp=Note(saves,14,374,822,37,null,true);Lower(backState,backup,restore,restoreHelp);
        displayName=Note(settings,18,17,370,26,heavy);
        resolution=Pick(settings,18,51,193);resolution.Items.AddRange(Options.Sizes);
        windowed=Box(settings,232,48,500);
        var gameLabel=Note(settings,18,105,780,27,heavy,true);
        settingsStatus=Note(settings,18,140,810,58,null,true);
        compatibility=Note(settings,18,205,812,60,null,true);
        paths=Btn(settings,18,279,210,37,async(s,e)=>await Settings());
        diagnose=Btn(settings,240,279,186,37,async(s,e)=>await Inspect());
        refresh=Btn(settings,438,279,172,37,(s,e)=>Reload());
        var settingsHelp=Note(settings,18,326,812,74,null,true);
        status=Note(this,20,526,626,77,null,true);
        play=Btn(this,656,541,224,51,async(s,e)=>await StartSelection());
        play.Font=heavy;Lower(status,play);AnchorRight(play);
        AcceptButton=play;
        void Localize(){
            stageLabel.Text=T("Этап","Stage");
            sourceLabel.Text=T("Откуда взять мир","Source profile");
            worldLabel.Text=T("Сохранение","Saved world");
            restoreHelp.Text=T("При восстановлении весь текущий профиль останется в отдельной папке.","Recovery keeps the current profile in a separate folder.");
            gameLabel.Text=T("Установка и совместимость","Game and compatibility");
            settingsHelp.Text=T("Играй через Steam для обычной галактики. Менеджер запускает отдельный профиль Continuum. В игре F5 открывает разделы, F6 сворачивает панель.",
                "Use Steam for the original galaxy. This manager uses a separate Continuum profile. In game, press F5 for sections and F6 to fold the panel.");
        }
        localize=Localize;
        pages.SelectedIndexChanged+=(s,e)=>{if(initializing)return;Reload();};
        stage.SelectedIndexChanged+=(s,e)=>{if(!initializing && stage.SelectedIndex>=0){pref.Stage=stage.SelectedIndex;Save();UpdatePoint();}};
        provider.SelectedIndexChanged+=(s,e)=>{if(!initializing)Sources();};
        saveName.SelectedIndexChanged+=(s,e)=>freeze.Enabled=!busy && saveName.SelectedIndex>=0;
        minimal.CheckedChanged+=(s,e)=>{if(initializing)return;pref.Minimal=minimal.Checked;Save();UpdatePoint();};
        skip.CheckedChanged+=(s,e)=>{if(initializing)return;pref.Skip=skip.Checked;Save();};
        compare.CheckedChanged+=(s,e)=>{if(initializing)return;pref.Compare=compare.Checked;UpdatePoint();};
        windowed.CheckedChanged+=(s,e)=>{if(initializing)return;pref.Windowed=windowed.Checked;Save();};
        resolution.SelectedIndexChanged+=(s,e)=>{if(initializing || resolution.SelectedIndex<0)return;pref.Size=resolution.SelectedIndex;Save();};
        FormClosing+=(s,e)=>{if(busy && e.CloseReason==CloseReason.UserClosing){e.Cancel=true;if(inGame)WindowState=FormWindowState.Minimized;}};
        Shown+=async(s,e)=>{Reload();if(autoplay && !preview)await StartSelection();};
        KeyPreview=true;
        KeyDown+=(s,e)=>{
            if(busy || preview)return;
            if(e.KeyCode==Keys.F5){Reload();e.SuppressKeyPress=true;}
            if(e.Control && e.KeyCode==Keys.R){RunAgain();e.SuppressKeyPress=true;}
        };
        pages.SelectedTab=modules;initializing=false;
        Language(false);ResumeLayout(true);
    }
    readonly Action localize;
    void Language(bool toggle=true){
        if(busy)return;
        if(toggle)pref.En=!pref.En;
        initializing=true;
        localize();
        modules.Text=T("Модули","Modules");saves.Text=T("Сохранения","Saves");
        settings.Text=T("Настройки","Settings");test.Text=T("Быстрый запуск","Quick start");history.Text=T("Журнал проверок","Test history");
        lang.Text=pref.En?"Русский":"English";help.SetToolTip(lang,T("Язык менеджера и игры","Manager and game language"));
        recommended.Text=T("Рекомендуемые","Recommended");
        help.SetToolTip(list,T("Двойной щелчок или пробел меняет состояние модуля.","Double-click or press Space to toggle a module."));
        list.Columns[0].Text=T("Модуль","Module");list.Columns[1].Text=T("Состояние","State");
        list.Columns[2].Text=T("Зависит от","Requires");list.Columns[3].Text=T("Совместимость","Compatibility");
        copies.Columns[0].Text=T("Дата копии","Backup date");copies.Columns[1].Text=T("Файлов","Files");copies.Columns[2].Text=T("Папка","Directory");
        eventsList.Columns[0].Text=T("Запуск","Started");eventsList.Columns[1].Text=T("Этап","Stage");
        eventsList.Columns[2].Text=T("Режим","Mode");eventsList.Columns[3].Text=T("Результат входа","Entry result");
        stage.Items.Clear();for(int i=0;i<5;i++)stage.Items.Add(Modules.Title(i,pref.En));stage.SelectedIndex=pref.Stage;
        int n=Math.Max(0,provider.SelectedIndex);provider.Items.Clear();
        provider.Items.AddRange(new[]{T("Кампания Continuum","Continuum campaign"),T("Последняя проверка","Last test")});
        provider.SelectedIndex=n;
        freeze.Text=T("Запомнить точку","Set starting point");
        minimal.Text=T("Только выбранный этап и обязательные компоненты","Selected stage and required components only");
        minimal.Checked=pref.Minimal;
        skip.Text=T("Пропустить вступление и использовать кэш графики прошлой проверки","Skip intro movies and keep the previous test graphics cache");
        skip.Checked=pref.Skip;
        compare.Text=T("Сравнить со SporeCrashFix 1.0.0 в этом запуске","Compare with SporeCrashFix 1.0.0 on this run");
        compare.Checked=pref.Compare;
        experiment.Text=T("Следующий запуск заменит тестовую копию. Сохрани нужную точку заранее.","A new run replaces test progress. Capture any point you want to keep first.");
        prepare.Text=T("Подготовить новый мир","Prepare a new world");
        repeat.Text=T("Повторить   Ctrl+R","Repeat   Ctrl+R");backToGame.Text=T("К кампании","To campaign");
        backup.Text=T("Создать копию","Create backup");restore.Text=T("Восстановить…","Restore…");
        displayName.Text=T("Окно игры","Game display");
        resolution.SelectedIndex=pref.Size;windowed.Text=T("Оконный режим","Windowed");windowed.Checked=pref.Windowed;
        refresh.Text=T("Обновить   F5","Refresh   F5");diagnose.Text=T("Проверить файлы","Verify files");
        help.SetToolTip(restore,T("Восстанавливает все сохранения и творения Continuum.","Restores all Continuum saves and creations."));
        initializing=false;
        if(toggle)Save();
        Reload();
    }
    void Save(){
        if(preview || initializing)return;
        try{
            var saved=pref.Copy();
            // The comparison package is never enabled persistently.
            saved.Compare=false;saved.Write();
        }catch(Exception e){Error(e);}
    }
    void Change(){Save();Rows();Buttons();}
    int Selection {get{return list.SelectedIndices.Count==0?-1:list.SelectedIndices[0]-1;}}
    void Rows(){
        int next=list.SelectedIndices.Count==1?list.SelectedIndices[0]:2;
        list.BeginUpdate();list.Items.Clear();
        var compatible=ready && !pending?T("По составу подходит","Compatible set"):T("Проверь установку","Check setup");
        list.Items.Add(new ListViewItem(new[]{T("Основа и сохранения","Core and saves"),T("Обязателен","Required"),"ModAPI Kit 1.5.14",compatible}));
        for(int i=0;i<Modules.Id.Length;i++){
            bool on=Modules.Has(pref.Mask,i);
            string state=on?T("Включён","Enabled"):T("Выключен","Disabled");
            bool missing=(Modules.Needs(i)&pref.Mask)!=Modules.Needs(i) || i==5 && !Modules.Adjacent(pref.Mask);
            var row=new ListViewItem(new[]{Modules.Title(i,pref.En),state,Modules.Dependency(i,pref.En),missing?T("Нужна зависимость","Needs dependency"):compatible});
            row.ToolTipText=Modules.Tip(i,pref.En);
            list.Items.Add(row);
        }
        list.Items[next].Selected=true;list.Items[next].Focused=true;
        list.EndUpdate();FitColumns(list);Selected();
    }
    void Selected(){
        int i=Selection;
        bool core=i<0;
        switchModule.Enabled=!core && !busy;
        switchModule.Text=core?T("Обязательный","Required"):
            Modules.Has(pref.Mask,i)?T("Выключить","Disable"):T("Включить","Enable");
        count.Text=(core?T("Основа и сохранения","Core and saves"):Modules.Title(i,pref.En))+"    ·    0.2";
        description.Text=core?T("Изоляция профиля, журнал, загрузка этапов и чтение сохранений. Всегда подключено.",
            "Profile isolation, event log, stage loading and save readers. Always enabled."):Modules.Tip(i,pref.En);
        dependency.Text=core?T("Galactic Adventures   ·   ModAPI Launcher Kit   ·   Windows x64","Galactic Adventures   ·   ModAPI Launcher Kit   ·   Windows x64"):
            Modules.Needs(i)!=0 || i==5?T("При включении нужные модули подключаются автоматически. Требуется ","Required modules are enabled automatically. Requires ")+Modules.Dependency(i,pref.En):
            T("Отключение сохранит данные модуля и выключит зависящие от него функции.","Disabling retains saved data and turns off dependent options.");
    }
    void Toggle(){
        int i=Selection;
        if(busy || i<0)return;
        pref.Mask=Modules.Change(pref.Mask,i,!Modules.Has(pref.Mask,i));Change();
    }
    void Buttons(){
        bool testRun=Practice;
        paths.Text=pending?T("Настроить пути…","Set up paths…"):T("Вернуть пути…","Restore paths…");
        int enabled=1+Enumerable.Range(0,Modules.Id.Length).Count(i=>Modules.Has(pref.Mask,i));
        profile.Text=testRun?T("Тестовая копия    /    ","Test copy    /    ")+Modules.Title(pref.Stage,pref.En):
            T("Кампания    /    Активных модулей   ","Campaign    /    Active modules   ")+enabled+" / "+(1+Modules.Id.Length);
        play.Text=testRun?hasPoint?T("Запустить этап","Start stage"):T("Подготовить мир","Prepare world"):
            pending?T("Настроить и играть","Set up and play"):T("Играть","Play");
        play.Enabled=!busy && ready && (!testRun || !invalidPoint);
        play.AccessibleDescription=profile.Text;
        if(!busy && ready)status.Text=pending?T("Для настройки путей на C потребуется подтверждение Windows.","Windows confirmation is required to set the game paths on C."):
            testRun?T("Только для проверки. Изменения не попадут в кампанию.","Private test. Changes stay out of the campaign."):
            T("Отдельная галактика Continuum. Steam должен быть открыт.","Separate Continuum galaxy. Keep Steam running.");
    }
    bool hasPoint,invalidPoint;
    void Sources(){
        string last=saveName.Text;
        saveName.Items.Clear();
        freeze.Enabled=false;
        if(preview)return;
        try{
            saveName.Items.AddRange(Fixtures.Names(provider.SelectedIndex==1));
            if(saveName.Items.Count>0)saveName.SelectedIndex=Math.Max(0,saveName.Items.IndexOf(last));
            freeze.Enabled=!busy && saveName.Items.Count>0;
        }catch(Exception e){freeze.Enabled=false;status.Text=Messages.For(e,pref.En);}
    }
    void UpdatePoint(){
        if(busy)return;
        invalidPoint=false;hasPoint=false;
        try{
            Fixture pt=preview?null:Fixtures.Selected(pref.Stage);
            hasPoint=pt!=null;
            slotInfo.Text=Modules.Title(pref.Stage,pref.En)+"   /   "+(pt==null?T("Нет стартовой точки","No starting point"):pt.World);
            help.SetToolTip(slotInfo,slotInfo.Text);
            source.Text=pt==null?T("Выбери сохранение сверху или подготовь новый мир. При первом входе выбери этап в GA, сохрани игру, выйди и запомни точку.",
                "Select a save above or prepare a world. For a new world, choose the stage in GA once, save, exit and set the starting point."):
                T("Каждый запуск берёт свежую копию точки. Смена мира в списке ничего не заменит до нажатия «Запомнить точку».",
                "Each run uses a fresh copy. Changing the list selection does not replace this point until you choose Set starting point.");
            var run=new Launch(pref,true,pt==null,pt);
            launchSet.Text=T("В этом запуске    ","This run    ")+Modules.Summary(run.Mask,pref.En);
            help.SetToolTip(launchSet,launchSet.Text);
        }catch(Exception e){invalidPoint=true;slotInfo.Text=Messages.For(e,pref.En);source.Text=T("Создай новую точку из сохранения.","Capture a new point from a save.");}
        Buttons();
    }
    void Reload(){
        if(busy)return;
        ready=true;
        try{
            if(!preview){
                pending=GamePaths.Pending()>0;
                foreach(string file in new[]{Local.Launcher,Local.Play+@"\SporebinEP1\SporeApp.exe",Local.Kit+@"\mLibs\Continuum.Tribe.dll"}){
                    Local.Safe(file);
                    if(!File.Exists(file))throw new IOException(T("Компонент не найден    ","Component missing    ")+Path.GetFileName(file));
                }
                ready=Installation.Version=="3.1.0.29";
            }
            if(!ready)status.Text=T("Нужна Steam GA 3.1.0.29. Смотри «Настройки».","Steam GA 3.1.0.29 required. See Settings.");
            Rows();
            if(Practice){
                Sources();UpdatePoint();
                compare.Enabled=!preview && Comparison.Available();
                help.SetToolTip(compare,compare.Enabled?T("Подключает исправление только к копии.","Adds the fix to this copy only."):
                    T("Не найден проверенный optional\\SporeCrashFix.sporemod.","Verified optional\\SporeCrashFix.sporemod not found."));
                if(!compare.Enabled)compare.Checked=false;
                repeat.Enabled=!preview && Files.Lines(Local.LocalData+@"\last-test.v1").Length>0;
            }
            if(pages.SelectedTab==settings){
                settingsStatus.Text=preview?"Steam GA 3.1.0.29":Installation.Summary(pref.En);
                compatibility.Text=T("Загрузчик   ModAPI Kit 1.5.14     •     Библиотека   2.5.588\r\nФайлы сверяются перед запуском. Работоспособность в игре проверяется отдельно.",
                    "Loader   ModAPI Kit 1.5.14     •     Runtime   2.5.588\r\nFiles are checked at launch. Gameplay still needs a separate playthrough.");
            }
            if(pages.SelectedTab==saves)Backups();
            if(pages.SelectedTab==history)History();
        }catch(Exception e){ready=false;status.Text=Messages.For(e,pref.En);Local.Log(e.Message);}
        Buttons();
    }
    void Backups(){
        copies.Items.Clear();restore.Enabled=false;
        if(preview)return;
        copyPaths=Snapshots.Continuum().History();
        backState.Text=Generations.State(pref.En);
        foreach(var dir in copyPaths){
            string manifest=dir+@"\files.sha256";Local.Safe(manifest);
            string files=File.Exists(manifest)?File.ReadLines(manifest).Count().ToString():"—";
            copies.Items.Add(new ListViewItem(new[]{Snapshots.Time(dir).ToString("dd.MM.yyyy   HH:mm:ss"),files,Path.GetFileName(dir)}));
        }
        if(copies.Items.Count>0)copies.Items[0].Selected=true;
        FitColumns(copies);
    }
    void History(){
        eventsList.Items.Clear();
        details.Text=T("Здесь появятся запуски этапов. Вход на этап не подтверждает работу механик.",
            "Stage runs will appear here. Entry alone does not confirm gameplay.");
        if(preview)return;
        foreach(var row in Journal.Recent()){
            int i=Array.IndexOf(Modules.Id,row[2]);if(i<0 || i>=5)continue;
            var item=new ListViewItem(new[]{row[1],Modules.Title(i,pref.En),row[3]=="prepare"?T("Подготовка","Setup"):T("Из точки","From save"),Journal.Explain(row,pref.En)});
            item.Tag=row;item.ToolTipText=item.SubItems[3].Text;eventsList.Items.Add(item);
        }
        if(eventsList.Items.Count>0)eventsList.Items[0].Selected=true;FitColumns(eventsList);
    }
    void ShowRun(){
        if(eventsList.SelectedItems.Count==1)details.Text=Journal.Detail((string[])eventsList.SelectedItems[0].Tag,pref.En);
    }
    bool Ask(string text){return MessageBox.Show(this,text,"Spore Continuum",MessageBoxButtons.YesNo,MessageBoxIcon.Question,
        MessageBoxDefaultButton.Button2)==DialogResult.Yes;}
    void Error(Exception e){
        Local.Log(e.ToString());
        string why=e is Win32Exception && ((Win32Exception)e).NativeErrorCode==1223?
            T("Настройка отменена в Windows.","Setup cancelled in Windows."):Messages.For(e,pref.En);
        status.Text=why;
        MessageBox.Show(this,why,"Spore Continuum",MessageBoxButtons.OK,MessageBoxIcon.Warning);
    }
    void Busy(bool on,string note=null){
        busy=on;
        pages.Enabled=lang.Enabled=play.Enabled=!busy;
        if(!on){
            if(inGame){WindowState=FormWindowState.Normal;inGame=false;}
            Reload();
        }
        if(note!=null)status.Text=note;
    }
    async Task Work(string progress,Func<string> task){
        if(busy || preview)return;
        try{
            Busy(true,progress);
            string result=await Task.Run(task);
            Busy(false,result);
        }catch(Exception e){Busy(false);Error(e);}
    }
    async Task SaveStartingPoint(){
        if(preview || busy || saveName.SelectedIndex<0)return;
        int target=pref.Stage;bool practice=provider.SelectedIndex==1;
        string world=saveName.Text;
        await Work(T("Сохраняю отправную точку…","Capturing starting point…"),()=>{
            Fixtures.Capture(target,practice,world);
            return T("Точка записана. При входе GA сверит этап.","Point saved. GA will check its stage on entry.");
        });
    }
    async Task StartSelection(){
        if(preview || busy)return;
        try{
            var point=Practice?Fixtures.Selected(pref.Stage):null;
            await BeginPlay(new Launch(pref,Practice,Practice && point==null,point));
        }catch(Exception e){Error(e);}
    }
    async void RunAgain(){
        if(preview || busy)return;
        try{
            var run=Fixtures.Repeat();
            if(run.Pref.Compare && !Comparison.Available())throw new IOException("SporeCrashFix 1.0.0");
            pages.SelectedTab=test;pref.Stage=run.Stage;stage.SelectedIndex=run.Stage;
            await BeginPlay(run);
        }catch(Exception e){Error(e);}
    }
    string SetupText(){return T("Настроить пути Spore на C? Это влияет и на обычный запуск. Вернуть значения можно в «Настройках».",
        "Use the Spore installation on C? This also applies to the base game. Use Settings to undo.");}
    async Task BeginPlay(Launch run){
        if(busy || preview)return;
        try{
            Local.CheckIdle();Local.SteamCheck();
            pending=GamePaths.Pending()>0;
            if(pending && !Ask(SetupText()))return;
            Busy(true,T("Подготовка запуска…","Preparing to start…"));
            if(pending)await Task.Run(()=>Run.Settings(false));
            await Task.Run(()=>Run.Start(run,
                msg=>BeginInvoke((Action)(()=>status.Text=msg)),
                ()=>BeginInvoke((Action)(()=>{
                    inGame=true;
                    status.Text=T("Игра подключила профиль.","Profile connected.");
                    WindowState=FormWindowState.Minimized;
                }))));
            if(run.Test){
                if(run.Prepare)provider.SelectedIndex=1;
                pref.Compare=false;compare.Checked=false;
            }
            Busy(false,run.Test?Journal.LastResult:T("Сеанс завершён. Обычные сохранения и творения не изменились.","Session closed. Original saves and creations unchanged."));
        }catch(Exception e){Busy(false);Error(e);}
    }
    async Task SaveBackup(){
        await Work(T("Создаю копию…","Creating backup…"),()=>{
            using(Run.Lock()){
                Local.CheckIdle();Local.PrepareProfile();
                var store=Snapshots.Continuum();
                Generations.Check(store.Fingerprint());
                return store.Backup()==null?T("Нет сохранений.","No saved games."):T("Копия сохранена.","Backup available.");
            }
        });
    }
    async Task Restore(){
        if(busy || preview || copies.SelectedIndices.Count!=1)return;
        string dir=copyPaths[copies.SelectedIndices[0]];
        if(!Ask(T("Восстановить весь профиль Continuum из копии от ","Restore the whole Continuum profile from ")+Snapshots.Time(dir).ToString("g")+"?"))return;
        await Work(T("Проверяю копию…","Checking backup…"),()=>{
            using(Run.Lock()){
                Local.CheckIdle();Local.PrepareProfile();
                var store=Snapshots.Continuum();
                string undo=store.Restore(dir);
                Generations.Publish(store);
                Local.Log("Recovered. Previous profile in "+Path.GetFileName(undo));
                return T("Копия восстановлена. Прежний профиль оставлен отдельно.","Restored. The previous profile is retained separately.");
            }
        });
    }
    async Task Inspect(){
        await Work(T("Проверяю компоненты…","Checking components…"),()=>{
            using(Run.Lock()){
                Local.CheckIdle();Comparison.Recover();Local.CheckInstall();Installation.Language(pref.En);
                Modules.Validate(pref.Mask);Snapshots.ValidateProfile();
                Generations.Check(Snapshots.Continuum().Fingerprint());
                return T("Состав и файлы совпали. Игра не запускалась.","Files and module set match. Game not started.");
            }
        });
    }
    async Task Settings(){
        if(busy || preview)return;
        try{
            bool rollback=GamePaths.Pending()==0;
            if(rollback && !GamePaths.CanRestore()){
                status.Text=T("Пути уже ведут на C. Более ранних значений нет.","Paths already point to C. No earlier values recorded.");return;
            }
            if(!Ask(rollback?T("Вернуть прежние значения реестра? Обычный запуск тоже изменится. Старые пути могут вести за пределы C.",
                "Restore the previous registry values for both launch modes? Old paths may refer to another drive."):SetupText()))return;
            await Work(T("Ожидаю Windows…","Waiting for Windows…"),()=>{
                Run.Settings(rollback);
                return T("Параметры обновлены.","Settings updated.");
            });
        }catch(Exception e){Error(e);}
    }
}
