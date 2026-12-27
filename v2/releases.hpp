#pragma once
#include <QtCore/QtCore>
#include <windows.h>
extern "C" IMAGE_DOS_HEADER __ImageBase;
namespace bt {
struct ReleaseNote {QString icon,heading,detail;};
struct Release {
    QString version,name,title;
    QList<ReleaseNote> notes;
    QString shortVersion()const{return version.endsWith(".0")?version.chopped(2):version;}
    // The visible history is local. Search across all text, including past versions.
    bool matches(const QStringList &terms)const{
        for(auto word:terms){
            const bool prefix=word.size()>1&&word[0]=='v'&&word[1].isDigit();
            if(prefix)word.remove(0,1);
            if(!word.isEmpty()&&word.front().isDigit()&&(prefix||word.contains('.'))){
                // A version query names leading components. "1.0" never matches "2.1.0".
                if(word.endsWith('.'))word.chop(1);
                if(version!=word&&!version.startsWith(word+"."))return false;
                continue;
            }
            auto includes=[&](const QString &text){return text.contains(word,Qt::CaseInsensitive);};
            if(includes(version)||includes(name)||includes(title))continue;
            bool hit=false;
            for(const auto &n:notes)if(includes(n.heading)||includes(n.detail)){hit=true;break;}
            if(!hit)return false;
        }
        return true;
    }
};
inline const QList<Release>& releases(){
    static const QList<Release> catalog=[]{
        QList<Release> items;
        HMODULE dll=reinterpret_cast<HMODULE>(&__ImageBase);
        HRSRC res=FindResourceW(dll,MAKEINTRESOURCEW(214),RT_RCDATA);
        if(!res)return items;
        const char *bytes=static_cast<const char*>(LockResource(LoadResource(dll,res)));
        if(!bytes)return items;
        auto raw=QByteArray::fromRawData(bytes,SizeofResource(dll,res));
        const auto entries=QJsonDocument::fromJson(raw).array();
        for(const auto &entry:entries){
            auto obj=entry.toObject();
            Release rec{obj["version"].toString(),obj["name"].toString(),obj["title"].toString(),{}};
            const auto notes=obj["notes"].toArray();
            for(const auto &item:notes){
                auto n=item.toArray();
                if(n.size()==3)rec.notes.append({n.at(0).toString(),n.at(1).toString(),n.at(2).toString()});
            }
            if(!rec.version.isEmpty()&&!rec.notes.isEmpty())items.append(std::move(rec));
        }
        return items;
    }();
    return catalog;
}
inline QStringList releaseTerms(const QString &query){
    return query.normalized(QString::NormalizationForm_KC).simplified().toCaseFolded().split(' ',Qt::SkipEmptyParts);
}
}
