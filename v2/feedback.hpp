#pragma once
#include "sound.hpp"
namespace bt {
// Paint the error in the field's own coordinates. The layout and caret stay in place.
class AlertRing final : public QWidget {
    QVariantAnimation timeline;
    qreal progress=1;
public:
    explicit AlertRing(QWidget *field):QWidget(field){
        setObjectName("btAlert");
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_NoSystemBackground);
        setFocusPolicy(Qt::NoFocus);
        setGeometry(field->rect());field->installEventFilter(this);
        timeline.setDuration(390);timeline.setStartValue(0.);timeline.setEndValue(1.);
        connect(&timeline,&QVariantAnimation::valueChanged,this,[this](const QVariant &v){progress=v.toDouble();update();});
    }
    void ring(bool brief){
        show();raise();
        if(!reduceMotion){progress=0;timeline.start();}
        if(brief)QTimer::singleShot(830,this,[this]{dismiss();});
    }
    void dismiss(){
        timeline.stop();setObjectName({});hide();deleteLater();
    }
protected:
    bool eventFilter(QObject *o,QEvent *e)override{
        if(o==parentWidget()&&e->type()==QEvent::Resize)setGeometry(parentWidget()->rect());
        return false;
    }
    void paintEvent(QPaintEvent*)override{
        qreal u=reduceMotion?1.:progress;
        qreal bounce=qSin(u*5.5*3.14159)*(1.-u)*(1.-u)*5.;
        qreal strength=(1.-u)*qSin(3.14159*u);
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
        QColor color(pick("#C3364A","#FF8797"));
        double edge=1.+strength;
        auto r=QRectF(rect()).adjusted(edge+qMax(0.,bounce),edge,-edge+qMin(0.,bounce),-edge);
        p.setPen(QPen(color,1.55+1.7*strength));
        color.setAlpha(9+int(54*strength));p.setBrush(color);
        p.drawRoundedRect(r,9,9);
    }
};
inline void clearAlert(QWidget *field){
    if(!field)return;
    auto ring=field->findChild<QWidget*>("btAlert",Qt::FindDirectChildrenOnly);
    if(ring)static_cast<AlertRing*>(ring)->dismiss();
}
inline void warnField(QWidget *field,bool brief=false,bool sound=true){
    if(!field)return;
    if(!brief){
        for(auto w=field->parentWidget();w;w=w->parentWidget()){
            if(auto scroll=qobject_cast<QScrollArea*>(w)){scroll->ensureWidgetVisible(field,18,30);break;}
        }
        field->setFocus(Qt::OtherFocusReason);
    }
    if(sound)SoundBank::hit(Cue::Error);
    clearAlert(field);
    auto effect=new AlertRing(field);
    effect->ring(brief);
}
inline void watchInput(QWidget *field){
    if(auto spin=qobject_cast<QSpinBox*>(field))
        QObject::connect(spin,&QSpinBox::valueChanged,field,[field]{clearAlert(field);});
    if(auto time=qobject_cast<QTimeEdit*>(field))
        QObject::connect(time,&QTimeEdit::timeChanged,field,[field]{clearAlert(field);});
    auto line=qobject_cast<QLineEdit*>(field);
    if(!line)line=field->findChild<QLineEdit*>();
    if(!line)return;
    QObject::connect(line,&QLineEdit::textChanged,field,[field]{clearAlert(field);});
    QObject::connect(line,&QLineEdit::inputRejected,field,[field]{
        if(field->isVisible()&&field->hasFocus())warnField(field,true);
    });
}
}
