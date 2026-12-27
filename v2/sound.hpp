#pragma once
#include "appearance.hpp"
#include <xaudio2.h>
extern "C" IMAGE_DOS_HEADER __ImageBase;
namespace bt {
enum class Cue { Press, Select, Off, Error };
struct SoundBank : QObject {
    // Four short mono resources. The only source of samples is the embedded audio.
    std::array<QVector<qint16>,4> clips;
    IXAudio2 *device=nullptr;
    IXAudio2MasteringVoice *master=nullptr;
    std::array<IXAudio2SourceVoice*,4> voices{};
    QTimer idle;
    QElapsedTimer clock;
    qint64 last=-1000, lastError=-1000, retry=0;
    int level=20;
    bool enabled=true;
    std::function<bool()> quiet;
    inline static SoundBank *current=nullptr;
    SoundBank(){
        current=this;
        clock.start();
        idle.setSingleShot(true);
        connect(&idle,&QTimer::timeout,this,[this]{shutdown();});
        HMODULE dll=reinterpret_cast<HMODULE>(&__ImageBase);
        for(int n=0;n<4;++n){
            auto res=FindResourceW(dll,MAKEINTRESOURCEW(210+n),RT_RCDATA);
            if(!res)continue;
            auto bytes=static_cast<const BYTE*>(LockResource(LoadResource(dll,res)));
            auto length=SizeofResource(dll,res);
            if(!bytes||!length||length>12000)continue;
            auto &pcm=clips[n];pcm.reserve(length);
            for(DWORD i=0;i<length;i++){
                // G.711 mu-law to PCM16.
                int u=bytes[i]^0xff;
                int v=(((u&15)*8+132)<<((u>>4)&7))-132;
                pcm.push_back(qint16(u&128?-v:v));
            }
        }
    }
    ~SoundBank()override{
        if(current==this)current=nullptr;
        shutdown();
    }
    void shutdown(){
        idle.stop();
        for(auto &v:voices)if(v){v->DestroyVoice();v=nullptr;}
        if(master){master->DestroyVoice();master=nullptr;}
        if(device){device->Release();device=nullptr;}
    }
    bool open(){
        if(master)return true;
        if(clock.elapsed()<retry)return false;
        WAVEFORMATEX fmt{WAVE_FORMAT_PCM,1,24000,48000,2,16,0};
        if(SUCCEEDED(XAudio2Create(&device,0,XAUDIO2_DEFAULT_PROCESSOR))&&
           SUCCEEDED(device->CreateMasteringVoice(&master))){
            bool ok=true;
            for(auto &v:voices)if(FAILED(device->CreateSourceVoice(&v,&fmt))||FAILED(v->Start())){ok=false;break;}
#if defined(BT_PREVIEW_TRACE)
            // The separate preview build sends no sound to the user's speakers.
            ok=ok&&SUCCEEDED(master->SetVolume(0.f));
#endif
            if(ok)return true;
        }
        shutdown();retry=clock.elapsed()+8000;return false;
    }
    void set(const Appearance &prefs){level=prefs.volume;enabled=prefs.sounds;}
    bool muted()const{return quiet&&quiet();}
    void silence(){if(master)shutdown();}
    bool play(Cue cue,int preview=-1){
        int gain=preview>=0?preview:enabled?level:0;
        if(gain<=0||muted())return false;
        qint64 now=clock.elapsed();
        if(cue==Cue::Error){
            if(now-lastError<360)return false;
            lastError=now;
        }else if(preview<0&&(now-lastError<165||(cue==Cue::Press&&now-last<40)))return false;
        int index=int(cue);
        auto &pcm=clips[index];
        if(pcm.empty()||!open())return false;
        auto v=voices[index];XAUDIO2_VOICE_STATE state{};v->GetState(&state,XAUDIO2_VOICE_NOSAMPLESPLAYED);
        if(state.BuffersQueued)return false;
        XAUDIO2_BUFFER buf{};
        buf.Flags=XAUDIO2_END_OF_STREAM;
        buf.AudioBytes=UINT32(pcm.size()*sizeof(qint16));
        buf.pAudioData=reinterpret_cast<const BYTE*>(pcm.constData());
        last=now;
        idle.start(3600);
        if(FAILED(v->SetVolume(float(qBound(0,gain,100))*.01f)))return false;
        if(FAILED(v->SubmitSourceBuffer(&buf)))return false;
#if defined(BT_PREVIEW_TRACE)
        QFile trace("fx.tsv");
        if(trace.open(QIODevice::WriteOnly|QIODevice::Append))
            trace.write(QString("%1 %2 %3\n").arg(qApp->property("previewFrame").toInt()).arg(index).arg(gain).toUtf8());
#endif
        return true;
    }
    static void hit(Cue cue){if(current)current->play(cue);}
};
}
