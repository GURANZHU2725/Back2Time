#pragma once
#include "theme.hpp"
#include "sound.hpp"
namespace bt {
// OBS themes can set max-height below a fixed control's declared height.
// Reconcile the style bounds after Qt's initial polish.
inline void alignControls(QWidget *root){
    for(auto w:root->findChildren<QWidget*>()){
        if(w->property("btHeight").isValid())w->setFixedHeight(w->property("btHeight").toInt());
        else if(w->minimumHeight()>w->maximumHeight())w->setFixedHeight(w->minimumHeight());
    }
}

inline QFont fontAt(int px,int weight=400,QString family="Microsoft YaHei UI"){
    QFont f(family);f.setPixelSize(px);f.setWeight((QFont::Weight)weight);return f;
}
inline QString glyph(QString name){
    static const QMap<QString,QString> icons{
        {"游戏","M7 6h10c2 0 3 2 3.5 4l1.3 7c.5 2.8-2 3.5-3.4 2l-3-3H8.6l-3 3c-1.4 1.5-3.9.8-3.4-2l1.3-7C4 8 5 6 7 6z M6 11h4 M8 9v4 M16 12h.1 M18 10h.1"},
        {"学习","M2 9l10-5 10 5-10 5z M6 11v6q6 4 12 0v-6 M22 9v7"},
        {"会议","M5 6h9q2 0 2 2v8q0 2-2 2H5q-2 0-2-2V8q0-2 2-2 M16 10l5-3v10l-5-3"},
        {"创作","M4 20l2-6L17 3l4 4-11 11-6 2z M14 6l4 4M6 14l4 4M13 20h8"},
        {"影音","M5 4h14q2 0 2 2v12q0 2-2 2H5q-2 0-2-2V6q0-2 2-2M10 8.5l5 3.5-5 3.5z"},
        {"办公","M4 7h16q2 0 2 2v9q0 2-2 2H4q-2 0-2-2V9q0-2 2-2M8 7V4h8v3M2 12q10 4 20 0M12 12v3"},
        {"浏览","M21 12a9 9 0 1 1-18 0 9 9 0 1 1 18 0M3 12h18M12 3q-8 9 0 18 8-9 0-18"},
        {"其他","M3 4h7v7H3z M14 4h7v7h-7z M3 15h7v6H3z M14 15h7v6h-7z"},
        {"bell","M5 10a7 7 0 0 1 14 0v4l2 3H3l2-3z M9 20a4 4 0 0 0 6 0"},
        {"folder","M3 7V5h6l2 2h9q1 0 1 2v9q0 2-2 2H5q-2 0-2-2V7 M3 10h18"},
        {"spark","M10 4q1 8 8 9-7 1-8 9-1-8-8-9 7-1 8-9z M19 2v6 M16 5h6"},
        {"plus","M5 12h14 M12 5v14"},{"close","M6 6l12 12M18 6L6 18"},
        {"down","M6 9l6 6 6-6"},{"right","M9 6l6 6-6 6"},
        {"trash","M4 6h16 M9 6V3h6v3M6 6l1 15h10l1-15M10 10v7M14 10v7"},
        {"check","M4 12l5 5L20 6"},{"search","M17 10a7 7 0 1 1-14 0 7 7 0 1 1 14 0M15 15l6 6"},
        {"display","M3 5h18v12H3z M12 17v3M8 20h8 M7 9h5"},
        {"tune","M3 7h4M11 7h10M3 17h10M17 17h4 M11 7a2 2 0 1 1-4 0 2 2 0 1 1 4 0 M17 17a2 2 0 1 1-4 0 2 2 0 1 1 4 0"},
        {"bolt","M13 2L4 14h7l-1 8 10-13h-8z"},
        {"shield","M12 3L4 6v5q0 6 8 10 8-4 8-10V6z M9 12l2 2 4-5"},
        {"help","M21 12a9 9 0 1 1-18 0 9 9 0 1 1 18 0 M9 9a3 3 0 1 1 5 2q-2 1-2 3M12 17h.1"},
        {"arrow","M4 12h16 M14 6l6 6-6 6"},
        {"auto","M4 9a8 8 0 1 1 1 8M4 4v5h5 M12 8v5l3 1"},
        {"record","M21 12a9 9 0 1 1-18 0 9 9 0 1 1 18 0 M15 12a3 3 0 1 1-6 0 3 3 0 1 1 6 0"},
        {"replay","M4 9a8.5 8.5 0 1 1 0 6M4 4v5h5 M10 8l6 4-6 4z"},
        {"both","M12 5H5q-2 0-2 2v10q0 2 2 2h14q2 0 2-2v-4 M20 4a3 3 0 1 1-6 0 3 3 0 1 1 6 0M9 9l5 3-5 3z"},
        {"keyboard","M2 6h20v12H2zM5 9h.1M8 9h.1M11 9h.1M14 9h.1M18 9h.1M6 12h.1M9 12h.1M12 12h.1M15 12h.1M18 12h.1M8 15h8"},
        {"focus","M4 9V4h5M15 4h5v5M4 15v5h5M15 20h5v-5 M15 12a3 3 0 1 1-6 0 3 3 0 1 1 6 0"},
        {"sun","M17 12a5 5 0 1 1-10 0 5 5 0 1 1 10 0M12 2v2M12 20v2M2 12h2M20 12h2M5 5l1.5 1.5M17.5 17.5L19 19M5 19l1.5-1.5M17.5 6.5L19 5"},
        {"moon","M20.9 14a9 9 0 1 1-11-11 8.3 8.3 0 0 0 11 11zM17 3v5M14.5 5.5h5M21 10h.1"},
        {"clock","M21 12a9 9 0 1 1-18 0 9 9 0 1 1 18 0M12 7v5l3 2"},
        {"cycle","M4 9a8.5 8.5 0 0 1 14-3l2 2M20 4v4h-4M20 15a8.5 8.5 0 0 1-14 3l-2-2M4 20v-4h4"},
        {"disk","M3 14l2.5-9h13l2.5 9v4q0 2-2 2H5q-2 0-2-2zM3 13h18M6 16.5h.2M9 16.5h.2M14 16.5h4"},
        {"audio","M3 9h4l5-4v14l-5-4H3z M16 8q4 4 0 8M19 5q7 7 0 14"},
        {"boot","M12 2v10M7 5a9 9 0 1 0 10 0"},
        {"play","M7 4v16l12-8z"},
        {"up","M6 15l6-6 6 6"}
    };
    return icons.value(name);
}
inline QString accent(const QString &group){
    const QStringList palette{lavender,"#6EBCFF",mint,"#F9AA79","#FF8B9F","#8EAFFF","#7DDDE7","#BAC6DB"};
    return palette.value(categories.indexOf(group),mint);
}
inline QColor alpha(QString c,int a){QColor col(c);col.setAlpha(a);return col;}
inline QPixmap iconMap(QString name,QString color,int size){
    QPixmap pix;
    QString cache="b2t2/"+name+color+QString::number(size);
    if(QPixmapCache::find(cache,&pix))return pix;
    pix=QPixmap(size*2,size*2);pix.fill(Qt::transparent);pix.setDevicePixelRatio(2);
    QPainter p(&pix);
    QString shape="<path d='"+glyph(name)+"'/>";
    auto xml=QString("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' stroke='%1' stroke-width='1.75' fill='none' stroke-linejoin='round' stroke-linecap='round'>%2</svg>").arg(color,shape);
    QSvgRenderer svg(xml.toUtf8());svg.render(&p,QRectF(0,0,size,size));p.end();
    QPixmapCache::insert(cache,pix);return pix;
}
inline void updateLabel(QLabel *label){
    const QString art=label->property("btSvg").toString();
    if(!art.isEmpty())label->setPixmap(iconMap(art,tintText(label->property("btRole").toString()),label->width()));
    else if(label->property("btPx").isValid()&&label->objectName().isEmpty())
        label->setStyleSheet(QString("font-size:%1px;color:%2;font-weight:%3;background:transparent;border:0;padding:0;")
            .arg(label->property("btPx").toInt()).arg(tintText(label->property("btRole").toString())).arg(label->property("btWeight").toInt()));
}
inline void repaintTheme(QWidget *root){
    root->setStyleSheet(themeStyle());
    for(auto label:root->findChildren<QLabel*>())updateLabel(label);
    alignControls(root);
    root->update();
}
inline void drawGlyph(QPainter &p,QPointF center,QString name,QString color,int size,qreal phase);
class Symbol:public QLabel {
public:
    Motion motion{this};
    Symbol(QString name,QString color,int size){
        setFixedSize(size,size);setProperty("btSvg",name);setProperty("btRole",color);
    }
    void paintEvent(QPaintEvent*)override{
        QPainter p(this);drawGlyph(p,{width()/2.,height()/2.},property("btSvg").toString(),
            tintText(property("btRole").toString()),width(),motion.n);
    }
};
inline Symbol *symbol(QString name,QString color=dim,int size=18){
    return new Symbol(name,color,size);
}
inline QLabel *textLabel(QString text,int px=14,QString color=ink,int weight=400){
    auto l=new QLabel(text);l->setTextFormat(Qt::PlainText);
    l->setProperty("btRole",color);l->setProperty("btPx",px);l->setProperty("btWeight",weight);updateLabel(l);
    return l;
}
inline QFrame *panel(const char *name="panel"){
    auto f=new QFrame;f->setObjectName(name);return f;
}
inline QBoxLayout *box(QWidget *w,bool vertical,int margin=0,int gap=0){
    QBoxLayout *b=vertical?static_cast<QBoxLayout*>(new QVBoxLayout(w)):static_cast<QBoxLayout*>(new QHBoxLayout(w));
    b->setContentsMargins(margin,margin,margin,margin);b->setSpacing(gap);return b;
}
inline QHBoxLayout *row(int gap=10){auto l=new QHBoxLayout;l->setSpacing(gap);l->setContentsMargins(0,0,0,0);return l;}
inline QFrame *line(){auto f=panel("line");f->setFixedHeight(1);return f;}
inline void drawGlyph(QPainter &p,QPointF center,QString name,QString color,int size,qreal phase){
    if(name.isEmpty())return;
    p.save();
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    const qreal beat=reduceMotion?0:qSin(phase*3.14159265);
    p.translate(center);
    if(name=="replay"||name=="auto")p.rotate(-44*beat);
    else if(name=="sun"||name=="spark"||name=="tune"||name=="plus")p.rotate(36*beat);
    else if(name=="up"||name=="down"||name=="arrow")p.translate(name=="arrow"?3*beat:0,(name=="up"?-3:name=="down"?3:0)*beat);
    else if(name=="search"||name=="focus")p.translate(2*beat*qCos(6.28*phase),-2.5*beat);
    else if(name=="folder"||name=="display"||name=="both")p.translate(0,-2.5*beat);
    else if(name=="check"&&beat>.02){
        p.setClipRect(QRectF(-size/2.,-size/2.,size*qMin(phase*2.1,1.),size));
    }else p.rotate(beat*qSin(phase*6.28)*20);
    qreal scale=1+beat*(name=="spark"||name=="sun"?.21:.12);
    p.scale(scale,scale);
    p.drawPixmap(QPointF(-size/2.,-size/2.),iconMap(name,color,size));
    p.restore();
}
class Action:public QPushButton {
public:
    QString type,shape,color;
    Motion hover{this},press{this},select{this},pulse{this};
    Action(QString label,QString key,QString symbol,QString hue):QPushButton(label),type(key),shape(symbol),color(hue){
        setObjectName(key);setCursor(Qt::PointingHandCursor);setAutoDefault(false);setAttribute(Qt::WA_LayoutUsesWidgetRect);
        setMouseTracking(true);
        if(label.isEmpty()){setFixedSize(34,34);setAccessibleName(symbol);}
        else setFixedHeight(39);
        setProperty("btHeight",key=="skin"?32:key=="tab"?42:key=="preset"?75:key=="ghost"||key=="clear"?34:39);
        connect(this,&QPushButton::pressed,this,[this]{
            press.to(1,74);pulse.pulse();
            if(!property("quietButton").toBool())SoundBank::hit(Cue::Press);
        });
        connect(this,&QPushButton::clicked,this,[this]{
            if(isCheckable())SoundBank::hit(Cue::Select);
        });
        connect(this,&QPushButton::released,this,[this]{press.to(0,175,QEasingCurve::OutQuart);});
        connect(this,&QPushButton::toggled,this,[this](bool yes){
            select.to(yes?1:0,yes?210:150);
            if(yes&&pulse.state()!=QAbstractAnimation::Running&&isVisible())pulse.pulse();
        });
    }
    QSize sizeHint()const override{
        if(text().isEmpty())return {34,34};
        bool compact=type=="tab"||type=="ghost"||type=="period"||type=="skin";
        int length=QFontMetrics(fontAt(type=="period"||type=="skin"?13:14,600)).horizontalAdvance(text());
        return {length+(shape.isEmpty()?0:25)+(compact?20:32),type=="skin"?32:39};
    }
    QSize minimumSizeHint()const override{return sizeHint();}
    void enterEvent(QEnterEvent *e)override{QPushButton::enterEvent(e);hover.to(1,125);}
    void leaveEvent(QEvent *e)override{QPushButton::leaveEvent(e);hover.to(0,160);}
    void hideEvent(QHideEvent *e)override{
        QPushButton::hideEvent(e);hover.stop();hover.n=0;press.stop();press.n=0;
        pulse.stop();pulse.n=1;select.stop();select.n=isChecked()?1:0;
    }
    void showEvent(QShowEvent *e)override{QPushButton::showEvent(e);select.stop();select.n=isChecked()?1:0;}
    void paintEvent(QPaintEvent*)override{
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);p.setRenderHint(QPainter::TextAntialiasing);
        qreal h=isEnabled()?hover.n:0, s=select.n, d=press.n;
        bool tab=type=="tab",skin=type=="skin",ghost=type=="ghost"||type=="clear";
        bool primary=type=="cta",sub=type=="sub",period=type=="period";
        QColor fg(fore()),accent(sea()),soft(selectedFill()),muted(minor()),base(surface()),clear(0,0,0,0);
        QColor outline=QColor(lineColor()),bg=base,icon(tintText(color));
        if(tab||ghost||skin){
            bg=blend(clear,alpha(minor(),22),h);outline=clear;fg=blend(muted,fg,h);
            if(ghost&&type=="clear"){
                bg=blend(clear,alpha("#E15572",35),h);fg=blend(muted,QColor(pick("#A5284B","#FF9BAA")),h);
            }
            if(skin){bg=blend(bg,QColor(pick("#FFFFFF","#344258")),s);fg=blend(fg,accent,s);}
            if(tab)fg=blend(fg,accent,s);
            icon=type=="clear"?fg:blend(QColor(tintText(color)),fg,tab||skin?s:h);
        }else if(primary){
            bg=blend(accent,QColor(pick("#005E52","#8FF1D4")),h);
            fg=QColor(pick("#FFFFFF","#0A312A"));outline=clear;icon=fg;
        }else if(sub||period){
            qreal f=sub?1:s;
            bg=blend(base,soft,f);fg=blend(fg,accent,f);icon=fg;
            outline=blend(outline,alpha(sea(),sub?62:145),f);
            bg=blend(bg,accent,h*.08);outline=blend(outline,accent,.4*h);
        }else{bg=blend(bg,QColor(selectedFill()),h*.72);outline=blend(outline,accent,h*.64);icon=fg;}
        if(!isEnabled()){
            bg=ghost?clear:QColor(pick("#EBF0F3","#222C39"));fg=QColor(minor());icon=fg;outline=clear;
        }
        bg=blend(bg,fg,.08*d);
        QRectF rect=QRectF(this->rect()).adjusted(.7,.7,-.7,-.7);
        p.save();p.translate(rect.center());p.scale(1-.035*d,1-.055*d);p.translate(-rect.center());
        p.setPen(QPen(outline,1));p.setBrush(bg);p.drawRoundedRect(rect,skin?8:9,skin?8:9);
        int fs=period||skin?13:14;
        p.setFont(fontAt(fs,(isChecked()||primary||sub)?600:500));
        int iconSize=skin?17:18;
        auto textWidth=p.fontMetrics().horizontalAdvance(text());int space=text().isEmpty()?0:7;
        int group=textWidth+(shape.isEmpty()?0:iconSize+space);
        qreal x=(width()-group)/2.;
        if(!shape.isEmpty()){
            drawGlyph(p,{x+iconSize/2.,height()/2.},shape,icon.name(),iconSize,pulse.n);
            x+=iconSize+space;
        }
        p.setPen(fg);
        p.drawText(QRectF(x,0,textWidth+2,height()),Qt::AlignLeft|Qt::AlignVCenter,text());
        p.restore();
        if(tab&&s>.001){
            p.setPen(Qt::NoPen);p.setBrush(accent);
            double span=(width()-16)*s;
            p.drawRoundedRect(QRectF((width()-span)/2.,height()-3,span,2.8),1.4,1.4);
        }
        if(hasFocus()&&testAttribute(Qt::WA_KeyboardFocusChange)){
            p.setPen(QPen(QColor(pick("#2372D4","#A7CEFF")),1.6));p.setBrush(Qt::NoBrush);p.drawRoundedRect(rect.adjusted(.6,.6,-.6,-.6),8,8);
        }
    }
};
inline Action *button(QString label,const char *type="button",QString sym={},QString color=dim){
    return new Action(label,QString::fromLatin1(type),sym,color);
}
class Toggle:public QAbstractButton {
    Motion slide{this},press{this},hover{this};
public:
    explicit Toggle(QString name){
        setCheckable(true);setAccessibleName(name);setToolTip(name);setCursor(Qt::PointingHandCursor);
        setFixedSize(44,26);
        connect(this,&QAbstractButton::toggled,this,[this](bool on){slide.to(on?1:0,180,QEasingCurve::OutQuart);});
        connect(this,&QAbstractButton::pressed,this,[this]{
            press.to(1,70);if(!property("quietButton").toBool())SoundBank::hit(Cue::Press);
        });
        connect(this,&QAbstractButton::clicked,this,[this](bool on){
            if(!property("quietButton").toBool())SoundBank::hit(on?Cue::Select:Cue::Off);
        });
        connect(this,&QAbstractButton::released,this,[this]{press.to(0,125);});
    }
    void enterEvent(QEnterEvent *e)override{QAbstractButton::enterEvent(e);hover.to(1,100);}
    void leaveEvent(QEvent *e)override{QAbstractButton::leaveEvent(e);hover.to(0,140);}
    void paintEvent(QPaintEvent*)override{
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
        if(!isEnabled())p.setOpacity(.6);
        auto from=QColor(pick("#7C8D9C","#465568"));
        p.setPen(hasFocus()?QPen(QColor(pick("#327BC2","#BBE1FF")),1.4):QPen(Qt::NoPen));
        auto color=blend(from,QColor(sea()),slide.n);
        p.setBrush(blend(color,QColor(fore()),hover.n*.08));p.drawRoundedRect(QRectF(1,1,42,24),12,12);
        p.setPen(Qt::NoPen);p.setBrush(blend(QColor("#FFFFFF"),QColor(pick("#FFFFFF","#103E35")),slide.n));
        p.drawRoundedRect(QRectF(4+18*slide.n-press.n*3*slide.n,4,18+press.n*3,18),9,9);
    }
};
class Combo:public QComboBox {
    Motion open{this};
public:
    Combo(){setAttribute(Qt::WA_LayoutUsesWidgetRect);setFixedHeight(41);setCursor(Qt::PointingHandCursor);setView(new QListView);
        connect(this,&QComboBox::activated,this,[](int){SoundBank::hit(Cue::Select);});
    }
    void showPopup()override{SoundBank::hit(Cue::Press);open.to(1);QComboBox::showPopup();}
    void hidePopup()override{open.to(0);QComboBox::hidePopup();}
    void paintEvent(QPaintEvent *e)override{
        QComboBox::paintEvent(e);QPainter p(this);p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.translate(width()-19,height()/2.);p.rotate(180*open.n);p.drawPixmap(-8,-8,iconMap("down",minor(),16));
    }
};
class Preset:public Action{
    int mode;
public:
    Preset(const QString &name,int index):Action(name,"preset",{},dim),mode(index){
        setCheckable(true);setFixedHeight(75);setMinimumWidth(0);
        setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
    }
    QSize sizeHint()const override{return {178,75};}
    QSize minimumSizeHint()const override{return {130,75};}
    void paintEvent(QPaintEvent *)override{
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);p.setRenderHint(QPainter::TextAntialiasing);
        auto s=select.n,h=hover.n,d=press.n;
        auto bg=blend(QColor(surface()),QColor(selectedFill()),qMin(1.,s+h*.34+d*.22));
        auto border=blend(QColor(lineColor()),QColor(sea()),qMin(1.,s*.86+h*.42));
        p.translate(width()*.5,height()*.5);p.scale(1.-.028*d,1.-.044*d);p.translate(-width()*.5,-height()*.5);
        auto rect=QRectF(this->rect()).adjusted(1,1,-1,-1);
        p.setBrush(bg);p.setPen(QPen(hasFocus()&&testAttribute(Qt::WA_KeyboardFocusChange)?QColor("#568ADE"):border,1+.5*s));
        p.drawRoundedRect(rect,12,12);
        auto color=tintText(QStringList{mint,"#8AC5FF",lavender,"#FF8B9F","#8AC5FF",lavender}[mode]);
        auto hue=blend(QColor(color),QColor(sea()),s);
        const bool narrow=width()<177;int offset=narrow?38:51;
        drawGlyph(p,{narrow?20.:27.,height()/2.},QStringList{"auto","display","游戏","record","replay","both"}[mode],hue.name(),narrow?21:25,pulse.n);
        p.setFont(fontAt(narrow?13:15,600));p.setPen(blend(QColor(fore()),QColor(sea()),s));
        p.drawText(offset,32,QStringList{"跟随 OBS","日常","游戏","仅完整录制","只回放","录制＋回放"}[mode]);
        p.setFont(fontAt(12,400));p.setPen(QColor(minor()));
        p.drawText(offset,53,QStringList{"使用原设置","6 Mbps · 30 FPS","20 Mbps · 60 FPS","保存全程","按需保存片段","全程和片段"}[mode]);
        if(s>.01){
            p.save();p.translate(width()-17,16);p.scale(s,s);
            p.setBrush(QColor(sea()));p.setPen(Qt::NoPen);p.drawEllipse(QPointF(),8,8);
            drawGlyph(p,{0,0},"check",pick("#FFFFFF","#123D33"),14,pulse.n);p.restore();
        }
    }
};
class RuleItem:public QWidget{
    Motion selection{this},reaction{this};
    bool selected=false;
public:
    Rule rule;bool matched=false;
    QString group;
    explicit RuleItem(const Rule &r):rule(r),group(r.group()){setFixedHeight(66);setAttribute(Qt::WA_TransparentForMouseEvents);}
    void choose(bool enabled){
        if(selected==enabled)return;
        selected=enabled;selection.to(enabled?1:0,185);
        if(enabled)reaction.pulse(325);
    }
    void paintEvent(QPaintEvent*)override{
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
        auto hue=tintText(accent(group));
        p.setPen(Qt::NoPen);QColor fill(selectedFill());
        fill.setAlphaF(selection.n);p.setBrush(fill);p.drawRoundedRect(rect().adjusted(1,1,-1,-1),11,11);
        if(!rule.enabled)p.setOpacity(.78);
        p.translate(2*selection.n,0);
        p.setBrush(alpha(hue,light?24:36));p.drawRoundedRect(QRect(12,14,38,38),11,11);
        drawGlyph(p,{31,33},group,hue,22,reaction.n);
        p.setFont(fontAt(15,600));p.setPen(QColor(fore()));
        p.drawText(62,28,p.fontMetrics().elidedText(rule.label(),Qt::ElideRight,width()-92));
        p.setFont(fontAt(12));p.setPen(QColor(minor()));
        auto detail=group+"  ·  "+(rule.enabled?(rule.fps?QString::number(rule.fps)+" FPS":"跟随 OBS"):"已暂停");
        if(rule.enabled&&rule.mode!=Rule::Full)detail=(rule.mode==Rule::ReplayOnly?"只回放":"录制＋回放")+QString("  ·  ")+timeLabel(rule.seconds);
        p.drawText(62,48,detail);
        if(matched&&rule.enabled){p.setPen(Qt::NoPen);p.setBrush(QColor(sea()));p.drawEllipse(width()-23,30,7,7);}
    }
};
class Illustration:public QWidget{
public:
    QTimer frames;
    Motion greeting{this};
    qreal phase=0;
    Illustration(){
        setObjectName("welcomeArt");setFixedHeight(180);
        frames.setTimerType(Qt::PreciseTimer);frames.setInterval(33);
        connect(&frames,&QTimer::timeout,this,[this]{
            if(reduceMotion||!isVisible()){frames.stop();phase=0;update();return;}
            if(!window()->isMinimized()&&window()->isVisible()){
                phase+=.047;update(QRect(width()/2-200,0,400,180));
            }
        });
    }
    void sync(){if(isVisible()&&!reduceMotion)frames.start();else{frames.stop();phase=0;update();}}
    void showEvent(QShowEvent *e)override{QWidget::showEvent(e);sync();}
    void hideEvent(QHideEvent *e)override{frames.stop();QWidget::hideEvent(e);}
    void enterEvent(QEnterEvent *e)override{QWidget::enterEvent(e);greeting.pulse(550);}

    void paintEvent(QPaintEvent*)override{
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);p.translate(width()/2,90);
        p.save();p.scale(1.95,1);QRadialGradient g(0,0,90);g.setColorAt(0,alpha(sea(),48));g.setColorAt(1,alpha(mint,0));
        p.fillRect(-91,-90,182,180,g);p.restore();
        p.setPen(Qt::NoPen);
        for(int i=-12;i<=12;i++)for(int j=-4;j<=4;j++){
            p.setBrush(alpha("#82AFC5",qMax(0,122-qAbs(i)*6-qAbs(j)*15)));p.drawEllipse(QPointF(i*15,j*15),1.1,1.1);
        }
        const double t=reduceMotion?0:phase;
        const double pulse=greeting.bump();
        p.translate(0.,3.*qSin(t)-pulse*3);
        p.save();p.rotate(-10+qSin(t)*1.7);p.setPen(QColor("#515576"));p.setBrush(QColor("#262945"));p.drawRoundedRect(QRect(-91,-58,160,101),14,14);p.restore();
        QLinearGradient b(-70,-42,90,65);b.setColorAt(0,QColor("#213642"));b.setColorAt(1,QColor("#141D2C"));
        p.setBrush(b);p.setPen(QPen(QColor("#53747C"),1.5));p.drawRoundedRect(QRect(-76,-51,166,106),14,14);
        p.setPen(Qt::NoPen);
        for(int i=0;i<3;i++){p.setBrush(QColor(i==0?mint:"#597180"));p.drawEllipse(-63+i*10,-40,5,5);}
        p.setPen(QPen(QColor("#405A68"),1));p.drawLine(-75,-26,89,-26);
        for(int i=0;i<30;i++){
            double glow=reduceMotion?0:pow(qMax(0.,qCos(t*1.8-i*.22)),6.);
            double h=4+qAbs(qSin(i*1.72+t*2.7)*qCos(i*.48-t*.84))*(25+9*glow+6*pulse);
            p.setPen(QPen(alpha(mint,int(140+96*glow)),2.6,Qt::SolidLine,Qt::RoundCap));
            p.drawLine(QPointF(i*4.6-60,14-h/2),QPointF(i*4.6-60,14+h/2));
        }
        p.setPen(Qt::NoPen);p.save();p.translate(73.,43.+1.5*qSin(t*1.5));
        p.scale(1.+pulse*.075,1.+pulse*.075);
        if(!reduceMotion){
            qreal ring=(1+qSin(t*1.5))*.5;
            p.setBrush(alpha(mint,int(30*(1.-ring))));p.drawEllipse(QPointF(),29+7*ring,29+7*ring);
        }
        p.rotate(-pulse*16);p.setRenderHint(QPainter::SmoothPixmapTransform);
        window()->windowIcon().paint(&p,-24,-24,48,48);p.restore();
        auto star=[&](int x,int y,QString color,int size,int dir){
            p.save();p.translate(x,y);qreal scale=1+.11*qSin(t*2.5)*dir+.14*pulse;
            p.rotate(dir*7*qSin(t*1.2));p.scale(scale,scale);
            p.drawPixmap(-size/2,-size/2,iconMap("spark",color,size));p.restore();
        };
        star(-108,23,tintText(lavender),31,1);star(116,-46,sea(),25,-1);
    }
};
}
