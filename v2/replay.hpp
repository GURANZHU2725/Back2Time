#pragma once
#include "record.hpp"
#include <atomic>

namespace bt {
// Private OBS replay output. Never start, save or stop the user's own buffer.
class Replay : public QObject, public QAbstractNativeEventFilter {
    Output *out=nullptr;
    std::atomic<bool> written{false};
    bool stopping=false;
    bool fallback=false;
    bool mp4Compatible()const{
        if(!out)return false;
        auto codec=[](Encoder *enc){
            auto id=enc?obs_encoder_get_codec(enc):nullptr;
            return id?QByteArray(id):QByteArray();
        };
        QList<QByteArray> audio;
        for(int i=0;i<6;i++)if(auto track=obs_output_get_audio_encoder(out,i))audio<<codec(track);
        return canReplayMp4(codec(obs_output_get_video_encoder(out)),audio);
    }
    qint64 pendingAt=-1,stopAt=-1;
    int lastSecond=-1;
    VideoInfo videoInfo{};
    QElapsedTimer elapsed;
    HWND mainWindow=nullptr;
    ATOM keyId=0;
    UINT key=0,mods=0;
    QPointer<QPushButton> badge;
    static void onSaved(void *ctx,CallData*){
        // The muxer signals on a worker thread. All OBS and Qt UI work stays
        // in the main thread, including output teardown and path inspection.
        static_cast<Replay*>(ctx)->written.store(true);
    }
    void bindKey(){
        if(rule.shortcut==4)return;
        key=rule.shortcut==3?VK_F9:VK_F10;
        mods=rule.shortcut==1?(MOD_CONTROL|MOD_SHIFT):rule.shortcut==2?MOD_ALT:(MOD_CONTROL|MOD_ALT);
        mainWindow=(HWND)obs_frontend_get_main_window_handle();
        keyId=GlobalAddAtomW(L"Back2Time.2.1.SaveReplay");
        if(keyId&&mainWindow&&RegisterHotKey(mainWindow,keyId,mods|MOD_NOREPEAT,key)){
            qApp->installNativeEventFilter(this);
            blog(LOG_INFO,"[Back2Time] Replay shortcut registered.");
        }else{
            if(keyId)GlobalDeleteAtom(keyId);
            keyId=0;
        }
    }
    void unbind(){
        if(keyId){
            qApp->removeNativeEventFilter(this);
            UnregisterHotKey(mainWindow,keyId);
            GlobalDeleteAtom(keyId);keyId=0;
        }
        if(badge){badge->hide();badge->deleteLater();badge=nullptr;}
    }
    void updateBadge(){
        if(!badge)return;
        auto t=seconds();
        if(t==lastSecond)return;
        lastSecond=t;
        badge->setText(saving()?"正在导出回放…":QString("回放  %1  ·  保存片段").arg(timeLabel(t)));
    }
    void cleanup(){
        unbind();
        if(!out)return;
        signal_handler_disconnect(obs_output_get_signal_handler(out),"saved",onSaved,this);
        obs_output_release(out);out=nullptr;
        stopping=false;pendingAt=stopAt=-1;lastSecond=-1;written.store(false);
    }
    void finishSave(){
        CallData data{};const char *path=nullptr;QString saved;
        if(proc_handler_call(obs_output_get_proc_handler(out),"get_last_replay",&data)
            &&calldata_get_string(&data,"path",&path)&&path)saved=QString::fromUtf8(path);
        bfree(data.stack);pendingAt=-1;lastSecond=-1;
        if(!saved.isEmpty()&&saved!=lastFile&&QFileInfo(saved).isFile()&&QFileInfo(saved).size()>0){
            blog(LOG_INFO,"[Back2Time] Replay saved and verified.");
            lastFile=saved;
            notify((fallback?"回放已用 MKV 保留全部音轨  ·  ":"已保存回放  ·  ")+QDir::toNativeSeparators(saved),false);
            if(confirmed)confirmed(saved);
        }else notify("回放导出没有生成有效文件，请检查磁盘空间",true);
    }
    void beginStop(){
        if(stopAt>=0||!out)return;
        stopAt=elapsed.elapsed();
        if(obs_output_active(out))obs_output_stop(out);
    }
public:
    Rule rule;
    QString folder,lastFile;
    std::function<void(QString,bool)> notify;
    std::function<void(QString)> confirmed;
    bool preferMkv=true;
    bool useMkv()const{return preferMkv||(out&&!mp4Compatible());}
    bool busy()const{return out!=nullptr;}
    bool live()const{return out&&!stopping&&obs_output_active(out);}
    bool only()const{return live()&&rule.mode==Rule::ReplayOnly;}
    bool saving()const{return pendingAt>=0;}
    bool keyAvailable()const{return keyId!=0;}
    int seconds()const{
        if(!live()||!videoInfo.num)return 0;
        qint64 frames=obs_output_get_total_frames(out);
        return qBound(0,int(frames*videoInfo.den/videoInfo.num),rule.seconds);
    }
    bool nativeEventFilter(const QByteArray &type,void *raw,qintptr *result)override{
        if(type!="windows_generic_MSG"&&type!="windows_dispatcher_MSG")return false;
        auto m=static_cast<MSG*>(raw);
        if(!keyId||m->hwnd!=mainWindow||m->message!=WM_HOTKEY||m->wParam!=keyId||
           HIWORD(m->lParam)!=key||LOWORD(m->lParam)!=mods)return false;
        blog(LOG_INFO,"[Back2Time] Replay shortcut received.");
        save();
        if(result)*result=0;
        return true;
    }
    QString start(const Rule &r,const QString &base,bool steady=false){
        if(out)return "先前的回放还在结束";
        if(r.mode==Rule::Full||r.seconds<5||r.seconds>1800)return "请选择回放时长";
        rule=r;folder=replayDirectory(base);
        lastFile.clear();
        Data cfg;
        obs_data_set_string(cfg,"directory",folder.toUtf8().constData());
        obs_data_set_string(cfg,"extension","mkv");
        obs_data_set_int(cfg,"max_time_sec",r.seconds);
        obs_data_set_int(cfg,"max_size_mb",replayLimitMB());
        obs_data_set_string(cfg,"format","Replay %CCYY-%MM-%DD %hh-%mm-%ss");
        obs_data_set_bool(cfg,"allow_spaces",true);
        out=obs_output_create("replay_buffer","Back2Time Replay",cfg,nullptr);
        if(!out)return "OBS 回放模块不可用，请检查 obs-ffmpeg";
        signal_handler_connect(obs_output_get_signal_handler(out),"saved",onSaved,this);
        if(r.mode==Rule::ReplayOnly){
            auto err=Recorder::attach(out,r,"mkv",1,steady);
            if(!err.isEmpty()){cleanup();return err;}
        }else{
            auto file=obs_frontend_get_recording_output();
            auto video=file?obs_output_get_video_encoder(file):nullptr;
            if(!video||!obs_output_get_audio_encoder(file,0)){
                if(file)obs_output_release(file);
                cleanup();return "当前录制格式无法共享编码器，回放未启动";
            }
            obs_output_set_video_encoder(out,video);
            for(int i=0;i<6;i++)if(auto audio=obs_output_get_audio_encoder(file,i))
                obs_output_set_audio_encoder(out,audio,i);
            obs_output_release(file);
        }
        if(!obs_output_start(out)){cleanup();return "回放启动失败，请检查录制编码器和 OBS 日志";}
        obs_get_video_info(&videoInfo);
        elapsed.restart();bindKey();
        auto main=static_cast<QMainWindow*>(obs_frontend_get_main_window());
        if(main&&main->statusBar()){
            badge=new QPushButton(main->statusBar());badge->setObjectName("b2tSaveReplay");
            badge->setCursor(Qt::PointingHandCursor);
            badge->setStyleSheet("QPushButton{background:#1C403B;color:#82EACE;border-radius:5px;padding:2px 9px;font-size:12px;}QPushButton:hover{background:#265B4F;}");
            badge->setToolTip(keyId?"保存最近的画面  ·  "+shortcutNames[r.shortcut]:"点击保存最近的画面");
            main->statusBar()->addPermanentWidget(badge);
            connect(badge,&QPushButton::clicked,this,[this]{save();});
            updateBadge();
        }
        blog(LOG_INFO,"[Back2Time] Replay ready: %s, %d seconds, %d MiB cap.",
             r.mode==Rule::ReplayOnly?"only":"shared",r.seconds,replayLimitMB());
        if(!keyId&&r.shortcut!=4)notify("快捷键被占用，请点击 OBS 底部的「保存片段」",true);
        else notify(QString("回放已开启  ·  ")+(keyId?shortcutNames[r.shortcut]:"点下方按钮")+" 保存最近 "+timeLabel(r.seconds),false);
        return {};
    }
    void save(){
        if(!live()){notify("当前没有正在缓存的应用",false);return;}
        if(saving()){notify("上一段回放正在保存，请稍候",false);return;}
        if(obs_encoder_paused(obs_output_get_video_encoder(out))){notify("录制已暂停，请先恢复录制",false);return;}
        if(obs_output_get_total_frames(out)<1){notify("正在等待第一个关键帧，请稍后保存",false);return;}
        if(folder.isEmpty()||!QDir().mkpath(folder)){notify("无法创建即刻回放目录",true);return;}
        Data settings;
        QString name=safeName(rule.label()).replace('%','_')+" 回放 "+QDateTime::currentDateTime().toString("yyyy-MM-dd HH-mm-ss-zzz");
        const bool mkv=useMkv();
        fallback=!preferMkv&&mkv;
        const QString extension=mkv?"mkv":"mp4";
        if(QFileInfo::exists(QDir(folder).filePath(name+"."+extension)))name+=" "+uid().left(8);
        obs_data_set_string(settings,"extension",mkv?"mkv":"mp4");
        // A replay-only rule may change location while retaining its unsaved buffer.
        obs_data_set_string(settings,"directory",folder.toUtf8().constData());
        obs_data_set_string(settings,"format",name.toUtf8().constData());
        obs_output_update(out,settings);
        CallData data{};
        bool sent=proc_handler_call(obs_output_get_proc_handler(out),"save",&data);
        bfree(data.stack);
        if(!sent){notify("当前 OBS 无法保存回放",true);return;}
        pendingAt=elapsed.elapsed();lastSecond=-1;updateBadge();
        notify("正在保存回放…",false);
    }
    void stop(){
        if(!out||stopping)return;
        stopping=true;unbind();
        if(!saving())beginStop();
    }
    void poll(){
        if(!out)return;
        if(written.exchange(false))finishSave();
        if(saving()&&elapsed.elapsed()-pendingAt>30000){
            pendingAt=-1;lastSecond=-1;notify("回放保存超时，请检查目录与磁盘空间",true);
        }
        if(!obs_output_active(out)){
            if(!stopping)notify("回放输出意外停止，请检查编码器",true);
            if(!saving()){
                cleanup();
                blog(LOG_INFO,"[Back2Time] Replay stopped.");
            }
            return;
        }
        if(stopping&&!saving()){
            beginStop();
            if(elapsed.elapsed()-stopAt>7000){obs_output_force_stop(out);stopAt=elapsed.elapsed();}
        }else updateBadge();
    }
    void shutdown(){
        if(!out)return;
        stop();
        for(int i=0;saving()&&i<120;i++){
            if(written.load())break;
            Sleep(10);
        }
        // The replay muxer consumes the stop request on the next packet.
        // Retain the output until that callback has detached the encoders.
        if(obs_output_active(out)){
            obs_output_force_stop(out);
            for(int i=0;i<150&&obs_output_active(out);i++)Sleep(10);
            if(obs_output_active(out))obs_output_end_data_capture(out);
        }
        cleanup();
    }
};
}
