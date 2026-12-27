#pragma once
#include "appearance.hpp"
namespace bt {
// Values from OBS 32 media-io/video-io.h.
inline constexpr int cs709=2,csPQ=4,csHLG=5,nv12=2,i010=17,p010=18;
inline bool hdrTarget(const VideoInfo &v){return v.space==csPQ||v.space==csHLG;}
inline bool highDepth(const VideoInfo &v){return v.format>=i010&&v.format<=23;}
inline bool canKeepHdr(const VideoInfo &v,QByteArray codec){
    return highDepth(v)&&(codec=="hevc"||codec=="av1"||codec=="h265");
}
inline bool convertTo709(const VideoInfo &v,const Appearance &p,const QByteArray &codec){
    return p.hdr&&hdrTarget(v)&&(p.forceSDR||!canKeepHdr(v,codec));
}
inline bool canReplayMp4(QByteArray video,const QList<QByteArray> &audio){
    if(video!="h264"&&video!="hevc"&&video!="av1")return false;
    if(audio.isEmpty())return false;
    // Restrict replay export to broadly compatible MP4 audio. Preserve all
    // tracks in MKV if a single track requires the wider codec support.
    for(const auto &codec:audio)if(codec!="aac")return false;
    return true;
}
struct PacePlan {uint32_t divisor=1;int reset=0;bool inherited=false;};
inline PacePlan framePlan(const VideoInfo &v,const Rule &r,bool hybrid,bool steady){
    if(!r.fps||!v.den||v.num==uint64_t(r.fps)*v.den)return {};
    // mp4_output uses the encoder timebase. OBS 32 ffmpeg_muxer and private
    // replay_buffer instead write the global canvas timebase, so never decimate those.
    const uint64_t step=uint64_t(v.den)*r.fps;
    if(hybrid&&r.kbps&&r.mode==Rule::Full&&v.num>step&&v.num%step==0)
        return {uint32_t(v.num/step),0,false};
    if(steady)return {1,0,true};
    return {1,r.fps,false};
}
struct SignalInfo {
    bool hdr=false,filtered=false,display=false,forceSdr=false,windowsCapture=false;
    int hdrCount=0;
    QString monitor;
};
inline int chooseWhite(const SignalInfo &signal,const Appearance &prefs,int screenWhite,float initial){
    if(!prefs.hdr||!signal.hdr||signal.filtered)return 0;
    if(prefs.white>=80&&prefs.white<=480)return prefs.white;
    // Respect an explicit studio reference, especially for calibrated capture cards.
    if(qAbs(initial-300.f)>.1f)return 0;
    if(signal.windowsCapture&&signal.hdrCount==1&&screenWhite>=80&&screenWhite<=480)return screenWhite;
    return 203;
}
inline QString videoDescription(const VideoInfo &v){
    QString cs=v.space==csPQ?"Rec.2100 PQ":v.space==csHLG?"Rec.2100 HLG":v.space==cs709?"Rec.709":v.space==1?"Rec.601":"sRGB";
    return QString("%1  ·  %2").arg(v.format==p010?"P010":v.format==i010?"I010":v.format==nv12?"NV12":highDepth(v)?"高位深":"SDR",cs);
}
}
