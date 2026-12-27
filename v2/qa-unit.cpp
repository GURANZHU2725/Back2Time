#include "vision.hpp"
#include "output-policy.hpp"
#include "sound.hpp"
#include "login.h"
#include "size-estimate.hpp"
#include "releases.hpp"
#include "design.hpp"
#include <cstdio>
using namespace bt;
static void check(bool ok,const char *label){
    printf("%s %s\n",ok?"PASS":"FAIL",label);
    if(!ok)exit(1);
}
static void checkHistory(){
    const auto &catalog=releases();
    check(catalog.size()>=10&&catalog.last().version=="1.0.0","history available entirely from Win32 resources");
    int count=0;QVersionNumber previous;
    bool ordered=true,icons=true,complete=true;
    for(const auto &release:catalog){
        const auto version=QVersionNumber::fromString(release.version);
        ordered&=version.segmentCount()==3&&(previous.isNull()||previous>version);previous=version;
        complete&=!release.title.isEmpty()&&!release.name.isEmpty()&&release.notes.size()>=3;
        for(const auto &note:release.notes){
            ++count;
            complete&=!note.heading.isEmpty()&&!note.detail.isEmpty();
            icons&=!glyph(note.icon).isEmpty();
        }
    }
    check(complete&&count>=32,"all release notes have headings and text");
    check(ordered,"release order newest first without duplicate versions");
    check(icons,"every history symbol resolves to SVG geometry");
    auto search=[&](const QString &q){
        QStringList result;auto terms=releaseTerms(q);
        for(const auto &r:catalog)if(r.matches(terms))result.append(r.version);
        return result;
    };
    check(search("  ").size()==catalog.size()&&search("未知版本 99.99").isEmpty(),"empty search and no-matches behavior");
    check(search("v1.0")==QStringList{"1.0.0"}&&search("2.0")==QStringList{"2.0.0"},"release segments match only at the start");
    check(search("  Ｖ２．７   ｍＫＶ HDR  ")==QStringList{"2.7.0"},"case, space and full-width input normalization");
    check(search("回放").contains("2.1.0")&&search("DeepSeek").contains("2.0.0"),"feature names and historical details indexed");
    check(search("流光溢彩")==QStringList{"2.7.0"}&&search("时光倒流  回放")==QStringList{"2.1.0"},"search short Chinese release titles and feature terms");
    check(search("第一帧").contains("1.0.0")&&search("时光成册")==QStringList{"2.8.0"},"first and current titles discoverable");
    Release future{"2.10.0","example","example",{}};
    check(!future.matches(releaseTerms("v2.1"))&&search("<.*>").isEmpty(),"no partial numeric segment or expression matching");
}
static void checkPolicies(){
    Appearance p;
    check(!p.matchCanvas&&p.saveBadge&&p.replayMkv&&!p.hdr&&!p.forceSDR&&p.white==0,"global defaults preserve prior output");
    VideoInfo v{};v.num=60;v.den=1;v.format=nv12;v.space=cs709;
    Rule r;r.fps=30;r.kbps=9000;
    auto a=framePlan(v,r,true,false);
    check(a.divisor==2&&!a.reset&&!a.inherited,"hybrid 60 to 30 divider without reset");
    check(framePlan(v,r,false,false).reset==30&&framePlan(v,r,false,true).inherited,"FFmpeg canvas timebase protected");
    r.mode=Rule::Both;
    check(framePlan(v,r,true,false).reset==30&&framePlan(v,r,true,true).inherited,"shared replay does not receive a wrong timebase");
    r.mode=Rule::ReplayOnly;check(framePlan(v,r,true,false).divisor==1,"replay-only avoids decimation");
    r.mode=Rule::Full;r.kbps=0;
    check(framePlan(v,r,true,false).reset==30,"native encoder is never modified");
    v.num=60000;v.den=1001;r.kbps=18000;
    check(framePlan(v,r,true,false).reset==30,"59.94 is not silently treated as 60");
    v.num=60;v.den=1;r.fps=0;
    check(!framePlan(v,r,true,true).inherited&&!framePlan(v,r,false,false).reset,"follow original rate");
    check(canReplayMp4("h264",{"aac","aac"})&&canReplayMp4("hevc",{"aac"})&&canReplayMp4("av1",{"aac"}),"MP4 compatible codecs");
    check(!canReplayMp4("h264",{"aac","opus"})&&!canReplayMp4("vp9",{"aac"})&&!canReplayMp4("hevc",{}),"MKV fallback keeps every track");
    SignalInfo sig;
    sig.hdr=true;sig.hdrCount=1;sig.windowsCapture=true;
    check(!chooseWhite(sig,p,160,300),"disabled HDR is inert");
    p.hdr=true;
    check(chooseWhite(sig,p,160,300)==160&&chooseWhite(sig,p,0,300)==203,"display and reference white");
    check(chooseWhite(sig,p,1001,300)==203&&!chooseWhite(sig,p,160,220),"invalid display reading and calibrated OBS level");
    sig.hdrCount=2;check(chooseWhite(sig,p,160,300)==203,"ambiguous display not used");
    p.white=240;
    check(chooseWhite(sig,p,160,300)==240,"manual white for HDR");
    sig.filtered=true;check(!chooseWhite(sig,p,160,300),"source HDR filter left alone");
    sig.filtered=false;sig.hdr=false;check(!chooseWhite(sig,p,160,300),"no SDR correction from display status alone");
    check(!convertTo709(v,p,"h264"),"SDR already usable");
    v.space=csPQ;v.format=p010;
    check(convertTo709(v,p,"h264")&&!convertTo709(v,p,"hevc")&&!convertTo709(v,p,"av1"),"native PQ versus 8 bit encoder");
    v.space=csHLG;check(!convertTo709(v,p,"hevc"),"native HLG preserved");
    p.forceSDR=true;check(convertTo709(v,p,"hevc"),"explicit SDR compatibility");
    p.hdr=false;check(!convertTo709(v,p,"h264"),"global switch gates SDR compatibility");
}
static void checkFolders(const QString &path){
    Rule r;r.exe="demo.exe";r.name="游戏一";
    const QString fallback="D:/OBS";
    check(!r.separateFolder&&recordingDirectory(r,"",fallback,"游戏")==fallback,"shared location defaults to OBS");
    r.organize=true;r.folder="E:/Custom";
    auto base=recordingDirectory(r,"D:/Library",fallback,"游戏");
    check(base=="D:/Library/游戏/游戏一"&&replayDirectory(base)==base+"/即刻回放","shared recording and replay paths ignore dormant override");
    r.separateFolder=true;
    check(recordingDirectory(r,"D:/Library",fallback,"游戏")=="E:/Custom/游戏/游戏一","individual archive anchored at custom root");
    r.organize=false;r.folder="";
    check(!r.error().isEmpty()&&recordingDirectory(r,"D:/Library",fallback,"游戏").isEmpty(),"empty custom root never falls through to another drive");
    r.folder="bad?";
    check(!r.error().isEmpty(),"invalid override blocked");r.separateFolder=false;
    check(r.error().isEmpty()&&recordingDirectory(r,"D:/Library",fallback,"游戏")=="D:/Library","unchecked override cannot block shared location");
    check(validRoot("C:/")&&validRoot("//nas/clips")&&!validRoot("../wrong")&&!validRoot("D:/bad?")&&!validRoot(":/icons"),"local drive, network folder, invalid path");
    auto load=[&](const QByteArray &content){
        QFile f(path);
        check(f.open(QIODevice::WriteOnly)&&f.write(content)==content.size(),"write temporary path settings");
        f.close();return Settings::load(path);
    };
    auto same=load(R"({"version":2,"rules":[{"exe":"one.exe","folder":"D:\\Clips"},{"exe":"two.exe","folder":"D:/Clips/"}]})");
    check(same.rules.size()==2&&same.sharedFolder=="D:/Clips"&&!same.rules[0].separateFolder&&!same.rules[1].separateFolder,"v2 single destination promoted to shared without opt-ins");
    auto legacy=load(R"({"version":2,"rules":[{"exe":"one.exe","folder":"D:/Daily"},{"exe":"two.exe","folder":"E:/Game"},{"exe":"three.exe","folder":""}]})");
    check(legacy.sharedFolder.isEmpty()&&legacy.rules.size()==3&&legacy.rules[0].separateFolder&&legacy.rules[1].separateFolder&&!legacy.rules[2].separateFolder,"v2 mixed locations and OBS fallback preserved");
    legacy.sharedFolder="F:/新目录";legacy.rules[0].separateFolder=false;
    check(legacy.save(path),"save mixed shared and separate settings");
    auto stored=Settings::load(path);
    check(stored.data()==legacy.data()&&stored.rules[0].folder=="D:/Daily"&&
        recordingDirectory(stored.rules[0],stored.sharedFolder,fallback,"游戏")=="F:/新目录"&&
        recordingDirectory(stored.rules[1],stored.sharedFolder,fallback,"游戏")=="E:/Game"&&
        recordingDirectory(stored.rules[2],stored.sharedFolder,fallback,"游戏")=="F:/新目录","round trip restores shared and separate paths, remembers disabled choice");
    auto fresh=load(R"({"version":3,"shared_folder":"F:/Shared","rules":[{"exe":"one.exe","folder":"D:/Old"}]})");
    check(fresh.rules.size()==1&&!fresh.rules[0].separateFolder,"v3 missing toggle defaults off");
}
int main(int argc,char **argv){
    QCoreApplication app(argc,argv);
    QTemporaryDir tmp("check-test-XXXXXX");
    check(tmp.isValid(),"temporary local configuration folder");
    QString path=tmp.filePath("settings.json");
    checkHistory();checkPolicies();
    checkFolders(tmp.filePath("folders.json"));
    // All login-shortcut operations are confined to this temporary test folder.
    auto dir=QDir::toNativeSeparators(tmp.path()).toStdWString();
    QString fileName=tmp.filePath("obs64.exe");
    auto exe=QDir::toNativeSeparators(fileName).toStdWString();
    QString linkPath=tmp.filePath(QString::fromWCharArray(BT_LINK_NAME));
    check(QFile::copy(QCoreApplication::applicationFilePath(),fileName),"inert shortcut target");
    auto shortcut=[&](int action,bool portable=false){return bt_login(dir.c_str(),exe.c_str(),portable,action);};
    check(shortcut(BT_QUERY)==BT_DISABLED&&!QFile::exists(linkPath),"sign-in off by default");
    check(shortcut(BT_ENABLE)==BT_ENABLED&&QFile::exists(linkPath),"sign-in shortcut created only in temp");
    check(shortcut(BT_QUERY)==BT_ENABLED&&shortcut(BT_ENABLE)==BT_ENABLED,"working directory, OBS target, tray arguments and idempotence");
    check(shortcut(BT_DISABLE,true)==BT_CONFLICT&&QFile::exists(linkPath),"unrelated target not removed");
    check(shortcut(BT_DISABLE)==BT_DISABLED&&!QFile::exists(linkPath),"opt-out removes owned shortcut");
    check(shortcut(BT_ENABLE,true)==BT_ENABLED&&shortcut(BT_QUERY,true)==BT_ENABLED,"portable OBS tray shortcut");
    check(bt_login(dir.c_str(),nullptr,0,BT_DISABLE)==BT_DISABLED&&!QFile::exists(linkPath),"uninstaller removes owned shortcut");
    QFile other(linkPath);check(other.open(QIODevice::WriteOnly)&&other.write("foreign")==7,"foreign link fixture");other.close();
    check(shortcut(BT_ENABLE)==BT_CONFLICT,"foreign link not replaced");
    check(bt_login(dir.c_str(),nullptr,0,BT_DISABLE)==BT_CONFLICT,"foreign link not removed");
    WIN32_FILE_ATTRIBUTE_DATA fileInfo{};
    check(GetFileAttributesExW(QDir::toNativeSeparators(linkPath).toStdWString().c_str(),GetFileExInfoStandard,&fileInfo)&&fileInfo.nFileSizeLow==7,"unrecognized shortcut retained");
    auto init=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    {
        SoundBank fx;
        for(auto &clip:fx.clips){
            int peak=0;
            for(auto s:clip)peak=qMax(peak,qAbs(int(s)));
            check(clip.size()>=1200&&clip.size()<=7200&&peak>1800&&peak<23000&&qAbs(clip.back())<90,"embedded audio length, headroom and tail");
        }
        fx.enabled=false;check(!fx.play(Cue::Press)&&!fx.master,"disabled sound skips device");
        fx.enabled=true;fx.level=0;check(!fx.play(Cue::Press)&&!fx.master,"zero volume skips device");
        fx.level=20;fx.quiet=[]{return true;};check(!fx.play(Cue::Off)&&!fx.play(Cue::Select,50)&&!fx.master,"capture blocks clicks and preview");
        fx.quiet={};
        if(fx.open()){
            check(SUCCEEDED(fx.master->SetVolume(0.f)),"mute only test audio bus");
            for(auto cue:{Cue::Press,Cue::Select,Cue::Off,Cue::Error}){
                check(fx.play(cue),"XAudio2 accepts PCM");
                Sleep(360);
                XAUDIO2_VOICE_STATE state{};fx.voices[int(cue)]->GetState(&state);
                check(state.BuffersQueued==0,"audio cue completed on muted bus");
            }
        }else puts("SKIP XAudio2 endpoint unavailable");
    }
    if(SUCCEEDED(init))CoUninitialize();
    SizeEstimate calc;
    calc.video=6000;
    check(calc.bytes(3600)==2700000000.&&calc.file(3600)=="2.70 GB","6000 kbps hour without audio");
    calc.video=20000;calc.audio=160;
    check(calc.file(3600)=="9.07 GB"&&calc.file(1800)=="4.54 GB","20 Mbps with 160 kbps audio, hour and 30 minutes");
    check(calc.file(60)=="151 MB"&&calc.memory(60)==145,"file MB distinct from cache MiB");
    calc.audio=160+128;
    check(calc.bytes(60)==152160000.,"sum of two audio tracks");
    calc.video=300000;calc.audio=0;
    check(calc.file(86400)=="3.24 TB"&&calc.limited(1800,2048),"24 hours at highest bitrate plus cache warning");
    calc.video=200;
    check(calc.file(5)=="125.0 KB"&&calc.file(60)=="1.5 MB","low bitrate and short replay");
    calc.source=SizeEstimate::Sample;
    calc.observe(50000,20,30,1);
    check(calc.source==SizeEstimate::Sample,"do not extrapolate a startup frame");
    calc.observe(3000000,120,30,1);
    check(calc.source==SizeEstimate::Live&&calc.file(3600)=="2.70 GB","estimate from muxer byte count and frames");
    Appearance prefs;
    check(prefs.gameBadge,"recording notice enabled by default");prefs.gameBadge=false;
    check(prefs.sounds&&prefs.volume==20,"default soft feedback");
    prefs.sounds=false;prefs.volume=34;
    check(!prefs.isDay(QTime(6,59))&&prefs.isDay(QTime(7,0))&&prefs.isDay(QTime(18,59))&&!prefs.isDay(QTime(19,0)),"local schedule endpoints");
    prefs.sunrise=22*60;prefs.sunset=5*60;
    check(prefs.isDay(QTime(23,30))&&prefs.isDay(QTime(0,5))&&!prefs.isDay(QTime(5,0))&&!prefs.isDay(QTime(12,0)),"schedule crossing midnight");
    prefs.mode=Appearance::Day;
    check(prefs.isDay(QTime(3,0))&&prefs.isDay(QTime(13,0)),"manual day override");
    prefs.mode=Appearance::Night;prefs.reduced=true;
    check(!prefs.isDay(QTime(12,30))&&prefs.save(path)&&!QFileInfo::exists(path),"night override and isolated appearance preferences");
    auto savedLook=Appearance::load(path);
    check(!savedLook.gameBadge,"disabled game indication persisted");
    check(savedLook.sunset==300&&savedLook.sunrise==1320&&savedLook.mode==Appearance::Night&&savedLook.reduced&&!savedLook.sounds&&savedLook.volume==34,"appearance preferences persisted");
    prefs.sunset=prefs.sunrise;
    check(!prefs.save(path)&&Appearance::load(path).sunset==300,"identical schedule endpoints rejected without overwrite");
    QFile old(path);
    old.open(QIODevice::WriteOnly);
    old.write(R"({"enabled":true,"exe":"demo.exe","title":"网课","auto_stop":true,"stop_seconds":8,"foreground":true})");
    old.close();
    auto cfg=Settings::load(path);
    check(cfg.enabled&&cfg.rules.size()==1&&cfg.rules[0].front&&cfg.rules[0].delay==8&&
        cfg.rules[0].group()=="学习"&&cfg.rules[0].ai==0,"legacy rule migration with local detection only");
    Rule original=Rule::read(QJsonObject{{"exe","demo.exe"},{"fps",60},{"kbps",20000}});
    check(original.enabled&&original.mode==Rule::Full&&original.seconds==0,"2.0 rules do not enable replay or choose a duration");
    Rule replay=original;replay.mode=Rule::ReplayOnly;
    check(!replay.error().isEmpty()&&!Rule::read(replay.json()).enabled,"replay duration is mandatory");
    replay.seconds=47;replay.shortcut=3;
    check(Rule::read(replay.json()).json()==replay.json()&&timeLabel(replay.seconds)=="00:47","per-app custom replay length persisted");
    replay.mode=Rule::Both;replay.seconds=1800;
    check(replay.error().isEmpty()&&timeLabel(replay.seconds)=="30:00","combined mode 30 minute upper bound");
    replay.seconds=1801;
    check(!replay.error().isEmpty(),"out of range replay rejected");
    QByteArray key="sk-this-is-a-fake-local-test-value";
    cfg.key=protect(key,false);
    check(!cfg.key.isEmpty()&&!cfg.data().contains(key)&&cfg.save(path)&&protect(Settings::load(path).key,true)==key,
        "Windows DPAPI key round trip without plaintext in settings");
    check(protect("broken",true).isEmpty(),"invalid encrypted value fails closed");
    Rule r;r.exe="demo.exe";r.title="Agenda";r.ai=2;r.prompt="会议开始时录制";
    cfg.rules<<r;
    check(cfg.save(path)&&Settings::load(path).data()==cfg.data(),"Unicode configuration round trip");
    check(Rule{}.error().size()>0&&!r.error().size(),"invalid and valid target rules");
    check(classify("javaw.exe","Minecraft 1.2")=="游戏"&&classify("Zoom.exe")=="会议"&&classify("blender.exe")=="创作"
        &&classify("msedge.exe","大学讲座")=="学习"&&classify("chrome.exe","YouTube")=="影音"&&classify("excel.exe")=="办公"
        &&classify("msedge.exe")=="浏览"&&classify("unused.exe")=="其他","eight local categories");
    Snapshot s;s.ok=true;s.processes={{123,"demo.exe"},{124,"other.exe"}};
    s.windows={{123,HWND(10),"demo.exe","unrelated",true},{124,HWND(11),"other.exe","Agenda",false}};
    check(!s.match(r).pid,"different windows cannot satisfy one rule");
    s.windows[0].title="New AGENDA";auto w=s.match(r);
    check(w.pid==123,"case insensitive local match on the foreground candidate");
    s.windows[0].foreground=false;
    check(!s.match(r).pid&&picture(Window{}).isEmpty(),"background or invalid window never yields image");
    r.ai=1;
    check(s.match(r).pid==123,"title mode does not depend on focus");
    auto text=composeRequest(r,w,{});
    check(!text.contains("image_url")&&!text.contains("other.exe")&&!text.contains(key)&&text.contains("deepseek-flash"),
        "text request excludes images, other windows, and authentication data");
    QImage demo(320,180,QImage::Format_RGB32);demo.fill(QColor("#654C98"));
    QPainter p(&demo);p.fillRect(QRect(50,30,180,90),QColor("#65E5C1"));p.end();
    QBuffer image;image.open(QIODevice::WriteOnly);check(demo.save(&image,"JPEG",76),"synthetic JPEG encoding with OBS Qt");
    r.ai=2;
    auto encoded=composeRequest(r,w,image.data());
    check(encoded.contains("data:image/jpeg;base64,")&&encoded.contains(image.data().toBase64())&&!encoded.contains(key),
        "DeepSeek visual request built locally");
    auto response=[](QString text){return QJsonDocument(QJsonObject{{"choices",QJsonArray{QJsonObject{{"message",QJsonObject{{"content",text}}}}}}}).toJson();};
    auto yes=parseReply(response(R"({"record":true,"category":"会议"})"));
    auto no=parseReply(response(R"({"record":false,"category":"学习"})"));
    check(yes.yes&&yes.category=="会议"&&!no.yes&&no.error.isEmpty(),"mock positive and negative decisions");
    check(!parseReply("garbage").yes&&!parseReply(response(R"({"record":"true","category":"会议"})")).yes
        &&!parseReply(response(R"({"record":true,"category":"../invalid"})")).yes
        &&!parseReply(response("")).yes&&!request({},r,w).error.isEmpty(),"network-independent rejection of malformed results and missing key");
    check(!safeName("../文档").contains("/")&&!safeName("..").contains("..")&&safeName("CON")=="_CON","safe output folder names");
    return 0;
}
