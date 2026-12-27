// Test-only build. On an isolated desktop the Windows foreground query does
// not return the fixture. The real output callback, timer, widget and encoding
// all come from the production code. Never packed into the release.
#include <QtWidgets/QtWidgets>
#include <windows.h>
static HWND WINAPI gameFixture(){return FindWindowW(L"STATIC",L"BK2T game fixture");}
#define GetForegroundWindow gameFixture
#define obs_module_load loadNoticeFixture
#include "plugin.cpp"
#undef obs_module_load
#undef GetForegroundWindow
// Simulate the disk and status edge cases without filling a real drive or
// disrupting a running output. The full case below also tests the real signal.
static bool checkReceiptFailures(){
    QTemporaryDir sample("qa-receipt-XXXXXX");
    if(!sample.isValid())return false;
    Recorder rec;
    rec.lastPath=sample.filePath("not-a-real-take.mp4");
    rec.openedAt=QDateTime::currentMSecsSinceEpoch();
    auto accepted=[&](long long status){
        RecordingWatch probe;
        probe.start();probe.result.store(status);
        return !probe.close(rec).isEmpty();
    };
    if(accepted(0))return false;
    QFile f(rec.lastPath);
    if(!f.open(QIODevice::WriteOnly))return false;
    f.close();
    if(accepted(0)||badge::Receipt::fromFile(rec.lastPath,false).valid())return false;
    if(!f.open(QIODevice::WriteOnly)||f.write("test")!=4)return false;
    f.close();
    if(accepted(-4)||!accepted(0))return false;
    rec.openedAt=QFileInfo(f).lastModified().toMSecsSinceEpoch()+10000;
    return !accepted(0);
}
static void verifyGame(obs_frontend_event e,void*){
    if(e!=OBS_FRONTEND_EVENT_FINISHED_LOADING)return;
    QTimer::singleShot(0,qApp,[]{
    if(!engine){blog(LOG_ERROR,"[Badge-QA] FAIL no engine");return;}
    blog(LOG_INFO,"[Badge-QA] test observer active");
    bool guards=checkReceiptFailures();
    blog(LOG_INFO,"[Badge-QA] Save guard checks %s (missing/empty/error/success/stale)",guards?"ok":"failed");
    auto timer=new QTimer(engine);
    timer->setInterval(65);
    QObject::connect(timer,&QTimer::timeout,engine,[timer,start=GetTickCount64(),shown=0,prior=false,pass=guards,requested=false,stopped=false,clipSeen=false,fileSeen=false,startChecked=false]()mutable{
        auto &n=engine->gameNotice;
        bool visible=n.popup&&n.popup->isVisible();
        auto mode=engine->cfg.rules.first().mode;
        if(visible){
            auto rec=obs_frontend_recording_active();
            auto replay=engine->replay.live();
            pass&=badge::protectedWindow((HWND)n.popup->winId());
            pass&=rec==(mode!=Rule::ReplayOnly)&&replay==(mode!=Rule::Full)&&n.popup->accessibleName()==badge::headline(mode);
            if(!prior){++shown;blog(LOG_INFO,"[Badge-QA] appeared. recording=%d replay=%d",rec,replay);}
            if(!QFileInfo::exists("badge-real.png")&&GetTickCount64()-start>2000)
                pass&=n.popup->grab().save("badge-real.png");
        }
        prior=visible;
        const auto age=GetTickCount64()-start;
        if(age<5310)return;
        const bool enabled=engine->prefs.gameBadge;
        if(!startChecked){
            pass&=(shown==(enabled?1:0))&&!visible&&
                (mode==Rule::ReplayOnly?engine->replay.only():engine->owned&&obs_frontend_recording_active());
            startChecked=true;
        }
        if(!requested&&mode!=Rule::Full){
            requested=true;engine->replay.save();
        }
        auto &card=engine->saveNotice.popup;
        if(card&&card->isVisible()){
            pass&=badge::protectedWindow((HWND)card->winId())&&engine->prefs.saveBadge;
            if(card->accessibleName()=="回放已保存"){
                clipSeen=true;pass&=QFileInfo(engine->replay.lastFile).size()>0;
                if(age>6560&&!QFileInfo::exists("receipt-live-clip.png"))pass&=card->grab().save("receipt-live-clip.png");
            }
            if(card->accessibleName()=="录像已保存"){
                fileSeen=true;pass&=QFileInfo(engine->rec.lastPath).size()>0;
                if(age>9110&&!QFileInfo::exists("receipt-live-full.png"))pass&=card->grab().save("receipt-live-full.png");
            }
        }
        if(!stopped&&age>7100){
            stopped=true;
            if(obs_frontend_recording_active())obs_frontend_recording_stop();
            else engine->replay.stop();
        }
        if(age<10350)return;
        timer->stop();
        pass&=clipSeen==(engine->prefs.saveBadge&&mode!=Rule::Full);
        pass&=fileSeen==(engine->prefs.saveBadge&&mode!=Rule::ReplayOnly);
        blog(LOG_INFO,"[Badge-QA] %s mode=%d count=%d dismissed=%d clip=%d file=%d",pass?"PASS":"FAIL",mode,shown,!visible,clipSeen,fileSeen);
        QTimer::singleShot(400,engine,[]{static_cast<QMainWindow*>(obs_frontend_get_main_window())->close();});
    });
    timer->start();
    });
}
extern "C" EXPORT bool obs_module_load(){
    if(!QFileInfo::exists("qa-portable-only")||!QFileInfo::exists("qa-notice-only")||!gameFixture())return false;
    if(!loadNoticeFixture())return false;
    obs_frontend_add_event_callback(verifyGame,nullptr);
    return true;
}
