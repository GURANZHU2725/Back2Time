#pragma once
#include <QtWidgets/QtWidgets>
#include <QtSvg/QSvgRenderer>
#include <windows.h>
#include <tlhelp32.h>
#include <dwmapi.h>
#include <wincrypt.h>
#include <winhttp.h>
#include <future>
#include <optional>
#include <array>
#include "obs.hpp"

namespace bt {
const QStringList categories{"游戏","学习","会议","创作","影音","办公","浏览","其他"};
inline QString classify(const QString &exe, const QString &title={}) {
    const QString s=(exe+" "+title).toLower();
    static const QList<QStringList> keys{
        {"游戏","valorant","league of legends","leagueoflegends","minecraft","cs2.exe","dota","fortnite","genshin","原神","绝区零","overwatch","steam.exe","-win64-shipping","apex legends","r5apex","roblox","vrchat","counter-strike","英雄联盟","无畏契约","battlefield","honkai","starrail","eldenring","terraria","steamvr","beatsaber"},
        {"学习","课程","网课","课堂","讲座","课件","学习","tutorial","lecture","coursera","udemy","edx","canvas.sfu","khan academy","classroom","哔哩哔哩公开课"},
        {"会议","会议","zoom.exe","wemeet","腾讯会议","teams.exe","webex","google meet","视频通话","meeting","飞书","钉钉","dingtalk","discord"},
        {"创作","blender","photoshop","illustrator","premiere","afterfx","resolve.exe","davinci","figma","capcut","剪映","fl64.exe","ableton","绘画","krita","clipstudio","audition"},
        {"影音","bilibili","哔哩哔哩","youtube","netflix","播放器","vlc.exe","potplayer","mpv.exe","spotify","爱奇艺","腾讯视频","优酷","网易云音乐","电影","直播"},
        {"办公","winword","powerpnt","excel","wps","onenote","notion","word.exe","code.exe","devenv","文档","表格","记事本","notepad","obsidian","outlook"},
        {"浏览","chrome.exe","msedge.exe","firefox.exe","brave.exe","opera.exe","浏览器","vivaldi.exe"}
    };
    for(auto &group:keys) for(int i=1;i<group.size();++i) if(s.contains(group[i])) return group[0];
    return "其他";
}
inline QString uid(){return QUuid::createUuid().toString(QUuid::WithoutBraces);}
inline const QStringList shortcutNames{"Ctrl + Alt + F10","Ctrl + Shift + F10","Alt + F10","Ctrl + Alt + F9","仅用按钮保存"};
inline int replayLimitMB(){
    MEMORYSTATUSEX info{sizeof(info)};
    return GlobalMemoryStatusEx(&info)?qBound(128,int(info.ullTotalPhys/(1024u*1024u*8u)),2048):512;
}
inline QString timeLabel(int seconds){
    return QString("%1:%2").arg(seconds/60,2,10,QChar('0')).arg(seconds%60,2,10,QChar('0'));
}
inline QString folderValue(const QString &s){
    return QDir::fromNativeSeparators(s.trimmed());
}
inline bool validRoot(const QString &path){
    static const QRegularExpression invalid("[*?\"<>|\\x00-\\x1f]");
    return !path.isEmpty()&&QDir::isAbsolutePath(path)&&!path.startsWith(":/")&&
        !path.mid(2).contains(':')&&!path.contains(invalid);
}
inline QString invalidFolder(){return "请选择有效的绝对路径，例如 D:\\录像。";}
struct Rule {
    QString id=uid(), name,exe,title,category,folder,prompt;
    bool enabled=true, front=false, organize=false, stop=true, separateFolder=false;
    int delay=10,kbps=0,fps=0,ai=0;
    enum Mode { Full=0, ReplayOnly=1, Both=2 };
    int mode=Full,seconds=0,shortcut=0;
    QString label() const {return !name.isEmpty()?name:exe.isEmpty()?title:QFileInfo(exe).completeBaseName();}
    QString group(QString caption={})const{return category.isEmpty()?classify(exe,caption.isEmpty()?title:caption):category;}
    enum class Issue { None, Target, Exe, Bitrate, Fps, Delay, Mode, Length, Folder, Prompt, Key };
    QString error(Issue *where=nullptr) const {
        auto fail=[where](Issue kind,QString why){if(where)*where=kind;return why;};
        if(where)*where=Issue::None;
        if(exe.isEmpty()&&title.isEmpty())return fail(Issue::Target,"请先选择应用，或填写标题关键词。");
        if(!exe.isEmpty()&&(!exe.endsWith(".exe",Qt::CaseInsensitive)||exe.size()<5||exe.contains(QRegularExpression("[\\\\/:*?\"<>|]"))))
            return fail(Issue::Exe,"进程名应类似 game.exe，请勿填写路径。");
        if(kbps!=0&&(kbps<200||kbps>300000))return fail(Issue::Bitrate,"码率范围为 200 至 300000 kbps，填 0 跟随 OBS。");
        if(fps!=0&&(fps<1||fps>240))return fail(Issue::Fps,"帧率应在 1 至 240 FPS 之间。");
        if(delay<1||delay>3600)return fail(Issue::Delay,"停录延时应在 1 至 3600 秒之间。");
        if(mode<Full||mode>Both||shortcut<0||shortcut>=shortcutNames.size())return fail(Issue::Mode,"请重新选择回放模式和快捷键。");
        if(mode!=Full&&(seconds<5||seconds>1800))return fail(Issue::Length,"请先选择回放时长，支持 5 到 1800 秒。");
        if(separateFolder&&folder.isEmpty())return fail(Issue::Folder,"请选择此应用的专属目录，或关闭单独保存。");
        if(separateFolder&&!validRoot(folder))return fail(Issue::Folder,invalidFolder());
        if(ai&&exe.isEmpty())return fail(Issue::Exe,"使用 AI 识别时，请指定进程名。");
        if(ai<0||ai>2||(ai&&prompt.isEmpty()))return fail(Issue::Prompt,"请填写 AI 判断的录制条件。");
        return {};
    }
    QJsonObject json() const {
        return {{"id",id},{"name",name},{"exe",exe},{"title",title},{"category",category},
         {"folder",folder},{"separate_folder",separateFolder},{"prompt",prompt},{"enabled",enabled},{"foreground",front},{"organize",organize},
         {"auto_stop",stop},{"stop_seconds",delay},{"kbps",kbps},{"fps",fps},{"ai",ai},
         {"mode",mode},{"replay_seconds",seconds},{"replay_shortcut",shortcut}};
    }
    static Rule read(QJsonObject j,bool legacy=false) {
        Rule r;
        r.id=j["id"].toString(r.id);r.name=j["name"].toString();r.exe=j["exe"].toString().trimmed();
        r.title=j["title"].toString().trimmed();r.category=j["category"].toString();
        if(!categories.contains(r.category))r.category.clear();
        r.folder=folderValue(j["folder"].toString());
        r.separateFolder=j["separate_folder"].toBool(legacy&&!r.folder.isEmpty());
        r.prompt=j["prompt"].toString().trimmed();
        r.enabled=j["enabled"].toBool(true);r.front=j["foreground"].toBool();r.organize=j["organize"].toBool();
        r.stop=j["auto_stop"].toBool(true);r.delay=j["stop_seconds"].toInt(10);
        r.kbps=j["kbps"].toInt();r.fps=j["fps"].toInt();r.ai=j["ai"].toInt();
        r.mode=j["mode"].toInt();r.seconds=j["replay_seconds"].toInt();r.shortcut=j["replay_shortcut"].toInt();
        if(!r.error().isEmpty()) r.enabled=false;
        return r;
    }
};
inline QByteArray protect(const QByteArray &bytes,bool decrypt) {
    if(bytes.isEmpty())return {};
    DATA_BLOB in{DWORD(bytes.size()),(BYTE*)bytes.constData()},out{};
    bool ok=decrypt ? CryptUnprotectData(&in,nullptr,nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&out):
        CryptProtectData(&in,L"Back2Time",nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&out);
    if(!ok)return {};
    QByteArray result((char*)out.pbData,out.cbData);
    SecureZeroMemory(out.pbData,out.cbData);LocalFree(out.pbData);
    return result;
}
struct Settings {
    QList<Rule> rules;
    QString sharedFolder;
    bool enabled=false;
    QByteArray key;
    QByteArray data()const{
        QJsonArray a;for(const auto &r:rules)a.append(r.json());
        return QJsonDocument(QJsonObject{{"version",3},{"shared_folder",sharedFolder},{"enabled",enabled},{"rules",a},{"protectedKey",QString::fromLatin1(key.toBase64())}}).toJson();
    }
    static Settings load(QString file){
        QFile f(file);Settings s;if(!f.open(QIODevice::ReadOnly))return s;
        const auto j=QJsonDocument::fromJson(f.readAll()).object();
        const bool legacy=j["version"].toInt()<3&&!j.contains("shared_folder");
        s.sharedFolder=folderValue(j["shared_folder"].toString());
        s.enabled=j["enabled"].toBool();s.key=QByteArray::fromBase64(j["protectedKey"].toString().toLatin1());
        QSet<QString> ids;
        for(auto item:j["rules"].toArray()){
            auto r=Rule::read(item.toObject(),legacy);if(r.id.isEmpty()||ids.contains(r.id))r.id=uid();
            ids.insert(r.id);s.rules<<r;
        }
        if(!j.contains("rules")&&(!j["exe"].toString().isEmpty()||!j["title"].toString().isEmpty())){
            auto r=Rule::read(j,legacy);r.enabled=r.error().isEmpty();r.stop=j["auto_stop"].toBool(false);s.rules<<r;
        }
        // A single old destination can be promoted without changing any output.
        // Preserve differing explicit locations and OBS-following rules exactly.
        if(legacy&&!s.rules.isEmpty()){
            const auto common=s.rules.first().folder;
            bool same=validRoot(common);
            for(const auto &r:std::as_const(s.rules))
                if(!r.separateFolder||QDir::cleanPath(common).compare(QDir::cleanPath(r.folder),Qt::CaseInsensitive))same=false;
            if(same){
                s.sharedFolder=common;
                for(auto &r:s.rules){r.separateFolder=false;r.folder.clear();}
            }
        }
        if(s.rules.isEmpty())s.enabled=false;
        return s;
    }
    bool save(QString file)const{
        if(!QDir().mkpath(QFileInfo(file).absolutePath()))return false;
        QSaveFile f(file);QByteArray b=data();
        return f.open(QIODevice::WriteOnly)&&f.write(b)==b.size()&&f.commit();
    }
};
struct Window {
    DWORD pid=0;
    HWND hwnd=nullptr;
    QString exe,title;
    bool foreground=false;
    QString token()const{return QString::number(pid)+":"+QString::number(quintptr(hwnd))+":"+title;}
};
struct Snapshot {
    QHash<DWORD,QString> processes;
    QList<Window> windows;
    bool ok=false;
    static BOOL CALLBACK visit(HWND hwnd,LPARAM param){
        auto &s=*(Snapshot*)param;
        DWORD pid=0;if(!IsWindowVisible(hwnd)||!GetWindowThreadProcessId(hwnd,&pid)||pid==GetCurrentProcessId())return TRUE;
        wchar_t title[2048]={};
        GetWindowTextW(hwnd,title,2048);
        if(!*title && hwnd!=GetForegroundWindow())return TRUE;
        BOOL cloak=FALSE;
        if(SUCCEEDED(DwmGetWindowAttribute(hwnd,DWMWA_CLOAKED,&cloak,sizeof(cloak)))&&cloak)return TRUE;
        s.windows.append({pid,hwnd,s.processes.value(pid),QString::fromWCharArray(title),hwnd==GetForegroundWindow()});
        return TRUE;
    }
    static Snapshot take(){
        Snapshot s;
        HANDLE h=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);
        if(h==INVALID_HANDLE_VALUE)return s;
        PROCESSENTRY32W e{};e.dwSize=sizeof(e);
        if(Process32FirstW(h,&e))do{
            if(e.th32ProcessID!=GetCurrentProcessId())s.processes.insert(e.th32ProcessID,QString::fromWCharArray(e.szExeFile));
        }while(Process32NextW(h,&e));
        bool complete=GetLastError()==ERROR_NO_MORE_FILES;
        CloseHandle(h);s.ok=complete&&EnumWindows(visit,LPARAM(&s));
        return s;
    }
    Window match(const Rule &r)const{
        Window chosen;
        if(!ok || (r.exe.isEmpty()&&r.title.isEmpty()))return {};
        for(auto &w:windows){
            if((r.front||r.ai==2)&&!w.foreground)continue;
            if(!r.exe.isEmpty()&&r.exe.compare(w.exe,Qt::CaseInsensitive))continue;
            if(!r.title.isEmpty()&&!w.title.contains(r.title,Qt::CaseInsensitive))continue;
            if(w.foreground)return w;
            if(!chosen.pid)chosen=w;
        }
        if(!chosen.pid&&!r.front&&r.title.isEmpty()&&!r.ai)
            for(auto it=processes.begin();it!=processes.end();++it)
                if(!it.value().compare(r.exe,Qt::CaseInsensitive))return {it.key(),nullptr,it.value(),{},false};
        return chosen;
    }
};
inline QString safeName(QString s){
    s=s.trimmed().replace(QRegularExpression("[\\\\/:*?\"<>|\\x00-\\x1f]"),"_").left(65);
    while(s.endsWith('.')||s.endsWith(' '))s.chop(1);
    if(s.isEmpty()||s.contains(QRegularExpression("^(con|prn|aux|nul|com\\d|lpt\\d)(\\.|$)",QRegularExpression::CaseInsensitiveOption)))s="_"+s;
    return s;
}
// Used by both UI previews and actual OBS output. Resolve the root once,
// then apply category/application nesting and the replay subdirectory in order.
inline QString recordingDirectory(const Rule &r,const QString &shared,const QString &fallback,const QString &group){
    const QString root=folderValue(r.separateFolder?r.folder:shared.isEmpty()?fallback:shared);
    if(!validRoot(root))return {};
    auto base=QDir::cleanPath(root);
    return r.organize?QDir(base).filePath(safeName(group)+"/"+safeName(r.label())):base;
}
inline QString replayDirectory(const QString &base){
    return base.isEmpty()?QString():QDir(base).filePath("即刻回放");
}
}
