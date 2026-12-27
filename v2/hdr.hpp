#pragma once
#include "output-policy.hpp"
#include <vector>
namespace bt {
inline bool otherVideoOutputs(){
    return obs_frontend_streaming_active()||obs_frontend_replay_buffer_active()||obs_frontend_virtualcam_active();
}
// Only inspect active inputs. Keep the OBS source mutex out of graphics and filter calls.
inline SignalInfo inspectSignal(){
    SignalInfo info;
    QList<Source*> sources;
    obs_enum_sources([](void *ctx,Source *s){
        if(obs_source_active(s)&&(obs_source_get_output_flags(s)&1u))
            if(auto ref=obs_source_get_ref(s))static_cast<QList<Source*>*>(ctx)->append(ref);
        return true;
    },&sources);
    for(auto s:sources){
        const char *raw=obs_source_get_unversioned_id(s);
        const QByteArray id=raw?raw:"";
        const bool desktop=id=="monitor_capture";
        const bool windows=desktop||id=="game_capture"||id=="window_capture";
        info.display|=desktop;
        // Prefer scRGB, high-precision SDR, extended-linear HDR, then ordinary SDR.
        // Ten-bit SDR game surfaces must not be classified as PQ.
        const int choices[]{3,1,2,0};
        obs_enter_graphics();
        int cs=obs_source_get_color_space(s,4,choices);
        obs_leave_graphics();
        if(windows){
            if(auto data=obs_source_get_settings(s)){
                info.forceSdr|=obs_data_get_bool(data,"force_sdr");
                if(desktop&&cs>=2){
                    auto monitor=obs_data_get_string(data,"monitor_id");
                    if(monitor)info.monitor=QString::fromUtf8(monitor);
                }
                obs_data_release(data);
            }
        }
        if(cs==2||cs==3){
            info.hdr=true;info.hdrCount++;info.windowsCapture|=windows;
            obs_source_enum_filters(s,[](Source*,Source *filter,void *ptr){
                auto name=obs_source_get_unversioned_id(filter);
                if(name&&strcmp(name,"hdr_tonemap_filter")==0&&obs_source_enabled(filter))
                    static_cast<SignalInfo*>(ptr)->filtered=true;
            },&info);
        }
        obs_source_release(s);
    }
    return info;
}
// Query Windows' per-output SDR white value, not panel peak brightness.
// No display mode, colour profile, slider or OBS profile setting is written here.
inline int windowsWhite(const QString &monitor,HWND target){
    QString device;
    if(monitor.isEmpty()&&target&&IsWindow(target)){
        MONITORINFOEXW mon{};mon.cbSize=sizeof(mon);
        if(GetMonitorInfoW(MonitorFromWindow(target,MONITOR_DEFAULTTONULL),&mon))
            device=QString::fromWCharArray(mon.szDevice);
    }
    UINT32 n=0,m=0;
    if(GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS,&n,&m)!=ERROR_SUCCESS||!n||n>128||m>1024)return 0;
    std::vector<DISPLAYCONFIG_PATH_INFO> paths(n);
    std::vector<DISPLAYCONFIG_MODE_INFO> modes(m);
    if(QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS,&n,paths.data(),&m,modes.data(),nullptr)!=ERROR_SUCCESS)return 0;
    int answer=0;
    for(UINT32 i=0;i<n;i++){
        auto &output=paths[i].targetInfo;
        auto &source=paths[i].sourceInfo;
        auto fill=[&](auto &req,int type){
            req.header={static_cast<DISPLAYCONFIG_DEVICE_INFO_TYPE>(type),sizeof(req),output.adapterId,output.id};
            return DisplayConfigGetDeviceInfo(&req.header)==ERROR_SUCCESS;
        };
        if(!monitor.isEmpty()){
            DISPLAYCONFIG_TARGET_DEVICE_NAME name{};
            if(!fill(name,DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_NAME)||
                monitor.compare(QString::fromWCharArray(name.monitorDevicePath),Qt::CaseInsensitive))continue;
        }else if(!device.isEmpty()){
            DISPLAYCONFIG_SOURCE_DEVICE_NAME name{};
            name.header={DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME,sizeof(name),source.adapterId,source.id};
            if(DisplayConfigGetDeviceInfo(&name.header)!=ERROR_SUCCESS||
               device.compare(QString::fromWCharArray(name.viewGdiDeviceName),Qt::CaseInsensitive))continue;
        } // With no window yet, only unambiguous active HDR readings are usable.
        // The newer status distinguishes Windows HDR from SDR wide colour.
        struct Modern {DISPLAYCONFIG_DEVICE_INFO_HEADER header;UINT32 flags,encoding,bits,mode;} modern{};
        if(fill(modern,15)){
            if(modern.mode!=2)continue;
        }else{
            DISPLAYCONFIG_GET_ADVANCED_COLOR_INFO legacy{};
            if(!fill(legacy,DISPLAYCONFIG_DEVICE_INFO_GET_ADVANCED_COLOR_INFO)||!legacy.advancedColorEnabled)continue;
        }
        DISPLAYCONFIG_SDR_WHITE_LEVEL level{};
        if(!fill(level,DISPLAYCONFIG_DEVICE_INFO_GET_SDR_WHITE_LEVEL))continue;
        int nits=qRound(level.SDRWhiteLevel*.08);
        if(nits<80||nits>480||(answer&&answer!=nits))return 0;
        answer=nits;
    }
    return answer;
}
struct HdrSession {
    Appearance prefs;
    float original=0,ours=0;
    bool running=false;
    HWND target=nullptr;
    DWORD pid=0;
    QElapsedTimer clock;
    qint64 next=0,nextWhite=0;
    int cachedWhite=0;
    QString lastMonitor;
    HMONITOR lastScreen=nullptr;
    void follow(const Window &candidate){
        if(!running||!candidate.hwnd||!candidate.pid)return;
        if(target!=candidate.hwnd||pid!=candidate.pid){
            target=candidate.hwnd;pid=candidate.pid;next=nextWhite=0;
        }
    }
    QString status;
    HWND validTarget()const{
        DWORD owner=0;
        return running&&target&&GetWindowThreadProcessId(target,&owner)&&owner==pid?target:nullptr;
    }
    float baseline(float current)const{
        return running&&ours&&std::abs(current-ours)<.1f?original:current;
    }
    void release(){
        if(ours&&std::abs(obs_get_video_sdr_white_level()-ours)<.1f){
            obs_set_video_levels(original,obs_get_video_hdr_nominal_peak_level());
            blog(LOG_INFO,"[Back2Time] HDR reference restored to %.1f nits.",double(original));
        }
        ours=0;
    }
    void finish(){release();running=false;status.clear();target=nullptr;pid=0;}
    void update(bool allowed){
        if(!running)return;
        if(ours&&std::abs(obs_get_video_sdr_white_level()-ours)>.1f){
            ours=0;running=false;status="已保留手动调整的参考白";return;
        }
        if(!allowed||otherVideoOutputs()){
            release();status="其他输出正在使用画面，沿用 OBS 色彩";next=0;return;
        }
        if(clock.elapsed()<next)return;
        next=clock.elapsed()+1800;
        VideoInfo vi{};
        if(!obs_get_video_info(&vi)||hdrTarget(vi)){finish();return;}
        auto signal=inspectSignal();
        target=validTarget();
        int white=0;
        if(signal.hdr&&signal.windowsCapture&&!signal.filtered&&signal.hdrCount==1&&!prefs.white){
            auto screen=target?MonitorFromWindow(target,MONITOR_DEFAULTTONULL):nullptr;
            if(clock.elapsed()>=nextWhite||signal.monitor!=lastMonitor||screen!=lastScreen){
                cachedWhite=windowsWhite(signal.monitor,target);
                lastMonitor=signal.monitor;lastScreen=screen;nextWhite=clock.elapsed()+8000;
            }
            white=cachedWhite;
        }else nextWhite=0;
        int wanted=chooseWhite(signal,prefs,white,original);
        if(!wanted){
            release();
            status=signal.filtered?"沿用来源的色调映射":signal.hdr?"沿用 OBS 自定义参考白":signal.forceSdr?"来源已强制 SDR":"当前来源为 SDR";
            return;
        }
        status=QString("HDR → SDR  ·  参考白 %1 尼特").arg(wanted);
        if(ours==wanted)return;
        const auto current=obs_get_video_sdr_white_level();
        if(!ours&&std::abs(current-original)>.1f){running=false;status="已保留手动调整的参考白";return;}
        if(std::abs(current-wanted)<.1f)return;
        obs_set_video_levels(float(wanted),obs_get_video_hdr_nominal_peak_level());
        ours=float(wanted);
        blog(LOG_INFO,"[Back2Time] HDR -> SDR, source confirmed. White %.1f -> %d nits (%s).",double(original),wanted,
             prefs.white?"manual":white?"display":"reference");
    }
    void begin(const Appearance &p,const VideoInfo &vi,const Window &win){
        finish();
        if(!p.hdr)return;
        if(hdrTarget(vi)){
            status="保留 HDR  ·  "+videoDescription(vi);
            blog(LOG_INFO,"[Back2Time] HDR native output, %s.",videoDescription(vi).toUtf8().constData());return;
        }
        prefs=p;target=win.hwnd;pid=win.pid;running=true;
        original=obs_get_video_sdr_white_level();clock.start();next=nextWhite=0;
        update(!obs_frontend_recording_active());
    }
};
}
