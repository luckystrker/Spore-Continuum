// Production window controllers, message handlers and real sheet entries.
// Fake parent windows are in memory. There is no on-screen or game rendering.
#define NOMINMAX
#include <windows.h>
#include "Inspect.h"
#include "WindowModel.h"
#include "../src/tribe/Pointer.h"
#include <fstream>
#include <sstream>
namespace {
using namespace UTFWin;
using sheets::Sheet;
using sheets::Native;
using sheets::first;
int sheetsSeen=0,commands=0,disabled=0;
bool keys(IWindow*,const Message&){return false;}
int visibleCount(IWindow* container){
    int n=0;for(auto* child:container->children)if(child->IsVisible())++n;return n;
}
bool inside(IWindow* child){
    auto* p=child->GetParent();if(!p)return false;
    auto b=child->GetArea(),a=p->GetArea();
    return b.x>=0 && b.y>=0 && b.right<=a.GetWidth() && b.bottom<=a.GetHeight() && b.GetWidth()>0 && b.GetHeight()>0;
}
std::wstring caption(IWindow* w){return reinterpret_cast<const wchar_t*>(w->GetCaption());}
void verifyCards(){
    constexpr int command=65004;
    Sheet q(false);q.heading(L"Subject",1,2,3,command,true);
    for(bool legacy:{false,true}){
        UILayout::skipDefault=legacy;
        for(auto pair:{std::pair<int,int>{800,600},{1280,720},{1920,1080},{2560,1440}}){
            IWindow main;main.SetArea({0,0,float(pair.first),float(pair.second)});
            Native panel;
            EXPECT(panel.open(&main,keys) && panel.open(&main,keys));
            EXPECT(main.listeners.size()==1 && main.children.size()==1);
            for(int stage=0;stage<5;stage++){
                auto status=mission::overview(stage,command,false,100,10);
                EXPECT(panel.render(q,status));
                auto* root=panel.root.get();
                EXPECT(panel.active && root->shown && inside(root));
                EXPECT(panel.summary.source && panel.summary.source->file==mission::cards[stage].layout);
                EXPECT(!panel.style.frame->shown && visibleCount(root)==4);
                auto& node=panel.summary;
                for(auto* w:{node.head.get(),node.plate.get(),node.caption.get(),node.detail.get()}){
                    EXPECT(w && w->parent==root && inside(w) && w->IsVisible());
                    EXPECT(bool(w->flags&kWinFlagIgnoreMouse)==(w!=node.head.get()));
                }
                EXPECT(node.caption->font==0x05e8f5eb && node.detail->font==0x05e8f5eb);
                EXPECT(caption(node.caption.get())==status.title && caption(node.detail.get())==status.body);
                auto* ptr=node.head.get();int loads=UILayout::loads;
                EXPECT(panel.render(q,status) && node.head.get()==ptr && node.detail->writes==1 && loads==UILayout::loads);
                panel.painted=false;root->emit(kMsgPaint);EXPECT(panel.painted);
                EXPECT(node.head->id==first+command && node.head->command==first+command);
                EXPECT(root->emit(kMsgButtonClick,node.head.get(),node.head->command) && panel.take()==command);
                EXPECT(root->emit(kMsgButtonClick,node.head.get(),0) && panel.take()==command);
                EXPECT(root->emit(kMsgMouseDown) && root->emit(kMsgMouseUp));
                Sheet expanded(false);expanded.heading(L"New",1,2,3,command,false);
                expanded.text(L"Content");expanded.row({{8,L"Enabled"},{9,L"Disabled",false,false}});
                EXPECT(panel.render(expanded) && !node.head->shown && panel.style.frame->shown);
                EXPECT(visibleCount(panel.style.frame.get())==19 && visibleCount(root)==expanded.used+1);
                // A release from a vanished summary or a retired button
                // must not reach a different control reusing the command.
                root->emit(kMsgButtonClick,ptr,ptr->command);EXPECT(!panel.take());
                auto* stale=panel.controls[expanded.used-2].get();
                EXPECT(root->emit(kMsgButtonClick,stale,stale->command) && panel.take()==8);
                EXPECT(panel.render(q,status));root->emit(kMsgButtonClick,stale,stale->command);
                EXPECT(!panel.take() && !stale->shown);
                panel.hide();root->emit(kMsgButtonClick,ptr,ptr->command);EXPECT(!panel.take() && !root->shown);
            }
            panel.close();EXPECT(main.children.empty() && main.listeners.empty() && !Native::visible);
        }
    }
    UILayout::skipDefault=false;
    IWindow host;host.SetArea({0,0,800,600});Native p;
    UILayout::omitDetail=true;
    EXPECT(p.open(&host,keys) && p.render(q,mission::overview(4,command,false)));
    EXPECT(p.style.frame->shown && visibleCount(p.root.get())==2 && p.root->bounds.GetHeight()>=100);
    auto* fallback=p.controls[0].get();
    EXPECT(p.root->emit(kMsgButtonClick,fallback,fallback->command) && p.take()==command);
    p.close();UILayout::omitDetail=false;UILayout::omitDialog=true;
    EXPECT(!p.open(&host,keys) && host.children.empty() && host.listeners.empty());
    UILayout::omitDialog=false;
    Native a,b;
    EXPECT(a.open(&host,keys) && b.open(&host,keys) && a.render(q) && b.render(q));
    EXPECT(!a.active && b.active && !a.root->shown && b.root->shown);
    a.root->emit(kMsgButtonClick,a.controls[0].get(),first+command);
    EXPECT(!a.take() && !b.take());
    b.close();a.close();EXPECT(host.children.empty() && host.listeners.empty());
}
void verifyNotice(){
    using namespace live::controls;
    for(bool en:{false,true}){
        IWindow main;main.SetArea({0,0,800,600});
        IWindow replacement;replacement.SetArea({0,0,1280,720});
        SaveNotice alert;
        EXPECT(alert.step(&main,en) && !alert.frame && main.children.empty());
        alert.report(true);
        EXPECT(alert.step(nullptr,en) && !alert.frame && alert.pending==SaveNotice::WriteError);
        EXPECT(alert.step(&main,en) && alert.frame && !alert.pending);
        auto* panel=alert.frame.get();auto* first=alert.ok.get();
        EXPECT(panel && panel->id==SaveNotice::Panel && inside(panel));
        EXPECT(panel && panel->shown && panel->listeners.size()==1 && visibleCount(panel)==21);
        EXPECT(panel->bounds.GetWidth()==547 && panel->bounds.GetHeight()==160);
        EXPECT(alert.body->font==0xaf14b67f && alert.ok->font==0xaf14b67e);
        EXPECT(caption(alert.body.get())==SaveNotice::message(false,en));
        EXPECT(caption(first)==(en?L"OK":L"Понятно"));
        EXPECT(!panel->emit(kMsgButtonClick,nullptr,first->command) && !alert.accepted);
        EXPECT(!panel->emit(kMsgButtonClick,alert.body.get(),first->command) && !alert.accepted);
        int loads=UILayout::loads;
        alert.report(true);alert.report(false);alert.report(false);
        EXPECT(alert.step(&main,en) && alert.frame.get()==panel && UILayout::loads==loads);
        EXPECT(caption(alert.body.get())==SaveNotice::message(true,en) && alert.body->writes==2);
        EXPECT(alert.step(&main,en) && alert.body->writes==2);
        EXPECT(alert.step(&replacement,en) && alert.frame.get()!=panel && main.children.empty());
        EXPECT(panel->listeners.empty() && inside(alert.frame.get()) && !panel->shown);
        EXPECT(!alert.frame->emit(kMsgButtonClick,first,first->command) && !alert.accepted);
        EXPECT(alert.frame->emit(kMsgButtonClick,alert.ok.get(),alert.ok->command));
        EXPECT(alert.accepted && alert.frame && alert.frame->listeners.size()==1);
        // Disposing inside the button callback would invalidate the iterator.
        // A new error during acknowledgment must survive the old click.
        alert.report(true);EXPECT(alert.step(&replacement,en) && !alert.accepted);
        EXPECT(caption(alert.body.get())==SaveNotice::message(false,en));
        EXPECT(alert.frame->emit(kMsgButtonClick,alert.ok.get()));
        EXPECT(alert.step(&replacement,en) && replacement.children.empty() && !alert.frame);
        UILayout::omitDialog=true;alert.report(false);
        EXPECT(!alert.step(&main,en) && !alert.frame && main.children.empty());
        UILayout::omitDialog=false;
        alert.close();EXPECT(!SaveNotice::current);
    }
}
void verifyTribe(){
    live::controls::Card card;
    IWindow parent;parent.SetArea({0,0,800,600});
    auto& d=live::display;
    d.enabled=true;d.village.ui.folded=true;
    EXPECT(card.open(&parent));card.render(300,8);
    EXPECT(!card.failed && card.summary.stage==2 && visibleCount(card.root.get())==4);
    auto* head=card.summary.head.get();
    EXPECT(card.root->emit(kMsgButtonClick,head,head->command) && d.pressed==village::Action::Fold);
    d.village.ui.folded=false;d.pressed=village::Action::None;
    for(int i=0;i<4;i++){
        d.village.ui.page=i;card.render(300,8);EXPECT(!card.failed && !head->shown);
        EXPECT(inside(card.root.get()));
        for(int j=0;j<d.hud.used;++j){
            auto& action=card.actions[int(d.hud.list[j].action)];
            EXPECT(action && action->shown && inside(action.get()));
            d.pressed=village::Action::None;
            card.root->emit(kMsgButtonClick,action.get(),action->command);
            EXPECT(d.pressed==(action->enabled?d.hud.list[j].action:village::Action::None));
        }
    }
    auto* old=card.actions[int(village::Action::Auto)].get();
    d.pressed=village::Action::None;d.village.ui.folded=true;card.render(300,8);
    card.root->emit(kMsgButtonClick,old,old->command);EXPECT(d.pressed==village::Action::None);
    card.close();EXPECT(parent.children.empty());
}
void verifyLabels(){
    village::Labels layout;
    village::Labels::Box box;
    for(float width:{800.f,1280.f,1920.f,2560.f}){
        layout.reset(width,600,{width-230.f,10,width-50.f,100});
        EXPECT(layout.used==1);
        EXPECT(!layout.place(width-120,61,188,box));
        EXPECT(layout.place(11,28,188,box) && box.left>=6 && box.top>=6);
        EXPECT(layout.place(width-11,588,180,box) && box.right<=width-6 && box.bottom<=594);
        for(int i=0;i<4;i++)EXPECT(layout.place(350,300,188,box));
        EXPECT(!layout.place(350,300,188,box));
        EXPECT(!layout.place(-20,200,100,box) && !layout.place(100,618,100,box));
        for(int i=0;i<layout.used;++i)for(int j=0;j<i;++j)EXPECT(!layout.taken[i].hits(layout.taken[j]));
        layout.reset(width,600,{});
        EXPECT(layout.used==0);
        for(int i=0;i<9;++i)EXPECT(layout.place(60+i*50.f,300,41,box));
        EXPECT(!layout.place(55,510,100,box));
    }
}
void verifyVillageColumns(){
    using namespace village;
    auto& d=live::display;
    d=live::FakeDisplay{};d.enabled=true;
    auto& s=d.scene;s.tribe=50;s.count=s.population=20;s.food=9999;s.home={100,0,0};
    for(int i=0;i<20;++i){s.adults[i].id=70+i;s.adults[i].pos=s.home;s.adults[i].adult=true;}
    s.neighbours[0]={52,9999,false};s.partnerCount=1;
    auto& village=d.village;
    village.sync(s);
    village.ui.choice=89;village.s.wood=60;village.s.season=1;village.s.reserve=40;
    village.s.delivered=village.s.trades=100000000;village.s.completed=1;
    IWindow main;main.SetArea({0,0,800,600});
    live::controls::Card card;EXPECT(card.open(&main));
    FILE* report=nullptr;EXPECT(!fopen_s(&report,"village-ui.tsv","wb") && report);
    if(!report){card.close();return;}
    wchar_t text[10]{};
    Sheet::shortName(text,L"abcd\U0001f331efgh",300);
    EXPECT(std::wstring(text)==L"abcd\U0001f331ef…");
    Sheet::shortName(text,L"ab\xD800",300);EXPECT(std::wstring(text)==L"ab…");
    Sheet::shortName(text,L"a\nb\tc",300);EXPECT(std::wstring(text)==L"a b c");
    Sheet::shortName(text,L"abcdefg\U0001f331more",300);
    EXPECT(std::wstring(text)==L"abcdefg…");
    int pages=0,labels=0;
    for(bool en:{false,true}){
        village.ui.english=en;
        wcscpy_s(d.resident,en?L"WWWWWWWWWWWWWWWWWWWWWWWW":L"ЩЩЩЩЩЩЩЩЩЩЩЩЩЩЩЩЩЩЩЩЩЩ");
        wcscpy_s(d.other,en?L"WWW\tWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW":L"ЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖЖ");
        auto check=[&](int page,int mode){
            village.ui.page=page;
            card.render(300,8);
            EXPECT(!card.failed && card.root->IsVisible() && inside(card.root.get()));++pages;
            std::vector<IWindow*> fields;
            for(auto& obj:card.lines)if(obj && obj->shown)fields.push_back(obj.get());
            for(auto& obj:card.actions)if(obj && obj->shown)fields.push_back(obj.get());
            bool cropped=false;
            for(size_t i=0;i<fields.size();++i){
                auto* node=fields[i];
                auto a=node->GetArea();auto t=caption(node);
                EXPECT(inside(node) && !t.empty() && t.find_first_of(L"\t\r\n")==std::wstring::npos);
                if(t.find(L'…')!=std::wstring::npos)cropped=true;
                for(size_t j=0;j<i;++j){
                    auto b=fields[j]->GetArea();
                    EXPECT(a.right<=b.left || a.left>=b.right || a.top>=b.bottom || a.bottom<=b.top);
                }
                std::string safe=checks::utf8(t.c_str());
                fprintf(report,"%d\t%d\t%d\t%d\t%d\t%s\n",en,page,mode,node->command!=0,int(a.GetWidth()),safe.c_str());++labels;
            }
            if(!village.ui.folded && (page==0 || (page==2 && s.partnerCount)))EXPECT(cropped);
        };
        village.ui.folded=false;
        for(int p=0;p<4;++p)check(p,0);
        auto* actor=village.worker(89);EXPECT(actor!=nullptr);
        if(actor){
            actor->role=Role::Wood;actor->logging=8;
            for(int i=0;i<=int(Task::Resting);++i){actor->task=Task(i);check(0,i+1);}
            village.ui.pilot=89;village.ui.manualChop=true;village.ui.waypoint={101,0,0};
            check(0,8);actor->wood=4;check(0,9);actor->wood=0;
            village.ui.pilot=Invalid;village.ui.manualChop=false;
        }
        s.partnerCount=0;check(2,1);s.partnerCount=1;
        s.neighbours[0].hostile=true;check(2,2);s.neighbours[0].hostile=false;
        for(int note=0;note<=int(Note::FinishedFull);++note){
            village.ui.toast.show(Note(note),99);check(0,10+note);
        }
        village.ui.toast.visible=0;
        // The small text-only fallback is used if a native goal card is missing.
        village.ui.folded=true;UILayout::omitDetail=true;check(0,100);UILayout::omitDetail=false;
        card.summary.close();
    }
    fclose(report);card.close();EXPECT(main.children.empty());
    printf("Village: %d layouts, %d labels and controls\n",pages,labels);
}
void exercise(Native& panel,Sheet& layout){
    ++sheetsSeen;
    EXPECT(panel.render(layout));
    auto* root=panel.root.get();
    EXPECT(root && inside(root) && visibleCount(root)==layout.used+1 && panel.active);
    EXPECT(root->bounds.GetWidth()==Sheet::width && root->bounds.GetHeight()>=layout.height());
    for(int i=0;i<layout.used;++i){
        auto& e=layout.parts[i];auto* node=panel.controls[i].get();auto* button=object_cast<IButton>(node);
        if(!button){EXPECT(false);continue;}
        EXPECT(inside(node) && node->shown && node->enabled==e.enabled);
        EXPECT(node->parent==root && node->bounds.x==e.x && node->bounds.y==e.y);
        EXPECT(node->bounds.GetWidth()==e.width && node->bounds.GetHeight()==e.height);
        EXPECT(caption(node)==e.text && node->font==0xaf14b67e && button->outline==57);
        EXPECT(button->align==((e.command || e.centre)?AlignmentH::Center:AlignmentH::Left));
        if(e.command){
            ++commands;if(!e.enabled)++disabled;
            EXPECT(button->selected==e.chosen && button->hot==&rollover && node->image==&face);
            EXPECT(button->colors[0]==321 && button->colors[7]==328 && button->borders.x==2 && node->cursor==56);
            EXPECT(node->command==first+e.command && node->command==node->id);
            root->emit(kMsgButtonClick,node,node->command);
            EXPECT(panel.take()==(e.enabled?e.command:0));
        }else{
            EXPECT((node->flags&kWinFlagIgnoreMouse) && node->command==0 && !node->image);
            root->emit(kMsgButtonClick,node,node->command);
            EXPECT(!panel.take());
        }
    }
}
void readSheets(const char* path){
    std::ifstream file(path,std::ios::binary);
    if(!file){printf("Missing report %s\n",path);EXPECT(false);return;}
    std::string line,part;
    Sheet q(false);int n=0;
    IWindow host;host.SetArea({0,0,800,600});
    Native panel;EXPECT(panel.open(&host,keys));
    while(std::getline(file,line)){
        if(line.empty())continue;
        std::istringstream input(line);
        std::vector<std::string> v;
        while(std::getline(input,part,'\t'))v.push_back(part);
        if(v[0]=="#"){
            if(v.size()!=5 || q.used!=n){EXPECT(false);return;}
            if(n)exercise(panel,q);
            q=Sheet(v[1].rfind("EN/",0)==0);
            q.cursor=std::stoi(v[3])-Sheet::pad;n=std::stoi(v[4]);EXPECT(n>0 && n<=Sheet::maxEntries);
        }else{
            if(v.size()!=11 || q.used>=Sheet::maxEntries){printf("Regenerate panel reports with Offline.ps1 -Target All\n");EXPECT(false);return;}
            auto& e=q.parts[q.used++];
            e.command=std::stoi(v[0]);e.x=std::stoi(v[1]);e.y=std::stoi(v[2]);e.width=std::stoi(v[3]);e.height=std::stoi(v[4]);
            e.enabled=std::stoi(v[5])!=0;e.chosen=std::stoi(v[6])!=0;e.ink=std::stoul(v[7],nullptr,16);e.centre=std::stoi(v[10])!=0;
            EXPECT(MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,v[9].c_str(),-1,e.text,_countof(e.text))>0);
        }
    }
    EXPECT(n && q.used==n);
    if(n)exercise(panel,q);
    panel.close();EXPECT(host.children.empty() && host.listeners.empty());
}
}
int main(){
    SetErrorMode(SEM_NOGPFAULTERRORBOX|SEM_FAILCRITICALERRORS);
    verifyCards();verifyNotice();verifyTribe();verifyLabels();verifyVillageColumns();readSheets("models.tsv");
#ifdef CONTINUUM_SOURCE_TEST
    EXPECT(sheetsSeen>=466 && disabled>0 && commands>4000);
#else
    readSheets("game-panels.tsv");
    EXPECT(sheetsSeen>2000 && disabled>0 && commands>16000);
#endif
    printf("Offline widget dispatch: %d layouts, %d commands including %d disabled\n",sheetsSeen,commands,disabled);
    printf("%d assertions, %d failures. No renderer or GA interaction.\n",checks::cases,checks::problems);
    return checks::problems?1:0;
}
