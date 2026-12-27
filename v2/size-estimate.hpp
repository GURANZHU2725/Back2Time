#pragma once
#include "record.hpp"

namespace bt {
struct SizeEstimate {
    enum Source { Fixed, Profile, Sample, Live } source=Fixed;
    int video=0,audio=0,tracks=0;
    double bytesPerSecond=0;

    static QString format(double bytes){
        if(bytes<1000.)return QString::number(qRound64(bytes))+" B";
        if(bytes<1e6)return QString::number(bytes/1e3,'f',1)+" KB";
        if(bytes<1e9)return QString::number(bytes/1e6,'f',bytes<1e8?1:0)+" MB";
        if(bytes<1e12)return QString::number(bytes/1e9,'f',2)+" GB";
        return QString::number(bytes/1e12,'f',2)+" TB";
    }
    double bytes(int seconds)const{
        // Bitrate is decimal kbps, file sizes use decimal MB/GB. RAM uses MiB.
        return (source==Live?bytesPerSecond:(double(video)+audio)*125.)*qMax(0,seconds);
    }
    QString file(int seconds)const{return format(bytes(seconds));}
    int memory(int seconds)const{return int(std::ceil(bytes(seconds)/1048576.));}
    bool limited(int seconds,int cap)const{return bytes(seconds)>=double(cap)*1048576.;}
    void observe(uint64_t total,int frames,uint32_t num,uint32_t den){
        if(source!=Sample||!num||!den||!total||frames<=0)return;
        double elapsed=double(frames)*den/num;
        if(elapsed<3.)return;
        bytesPerSecond=double(total)/elapsed;
        source=Live;
    }
};

inline int obsRecordingRate(Config *cfg,bool adv){
    if(!adv){
        // Simple quality presets (CRF, CQP, etc.) do not use the streaming rate.
        return value(cfg,"SimpleOutput","RecQuality")=="Stream"?
            int(config_get_uint(cfg,"SimpleOutput","VBitrate")):0;
    }
    auto rec=value(cfg,"AdvOut","RecEncoder");
    if(rec.isEmpty())return 0;
    Enc enc{obs_get_encoder_by_name(rec=="none"?"advanced_video_stream":"advanced_video_recording")};
    if(!enc.p)return 0;
    Data settings{obs_encoder_get_settings(enc)};
    if(!settings.p||!obs_data_has_user_value(settings,"rate_control")||
       !obs_data_has_user_value(settings,"bitrate"))return 0;
    auto mode=QString::fromUtf8(obs_data_get_string(settings,"rate_control"));
    if(mode.compare("CBR",Qt::CaseInsensitive))return 0;
    return int(obs_data_get_int(settings,"bitrate"));
}

inline SizeEstimate estimateSize(const Rule &r,int reference,bool measuring){
    SizeEstimate result;
    auto cfg=obs_frontend_get_profile_config();
    bool adv=cfg&&advanced(cfg);
    result.video=r.kbps;
    if(!r.kbps){
        result.video=cfg?obsRecordingRate(cfg,adv):0;
        result.source=SizeEstimate::Profile;
        if(result.video<=0||result.video>1000000){
            result.source=SizeEstimate::Sample;result.video=reference;
        }
    }
    if(measuring&&result.source==SizeEstimate::Sample){
        auto out=obs_frontend_get_recording_output();
        if(out){
            VideoInfo vi{};
            if(obs_output_active(out)&&obs_get_video_info(&vi))
                result.observe(obs_output_get_total_bytes(out),obs_output_get_total_frames(out),vi.num,vi.den);
            obs_output_release(out);
        }
    }
    // Live byte counts already include all audio. The example rate models video only.
    if(!cfg||result.source==SizeEstimate::Live||result.source==SizeEstimate::Sample)return result;
    const char *section=adv?"AdvOut":"SimpleOutput";
    auto codec=value(cfg,section,"RecAudioEncoder").toLower();
    if(!codec.isEmpty()&&!codec.contains("aac")&&!codec.contains("opus")&&!codec.contains("mp3"))return result;
    auto ext=r.mode==Rule::ReplayOnly?QString("mkv"):value(cfg,section,"RecFormat2").section('_',-1);
    int mask=recordingTracks(cfg,adv,ext);
    for(int i=0;i<6;i++)if(mask&(1<<i)){
        int rate=recordingAudioKbps(cfg,adv,i);
        if(rate<=0||rate>10000){result.audio=result.tracks=0;break;}
        result.audio+=rate;++result.tracks;
    }
    return result;
}
}
