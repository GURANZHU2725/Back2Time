#include "model.hpp"
#include "daylight.hpp"
#include <cstdio>
static HWND demoFocus;
// This private desktop is never made the input desktop. Substitute only the
// foreground query; HWND identity, sizing, painting, placement and timers are real.
static HWND WINAPI isolatedFocus(){return demoFocus;}
#define GetForegroundWindow isolatedFocus
#include "game-badge.hpp"
#undef GetForegroundWindow

using namespace bt;
static bool ok=true;
static void check(bool passed,const char *test){
    printf("%s %s\n",passed?"PASS":"FAIL",test);fflush(stdout);
    if(!passed)ok=false;
}
static void settle(int ms){
    QEventLoop loop;QTimer::singleShot(ms,&loop,&QEventLoop::quit);loop.exec();
}
static bool checkExclusion(){
    QWidget w(nullptr,Qt::Tool|Qt::FramelessWindowHint|Qt::WindowStaysOnTopHint|Qt::WindowTransparentForInput|
                        Qt::WindowDoesNotAcceptFocus|Qt::NoDropShadowWindowHint);
    w.setAttribute(Qt::WA_TranslucentBackground);w.setAttribute(Qt::WA_ShowWithoutActivating);
    w.setGeometry(-29000,-29000,240,120);
    auto hwnd=(HWND)w.winId();
    auto ex=GetWindowLongPtrW(hwnd,GWL_EXSTYLE);
    SetWindowLongPtrW(hwnd,GWL_EXSTYLE,ex|WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW|WS_EX_TRANSPARENT|WS_EX_LAYERED);
    auto version=QOperatingSystemVersion::current();
    printf("INFO Windows %d.%d.%d\n",version.majorVersion(),version.minorVersion(),version.microVersion());
    auto query=[&]{
        SetLastError(0);BOOL ok=SetWindowDisplayAffinity(hwnd,0x11);
        auto err=GetLastError();DWORD val=0;SetLastError(0);
        BOOL read=GetWindowDisplayAffinity(hwnd,&val);
        printf("INFO affinity set=%d err=%lu get=%d err=%lu result=0x%lx, protected=%d\n",ok,err,read,GetLastError(),val,badge::protectedWindow(hwnd));
        return read&&val==0x11;
    };
    bool before=query();w.show();settle(85);bool after=query();w.hide();return before&&after;
}
static void verify(){
    check(checkExclusion(),"Windows confirms window exclusion");
    QTemporaryDir cfg("notice-XXXXXX");
    QString path=cfg.filePath("settings.json");
    Appearance prefs;prefs.mode=Appearance::Night;
    check(cfg.isValid()&&prefs.save(path),"private appearance file");
    QWidget target(nullptr,Qt::FramelessWindowHint);target.setGeometry(52,50,820,490);
    target.setWindowTitle("BK2T fixture");target.show();settle(90);
    demoFocus=reinterpret_cast<HWND>(target.winId());
    printf("INFO private desktop foreground matches=%d\n",GetForegroundWindow()==demoFocus);
    Window fixture{GetCurrentProcessId(),demoFocus,"demo.exe","BK2T fixture",true};
    Rule rule;rule.exe=fixture.exe;
    Snapshot state;state.ok=true;state.windows.append(fixture);
    GameNotice note;
    auto sync=[&](bool ready,bool replay=false,int age=1000,QString group="游戏"){
        note.update(path,rule,state,group,ready,replay,age);
    };
    rule.category="学习";note.arm(rule,rule.category);sync(true);
    check(!note.popup&&!note.armed,"manual non-game category never displays");
    rule.category.clear();note.arm(rule,"其他");sync(true,false,1000,"其他");
    check(!note.popup,"unrecognized process does not show");
    sync(false);
    check(!note.popup,"no notification before output confirmation");
    state.windows[0].foreground=false;sync(true);
    check(!note.popup&&note.armed,"wait for matching foreground");
    state.windows[0].foreground=true;
    ++state.windows[0].pid;sync(true);
    check(!note.popup,"wrong PID rejected");--state.windows[0].pid;
    demoFocus=nullptr;sync(true);
    check(!note.popup,"stale foreground ignored");demoFocus=fixture.hwnd;
    auto previous=GetActiveWindow();
    sync(true);settle(640);
    check(note.popup&&note.popup->isVisible()&&!note.armed,"game foreground shows once on real native window");
    if(!note.popup)return;
    auto popup=reinterpret_cast<HWND>(note.popup->winId());
    auto ex=GetWindowLongPtrW(popup,GWL_EXSTYLE);
    check(GetActiveWindow()==previous&&GetActiveWindow()!=popup,"no focus change");
    check((ex&WS_EX_TRANSPARENT)&&(ex&WS_EX_LAYERED)&&(ex&WS_EX_TOPMOST)&&(ex&WS_EX_NOACTIVATE)&&(ex&WS_EX_TOOLWINDOW),"transparent topmost noactivate tool styles");
    RECT game{},tag{};GetWindowRect(fixture.hwnd,&game);GetWindowRect(popup,&tag);
    check(tag.right<game.right&&game.right-tag.right<36&&tag.top>game.top&&tag.top-game.top<36,"anchored inside client top right");
    check(SendMessageW(popup,WM_NCHITTEST,0,MAKELPARAM(tag.left+88,tag.top+49))==HTTRANSPARENT,"transparent native hit-test");
    DWORD affinity=0;BOOL read=GetWindowDisplayAffinity(popup,&affinity);
    printf("INFO display affinity queried=%d value=0x%lx\n",read,affinity);
    check(read&&affinity==0x11,"recording popup excluded from capture");
    auto f1=note.popup->grab().toImage();check(f1.save("native.png"),"native Qt snapshot");
    target.move(115,83);settle(310);
    RECT after{};GetWindowRect(popup,&after);
    check(after.top>tag.top&&after.left>tag.left,"badge follows moving game");
    check(badge::reduced(prefs)||f1!=note.popup->grab().toImage(),"real timer updates graphics");
    settle(badge::lifetime-845);sync(true);
    check(!note.popup&&!IsWindow(popup),"timeout dismisses and destroys window");
    sync(true);check(!note.popup,"continuous detection does not retrigger");
    rule.mode=Rule::Both;note.arm(rule,"游戏");sync(true,true);settle(650);
    check(note.popup&&note.popup->accessibleName()=="本游戏正在由BK2T进行录屏","full plus replay exact prompt");
    if(note.popup)note.popup->grab().save("both.png");
    sync(false);check(!note.popup,"stop dismisses immediately");
    rule.mode=Rule::ReplayOnly;note.arm(rule,"游戏");sync(true,true);settle(650);
    check(note.popup&&note.popup->accessibleName().contains("缓存")&&!note.popup->accessibleName().contains("录屏"),"buffer only never claims recording");
    if(note.popup)note.popup->grab().save("replay.png");
    demoFocus=nullptr;settle(160);sync(true,true);
    check(!note.popup,"alt-tab dismisses");demoFocus=fixture.hwnd;
    note.arm(rule,"游戏");sync(true,true,91000);check(!note.popup&&!note.armed,"startup grace expires");
    prefs.gameBadge=false;prefs.save(path);note.arm(rule,"游戏");sync(true,true);
    check(!note.popup&&!note.armed,"disabled at startup");
    prefs.gameBadge=true;prefs.reduced=true;prefs.mode=Appearance::Day;prefs.save(path);
    note.arm(rule,"游戏");sync(true,true);settle(200);
    if(note.popup){
        auto a=note.popup->grab().toImage();settle(320);
        check(a==note.popup->grab().toImage(),"reduced motion is static");
    }else check(false,"show with reduced motion");
    note.reset();
    SaveNotice saved;
    auto receipt=badge::Receipt{true,"MKV   ·   42.8 MB   ·   20:36:08"};
    prefs.reduced=false;prefs.mode=Appearance::Night;
    check(!saved.show(badge::Receipt::fromFile("nothing-here.mkv",true),prefs,fixture),"missing file cannot show a success notice");
    check(saved.show(receipt,prefs,fixture),"show saved clip in foreground");
    settle(650);
    if(saved.popup){
        auto handle=(HWND)saved.popup->winId();
        check(badge::protectedWindow(handle)&&GetActiveWindow()!=handle,"saved clip popup protected and inactive");
        check(saved.popup->grab().save("saved-clip.png"),"saved replay artwork");
        check(SetWindowDisplayAffinity(handle,0),"test loss of exclusion");
        settle(260);saved.poll();check(!saved.popup,"unprotected popup is dismissed");
    }
    prefs.mode=Appearance::Day;receipt={false,"MP4   ·   1.86 GB   ·   15:08:24"};
    check(saved.show(receipt,prefs,{}),"save after game exit");
    settle(680);
    if(saved.popup){
        check(badge::protectedWindow((HWND)saved.popup->winId()),"full receipt also excluded");
        check(saved.popup->grab().save("saved-full.png"),"saved recording artwork");
    }
    saved.dismiss();prefs.saveBadge=false;
    check(!saved.show(receipt,prefs,fixture),"disable saved prompts separately");
}

static void demo(){
    light=false;
    Skyline skyline;skyline.resize(354,68);
    QImage back(560,232,QImage::Format_RGB32);back.fill(QColor(canvas()));
    { QPainter p(&back);p.setRenderHint(QPainter::Antialiasing);
      p.translate(-636,-16);p.scale(4.,4.);skyline.render(&p); }
    QDir().mkpath("frames");
    for(int i=0;i<486;++i){
        QImage out=back.copy();QPainter p(&out);
        p.translate(out.width()-badge::outerWidth-8,8);
        int ms=qRound(i*1000./60)-150;
        if(ms<badge::lifetime)badge::draw(p,ms,Rule::Both,false,false);
        else badge::drawSaved(p,ms-badge::lifetime-215,{true,"MKV   ·   42.8 MB   ·   18:26:10"},false,false);
        p.end();
        if(!out.save(QString("frames/%1.bmp").arg(i,4,10,QChar('0')))){check(false,"preview write");return;}
    }
    puts("PASS 486 native vector preview frames");
}
static int run(int argc,char **argv){
    QApplication app(argc,argv);
    app.setQuitOnLastWindowClosed(false);
    if(argc>1&&QString::fromLocal8Bit(argv[1])=="--affinity")return checkExclusion()?0:1;
    verify();
    if(argc>1&&QString::fromLocal8Bit(argv[1])=="--film")demo();
    return ok?0:1;
}
int main(int argc,char **argv){
    if(argc>1&&strcmp(argv[1],"--affinity")==0)return run(argc,argv);
    wchar_t title[72];
    swprintf(title,72,L"B2T-Badge-Test-%lu",GetCurrentProcessId());
    HDESK original=GetThreadDesktop(GetCurrentThreadId());
    HDESK desk=CreateDesktopW(title,nullptr,nullptr,0,GENERIC_ALL,nullptr);
    if(!desk||!SetThreadDesktop(desk)){puts("FAIL private desktop");return 2;}
    int result=run(argc,argv);
    SetThreadDesktop(original);CloseDesktop(desk);
    return result;
}
