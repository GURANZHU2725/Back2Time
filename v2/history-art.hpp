#pragma once
#include "daylight.hpp"
#include "releases.hpp"
namespace bt {
// The trail, its milestones and the sky use the same day/night palette as the studio.
class ReleaseBanner final:public QWidget {
    Motion arrival{this};
    QLabel *current=nullptr;
public:
    ReleaseBanner(const Release &r,bool latest){
        setFixedHeight(108);setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
        auto content=box(this,true,0,3);content->setContentsMargins(21,0,8,0);content->addStretch();
        auto top=row(10);
        auto version=textLabel("v"+r.version,14,mint,630);version->setProperty("releaseVersion",true);
        top->addWidget(version);
        if(latest){
            current=textLabel("当前版本",12,mint,550);
            current->setFixedSize(66,22);current->setAlignment(Qt::AlignCenter);top->addWidget(current);
        }
        top->addStretch();content->addLayout(top);
        auto title=textLabel(r.title,24,ink,680);title->setProperty("releaseTitle",true);
        content->addWidget(title);
        content->addWidget(textLabel(r.name,13,dim,500));
        content->addStretch();
    }
    void showEvent(QShowEvent *e)override{QWidget::showEvent(e);arrival.pulse(530);}
    void paintEvent(QPaintEvent *)override{
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        QPainterPath clip;clip.addRoundedRect(QRectF(rect()),14,14);p.setClipPath(clip);
        const QColor mist(pick("#E4F5F0","#173132"));
        QLinearGradient sky(0,0,width(),-28);
        sky.setColorAt(0,mist);sky.setColorAt(.4,mist);
        sky.setColorAt(1,QColor(pick("#C2E6F3","#21325C")));p.fillRect(rect(),sky);
        if(current){
            p.setBrush(alpha(sea(),light?24:36));p.drawRoundedRect(QRectF(current->geometry()),7,7);
        }
        p.translate(width()-240,0);
        qreal t=reduceMotion?1:arrival.n;
        p.translate((1-t)*5,0);
        auto dot=[&](double x,double y,double radius,QColor c){p.setBrush(c);p.drawEllipse(QPointF(x,y),radius,radius);};
        if(light){
            dot(174,36,30,QColor(255,252,235,60));dot(174,36,22,QColor(255,252,230,110));
            dot(174,36,16,QColor("#FFB954"));
            p.setPen(QPen(QColor(255,255,255,199),2.3,Qt::SolidLine,Qt::RoundCap));
            for(auto line:{QLineF(75,35,110,35),QLineF(98,29,121,29),QLineF(177,46,215,46),QLineF(206,41,225,41)})p.drawLine(line);
            p.setPen(Qt::NoPen);
        }else{
            dot(174,34,26,QColor(130,194,240,25));
            QPainterPath moon,cut;moon.addEllipse(QPointF(174,34),15,15);cut.addEllipse(QPointF(180,28),14,14);
            p.fillPath(moon.subtracted(cut),QColor("#FFF0C7"));
            for(auto pt:{QPointF(80,28),QPointF(115,15),QPointF(140,36),QPointF(206,18),QPointF(220,36),QPointF(61,56)})
                dot(pt.x(),pt.y(),1.4,QColor("#B1D4F0"));
        }
        auto ridge=[&](QPolygonF path,const char *day,const char *night){
            p.setBrush(QColor(pick(day,night)));p.drawPolygon(path);
        };
        ridge({{-6,78},{63,55},{79,62},{129,38},{182,71},{208,50},{249,68},{249,114},{-6,114}},"#95CDCF","#395678");
        ridge({{5,91},{84,62},{107,74},{149,52},{173,60},{206,37},{250,75},{250,114},{5,114}},"#5AAEAD","#2D6071");
        ridge({{23,111},{124,70},{155,80},{194,55},{223,72},{249,63},{249,116}},"#358782","#1D464F");
        ridge({{76,114},{140,88},{183,95},{216,75},{245,84},{245,116}},"#1A6964","#11353B");
        QPainterPath trail;trail.moveTo(59,107);trail.cubicTo(93,108,107,88,125,89);
        trail.cubicTo(173,91,174,60,205,60);
        p.setPen(QPen(QColor(pick("#E8FFF2","#7DE8D0")),2,Qt::DotLine,Qt::RoundCap));
        p.drawPath(trail);
        p.setPen(QPen(QColor(pick("#FFFFFF","#CAFAF0")),1.8));
        for(double f:{.22,.5,.76,1.}){
            QPointF pt=trail.pointAtPercent(f);
            const auto grow=qBound(0.,1.-qAbs(t-f)*6.,1.)*(1.-t);
            dot(pt.x(),pt.y(),(f==1.?4.:3.)+3.*grow,QColor(f==1.?"#FFB755":pick("#158271","#188878")));
        }
        p.setPen(Qt::NoPen);
        QLinearGradient fade(2,0,103,0);fade.setColorAt(0,mist);
        auto transparent=mist;transparent.setAlpha(0);fade.setColorAt(1,transparent);
        p.fillRect(QRectF(-10,0,115,112),fade);
    }
};
class HistoryRail final:public QStyledItemDelegate {
    QListWidget *view;
public:
    Motion pulse;
    HistoryRail(QListWidget *w):QStyledItemDelegate(w),view(w),pulse(w->viewport()){}
    QSize sizeHint(const QStyleOptionViewItem&,const QModelIndex&)const override{return {195,45};}
    void paint(QPainter *p,const QStyleOptionViewItem &opt,const QModelIndex &index)const override{
        const int id=index.data(Qt::UserRole).toInt();
        const auto &r=releases().at(id);
        const bool active=opt.state&QStyle::State_Selected,hovered=opt.state&QStyle::State_MouseOver;
        const bool focus=active&&view->hasFocus()&&view->testAttribute(Qt::WA_KeyboardFocusChange);
        p->save();p->setRenderHint(QPainter::Antialiasing);p->setRenderHint(QPainter::TextAntialiasing);
        const QRectF area(opt.rect);const qreal y=area.center().y();const qreal x=area.left()+17;
        p->setPen(focus?QPen(QColor(sea()),1):QPen(Qt::NoPen));
        if(active||hovered){
            p->setBrush(active?QColor(selectedFill()):QColor(well()));
            p->drawRoundedRect(area.adjusted(1,2,-2,-2),10,10);
        }
        p->setPen(QPen(QColor(lineColor()),1.5));
        if(index.row())p->drawLine(QPointF(x,area.top()),QPointF(x,y-5));
        if(index.row()+1<view->count())p->drawLine(QPointF(x,y+5),QPointF(x,area.bottom()));
        if(active){
            p->setPen(Qt::NoPen);p->setBrush(alpha(sea(),34));p->drawEllipse(QPointF(x,y),8.+pulse.bump()*2,8.+pulse.bump()*2);
        }
        p->setPen(QPen(QColor(active||id==0?sea():minor()),1.5));
        p->setBrush(QColor(active||id==0?sea():canvas()));p->drawEllipse(QPointF(x,y),3.5,3.5);
        p->setPen(QColor(active?sea():fore()));p->setFont(fontAt(14,active?700:600,"Segoe UI"));
        p->drawText(QRectF(area.x()+33,y-13,48,26),Qt::AlignLeft|Qt::AlignVCenter,r.version);
        p->setPen(QColor(active?sea():minor()));p->setFont(fontAt(14,active?600:450));
        p->drawText(QRectF(area.x()+85,y-13,area.width()-90,26),Qt::AlignLeft|Qt::AlignVCenter,
                    p->fontMetrics().elidedText(r.title,Qt::ElideRight,int(area.width())-91));
        p->restore();
    }
};
}
