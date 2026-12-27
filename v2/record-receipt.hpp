#pragma once
#include "record.hpp"
#include <atomic>
namespace bt {
// Frontend STOPPED also fires on encoder or disk errors. Only acknowledge a
// successful stop of the output we own, and a recent non-empty file on disk.
struct RecordingWatch {
    Output *watched=nullptr;
    std::atomic<long long> result{-1};
    QString openingPath;
    static void stopped(void *ctx,CallData *args){
        long long code=-1;
        if(calldata_get_data(args,"code",&code,sizeof(code)))
            static_cast<RecordingWatch*>(ctx)->result.store(code);
    }
    void detach(){
        if(!watched)return;
        signal_handler_disconnect(obs_output_get_signal_handler(watched),"stop",stopped,this);
        obs_output_release(watched);watched=nullptr;
    }
    void start(){
        detach();result.store(-1);openingPath.clear();
        watched=obs_frontend_get_recording_output();
        if(!watched)return;
        signal_handler_connect(obs_output_get_signal_handler(watched),"stop",stopped,this);
        Data options{obs_output_get_settings(watched)};
        if(options.p)if(auto raw=obs_data_get_string(options,"path"))openingPath=QString::fromUtf8(raw);
    }
    QString close(const Recorder &rec){
        if(!watched)return {};
        detach();
        if(result.load()!=0){
            blog(LOG_WARNING,"[Back2Time] Save not confirmed (OBS stop code %lld).",result.load());
            return {};
        }
        QString file=rec.lastPath;
        if(file.isEmpty()){
            auto native=obs_frontend_get_last_recording();
            if(native){file=QString::fromUtf8(native);bfree(native);}
            if(file.isEmpty())file=openingPath;
        }
        QFileInfo f(file);
        if(file.isEmpty()||!f.isFile()||f.size()<=0||f.lastModified().toMSecsSinceEpoch()+2000<rec.openedAt)return {};
        return file;
    }
};
}
