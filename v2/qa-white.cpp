// Private portable OBS test only. Keep real libobs source colour, capture
// lifecycle, tone mapping, encoding and muxing. Simulate a game on a display
// with a changing Windows reference. This file is not linked into the release.
#include "output-policy.hpp"
static unsigned fixtureNits=440;
static const char *fixtureKind(const Source *s){
    auto id=obs_source_get_unversioned_id(s);
    return id&&strcmp(id,"ffmpeg_source")==0?"game_capture":id;
}
static LONG WINAPI fixtureDisplay(DISPLAYCONFIG_DEVICE_INFO_HEADER *req){
    if(int(req->type)==15){
        struct Modern {DISPLAYCONFIG_DEVICE_INFO_HEADER header;UINT32 flags,encoding,bits,mode;};
        if(req->size!=sizeof(Modern))return ERROR_INVALID_PARAMETER;
        const UINT32 mode=2;
        memcpy(reinterpret_cast<BYTE*>(req)+offsetof(Modern,mode),&mode,sizeof(mode));
        return ERROR_SUCCESS;
    }
    if(req->type==DISPLAYCONFIG_DEVICE_INFO_GET_SDR_WHITE_LEVEL&&req->size==sizeof(DISPLAYCONFIG_SDR_WHITE_LEVEL)){
        reinterpret_cast<DISPLAYCONFIG_SDR_WHITE_LEVEL*>(req)->SDRWhiteLevel=fixtureNits*1000/80;
        return ERROR_SUCCESS;
    }
    return DisplayConfigGetDeviceInfo(req);
}
#define obs_source_get_unversioned_id fixtureKind
#define DisplayConfigGetDeviceInfo fixtureDisplay
#define obs_module_load loadWhiteFixture
#include "plugin.cpp"
#undef obs_module_load
#undef DisplayConfigGetDeviceInfo
#undef obs_source_get_unversioned_id
static void trackReference(obs_frontend_event event,void*){
    if(!engine)return;
    if(event==OBS_FRONTEND_EVENT_RECORDING_STARTED){
        QTimer::singleShot(2000,engine,[]{
            blog(LOG_INFO,"[White-QA] before change %.1f",double(obs_get_video_sdr_white_level()));
            fixtureNits=240;
            if(QFileInfo::exists("qa-external"))
                obs_set_video_levels(320.f,obs_get_video_hdr_nominal_peak_level());
        });
        QTimer::singleShot(10600,Qt::PreciseTimer,engine,[]{
            blog(LOG_INFO,"[White-QA] after change %.1f",double(obs_get_video_sdr_white_level()));
        });
    }else if(event==OBS_FRONTEND_EVENT_RECORDING_STOPPED){
        QTimer::singleShot(540,engine,[]{
            blog(LOG_INFO,"[White-QA] after stop %.1f",double(obs_get_video_sdr_white_level()));
        });
    }
}
extern "C" EXPORT bool obs_module_load(){
    if(!QFileInfo::exists("qa-portable-only")||!QFileInfo::exists("qa-white"))return false;
    if(!loadWhiteFixture())return false;
    obs_frontend_add_event_callback(trackReference,nullptr);
    return true;
}
