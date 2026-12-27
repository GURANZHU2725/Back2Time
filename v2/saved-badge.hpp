#pragma once
#include "design.hpp"

namespace bt::badge {
inline bool protectedWindow(HWND hwnd){
    DWORD flags=0;
    return hwnd&&GetWindowDisplayAffinity(hwnd,&flags)&&flags==0x11;
}
inline bool excludeWindow(HWND hwnd){
    // On pre-2004 Windows the same flag can create a black rectangle.
    if(!hwnd||QOperatingSystemVersion::current()<QOperatingSystemVersion(QOperatingSystemVersion::Windows,10,0,19041))
        return false;
    return SetWindowDisplayAffinity(hwnd,0x11)&&protectedWindow(hwnd);
}
struct Receipt {
    bool clip=false;
    QString detail;
    bool valid()const{return !detail.isEmpty();}
    QString heading()const{return clip?"回放已保存":"录像已保存";}
    static Receipt fromFile(const QString &path,bool clip){
        QFileInfo f(path);
        if(!f.isFile()||f.size()<=0)return {};
        auto bytes=f.size();
        QString size=bytes>=1000000000?QString::number(bytes/1.e9,'f',2)+" GB":
                     bytes>=1000000?QString::number(bytes/1.e6,'f',1)+" MB":QString::number((bytes+999)/1000)+" KB";
        return {clip,QString("%1   ·   %2   ·   %3").arg(f.suffix().left(6).toUpper(),size,QTime::currentTime().toString("HH:mm:ss"))};
    }
};
inline constexpr int savedTime=3250;
inline void drawSaved(QPainter &p,int ms,const Receipt &item,bool day,bool still){
    if(ms<0||ms>=savedTime)return;
    if(still)ms=1300;
    const double enter=out(ms/340.),exit=smooth((ms-savedTime+275)/275.);
    const double alpha=smooth(ms/165.)*(1.-exit),progress=smooth((ms-120)/390.);
    auto color=[=](const char *a,const char *b){return QColor(day?a:b);};
    p.save();p.setRenderHints(QPainter::Antialiasing|QPainter::TextAntialiasing);
    p.setOpacity(alpha);
    p.translate(pad+26*(1.-enter)+exit*13,pad+2-6*(1.-enter));
    p.translate(width-35,36);
    const double size=.91+.09*enter+.014*std::sin(unit(ms/390.)*3.14159265);
    p.scale(size,size);p.translate(35-width,-36);
    const QRectF rect(0,0,width,height);
    p.setPen(Qt::NoPen);
    for(int i=8;i>=1;i--){
        p.setBrush(QColor(5,16,29,day?10-i:20-2*i));
        p.drawRoundedRect(rect.adjusted(-i,3-i,i,i+3),17+i,17+i);
    }
    QLinearGradient bg(0,0,width,height);
    bg.setColorAt(0,color("#E1FAF2","#143B36"));
    bg.setColorAt(.55,color("#F6FCFB","#13252D"));bg.setColorAt(1,color("#F1F7FA","#151E2C"));
    p.setPen(QPen(color("#A2DBCA","#365E5B"),1));
    p.setBrush(bg);p.drawRoundedRect(rect,18,18);
    const QColor accent=color("#007664","#70EACA");
    const QPointF at(36,36);
    double wave=unit((ms-270.)/530.);
    p.setPen(QPen(color("#509F94","#70EACA"),1.5));p.setBrush(Qt::NoBrush);
    p.setOpacity(alpha*.55*(1.-wave));p.drawEllipse(at,19.+wave*11.,19.+wave*11.);
    p.setOpacity(alpha);p.setPen(Qt::NoPen);p.setBrush(accent);
    double radius=18.+2.*std::sin(unit((ms-85.)/420.)*3.14159265);
    p.drawEllipse(at,radius,radius);
    p.setPen(QPen(color("#F9FFFD","#093932"),3.,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
    QPointF a(28,36),b(34,42),c(45,30);
    QPainterPath tick(a);
    tick.lineTo(a+(b-a)*unit(progress*3.));
    if(progress>1./3.)tick.lineTo(b+(c-b)*unit((progress-1./3.)*1.5));
    p.drawPath(tick);
    p.setPen(color("#123836","#F6FAFF"));p.setFont(fontAt(16,650));
    p.drawText(QRectF(69,11,197,25),Qt::AlignLeft|Qt::AlignVCenter,item.heading());
    p.setPen(color("#48636D","#ACC6CF"));p.setFont(fontAt(13,500,"Segoe UI"));
    p.drawText(QRectF(69,36,211,25),Qt::AlignLeft|Qt::AlignVCenter,item.detail);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    auto pic=brandIcon().pixmap(42,42);
    p.drawPixmap(QRect(width-43,24,24,24),pic);
    p.setPen(QPen(accent,2.5,Qt::SolidLine,Qt::RoundCap));
    p.drawLine(QPointF(18,70.7),QPointF(18+(width-36)*(1.-unit((ms-510.)/2470.)),70.7));
    p.restore();
}
}
