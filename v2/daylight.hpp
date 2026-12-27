#pragma once
#include "design.hpp"
namespace bt {
// Only the plugin's own widgets are rendered into this short-lived overlay.
// It never receives focus, pointer events or input meant for the controls.
class Transition:public QWidget{
    QPixmap before;
    QPointF origin;
    bool wipe;
    qreal radius=0;
    Motion time{this};
public:
    static QPixmap capture(QWidget *from){
        if(!from->isVisible()||reduceMotion||from->isMinimized())return {};
        if(auto old=from->findChild<QWidget*>("btTransition",Qt::FindDirectChildrenOnly)){
            old->setObjectName("");old->hide();old->deleteLater();
        }
        return from->grab();
    }
    Transition(QWidget *host,QPixmap image,QPointF center,bool radial):QWidget(host),before(std::move(image)),origin(center),wipe(radial){
        setGeometry(host->rect());setObjectName("btTransition");
        setAttribute(Qt::WA_TransparentForMouseEvents);setAttribute(Qt::WA_NoSystemBackground);
        setFocusPolicy(Qt::NoFocus);
        radius=std::hypot(qMax(origin.x(),width()-origin.x()),qMax(origin.y(),height()-origin.y()))+2;
        connect(&time,&QVariantAnimation::finished,this,[this]{hide();deleteLater();});
        show();raise();
        time.to(1,radial?430:155,radial?QEasingCurve::InOutCubic:QEasingCurve::OutCubic);
    }
    void paintEvent(QPaintEvent*)override{
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
        if(wipe){
            double r=time.n*radius;
            QPainterPath mask;mask.setFillRule(Qt::OddEvenFill);
            mask.addRect(QRectF(rect()));mask.addEllipse(origin,r,r);
            p.setClipPath(mask);p.drawPixmap(0,0,before);p.setClipping(false);
            p.setPen(QPen(alpha(light?"#FFE8A5":"#7BE2E2",int(116*time.bump())),2));
            p.setBrush(Qt::NoBrush);p.drawEllipse(origin,r,r);
        }else{
            p.setOpacity(1-time.n);p.drawPixmap(QPointF(-time.n*6.,0),before);
        }
    }
};
class Skyline:public QWidget {
public:
    Skyline(){
        setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);setMinimumWidth(0);setFixedHeight(68);
        setAttribute(Qt::WA_TransparentForMouseEvents);
    }
    void paintEvent(QPaintEvent*)override{
        if(width()<66)return;
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);p.setClipRect(rect());
        const int w=qMin(width(),354);
        p.translate((width()-354)*.5,0.);
        QLinearGradient sky(0,0,0,68);
        sky.setColorAt(0,QColor(pick("#DBEDF8","#132139")));
        sky.setColorAt(.67,QColor(pick("#FFEDD0","#31586B")));
        sky.setColorAt(1,QColor(pick("#FAE1C3","#395C76")));
        p.fillRect(0,0,354,68,sky);
        if(light){
            p.setBrush(QColor("#FFBD55"));p.drawEllipse(QPointF(189,28),14,14);
            p.setPen(QPen(QColor("#FFFDF4"),1.7,Qt::SolidLine,Qt::RoundCap));
            p.drawLine(45,17,99,17);p.drawLine(84,13,120,13);p.drawLine(204,26,241,26);
            p.drawLine(215,22,258,22);
            p.setPen(QPen(QColor("#537481"),1.25,Qt::SolidLine,Qt::RoundCap));
            for(auto point:{QPointF(139,23),QPointF(149,15),QPointF(164,21)}){
                QPainterPath bird;bird.moveTo(point-QPointF(4,2));bird.quadTo(point-QPointF(1,2),point);
                bird.quadTo(point+QPointF(1,-2),point+QPointF(4,-2));p.drawPath(bird);
            }
        }else{
            p.setBrush(QColor("#D3F5EF"));
            QPainterPath disk,cut;disk.addEllipse(QPointF(189,24),12,12);cut.addEllipse(QPointF(194,19),11,11);
            p.drawPath(disk.subtracted(cut));
            for(int i=0;i<27;i++){
                p.setBrush(alpha("#C9ECFF",115+i*37%118));
                p.drawEllipse(QPointF(45+((i*47)%265),4+((i*23)%30)),.5+(i%3)*.19,.5+(i%3)*.19);
            }
            p.setPen(QPen(QColor("#AAF3E9"),1.1));
            for(auto point:{QPointF(132,17),QPointF(216,26),QPointF(243,9)}){
                p.drawLine(point-QPointF(0,2.8),point+QPointF(0,2.8));
                p.drawLine(point-QPointF(1.9,0),point+QPointF(1.9,0));
            }
        }
        p.setPen(Qt::NoPen);
        auto ridge=[&](QString c,std::initializer_list<QPoint> pts){
            p.setBrush(QColor(c));QPolygon shape;for(auto pt:pts)shape<<pt;p.drawPolygon(shape);
        };
        ridge(pick("#A8CDD0","#396278"),{{0,50},{73,30},{96,37},{126,26},{151,39},{166,35},{184,43},{219,32},{246,43},{282,27},{354,40},{354,68},{0,68}});
        ridge(pick("#7FB6B6","#295269"),{{0,46},{82,37},{109,20},{128,36},{135,34},{170,48},{198,49},{231,33},{244,35},{263,21},{280,35},{320,29},{354,48},{354,68},{0,68}});
        ridge(pick("#E6F2F1","#7A9FAA"),{{94,30},{109,20},{121,30},{111,26},{107,31},{106,26}});
        ridge(pick("#DEF1ED","#7298A9"),{{252,29},{263,21},{275,31},{265,26},{262,31},{260,26}});
        p.setBrush(QColor(pick("#A7DCD4","#387285")));p.drawRect(0,49,354,19);
        p.setPen(QPen(QColor(pick("#FFF2C5","#86C9CA")),1.4,Qt::SolidLine,Qt::RoundCap));
        for(int i=0;i<6;i++)p.drawLine(179+i+(i%2)*5,51+i*3,202-i*2,51+i*3);
        p.setPen(Qt::NoPen);
        ridge(pick("#4C968F","#1A4458"),{{0,40},{85,34},{129,45},{153,48},{173,52},{105,56},{0,62}});
        ridge(pick("#508B8C","#1D3D53"),{{208,54},{242,45},{253,44},{286,37},{354,33},{354,66}});
        auto pine=[&](int x,int y,int h){
            p.setBrush(QColor(pick("#286F70","#112D40")));
            for(int k=0;k<3;k++){
                int w=h*(k+3)/16,top=y-h+k*h/5;
                p.drawPolygon(QPolygon{{x,top},{x-w,top+h/2},{x+w,top+h/2}});
            }
        };
        for(int i=0;i<11;i++){pine(54+i*6,55+i/3,13+(i*7)%22);pine(256+i*6,57-i/3,12+(i*11)%19);}
        ridge(pick("#2E7673","#102B3A"),{{0,46},{49,53},{91,51},{118,55},{138,56},{169,64},{209,65},{263,53},{354,48},{354,68},{0,68}});
        QLinearGradient edges(177-w*.5,0,177+w*.5,0);QColor base(canvas());
        edges.setColorAt(0,base);edges.setColorAt(.04,alpha(canvas(),244));edges.setColorAt(.25,alpha(canvas(),0));
        edges.setColorAt(.75,alpha(canvas(),0));edges.setColorAt(.96,alpha(canvas(),244));edges.setColorAt(1,base);
        p.fillRect(0,0,354,68,edges);
    }
};
}
