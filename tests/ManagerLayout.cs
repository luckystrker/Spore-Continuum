// Compiled as a separate console test, never linked into the manager.
// No Application.Run, Form.Show, input synthesis, game, registry or save I/O.
using System;
using System.IO;
using System.Linq;
using System.Drawing;
using System.Windows.Forms;
using System.Collections.Generic;
using System.Drawing.Imaging;
internal static class OfflineManager {
    static readonly HashSet<string> failures=new HashSet<string>();
    static int checks,views,actions;
    static string area;
    internal static void Require(bool pass,string reason){
        ++checks;
        if(!pass && failures.Add(area+" "+reason))Console.WriteLine("FAIL "+area+" "+reason);
    }
    static string Tag(Control c){
        string text=c.Text.Replace("\r"," ").Replace("\n"," ");
        return c.GetType().Name+"("+text.Substring(0,Math.Min(26,text.Length))+")";
    }
    static void CheckParent(Control container){
        var items=container.Controls.Cast<Control>().ToArray();
        foreach(var c in items){
            var bounds=c.Bounds;
            Require(bounds.Left>=0 && bounds.Top>=0 && bounds.Right<=container.ClientSize.Width && bounds.Bottom<=container.ClientSize.Height,
                "outside "+Tag(c)+" "+bounds+" parent "+container.ClientSize);
            foreach(var other in items.TakeWhile(x=>x!=c))
                Require(!bounds.IntersectsWith(other.Bounds),"overlap "+Tag(c)+" "+Tag(other)+" "+bounds+" "+other.Bounds);
            if(c is Label || c is Button || c is CheckBox){
                int margin=c is Button?12:c is CheckBox?24:2;
                int width=Math.Max(c.ClientSize.Width-margin,1);
                var flags=TextFormatFlags.NoPadding|TextFormatFlags.NoPrefix|((c is Label)?TextFormatFlags.WordBreak:TextFormatFlags.SingleLine);
                var size=TextRenderer.MeasureText(c.Text,c.Font,new Size(width,400),flags);
                Require(size.Height<=c.ClientSize.Height && size.Width<=width+1,"text "+Tag(c)+" "+size+" room "+width+"x"+c.ClientSize.Height);
            }
            if(c is ComboBox){
                var combo=(ComboBox)c;
                foreach(var value in combo.Items){
                    int w=TextRenderer.MeasureText(value.ToString(),c.Font,Size.Empty,TextFormatFlags.NoPadding|TextFormatFlags.NoPrefix).Width;
                    Require(w+SystemInformation.VerticalScrollBarWidth+8<=combo.DropDownWidth,"choice "+value+" "+w+" into "+combo.DropDownWidth);
                }
            }
            if(c is ListView){
                var list=(ListView)c;
                int total=0;
                foreach(ColumnHeader col in list.Columns){
                    total+=col.Width;
                    int width=TextRenderer.MeasureText(col.Text,list.Font,Size.Empty,TextFormatFlags.NoPadding).Width;
                    Require(width+10<=col.Width,"column "+col.Text+" width "+col.Width);
                    foreach(ListViewItem item in list.Items)if(item.SubItems.Count>col.Index){
                        var label=item.SubItems[col.Index].Text;
                        width=TextRenderer.MeasureText(label,list.Font,Size.Empty,TextFormatFlags.NoPadding|TextFormatFlags.NoPrefix).Width;
                        Require(width+10<=col.Width,"cell "+label+" needs "+(width+10)+" room "+col.Width);
                    }
                }
                Require(total<=list.ClientSize.Width,"columns "+total+" room "+list.ClientSize.Width);
            }
        }
    }
    internal static void Check(Dashboard d,TabControl tabs,int tab,int w,bool en){
        area=(en?"en":"ru")+" "+tabs.SelectedTab.Text+" "+w;
        CheckParent(d);CheckParent(tabs.SelectedTab);
        Require(!d.Visible && !d.IsDisposed,"form became visible");
        Require(tabs.SelectedTab==tabs.TabPages[tab],"tab activation");
        Require(!tabs.SelectedTab.HorizontalScroll.Visible && !tabs.SelectedTab.VerticalScroll.Visible,"scrolling");
        ++views;
    }
    internal static void Action(){++actions;}
    [STAThread]
    public static int Main(){
        Application.EnableVisualStyles();
        Application.SetCompatibleTextRenderingDefault(false);
        try{
            foreach(bool en in new[]{false,true}){
                using(var form=new Dashboard(false,en,true)){form.OfflineCheck(en);}
            }
            area="dependency rules";
            for(int i=0;i<512;++i){
                try{Modules.Validate(i);}catch(InvalidDataException){continue;}
                for(int bit=0;bit<Modules.Id.Length;++bit)foreach(var state in new[]{false,true}){
                    int result=Modules.Change(i,bit,state);
                    Require(Modules.Has(result,bit)==state && Modules.Change(result,bit,state)==result,"toggle "+bit+" in "+i);
                    Modules.Validate(result);
                }
            }
            foreach(int stage in Enumerable.Range(0,5))foreach(bool prepare in new[]{false,true}){
                int minimal=Modules.Minimal(stage,prepare);
                Require(minimal==((1<<stage)|(prepare?Modules.Unlock:0)),"extra modules in quick start "+stage);
            }
        }catch(Exception e){Console.WriteLine(e);return 2;}
        Console.WriteLine("Manager: "+views+" layout states / "+actions+" changes / "+checks+" checks / "+failures.Count+" issues");
        return failures.Count==0?0:1;
    }
}
internal sealed partial class Dashboard {
    internal void OfflineCheck(bool en){
        if(!preview)throw new InvalidOperationException();
        var unused=Handle;unused=pages.Handle;
        foreach(TabPage page in pages.TabPages){
            unused=page.Handle;
            foreach(Control c in page.Controls)unused=c.Handle;
        }
        foreach(int width in new[]{900,1130,900}){
            ClientSize=new Size(width,width==900?620:730);
            PerformLayout();
            for(int tab=0;tab<pages.TabCount;++tab){
                pages.SelectedIndex=tab;Reload();pages.PerformLayout();pages.SelectedTab.PerformLayout();
                OfflineManager.Check(this,pages,tab,width,en);
                OfflineManager.Require(play.Enabled && AcceptButton==play && !busy,"launch inaccessible");
                if(pages.SelectedTab==modules){
                    for(int i=0;i<list.Items.Count;++i){
                        list.SelectedIndices.Clear();list.Items[i].Selected=true;Selected();
                        OfflineManager.Require(Selection==i-1 && switchModule.Enabled==(i>0),"bad selection "+i);
                        OfflineManager.Check(this,pages,tab,width,en);
                        if(i==0)continue;
                        int old=pref.Mask;
                        Toggle();OfflineManager.Action();
                        OfflineManager.Require(Modules.Has(pref.Mask,i-1)!=Modules.Has(old,i-1),"toggle "+i);
                        pref.Mask=old;Rows();
                    }
                }
                if(Practice){
                    OfflineManager.Require(saveName.Items.Count==0 && !freeze.Enabled,"empty source should block baseline capture");
                    foreach(int k in Enumerable.Range(0,5)){
                        stage.SelectedIndex=k;
                        OfflineManager.Require(stage.Text==Modules.Title(k,en) && stage.SelectedIndex==k && provider.Text.Length>0,"empty stage or profile label "+k);
                        foreach(bool value in new[]{false,true}){
                            minimal.Checked=value;
                            OfflineManager.Action();
                            OfflineManager.Require(pref.Stage==k && pref.Minimal==value && !invalidPoint,"stage "+k);
                            OfflineManager.Check(this,pages,tab,width,en);
                        }
                    }
                }
                if(width==900){
                    // Offscreen print of the page, not an operating-system screenshot.
                    var p=pages.SelectedTab;
                    using(var frame=new Bitmap(p.Width,p.Height)){
                        p.DrawToBitmap(frame,new Rectangle(Point.Empty,p.Size));
                        frame.Save("manager-"+(en?"en":"ru")+"-"+tab+".png",ImageFormat.Png);
                    }
                }
            }
        }
        Language();OfflineManager.Require(pref.En!=en && lang.Text==(en?"English":"Русский"),"switch language");
        Language();OfflineManager.Require(pref.En==en,"restore language");
    }
}
