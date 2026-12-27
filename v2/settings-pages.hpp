#pragma once
#include "controls.hpp"
namespace bt {
inline Toggle *preference(QString label,const char *key,bool on){
    auto t=new Toggle(label);t->setObjectName(key);t->setChecked(on);return t;
}
inline QBoxLayout *section(QBoxLayout *col,QString title,QString icon,QString explanation,Toggle *toggle){
    auto rowBox=row(12);
    rowBox->addWidget(symbol(icon,mint,21),0,Qt::AlignTop);
    auto content=new QVBoxLayout;content->setSpacing(5);
    content->addWidget(textLabel(title,15,ink,600));
    if(!explanation.isEmpty())content->addWidget(wrapped(explanation));
    rowBox->addLayout(content,1);rowBox->addWidget(toggle);col->addLayout(rowBox);
    return content;
}
inline QBoxLayout *newPage(QStackedWidget *stack){
    auto page=new QWidget;stack->addWidget(page);return box(page,true,1,16);
}
struct CaptureOptions {
    Toggle *steady=nullptr,*mkv=nullptr;
    void build(QStackedWidget *stack,const Appearance &before){
        auto page=newPage(stack);
        VideoInfo v{};obs_get_video_info(&v);
        auto canvasInfo=panel("hero");auto fields=box(canvasInfo,false,16,12);
        fields->addWidget(symbol("display",mint,24));
        auto video=new QVBoxLayout;video->setSpacing(4);
        video->addWidget(textLabel("OBS 当前画布",12,dim));
        auto fps=v.den?QString::number(double(v.num)/v.den,'g',5):QString("—");
        video->addWidget(textLabel(QString("%1 × %2   ·   %3 FPS").arg(v.outW).arg(v.outH).arg(fps),16,ink,640));
        fields->addLayout(video,1);
        auto format=textLabel("",13,mint,600);fields->addWidget(format);
        page->addWidget(canvasInfo);
        steady=preference("游戏优先","matchCanvas",before.matchCanvas);
        auto performance=section(page,"游戏优先","bolt","切帧率需要重置画布时，改用 OBS 帧率。",steady);
        auto hint=wrapped("");hint->setObjectName("fpsPolicy");
        performance->addWidget(hint);page->addWidget(line());
        mkv=preference("回放优先用 MKV","replayMkv",before.replayMkv);
        auto info=section(page,"回放优先用 MKV","replay","",mkv);
        auto why=wrapped("");info->addWidget(why);
        auto sync=[this,hint,format,why]{
            hint->setText(steady->isChecked()?"专用 NVENC 使用单遍编码并关闭前瞻，画质可能略有变化。":"开启后，专用 NVENC 会减少 GPU 运算，画质可能略有变化。");
            format->setText(formatCaption(Rule::Both,mkv->isChecked()));
            why->setText(mkv->isChecked()?"写入中断时更容易恢复，支持更多音视频编码。":"优先保存 MP4。编码不兼容时用 MKV 保留全部音轨。");
        };
        sync();QObject::connect(steady,&QAbstractButton::toggled,stack,sync);
        QObject::connect(mkv,&QAbstractButton::toggled,stack,sync);
        page->addStretch();
        page->addWidget(tip("全程录像的文件格式跟随 OBS。","folder"));
    }
};
class ColorBar final : public QWidget {
    Motion glow{this};
public:
    ColorBar(){setFixedHeight(8);setAccessibleName("色彩范围示意");}
    void pulse(){glow.pulse(620);}
    void paintEvent(QPaintEvent*)override{
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);p.setPen(Qt::NoPen);
        QLinearGradient spectrum(0,0,width(),0);
        spectrum.setColorAt(0,QColor("#5654B6"));spectrum.setColorAt(.2,QColor("#39A1DF"));
        spectrum.setColorAt(.42,QColor("#16B899"));spectrum.setColorAt(.65,QColor("#A5D270"));
        spectrum.setColorAt(.8,QColor("#FFC360"));spectrum.setColorAt(1,QColor("#FB8397"));
        p.setBrush(spectrum);p.drawRoundedRect(rect(),4,4);
        if(glow.bump()>.01){
            auto x=glow.n*width();
            QLinearGradient sheen(x-54,0,x+54,0);sheen.setColorAt(0,Qt::transparent);
            sheen.setColorAt(.5,QColor(255,255,255,155));sheen.setColorAt(1,Qt::transparent);
            p.setBrush(sheen);p.drawRoundedRect(rect(),4,4);
        }
    }
};
struct HdrOptions {
    Toggle *enabled=nullptr,*compat=nullptr;
    Combo *reference=nullptr;
    QSpinBox *white=nullptr;
    std::function<void()> read;
    int targetWhite()const{return reference->currentIndex()?white->value():0;}
    void build(QStackedWidget *stack,const Appearance &before,const HdrSession *session){
        auto page=newPage(stack);
        enabled=preference("HDR 智能适配","hdr",before.hdr);
        section(page,"HDR 智能适配","sun","识别当前来源，按录制格式处理亮度。",enabled);
        auto card=panel("hero");auto body=box(card,true,14,10);
        auto meter=new ColorBar;body->addWidget(meter);
        auto top=row(8);auto sources=textLabel("",14,ink,620);sources->setObjectName("hdrSignal");
        auto refresh=button("重新检测","ghost","cycle",mint);refresh->setObjectName("probeSignal");
        top->addWidget(sources);top->addStretch();top->addWidget(refresh);body->addLayout(top);
        auto result=wrapped("");result->setObjectName("hdrPlan");body->addWidget(result);
        page->addWidget(card);
        compat=preference("优先输出 SDR","forceSDR",before.forceSDR);
        section(page,"优先输出 SDR","display","方便在普通显示器和手机上观看。",compat);
        page->addWidget(line());
        auto lineWhite=row();
        auto label=textLabel("转 SDR 参考白",14,ink,560);
        auto help=button("","ghost","help",mint);help->setObjectName("whiteHelp");
        help->setCheckable(true);help->setAccessibleName("参考白是什么");help->setToolTip("参考白是什么？");
        lineWhite->setSpacing(5);lineWhite->addWidget(label);lineWhite->addWidget(help);lineWhite->addStretch();
        reference=new Combo;reference->setObjectName("whiteMode");reference->addItems({"自动","手动"});
        reference->setCurrentIndex(before.white>0);reference->setFixedWidth(116);reference->setAccessibleName("参考白模式");
        white=amount(80,480," 尼特");white->setObjectName("sdrWhite");white->setSingleStep(5);white->setFixedWidth(120);
        white->setValue(before.white?before.white:203);white->setAccessibleName("参考白亮度");white->setKeyboardTracking(true);
        lineWhite->addWidget(reference);lineWhite->addWidget(white);page->addLayout(lineWhite);
        auto levels=textLabel("",13,mint,600);levels->setObjectName("whiteLevels");
        auto guide=wrapped("");guide->setProperty("whiteHint",true);
        auto hints=new QVBoxLayout;hints->setSpacing(5);hints->addWidget(levels);hints->addWidget(guide);
        page->addLayout(hints);page->addStretch();
        auto sync=[this,guide,help,levels,page]{
            const bool on=enabled->isChecked();
            compat->setEnabled(on);reference->setEnabled(on);
            white->setEnabled(on);white->setVisible(reference->currentIndex()==1);
            levels->setVisible(help->isChecked());
            page->setSpacing(help->isChecked()?12:16);
            if(help->isChecked()){
                guide->setText("参考白决定普通白色（如网页白底）的亮度，阳光等高光可以更亮。转成 SDR 后若画面偏亮，可调高参考白，偏暗则调低。");
                return;
            }
            guide->setText(reference->currentIndex()?"范围 80–480 尼特。画面偏亮可适当调高，偏暗则调低。":
                "优先保留自定义参考白，或匹配 HDR 屏幕。无法匹配时用 203 尼特。");
        };
        auto probe=[=,this]{
            VideoInfo v{};
            if(!obs_get_video_info(&v)){sources->setText("等待 OBS 画面");result->setText("请在画面就绪后重新检测。");return;}
            auto sig=inspectSignal();auto codec=profileCodec();
            const float current=obs_get_video_sdr_white_level();
            const bool single=sig.windowsCapture&&sig.hdrCount==1;
            int screen=0;
            if(help->isChecked()||(single&&enabled->isChecked()&&!targetWhite()))
                screen=windowsWhite(single?sig.monitor:QString(),session->validTarget());
            if(help->isChecked()){
                const auto display=screen?QString("%1 尼特").arg(screen):QString("未确认 HDR 屏幕");
                levels->setText(QString("Windows  %1     ·     OBS 当前  %2 尼特").arg(display).arg(current,0,'g',5));
            }
            QString input=sig.hdr?"HDR 来源":sig.forceSdr?"来源强制 SDR":"未检测到 HDR";
            QString encoder=codec.isEmpty()?QString():QString("  ·  %1").arg(codec=="h264"?QString("H.264"):QString::fromUtf8(codec).toUpper());
            sources->setText(input+"    →    "+videoDescription(v)+encoder);
            if(!enabled->isChecked()){result->setText("沿用 OBS 色彩设置。");return;}
            if(otherVideoOutputs()){result->setText("有其他输出正在使用画面，保留 OBS 色彩设置。");return;}
            if(hdrTarget(v)&&canKeepHdr(v,codec)&&!compat->isChecked()){
                result->setText("保留原生 HDR，不做二次映射。");return;
            }
            QString lead=hdrTarget(v)?"录制时切换至 Rec.709。":"";
            if(sig.filtered)result->setText(lead+"沿用来源已有的 HDR 色调映射。");
            else if(sig.hdr){
                Appearance p;p.hdr=true;p.white=targetWhite();
                int level=chooseWhite(sig,p,screen,session->baseline(current));
                result->setText(lead+(level?QString("HDR → SDR  ·  参考白 %1 尼特").arg(level):"沿用 OBS 的自定义参考白。"));
            }else result->setText(lead+(sig.forceSdr?"请先检查捕获源的「强制 SDR」选项。":"普通 SDR 画面保持原亮度。"));
        };
        read=[=]{sync();meter->pulse();probe();};
        auto poll=new QTimer(stack);poll->setInterval(2500);
        QObject::connect(poll,&QTimer::timeout,stack,[=]{if(levels->isVisible())probe();});
        QObject::connect(help,&QAbstractButton::toggled,stack,[=](bool open){
            sync();
            if(open){probe();poll->start();}else poll->stop();
        });
        QObject::connect(enabled,&QAbstractButton::toggled,stack,read);
        QObject::connect(compat,&QAbstractButton::toggled,stack,read);
        QObject::connect(reference,&QComboBox::currentIndexChanged,stack,read);
        QObject::connect(white,&QSpinBox::editingFinished,stack,read);
        QObject::connect(refresh,&QPushButton::clicked,stack,read);
        sync();
    }
};
struct NoticeOptions {
    Toggle *game=nullptr,*save=nullptr;
    void build(QStackedWidget *stack,const Appearance &before){
        auto page=newPage(stack);
        game=preference("游戏录制角标","gameBadge",before.gameBadge);
        save=preference("保存完成提示","saveBadge",before.saveBadge);
        auto preview=new BadgePreview;
        auto option=[=](QString title,QString icon,Toggle *toggle,bool file){
            auto header=row(10);header->addWidget(symbol(icon,mint,20));header->addWidget(textLabel(title,15,ink,600));
            auto play=button("预览","ghost","play",mint);play->setObjectName(file?"previewSave":"badgePlay");
            header->addStretch();header->addWidget(play);header->addWidget(toggle);
            page->addLayout(header);
            play->setEnabled(toggle->isChecked());
            QObject::connect(toggle,&QAbstractButton::toggled,play,&QWidget::setEnabled);
            QObject::connect(play,&QPushButton::clicked,preview,[=]{preview->play(badge::reduced(before),file);});
        };
        option("游戏录制角标","游戏",game,false);
        option("保存完成提示","check",save,true);
        auto sample=panel("themeRail");auto body=box(sample,true,8,0);
        body->addWidget(preview,0,Qt::AlignCenter);
        page->addWidget(sample);page->addStretch();
        auto sync=[=,this]{
            preview->setVisible(game->isChecked()||save->isChecked());
            if(preview->isHidden())return;
            preview->play(badge::reduced(before),save->isChecked());
        };
        QObject::connect(game,&QAbstractButton::toggled,stack,sync);
        QObject::connect(save,&QAbstractButton::toggled,stack,sync);
        page->addWidget(tip("角标自动排除在捕获外。Windows 无法确认时，仅在 OBS 内提示。","shield"));
        preview->setVisible(game->isChecked()||save->isChecked());
        preview->saved=save->isChecked();
    }
};
}
