#pragma once
#include "hdr.hpp"
#include <cmath>
namespace bt {
inline QString value(Config *cfg,const char *section,const char *key){
    auto raw=config_get_string(cfg,section,key);return raw?QString::fromUtf8(raw):QString();
}
inline bool advanced(Config *cfg){return !value(cfg,"Output","Mode").compare("Advanced",Qt::CaseInsensitive);}
inline QString obsFolder(){
    auto cfg=obs_frontend_get_profile_config();
    return advanced(cfg)?value(cfg,"AdvOut","RecFilePath"):value(cfg,"SimpleOutput","FilePath");
}
inline QString formatCaption(int mode,bool mkv=true){
    const QString clip=mkv?"回放 MKV":"回放 MP4";
    if(mode==Rule::ReplayOnly)return clip;
    auto cfg=obs_frontend_get_profile_config();
    const bool adv=cfg&&advanced(cfg);
    const char *section=adv?"AdvOut":"SimpleOutput";
    QString ext=cfg?value(cfg,section,"RecFormat2").section('_',-1).toUpper():QString();
    if(!cfg||(!adv&&value(cfg,section,"RecQuality")=="Lossless")||
       (adv&&value(cfg,section,"RecType")=="FFmpeg")||config_get_bool(cfg,"Video","AutoRemux")||
       !QStringList{"MKV","MP4","MOV","FLV","TS","M3U8"}.contains(ext))ext="跟随 OBS";
    return "全程 "+ext+(mode==Rule::Both?"  ·  "+clip:"");
}
// Keep the estimator and the encoder on the same track selection and rates.
inline int recordingTracks(Config *cfg,bool adv,const QString &ext){
    int mask=int(config_get_uint(cfg,adv?"AdvOut":"SimpleOutput","RecTracks"))&63;
    if(!mask)mask=1;
    if(!adv&&value(cfg,"SimpleOutput","RecQuality")=="Stream")mask=1;
    if(ext=="flv")mask=adv?1<<qBound(0,int(config_get_uint(cfg,"AdvOut","FLVTrack"))-1,5):1;
    return mask;
}
inline int recordingAudioKbps(Config *cfg,bool adv,int index){
    return adv?int(config_get_uint(cfg,"AdvOut",("Track"+QByteArray::number(index+1)+"Bitrate").constData())):
               int(config_get_uint(cfg,"SimpleOutput","ABitrate"));
}
struct TemporaryValue {
    Config *cfg;const char *section,*key;bool existed;QByteArray previous;
    TemporaryValue(Config *c,const char *s,const char *k,QByteArray updated):cfg(c),section(s),key(k),
        existed(config_has_user_value(c,s,k)),previous(value(c,s,k).toUtf8()){
        config_set_string(cfg,section,key,updated.constData());
    }
    ~TemporaryValue(){
        if(existed)config_set_string(cfg,section,key,previous.constData());
        else config_remove_value(cfg,section,key);
    }
};
struct Data {
    obs_data_t *p=obs_data_create();
    ~Data(){if(p)obs_data_release(p);}
    operator obs_data_t*()const{return p;}
};
struct Enc {
    Encoder *p=nullptr;
    ~Enc(){if(p)obs_encoder_release(p);}
    operator Encoder*()const{return p;}
};
inline Encoder *profileEncoder(bool adv){
    auto enc=obs_get_encoder_by_name(adv?"advanced_video_recording":"simple_video_recording");
    return enc?enc:obs_get_encoder_by_name(adv?"advanced_video_stream":"simple_video_stream");
}
inline QByteArray profileCodec(){
    auto cfg=obs_frontend_get_profile_config();
    if(!cfg)return {};
    Enc video{profileEncoder(advanced(cfg))};
    auto id=video.p?obs_encoder_get_codec(video):nullptr;
    return id?QByteArray(id):QByteArray();
}
struct Recorder {
    Output *out=nullptr;
    Encoder *oldVideo=nullptr,*oldAudio[6]{};
    obs_data_t *oldData=nullptr;
    bool changedVideo=false;
    HdrSession hdr;
    QString lastPath,base;
    qint64 openedAt=0;
    bool busy()const{return out||changedVideo||hdr.running||!hdr.status.isEmpty();}
    void cleanup(bool exiting=false){
        if(out){
            if(!exiting && obs_output_active(out))return;
            if(!exiting && oldData){
                obs_output_set_video_encoder(out,oldVideo);
                for(int i=0;i<6;i++){
                    if(oldAudio[i]||obs_output_get_audio_encoder(out,i))
                        obs_output_set_audio_encoder(out,oldAudio[i],i);
                }
                Data live{obs_output_get_settings(out)};
                obs_data_clear(live);
                obs_output_update(out,oldData);
            }
            if(oldVideo)obs_encoder_release(oldVideo);
            for(auto &a:oldAudio){if(a)obs_encoder_release(a);a=nullptr;}
            if(oldData)obs_data_release(oldData);
            obs_output_release(out);oldData=nullptr;out=nullptr;oldVideo=nullptr;
        }
        hdr.finish();
        if(changedVideo&&(exiting||!obs_video_active())){
            changedVideo=false;
            if(!exiting)obs_frontend_reset_video();
        }
    }
    static QString attach(Output *dest,const Rule &r,const QString &ext,uint32_t divisor=1,bool steady=false){
        auto cfg=obs_frontend_get_profile_config();
        bool adv=advanced(cfg);
        Enc original{profileEncoder(adv)};
        if(!original.p)return "找不到 OBS 录制编码器";
        QByteArray id=obs_encoder_get_id(original);
        Data settings,source{obs_encoder_get_settings(original)};
        obs_data_apply(settings,source);
        if(r.kbps){
            obs_data_set_string(settings,"rate_control","CBR");
            obs_data_set_int(settings,"bitrate",r.kbps);
            obs_data_set_int(settings,"max_bitrate",r.kbps);
            obs_data_set_bool(settings,"use_bufsize",false);
        }else if(!adv){
            // Simple Output initializes these settings lazily on recording.
            auto quality=value(cfg,"SimpleOutput","RecQuality");
            if(quality=="Stream"){
                obs_data_set_string(settings,"rate_control","CBR");
                auto bitrate=config_get_uint(cfg,"SimpleOutput","VBitrate");
                if(bitrate)obs_data_set_int(settings,"bitrate",bitrate);
            }else if(quality=="Lossless"){
                return "只回放需要有损录制编码器";
            }else if(id=="obs_x264"||id.contains("nvenc")){
                double w=double(config_get_uint(cfg,"Video","OutputCX")),h=double(config_get_uint(cfg,"Video","OutputCY"));
                int q=(quality=="HQ"?16:23)-int(10.0*(1.0-qMin(1.0,std::hypot(w,h)/2000.0)));
                bool x264=id=="obs_x264";
                obs_data_set_string(settings,"rate_control",x264?"CRF":"CQP");
                obs_data_set_int(settings,x264?"crf":"cqp",q);
            }
        }
        if(id=="obs_x264"&&!adv)obs_data_set_string(settings,"preset","veryfast");
        if(steady&&id.startsWith("obs_nvenc_")){
            // These settings only belong to our temporary encoder. The
            // streaming/recording encoder, its JSON and quality profile are untouched.
            obs_data_set_bool(settings,"lookahead",false);
            obs_data_set_string(settings,"multipass","disabled");
            blog(LOG_INFO,"[Back2Time] Smooth NVENC: single pass, lookahead off.");
        }
        if(r.mode!=Rule::Full)obs_data_set_int(settings,"keyint_sec",1);
        Enc video{obs_video_encoder_create(id.constData(),"Back2Time Video",settings,nullptr)};
        if(!video.p)return "无法创建专用编码器";
        obs_encoder_set_video(video,obs_get_video());
        if(divisor>1&&!obs_encoder_set_frame_rate_divisor(video,divisor))
            return "专用编码器不支持这组帧率，请选择跟随 OBS";
        int mask=recordingTracks(cfg,adv,ext);
        std::array<Enc,6> tracks;
        int count=0;
        for(int i=0;i<6;i++)if(mask&(1<<i)){
            QByteArray key=adv?"adv_record_audio_":value(cfg,"SimpleOutput","RecAudioEncoder")=="opus"?"simple_opus_recording":"simple_aac_recording";
            Enc baseAudio{obs_get_encoder_by_name((key+QByteArray::number(i)).constData())};
            QByteArray codec=baseAudio.p?obs_encoder_get_id(baseAudio):"ffmpeg_aac";
            Data audio;
            if(baseAudio.p){Data originalSettings{obs_encoder_get_settings(baseAudio)};obs_data_apply(audio,originalSettings);}
            int rate=recordingAudioKbps(cfg,adv,i);
            if(rate)obs_data_set_int(audio,"bitrate",rate);
            QByteArray label=adv?value(cfg,"AdvOut",("Track"+QByteArray::number(i+1)+"Name").constData()).toUtf8():QByteArray();
            if(label.isEmpty())label="Back2Time Audio "+QByteArray::number(i+1);
            auto &track=tracks[count++];
            track.p=obs_audio_encoder_create(codec.constData(),label.constData(),audio,i,nullptr);
            if(!track.p)return "无法配置音轨，已取消本次录制";
            obs_encoder_set_audio(track.p,obs_get_audio());
        }
        obs_output_set_video_encoder(dest,video);
        for(int i=0;i<6;i++)if(i<count||obs_output_get_audio_encoder(dest,i))
            obs_output_set_audio_encoder(dest,tracks[i].p,i);
        VideoInfo vi{};obs_get_video_info(&vi);
        blog(LOG_INFO,"[Back2Time] Dedicated %s %s %d kbps, fps %u/%u, %d audio track(s)",id.constData(),
            r.kbps?"CBR":"profile",r.kbps,vi.num,vi.den*divisor,count);
        return {};
    }
    // Call on the OBS UI thread. Temporary config values are restored before
    // returning to the event loop. No profile or encoder file is rewritten.
    QString start(const Rule &r,const QString &group,const QString &shared,const Appearance &prefs,const Window &win){
        QElapsedTimer timer;timer.start();lastPath.clear();openedAt=QDateTime::currentMSecsSinceEpoch();
        auto cfg=obs_frontend_get_profile_config();
        bool adv=advanced(cfg);
        if(adv && value(cfg,"AdvOut","RecType").compare("Standard",Qt::CaseInsensitive)!=0 &&
           !value(cfg,"AdvOut","RecType").isEmpty())return "请在 OBS 输出中选择标准录制类型";
        base=recordingDirectory(r,shared,obsFolder(),group);
        if(base.isEmpty())return "请先指定有效的录像目录";
        if(!QDir().mkpath(base))return "无法创建录像目录";
        QTemporaryFile test(QDir(base).filePath(".b2t-XXXXXX"));
        if(!test.open())return "录像目录不可写";
        test.close();test.remove();
        QStorageInfo disk(base);
        if(disk.isValid()&&disk.bytesAvailable()<128ll*1024*1024)return "录像磁盘可用空间不足";
        VideoInfo vi{};
        if(!obs_get_video_info(&vi)||!vi.den)return "获取视频格式失败";
        auto profile=value(cfg,adv?"AdvOut":"SimpleOutput","RecFormat2");
        const bool hybrid=profile=="hybrid_mp4"||profile=="hybrid_mov";
        auto plan=framePlan(vi,r,hybrid,prefs.matchCanvas);
        const bool convert=prefs.hdr&&hdrTarget(vi)&&convertTo709(vi,prefs,profileCodec());
        if(plan.reset||convert){
            if(obs_video_active()||otherVideoOutputs())return "其他输出占用画面，无法切换视频格式";
            std::optional<TemporaryValue> type,fps,fmt,cs,range;
            if(plan.reset){
                type.emplace(cfg,"Video","FPSType","1");
                fps.emplace(cfg,"Video","FPSInt",QByteArray::number(plan.reset));
            }
            if(convert){
                fmt.emplace(cfg,"Video","ColorFormat","NV12");
                cs.emplace(cfg,"Video","ColorSpace","709");
                range.emplace(cfg,"Video","ColorRange","Partial");
                blog(LOG_INFO,"[Back2Time] HDR compatibility output: NV12 Rec.709.");
            }
            obs_frontend_reset_video();changedVideo=true;
            if(!obs_get_video_info(&vi)||!vi.den)return "获取视频格式失败";
            if(plan.reset&&vi.num!=uint32_t(plan.reset)*vi.den)return "OBS 未接受指定帧率";
            if(convert&&(vi.space!=cs709||vi.format!=nv12))return "OBS 无法建立 SDR 输出";
        }
        hdr.begin(prefs,vi,win);
        blog(LOG_INFO,"[Back2Time] Video prepare: %lld ms, canvas %u/%u, divider %u, reset %d, inherited %d.",
            timer.elapsed(),vi.num,vi.den,plan.divisor,int(changedVideo),int(plan.inherited));
        if(r.mode==Rule::ReplayOnly)return {};
        if(!r.kbps){
            TemporaryValue path(cfg,adv?"AdvOut":"SimpleOutput",adv?"RecFilePath":"FilePath",base.toUtf8());
            obs_frontend_recording_start();
            return {};
        }
        // OBS overwrites encoder settings on frontend start. Attach fresh
        // encoders to its existing file output for the duration of this take.
        out=obs_frontend_get_recording_output();
        if(!out||obs_output_active(out))return "OBS 录制输出不可用";
        QByteArray outputId=obs_output_get_id(out);
        if(outputId!="ffmpeg_muxer"&&outputId!="mp4_output"&&outputId!="mov_output")
            return "自定义码率需要 OBS 标准有损录制格式";
        QString format=value(cfg,adv?"AdvOut":"SimpleOutput","RecFormat2");
        QString ext=format.section('_',-1);
        if(!QStringList{"mkv","mp4","mov","flv","ts","m3u8"}.contains(ext))return "当前容器不支持独立码率，请选择 MKV 或 MP4";
        if(adv&&config_get_bool(cfg,"AdvOut","RecSplitFile"))return "自动分段开启时，请将码率设为跟随 OBS";
        // OBS stores a previous frontend path for auto-remux. Never remux a
        // previous take when starting a custom encoder directly.
        if(config_get_bool(cfg,"Video","AutoRemux"))return "请关闭 OBS 自动转封装，或选择跟随 OBS 码率";
        oldData=obs_data_create();
        Data current{obs_output_get_settings(out)};
        obs_data_apply(oldData,current);
        if(auto v=obs_output_get_video_encoder(out))oldVideo=obs_encoder_get_ref(v);
        for(int i=0;i<6;i++)if(auto a=obs_output_get_audio_encoder(out,i))oldAudio[i]=obs_encoder_get_ref(a);
        if(plan.divisor>1&&outputId!="mp4_output"&&outputId!="mov_output")
            return "OBS 录制格式已变更，请刷新设置或跟随 OBS 帧率";
        if(auto err=attach(out,r,ext,plan.divisor,prefs.matchCanvas);!err.isEmpty())return err;
        lastPath=QDir(base).filePath(safeName(r.label())+" "+QDateTime::currentDateTime().toString("yyyy-MM-dd HH-mm-ss-zzz")+"."+ext);
        if(QFileInfo::exists(lastPath))return "文件已存在，未覆盖";
        Data options;
        obs_data_set_string(options,"path",lastPath.toUtf8().constData());
        obs_data_set_bool(options,"split_file",false);
        if(format.startsWith("fragmented_"))obs_data_set_string(options,"muxer_settings","movflags=frag_keyframe+empty_moov+delay_moov");
        obs_output_update(out,options);
        if(!obs_output_start(out))return "录制启动失败，请检查 OBS 编码器和保存目录";
        return {};
    }
};
}
