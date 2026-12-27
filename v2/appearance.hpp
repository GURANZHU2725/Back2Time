#pragma once
#include "model.hpp"
#include <cmath>
namespace bt {
struct Appearance {
    enum Mode { Day, Night, Auto };
    int mode=Auto, sunrise=420, sunset=1140;
    bool reduced=false,sounds=true,gameBadge=true;
    int volume=20;
    // Global output preferences are independent of unsaved app edits.
    bool saveBadge=true,replayMkv=true,matchCanvas=false,hdr=false,forceSDR=false;
    int white=0; // 0 = use the display reference for a verified HDR input.
    bool isDay(QTime t) const {
        if(mode!=Auto)return mode==Day;
        int m=t.hour()*60+t.minute();
        return sunrise<sunset?(m>=sunrise&&m<sunset):(m>=sunrise||m<sunset);
    }
    static QTime at(int m){return QTime(m/60,m%60);}
    static QString config(const QString &rules){return QFileInfo(rules).dir().filePath("appearance.json");}
    bool valid()const{
        return mode>=Day&&mode<=Auto&&sunrise>=0&&sunset>=0&&sunrise<1440&&sunset<1440&&sunset!=sunrise;
    }
    static Appearance load(const QString &rules){
        QFile f(config(rules));if(!f.open(QIODevice::ReadOnly))return {};
        const auto j=QJsonDocument::fromJson(f.readAll()).object();Appearance p;
        p.mode=j["mode"].toInt(Auto);p.sunrise=j["day"].toInt(420);p.sunset=j["night"].toInt(1140);
        p.reduced=j["reduceMotion"].toBool();p.gameBadge=j["gameBadge"].toBool(true);
        p.sounds=j["sounds"].toBool(true);p.volume=qBound(0,j["volume"].toInt(20),100);
        p.saveBadge=j["saveBadge"].toBool(true);p.replayMkv=j["replayMkv"].toBool(true);
        p.matchCanvas=j["matchCanvas"].toBool();p.hdr=j["hdr"].toBool();p.forceSDR=j["forceSDR"].toBool();
        p.white=j["white"].toInt();if(p.white<80||p.white>480)p.white=0;
        return p.valid()?p:Appearance{};
    }
    bool save(const QString &rules)const{
        if(!valid()||!QDir().mkpath(QFileInfo(rules).absolutePath()))return false;
        QSaveFile f(config(rules));
        auto data=QJsonDocument(QJsonObject{{"mode",mode},{"day",sunrise},{"night",sunset},{"reduceMotion",reduced},{"gameBadge",gameBadge},{"sounds",sounds},{"volume",volume},
            {"saveBadge",saveBadge},{"replayMkv",replayMkv},{"matchCanvas",matchCanvas},{"hdr",hdr},{"forceSDR",forceSDR},{"white",white}}).toJson();
        return f.open(QIODevice::WriteOnly)&&f.write(data)==data.size()&&f.commit();
    }
};
// Private to this module. Never replace the palette or stylesheet of OBS.
inline bool light=false,reduceMotion=false;
inline void setAppearance(const Appearance &p,QTime t){
    BOOL systemAnimations=TRUE;
    SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&systemAnimations,0);
    light=p.isDay(t);reduceMotion=p.reduced||!systemAnimations;
}
inline QString pick(const char *day,const char *night){return QString::fromLatin1(light?day:night);}
inline const QString ink="#F1F4FA",dim="#9AA7BD",mint="#65E5C1",lavender="#B69BFF";
inline QString fore(){return pick("#142D38","#F0F5FC");}
inline QString minor(){return pick("#536776","#A5B5C9");}
inline QString sea(){return pick("#006E61","#66E6C3");}
inline QString lineColor(){return pick("#D9E3E8","#303B4A");}
inline QString canvas(){return pick("#FBFDFE","#131922");}
inline QString surface(){return pick("#FFFFFF","#1C2532");}
inline QString well(){return pick("#F0F5F8","#0F151F");}
inline QString selectedFill(){return pick("#DDF6EE","#183A36");}
inline QString tintText(QString role){
    if(role==ink)return fore();
    if(role==dim||role=="#B9C6D9"||role=="#CBD5E5")return minor();
    if(role==mint)return sea();
    if(!light)return role;
    if(role==lavender)return "#6948C0";
    if(role=="#6EBCFF"||role=="#8EAFFF"||role=="#8AC5FF")return "#2864AC";
    if(role=="#F9AA79"||role=="#FFAE98")return "#A64E25";
    if(role=="#FF8B9F")return "#B73359";
    if(role=="#7DDDE7")return "#006D86";
    if(role=="#BAC6DB"||role=="#B1BBD0")return minor();
    return role;
}
inline QColor blend(QColor a,QColor b,qreal t){
    t=qBound(0.,t,1.);
    return QColor::fromRgbF(float(a.redF()+(b.redF()-a.redF())*t),float(a.greenF()+(b.greenF()-a.greenF())*t),
        float(a.blueF()+(b.blueF()-a.blueF())*t),float(a.alphaF()+(b.alphaF()-a.alphaF())*t));
}
// Reversible single-property animation. Interruptions start at the displayed value.
struct Motion:QVariantAnimation {
    qreal n=0;
    QWidget *host;
    explicit Motion(QWidget *w):host(w){
        connect(this,&QVariantAnimation::valueChanged,w,[this](QVariant x){n=x.toReal();host->update();});
    }
    void to(qreal end,int ms=160,QEasingCurve::Type easing=QEasingCurve::OutCubic){
        stop();
        if(!host->isVisible()||reduceMotion||qFuzzyCompare(n+1,end+1)){
            n=end;host->update();return;
        }
        setEasingCurve(easing);setDuration(ms);setStartValue(n);setEndValue(end);start();
    }
    void pulse(int ms=315){stop();n=0;to(1,ms,QEasingCurve::OutQuad);}
    qreal bump()const{return reduceMotion?0:qSin(n*3.141592653589793);}
};
}
