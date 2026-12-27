#pragma once
#include "replay.hpp"
#include "vision.hpp"
#include "game-badge.hpp"
#include "record-receipt.hpp"
namespace bt {
inline void logInfo(const char *msg){blog(LOG_INFO,"[Back2Time] %s",msg);}
struct Engine : QObject {
    Settings cfg;
    Appearance prefs;
    QString file,status="自动录制已关闭",active,notice;
    Recorder rec;
    Replay replay;
    GameNotice gameNotice;
    SaveNotice saveNotice;
    RecordingWatch recordingWatch;
    Rule session;
    QString sessionGroup;
    Snapshot snapshot;
    QSet<QString> latched;
    QHash<QString,int> misses;
    QHash<QString,QString> groups;
    QTimer tick;
    QElapsedTimer clock;
    qint64 absent=-1,nextScan=0,startTime=-1,noticeUntil=0,lastAi=-60000;
    bool ending=false,requesting=false,owned=false,pending=false,otherStarting=false,stopIssued=false;
    bool watchUI=false;
    qint64 otherStartAt=0;
    std::future<Snapshot> scanner;
    std::future<Verdict> net;
    QString queried,queryToken;
    int revision=0,queryRevision=0;
    struct Cached { qint64 when; QString token; Verdict answer; };
    QHash<QString,Cached> cache;
    std::function<void()> refresh;
    std::function<void(QByteArray)> testCallback;
    std::future<Verdict> keyTest;
    explicit Engine(QString path):file(path){
        replay.notify=[this](QString msg,bool error){message(msg,error);};
        replay.confirmed=[this](QString path){saved(path,true);};
        cfg=Settings::load(file);preferences(Appearance::load(file));clock.start();
        status=cfg.enabled?"正在检测应用":"自动录制已关闭";
        connect(&tick,&QTimer::timeout,this,[this]{poll();});
        tick.start(200);
        logInfo(cfg.enabled?"Ready. Automatic recording on.":"Ready. Automatic recording off.");
        if(cfg.enabled)logInfo("Detector enabled.");
    }
    void preferences(const Appearance &value){
        prefs=value;replay.preferMkv=value.replayMkv;
        if(!prefs.hdr)rec.hdr.finish();
        if(!prefs.saveBadge)saveNotice.dismiss();
        if(!prefs.gameBadge)gameNotice.reset();
    }
    void saved(const QString &path,bool clip){
        if(ending||path.isEmpty())return;
        auto item=badge::Receipt::fromFile(path,clip);
        if(!item.valid())return;
        if(!clip)message("录像已保存  ·  "+QDir::toNativeSeparators(path));
        blog(LOG_INFO,"[Back2Time] Save verified: %s.",clip?"replay":"recording");
        if(!prefs.saveBadge)return;
        gameNotice.reset();
        const bool visible=saveNotice.show(item,prefs,snapshot.match(session));
        blog(LOG_INFO,"[Back2Time] Save receipt: %s.",visible?"excluded":"status only");
    }
    void message(QString text,bool error=false){
        notice=text;noticeUntil=clock.elapsed()+12000;
        if(error)blog(LOG_WARNING,"[Back2Time] %s",text.toUtf8().constData());
        QTimer::singleShot(50,this,[text]{
            auto main=static_cast<QMainWindow*>(obs_frontend_get_main_window());
            if(main&&main->statusBar())main->statusBar()->showMessage("Back2Time   ·   "+text,10000);
        });
    }
    QString summary()const{
        if(clock.elapsed()<noticeUntil)return notice;
        if(!active.isEmpty()&&!rec.hdr.status.isEmpty())return status+"   ·   "+rec.hdr.status;
        return status;
    }
    const Rule *find(const QString &id)const{
        for(const auto &r:cfg.rules)if(r.id==id)return &r;
        return nullptr;
    }
    bool apply(const Settings &next){
        if(!next.save(file))return false;
        if(!next.enabled||!cfg.enabled)latched.clear();
        else for(auto &r:next.rules){
            auto old=find(r.id);
            if(!old||old->exe!=r.exe||old->title!=r.title||old->front!=r.front||
               old->enabled!=r.enabled||old->ai!=r.ai||old->prompt!=r.prompt)latched.remove(r.id);
        }
        revision++;cache.clear();groups.clear();misses.clear();absent=-1;noticeUntil=0;
        cfg=next;nextScan=0;
        auto r=find(active);
        if(!cfg.enabled||!r||!r->enabled){
            gameNotice.reset();replay.stop();owned=false;pending=false;active.clear();
        }else if(replay.only()){
            // Changing just the destination must not throw away an unsaved clip.
            auto pathsOnly=session;
            pathsOnly.folder=r->folder;pathsOnly.separateFolder=r->separateFolder;
            pathsOnly.organize=r->organize;
            if(pathsOnly.json()!=r->json()){
                gameNotice.reset();replay.stop();latched.remove(active);active.clear();
            }else{
                session=*r;replay.rule=*r;
                rec.base=recordingDirectory(*r,cfg.sharedFolder,obsFolder(),sessionGroup);
                replay.folder=replayDirectory(rec.base);
            }
        }else if(owned&&session.mode==Rule::Both&&r->mode!=Rule::Both){
            replay.stop();
        }
        status=cfg.enabled?"正在检测应用":"自动录制已关闭";
        return true;
    }
    void event(obs_frontend_event e){
        // A recording started by the user is independent of a private buffer.
        if(replay.only())return;
        if(e==OBS_FRONTEND_EVENT_RECORDING_STARTING){
            otherStarting=!requesting;otherStartAt=clock.elapsed();
            if(!requesting){owned=pending=false;active.clear();}
        }else if(e==OBS_FRONTEND_EVENT_RECORDING_STARTED){
            otherStarting=false;
            owned=pending;pending=false;stopIssued=false;
            if(owned){
                recordingWatch.start();
                logInfo("Plugin recording started.");
                // Subscribe before the first keyframe reaches the file muxer.
                // A poll delay here can lose the first GOP of a long-GOP preset.
                if(session.mode==Rule::Both){
                    auto err=replay.start(session,rec.base,prefs.matchCanvas);
                    if(!err.isEmpty())message(err+"。完整录制继续进行",true);
                }
            }
            else active.clear();
        }else if(e==OBS_FRONTEND_EVENT_RECORDING_STOPPING){
            gameNotice.reset();stopIssued=true;replay.stop();
        }
        else if(e==OBS_FRONTEND_EVENT_RECORDING_STOPPED){
            gameNotice.reset();replay.stop();
            if(owned&&!active.isEmpty()){
                auto path=recordingWatch.close(rec);
                if(!path.isEmpty())saved(path,false);
                else message("未确认录像保存成功，请检查 OBS 输出记录",true);
            }else recordingWatch.detach();
            active.clear();owned=pending=stopIssued=otherStarting=false;absent=-1;
            if(!requesting&&!replay.busy())rec.cleanup();
        }
    }
    template<class T> static bool done(std::future<T>&f){
        return f.valid()&&f.wait_for(std::chrono::seconds(0))==std::future_status::ready;
    }
    void poll(){
        if(ending||requesting)return;
        qint64 now=clock.elapsed();
        saveNotice.poll();
        replay.poll();
        if(rec.hdr.running){
            if(!owned&&!pending&&!replay.busy())rec.hdr.finish();
            else rec.hdr.update(owned||!obs_frontend_recording_active());
        }
        if(!owned&&!pending&&!active.isEmpty()&&session.mode==Rule::ReplayOnly&&!replay.live()){
            active.clear();absent=-1;
        }
        if(done(keyTest)){
            auto answer=keyTest.get();
            if(testCallback)testCallback(answer.error.toUtf8());
            testCallback={};
        }
        if(done(net)){
            auto answer=net.get();
            if(queryRevision==revision){
                cache.insert(queried,{now,queryToken,answer});
                if(!answer.error.isEmpty())message(answer.error,true);
            }
        }
        if(pending&&!obs_frontend_recording_active()&&now-startTime>12000){
            pending=false;active.clear();message("OBS 没有启动，请检查输出设置",true);
        }
        if(otherStarting&&now-otherStartAt>15000)otherStarting=false;
        if(!pending&&!owned&&!replay.busy()&&!obs_frontend_recording_active()&&rec.busy())rec.cleanup();
        if(done(scanner)){
            snapshot=scanner.get();
            if(rec.hdr.running&&snapshot.ok&&!active.isEmpty())rec.hdr.follow(snapshot.match(session));
            if(cfg.enabled&&snapshot.ok)process(now);
            if(refresh)refresh();
        }
        if(gameNotice.armed||gameNotice.popup){
            if(!cfg.enabled||active!=session.id||stopIssued)gameNotice.reset();
            else if(!pending){
                const bool ready=session.mode==Rule::ReplayOnly?replay.only():owned&&obs_frontend_recording_active();
                gameNotice.update(file,session,snapshot,groups.value(session.id),ready,replay.live(),now-startTime);
            }
        }
        if((cfg.enabled||watchUI)&&now>=nextScan&&!scanner.valid()){
            nextScan=now+900;
            scanner=std::async(std::launch::async,[]{return Snapshot::take();});
        }
    }
    void process(qint64 now){
        const bool recording=obs_frontend_recording_active();
        const bool only=replay.only();
        bool external=recording&&!owned&&!only;
        const Rule *winner=nullptr;bool front=false,recognized=false,waiting=false;
        for(auto &r:std::as_const(cfg.rules)){
            if(!r.enabled)continue;
            auto w=snapshot.match(r);
            bool present=w.pid;
            QString group=r.group(w.title);
            if(!present){
                if(++misses[r.id]>=2){latched.remove(r.id);cache.remove(r.id);}
            }else{
                misses[r.id]=0;
                if(r.ai && ((!recording&&!only)||active==r.id)&&!external){
                    if(cfg.key.isEmpty())continue;
                    auto it=cache.constFind(r.id);
                    bool valid=it!=cache.cend() && it->token==w.token() && now-it->when<30000;
                    if(!valid){
                        waiting=true;
                        if(!net.valid()&&now-lastAi>=10000&&(!latched.contains(r.id)||active==r.id)){
                            queried=r.id;queryToken=w.token();queryRevision=revision;lastAi=now;
                            net=std::async(std::launch::async,request,protect(cfg.key,true),r,w);
                        }
                        present=active==r.id&&it!=cache.cend()&&it->token==w.token()&&it->answer.yes&&now-it->when<45000;
                    }else{
                        if(r.category.isEmpty()&&it->answer.error.isEmpty())group=it->answer.category;
                        present=it->answer.yes;
                        if(!present&&it->answer.error.isEmpty())latched.remove(r.id);
                    }
                }
            }
            groups[r.id]=group;
            if(!present)continue;
            if(active==r.id)recognized=true;
            if(external||otherStarting){latched.insert(r.id);continue;}
            if(latched.contains(r.id))continue;
            if(!winner||(w.foreground&&!front)){winner=&r;front=w.foreground;}
        }
        if(owned||pending||only){
            auto r=find(active);if(!r)return;
            status=(pending?"正在启动  ·  ":only?"正在缓存  ·  ":replay.live()?"录制与回放  ·  ":"正在录制  ·  ")+r->label();
            if(recognized)absent=-1;
            else if(only||(owned&&r->stop&&recording&&!stopIssued)){
                if(absent<0)absent=now;
                auto delta=r->delay*1000-(now-absent);
                status=QString("目标已离开，%1 秒后%2").arg((delta+999)/1000).arg(only?"停止缓存":"停录");
                if(delta<=0){
                    if(only){
                        logInfo("Target absent. Stopping private replay.");
                        replay.stop();active.clear();absent=-1;return;
                    }
                    stopIssued=true;logInfo("Target absent. Stopping plugin recording.");
                    obs_frontend_recording_stop();
                }
            }
            return;
        }
        if(external||otherStarting||stopIssued){status="OBS 正在录制或切换输出";return;}
        if(rec.busy()||replay.busy()){status="等待 OBS 释放视频输出";return;}
        status=waiting?"正在等待 DeepSeek 判断":"正在检测应用";
        if(!winner)return;
        Rule chosen=*winner;
        session=chosen;sessionGroup=groups.value(chosen.id);
        latched.insert(chosen.id);active=chosen.id;absent=-1;pending=true;requesting=true;
        startTime=now;noticeUntil=0;
        logInfo("Target detected. Requesting recording.");
        QElapsedTimer timer;timer.start();
        QString err=rec.start(chosen,sessionGroup,cfg.sharedFolder,prefs,snapshot.match(chosen));
        if(chosen.mode==Rule::ReplayOnly){
            pending=false;
            if(err.isEmpty())err=replay.start(chosen,rec.base,prefs.matchCanvas);
        }
        blog(LOG_INFO,"[Back2Time] Start request: %lld ms.",timer.elapsed());
        requesting=false;
        if(err.isEmpty()&&active==chosen.id){
            saveNotice.dismiss();gameNotice.arm(chosen,groups.value(chosen.id));
        }
        if(!err.isEmpty()){
            owned=pending=false;active.clear();rec.cleanup();message(err,true);
        }
    }
    void shutdown(){
        ending=true;tick.stop();refresh={};testCallback={};
        gameNotice.reset();saveNotice.dismiss();recordingWatch.detach();replay.shutdown();
        if(scanner.valid())scanner.wait();
        if(net.valid())net.wait();
        if(keyTest.valid())keyTest.wait();
        rec.cleanup(true);
    }
};
}
