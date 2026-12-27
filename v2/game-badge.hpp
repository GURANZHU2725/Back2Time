#pragma once
#include "design.hpp"
#include "brand.hpp"
#include <memory>
namespace bt {
// The preview and the transient game window use the exact same drawing code.
namespace badge {
constexpr int width=320,height=72,pad=14,lifetime=4200;
constexpr int outerWidth=width+pad*2,outerHeight=height+pad*2;
inline QString headline(int mode){
    return mode==Rule::ReplayOnly?"BK2T 正在缓存即刻回放":"本游戏正在由BK2T进行录屏";
}
inline double unit(double v){return qBound(0.,v,1.);}
inline double smooth(double v){v=unit(v);return v*v*(3.-2.*v);}
inline double out(double v){return 1.-std::pow(1.-unit(v),4.);}
inline bool reduced(const Appearance &prefs){
    BOOL animate=TRUE;
    SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&animate,0);
    return prefs.reduced||!animate;
}
inline void draw(QPainter &p,int elapsed,int mode,bool day,bool still){
    if(elapsed<0||elapsed>=lifetime)return;
    const int ms=still?1000:elapsed;
    const double t=ms*.001;
    const double leave=smooth((ms-3790.)/330.);
    const double appear=out(ms/275.);
    const double reveal=out((ms-130.)/520.)*(1.-leave);
    const double text=smooth((ms-268.)/240.)*(1.-smooth((ms-3730.)/185.));
    const double fade=smooth(ms/175.)*(1.-smooth((ms-3990.)/210.));
    const double beat=still?.5:.5+.5*qSin(t*4.6);
    const double spin=out((ms-35.)/585.);
    const double w=height+(width-height)*reveal;
    const double radius=height*.5-18.*reveal;
    const QRectF rect(width-w,0,w,height);
    const QPointF center(rect.left()+36.,36.);
    auto color=[=](const char *a,const char *b){return QColor(day?a:b);};
    const QColor stripe=color("#007462","#6FF0C7"),strong=color("#122F35","#F5FBFF");
    const QColor quiet=color("#48606B","#B2C8D3");
    const bool replay=mode==Rule::ReplayOnly;
    const QColor status=replay?stripe:color("#C02E49","#FF7385");
    p.save();
    p.setRenderHints(QPainter::Antialiasing|QPainter::TextAntialiasing|QPainter::SmoothPixmapTransform);
    p.translate(pad+24.*(1.-appear)+16.*(1.-smooth((lifetime-ms)/200.)),pad+2.);
    p.translate(width-36.,36.);
    double scale=.78+.22*appear+.042*qSin(unit(ms/405.)*3.14159265);
    p.scale(scale,scale);
    p.translate(36.-width,-36.);
    p.setPen(Qt::NoPen);p.setOpacity(fade);
    for(int i=10;i>0;--i){
        p.setBrush(QColor(4,14,23,day?1+(10-i):3+(10-i)*2));
        p.drawRoundedRect(rect.adjusted(-i,-i+2,i,i+2),radius+i,radius+i);
    }
    QLinearGradient base(rect.topLeft(),rect.bottomRight());
    base.setColorAt(0,color("#E5FCF4","#163631"));
    base.setColorAt(.39,color("#F9FEFF","#12212A"));
    base.setColorAt(1,color("#F2F8FC","#151D2C"));
    p.setPen(QPen(color("#ABD9CE","#38615F"),1.));
    p.setBrush(base);p.drawRoundedRect(rect,radius,radius);
    QPainterPath mask;mask.addRoundedRect(rect,radius,radius);
    p.save();p.setClipPath(mask,Qt::IntersectClip);
    if(!still){
        // A single moving reflection follows the opening. No perpetual shimmer.
        if(ms<940){
            double at=width*(1.3-1.7*smooth((ms-150.)/790.));
            QLinearGradient gleam(at-47,0,at+47,28);
            gleam.setColorAt(0,Qt::transparent);gleam.setColorAt(.5,QColor(255,255,255,day?85:18));gleam.setColorAt(1,Qt::transparent);
            p.fillRect(rect,gleam);
        }
        const double remain=unit((3740.-ms)/3180.);
        p.setOpacity(.86*fade*text);p.setPen(QPen(stripe,2.7,Qt::SolidLine,Qt::RoundCap));
        p.drawLine(QPointF(13,height-.8),QPointF(13+(width-26)*remain,height-.8));
    }
    if(text>.001){
        p.save();p.setOpacity(fade*text);p.translate(rect.left()+7.*(1.-text),0);
        p.setPen(strong);p.setFont(fontAt(16,630));
        p.drawText(QRectF(72,10,width-82,25),Qt::AlignLeft|Qt::AlignVCenter,headline(mode));
        p.setPen(Qt::NoPen);
        QColor aura=status;aura.setAlphaF(.08+.12*beat);p.setBrush(aura);
        p.drawEllipse(QPointF(73,48),5.+beat*2.,5.+beat*2.);
        p.setBrush(status);p.drawEllipse(QPointF(73,48),3.4,3.4);
        p.setPen(status);p.setFont(fontAt(12,700,"Segoe UI"));
        p.drawText(QRectF(83,37,56,21),Qt::AlignLeft|Qt::AlignVCenter,replay?"REPLAY":"REC");
        int x=replay?138:117;
        p.setPen(QPen(color("#BCD6D6","#425961"),1.));
        p.drawLine(x,43,x,53);
        p.setPen(quiet);p.setFont(fontAt(12,480));
        QString detail=mode==Rule::Both?"OBS 场景 + 即刻回放":replay?"按需保存片段":"OBS 当前场景";
        p.drawText(QRectF(x+10,37,176,21),Qt::AlignLeft|Qt::AlignVCenter,detail);
        // Decorative transport meter. It does not read any microphone or audio data.
        p.setPen(QPen(stripe,2.6,Qt::SolidLine,Qt::RoundCap));
        for(int i=0;i<7;i++){
            double y=1.+(1.-qAbs(3-i)*.21)*(4.8+2.8*qSin(t*7.8-i*1.26));
            p.drawLine(QPointF(270.+5.*i,48.-y),QPointF(270.+5.*i,48.+y));
        }
        p.restore();
    }
    p.restore();p.setOpacity(fade);
    p.translate(center);p.rotate(-65.*(1.-spin)-60.*leave);
    QPixmap logo;
    if(!QPixmapCache::find("BK2T/badge/2",&logo)){
        logo=brandIcon().pixmap(96,96);
        QPixmapCache::insert("BK2T/badge/2",logo);
    }
    p.drawPixmap(QRect(-21,-21,42,42),logo);
    QColor trim=stripe;trim.setAlphaF(.24+.27*beat);p.setBrush(Qt::NoBrush);p.setPen(QPen(trim,1.25,Qt::SolidLine,Qt::RoundCap));
    p.drawArc(QRectF(-26,-26,52,52),int(-t*82.*16),int(16.*spin*212.));
    p.drawArc(QRectF(-26,-26,52,52),int((234.-t*82)*16),int(16.*spin*58.));
    p.restore();
}
} // namespace badge
} // namespace bt
#include "saved-badge.hpp"
namespace bt {
class BadgePreview final : public QWidget {
    QTimer frames;
    QElapsedTimer elapsed;
    bool still=false;
public:
    bool saved=false;
    BadgePreview(){
        setFixedSize(badge::outerWidth,badge::outerHeight);setObjectName("badgeSample");
        setAttribute(Qt::WA_TransparentForMouseEvents);
        frames.setTimerType(Qt::PreciseTimer);
        connect(&frames,&QTimer::timeout,this,[this]{
            if(elapsed.elapsed()>=(saved?badge::savedTime:badge::lifetime))frames.stop();
            update();
        });
    }
    void play(bool reduced,bool showSave=false){
        saved=showSave;still=reduced;elapsed.restart();
        frames.start(still?badge::lifetime:16);update();
    }
    void paintEvent(QPaintEvent*)override{
        QPainter p(this);
        const int ms=frames.isActive()?int(elapsed.elapsed()):940;
        if(saved)badge::drawSaved(p,ms,{true,"MP4   ·   42.8 MB   ·   18:26:10"},light,still);
        else badge::draw(p,ms,Rule::Full,light,still);
    }
};
// Both the target HWND and the owner PID must still match at display time.
// The overlay is an ordinary top-level OBS window, separate from the game.
class GameBadge final : public QWidget {
    Window target;
    badge::Receipt receipt;
    bool anchored()const{return target.hwnd!=nullptr;}
    QTimer frames;
    QElapsedTimer elapsed;
    int mode;
    bool day,still,paintReady=false;
    HWND native=nullptr;
    QRect previous;
    bool place(){
        DWORD pid=0;
        RECT rc{};
        MONITORINFOEXW mon{};mon.cbSize=sizeof(mon);
        if(anchored()){
            if(GetForegroundWindow()!=target.hwnd||!GetWindowThreadProcessId(target.hwnd,&pid)||pid!=target.pid||
               IsIconic(target.hwnd)||!IsWindowVisible(target.hwnd)||!GetClientRect(target.hwnd,&rc))return false;
            POINT pt{0,0};if(!ClientToScreen(target.hwnd,&pt))return false;
            OffsetRect(&rc,pt.x,pt.y);
            if(!GetMonitorInfoW(MonitorFromWindow(target.hwnd,MONITOR_DEFAULTTONEAREST),&mon)||
               !IntersectRect(&rc,&rc,&mon.rcMonitor))return false;
        }else{
            if(!receipt.valid()||!GetMonitorInfoW(MonitorFromPoint({0,0},MONITOR_DEFAULTTOPRIMARY),&mon))return false;
            rc=mon.rcWork;
        }
        // Qt works in logical pixels. Position with the actual client edges in
        // native pixels to keep the same inset on monitors with different DPI.
        if(windowHandle()&&windowHandle()->screen()->name()!=QString::fromWCharArray(mon.szDevice)){
            for(auto scr:QGuiApplication::screens())if(scr->name()==QString::fromWCharArray(mon.szDevice)){
                setScreen(scr);break;
            }
        }
        qreal dpr=devicePixelRatioF();
        int w=qRound(width()*dpr),h=qRound(height()*dpr),inset=qRound(8*dpr);
        if(rc.right-rc.left<w+2*inset||rc.bottom-rc.top<h+2*inset)return false;
        QRect next(rc.right-inset-w,rc.top+inset,w,h);
        auto handle=reinterpret_cast<HWND>(winId());
        if(native!=handle){
            native=handle;previous={};
            auto style=GetWindowLongPtrW(native,GWL_EXSTYLE);
            SetWindowLongPtrW(native,GWL_EXSTYLE,style|WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW|WS_EX_TRANSPARENT|WS_EX_LAYERED);
            if(!badge::excludeWindow(native)){excludedFailed=true;return false;}
        }else if(!badge::protectedWindow(native)){excludedFailed=true;return false;}
        if(next!=previous){
            if(!SetWindowPos(native,HWND_TOPMOST,next.x(),next.y(),w,h,SWP_NOACTIVATE|SWP_NOOWNERZORDER))return false;
            previous=next;
        }
        return true;
    }
    void paintEvent(QPaintEvent*)override{
        QPainter p(this);
        p.setCompositionMode(QPainter::CompositionMode_Source);
        p.fillRect(rect(),Qt::transparent);
        if(!paintReady||!badge::protectedWindow(native))return;
        p.setCompositionMode(QPainter::CompositionMode_SourceOver);
        if(receipt.valid())badge::drawSaved(p,int(elapsed.elapsed()),receipt,day,still);
        else badge::draw(p,int(elapsed.elapsed()),mode,day,still);
    }
    bool nativeEvent(const QByteArray &type,void *m,qintptr *result)override{
        if(static_cast<MSG*>(m)->message==WM_NCHITTEST){*result=HTTRANSPARENT;return true;}
        return QWidget::nativeEvent(type,m,result);
    }
public:
    GameBadge(const Window &w,int output,const Appearance &prefs,badge::Receipt saved={})
        :QWidget(nullptr,Qt::Tool|Qt::FramelessWindowHint|Qt::WindowStaysOnTopHint|Qt::WindowTransparentForInput|
                         Qt::WindowDoesNotAcceptFocus|Qt::NoDropShadowWindowHint),
         target(w),receipt(std::move(saved)),mode(output),day(prefs.isDay(QTime::currentTime())),still(badge::reduced(prefs)){
        setObjectName(receipt.valid()?"bk2tSavedBadge":"bk2tGameBadge");
        setAccessibleName(receipt.valid()?receipt.heading():badge::headline(mode));
        setAttribute(Qt::WA_QuitOnClose,false);setAttribute(Qt::WA_ShowWithoutActivating);
        setAttribute(Qt::WA_TranslucentBackground);setAttribute(Qt::WA_TransparentForMouseEvents);
        setFocusPolicy(Qt::NoFocus);setFixedSize(badge::outerWidth,badge::outerHeight);
        frames.setTimerType(Qt::PreciseTimer);
        connect(&frames,&QTimer::timeout,this,[this]{
            if(elapsed.elapsed()>=(receipt.valid()?badge::savedTime:badge::lifetime)||(anchored()&&GetForegroundWindow()!=target.hwnd)||
                (elapsed.elapsed()-checkedAt>=110&&!recheck())){
                frames.stop();hide();return;
            }
            if(!still)update();
        });
    }
    qint64 checkedAt=0;
    bool excludedFailed=false;
    bool recheck(){checkedAt=elapsed.elapsed();return place();}
    bool begin(){
        winId();
        if(!place())return false;
        // OBS applies its global Hide OBS Windows option on QWindow::Show.
        // Keep this overlay completely clear until our own HWND is protected
        // again, without hiding or changing any other OBS window.
        elapsed.start();show();previous={};
        if(!badge::excludeWindow((HWND)winId())||!place()){hide();excludedFailed=true;return false;}
        QTimer::singleShot(0,this,[this]{
            if(!isVisible())return;
            if(!badge::protectedWindow(native)&&!badge::excludeWindow(native)){
                excludedFailed=true;frames.stop();hide();return;
            }
            paintReady=true;elapsed.restart();update();
        });
        // Ease in at full speed, then relax while the toast is readable.
        frames.start(still?90:16);
        if(!still)QTimer::singleShot(900,this,[this]{if(frames.isActive())frames.setInterval(33);});
        return true;
    }
};

struct GameNotice {
    std::unique_ptr<GameBadge> popup;
    bool armed=false,game=false;
    void reset(){armed=false;popup.reset();}
    void arm(const Rule &rule,const QString &group){
        reset();
        armed=rule.category.isEmpty()||rule.category=="游戏";
        game=group=="游戏";
    }
    void update(const QString &file,const Rule &rule,const Snapshot &state,const QString &group,
                bool ready,bool buffering,qint64 age){
        if(popup&&(!ready||!popup->isVisible()))popup.reset();
        if(!armed)return;
        if(age>90000){armed=false;return;}
        if(!ready||!state.ok||(!game&&group!="游戏"))return;
        auto w=state.match(rule);
        // Process-only matching may happen before the renderer creates a window.
        DWORD current=0;
        if(!w.hwnd||!w.foreground||w.hwnd!=GetForegroundWindow()||
           !GetWindowThreadProcessId(w.hwnd,&current)||current!=w.pid)return;
        RECT bounds{};
        if(!GetClientRect(w.hwnd,&bounds)||bounds.right<badge::outerWidth||bounds.bottom<badge::outerHeight)return;
        auto prefs=Appearance::load(file);
        if(!prefs.gameBadge){armed=false;return;}
        int mode=rule.mode==Rule::ReplayOnly?Rule::ReplayOnly:buffering?Rule::Both:Rule::Full;
        auto next=std::make_unique<GameBadge>(w,mode,prefs);
        if(next->begin()){popup=std::move(next);armed=false;}
        else if(next->excludedFailed)armed=false;
    }
};

struct SaveNotice {
    std::unique_ptr<GameBadge> popup;
    void dismiss(){popup.reset();}
    void poll(){if(popup&&!popup->isVisible())dismiss();}
    bool show(const badge::Receipt &item,const Appearance &prefs,Window target){
        dismiss();
        if(!prefs.saveBadge||!item.valid())return false;
        DWORD pid=0;RECT rc{};
        if(!target.hwnd||GetForegroundWindow()!=target.hwnd||!GetWindowThreadProcessId(target.hwnd,&pid)||
           pid!=target.pid||!GetClientRect(target.hwnd,&rc)||rc.right<400||rc.bottom<120)target={};
        auto next=std::make_unique<GameBadge>(target,Rule::Full,prefs,item);
        if(!next->begin())return false;
        popup=std::move(next);return true;
    }
};
}
