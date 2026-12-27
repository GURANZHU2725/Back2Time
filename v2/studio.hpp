#pragma once
#define B2T_STUDIO
#include "editor.hpp"
#include "options.hpp"
namespace bt {
class Studio:public QWidget {
public:
    Engine *engine;
    Appearance look;
    SoundBank audio;
    Illustration *illustration=new Illustration;
    QLabel *volumeInfo=textLabel("",12,dim);
    QList<Action*> skins;
    Action *schedule=nullptr;
    QTimer dayTimer;
    Settings draft;
    Editor *edit=new Editor;
    QListWidget *list=new QListWidget;
    QStackedWidget *content=new QStackedWidget;
    QLabel *count=textLabel("",12,dim),*headline=textLabel("",23,ink,650),*subtitle=textLabel("",13,dim),
        *status=textLabel("",13,dim),*connection=textLabel("",12,dim),*live=textLabel("",13,mint),
        *badge=new QLabel,*marker=new QLabel,*placeholder=textLabel("还没有应用",13,dim);
    Toggle *power=new Toggle("自动录屏总开关");
    QPushButton *save=button("保存设置","cta","check","#0B3F31"),*add=button("添加应用","sub","plus",mint);
    int index=-1;
    bool populated=false;
    qint64 toastUntil=0;
    Studio(Engine *e,QWidget *owner,Appearance prefs,const QIcon &icon):QWidget(owner,Qt::Window|Qt::FramelessWindowHint),engine(e),look(prefs),draft(e->cfg){
        audio.set(prefs);
        audio.quiet=[this]{return engine->ending||engine->pending||engine->requesting||engine->otherStarting||
            engine->owned||engine->replay.busy()||obs_frontend_recording_active()||
            obs_frontend_streaming_active()||obs_frontend_replay_buffer_active();};
        setObjectName("studio");setWindowTitle("Back2Time 自动录屏");setAttribute(Qt::WA_StyledBackground);
        setWindowIcon(icon);
        setStyleSheet(themeStyle());
        auto root=box(this,true,1,0);
        auto bar=row(9);bar->setContentsMargins(23,0,16,0);
        auto logo=new QLabel;logo->setFixedSize(32,32);
        logo->setPixmap(windowIcon().pixmap(QSize(32,32),2.0));bar->addWidget(logo);
        auto brand=textLabel("Back2Time",21,ink,700);
        brand->setObjectName("title");brand->setStyleSheet({});bar->addWidget(brand);
        const auto &history=releases();
        auto v=button(history.isEmpty()?"更新日志":history.first().shortVersion()+"  更新日志","sub",{},mint);
        v->setObjectName("historyEntry");v->setAccessibleName("查看版本更新");v->setToolTip("查看历次更新");
        v->setProperty("btHeight",30);v->setFixedSize(110,30);
        connect(v,&QPushButton::clicked,this,[this]{showHistory(this);});
        bar->addWidget(v);bar->addWidget(new Skyline,1);
        auto strip=panel("themeRail");strip->setFixedHeight(42);auto group=box(strip,false,3,1);
        for(int i=0;i<3;i++){
            auto mode=button(QStringList{"白天","夜晚","自动"}[i],"skin",QStringList{"sun","moon","cycle"}[i],
                i==0?"#F9AA79":i==1?lavender:mint);
            mode->setCheckable(true);mode->setFixedSize(73,32);mode->setChecked(i==look.mode);
            mode->setAccessibleName(mode->text()+"主题");mode->setToolTip(mode->text()+"模式");
            group->addWidget(mode);skins<<mode;
            connect(mode,&QPushButton::clicked,this,[this,i,mode]{
                auto next=look;next.mode=i;applyLook(next,mode);
            });
        }
        bar->addWidget(strip);
        schedule=button("","ghost","clock");schedule->setAccessibleName("外观设置");
        bar->addWidget(schedule);
        connect(schedule,&QPushButton::clicked,this,[this]{
            AppearanceSheet sheet(this,look);
            if(sheet.exec()==QDialog::Accepted)applyLook(sheet.resultValue,schedule);
        });
        auto divider=panel("line");divider->setFixedSize(1,22);bar->addWidget(divider);bar->addSpacing(5);
        bar->addWidget(textLabel("自动录屏",14,ink,550));
        power->setChecked(draft.enabled);bar->addWidget(power);bar->addSpacing(6);
        live->setFixedHeight(28);
        auto help=button("","ghost","help");help->setToolTip("快速上手");bar->addWidget(help);
        auto close=button("","ghost","close");close->setToolTip("关闭");bar->addWidget(close);root->addLayout(bar);root->addWidget(line());
        syncSkins();
        connect(&dayTimer,&QTimer::timeout,this,[this]{
            if(look.mode==Appearance::Auto&&look.isDay(QTime::currentTime())!=light)
                applyLook(look,skins[2],false);
        });
        dayTimer.start(1000);
        auto middle=row(0);middle->addWidget(sidebar());middle->addWidget(content,1);root->addLayout(middle,1);
        content->addWidget(emptyPage());
        auto scroll=new QScrollArea;scroll->setWidgetResizable(true);scroll->setFrameShape(QFrame::NoFrame);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        auto detail=details();detail->setMinimumHeight(618);
        scroll->setWidget(detail);scroll->viewport()->setAutoFillBackground(false);detail->setAutoFillBackground(false);
        content->addWidget(scroll);root->addWidget(line());
        auto foot=row(11);foot->setContentsMargins(24,13,23,13);
        marker->setFixedSize(9,9);foot->addWidget(marker);status->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
        foot->addWidget(status,1);
        auto cancel=button("取消","ghost");foot->addWidget(cancel);foot->addWidget(save);
        root->addLayout(foot);
        connect(help,&QPushButton::clicked,this,[this]{guide();});
        connect(close,&QPushButton::clicked,this,&QWidget::close);
        connect(cancel,&QPushButton::clicked,this,[this]{discard();});
        connect(save,&QPushButton::clicked,this,[this]{commit();});
        connect(power,&Toggle::toggled,this,[this](bool enabled){draft.enabled=enabled;changed();});
        connect(list,&QListWidget::itemClicked,this,[](auto){SoundBank::hit(Cue::Select);});
        connect(list,&QListWidget::currentRowChanged,this,[this](int i){choose(i);});
        edit->edited=[this]{
            if(index<0)return;
            draft.sharedFolder=edit->sharedPath();
            edit->write(draft.rules[index]);changed();
        };
        connect(edit->api,&QPushButton::clicked,this,[this]{apiDialog();});
        connect(edit->replay->saveNow,&QPushButton::clicked,this,[this]{
            if(index>=0&&engine->replay.rule.id==draft.rules[index].id){engine->replay.save();refresh();}
        });
        connect(edit->check,&QPushButton::clicked,this,[this]{
            auto r=draft.rules[index];
            Rule::Issue issue;
            auto why=r.error(&issue);
            if(issue==Rule::Issue::Target||issue==Rule::Issue::Exe){edit->mark(issue);toast(why,false);return;}
            bool fg=r.front||r.ai==2;r.front=false;r.ai=0;
            Window w=Snapshot::take().match(r);
            toast(w.pid?(fg?"找到了应用，切到前台才会触发。":"已匹配本地规则，本次检查不会录制。"):"当前没有匹配的进程或窗口。",w.pid);
        });
        engine->watchUI=true;engine->refresh=[this]{refresh();};
        refill(0);populated=true;refresh();
        setMinimumSize(886,550);
        auto screen=owner?owner->screen():QGuiApplication::primaryScreen();
        QRect area=screen->availableGeometry();
        resize(qMin(1024,area.width()-28),qMin(764,area.height()-22));
        move(area.center()-rect().center());
    }
    void syncSkins(){
        for(int i=0;i<skins.size();i++)skins[i]->setChecked(i==look.mode);
        QString times=QString("白天 %1   夜晚 %2").arg(Appearance::at(look.sunrise).toString("HH:mm"),Appearance::at(look.sunset).toString("HH:mm"));
        skins[2]->setToolTip("跟随本地时间切换\n"+times);
        schedule->setToolTip("外观设置与切换时间\n"+times);
    }
    void applyLook(Appearance next,QWidget *source,bool persist=true){
        if(persist&&!next.save(engine->file)){
            syncSkins();toast("外观保存失败，请检查配置目录权限。",false);return;
        }
        QTime now=QTime::currentTime();
        bool different=next.isDay(now)!=light;
        QPointF center=source->mapTo(this,source->rect().center());
        auto before=different&&!next.reduced?Transition::capture(this):QPixmap();
        look=next;engine->preferences(look);setAppearance(look,now);syncSkins();illustration->sync();
        if(!different)return;
        repaintTheme(this);
        for(auto w:findChildren<QDialog*>())if(w->objectName()=="sheet"&&w->isVisible())repaintTheme(w);
        toastUntil=0;refresh();update();
        if(!before.isNull()&&!reduceMotion)new Transition(this,before,center,true);
    }
    ~Studio()override{engine->refresh={};engine->watchUI=false;}
    void showEvent(QShowEvent *ev)override{QWidget::showEvent(ev);alignControls(this);}
    QWidget *sidebar(){
        auto rail=panel("rail");rail->setFixedWidth(260);auto b=box(rail,true,0,10);b->setContentsMargins(16,22,16,16);
        auto h=row();h->setContentsMargins(6,0,4,0);h->addWidget(textLabel("应用列表",15,ink,600));
        count->setAlignment(Qt::AlignCenter);count->setFixedSize(24,20);count->setObjectName("chip");count->setStyleSheet({});h->addWidget(count);h->addStretch();
        b->addLayout(h);b->addSpacing(1);b->addWidget(add);
        connect(add,&QPushButton::clicked,this,[this]{addRule();});
        list->setSelectionMode(QAbstractItemView::SingleSelection);list->setSpacing(2);
        list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        list->setCursor(Qt::PointingHandCursor);list->setFocusPolicy(Qt::StrongFocus);
        placeholder->setAlignment(Qt::AlignCenter);placeholder->setFixedHeight(65);b->addWidget(placeholder);
        b->addWidget(list,1);
        auto controls=row(5);controls->addWidget(textLabel("应用优先级",13,dim));controls->addStretch();
        for(int k:{-1,1}){
            auto m=button("","ghost",k==-1?"up":"down");m->setToolTip(k==-1?"上移，提高优先级":"下移，降低优先级");controls->addWidget(m);
            connect(m,&QPushButton::clicked,this,[this,k]{
                int dest=index+k;if(index<0||dest<0||dest>=draft.rules.size())return;
                draft.rules.swapItemsAt(index,dest);refill(dest);changed();
            });
        }
        b->addLayout(controls);b->addWidget(line());
        auto options=button("全局设置","ghost","tune",mint);options->setToolTip("录制与回放、HDR 色彩、通知、声音与启动");
        auto audioRow=row(4);audioRow->addWidget(options);audioRow->addStretch();audioRow->addWidget(volumeInfo);b->addLayout(audioRow);
        connect(options,&QPushButton::clicked,this,[this]{
            OptionsSheet sheet(this,look,engine,audio);
            if(sheet.exec()==QDialog::Accepted){
                look=sheet.prefs;engine->preferences(look);refresh();
                toast(engine->owned||engine->replay.live()?"偏好已保存。帧率与输出格式下次开录生效。":"偏好已保存。");
            }else audio.set(look);
        });
        auto open=button("DeepSeek 连接","ghost","spark",lavender);open->setToolTip("设置和测试 API Key");
        auto bottom=row(4);bottom->addWidget(open);bottom->addStretch();bottom->addWidget(connection);b->addLayout(bottom);
        connect(open,&QPushButton::clicked,this,[this]{apiDialog();});
        return rail;
    }
    QWidget *emptyPage(){
        auto page=new QWidget;auto col=box(page,true,24,12);col->addStretch();
        col->addWidget(illustration);
        col->addWidget(textLabel("打开应用，自动开录",24,ink,650),0,Qt::AlignHCenter);
        col->addWidget(textLabel("选择应用，设置录制或即刻回放。",14,dim),0,Qt::AlignHCenter);
        col->addSpacing(13);auto start=button("添加第一个应用","cta","plus","#0E392F");
        start->setFixedHeight(44);col->addWidget(start,0,Qt::AlignHCenter);
        connect(start,&QPushButton::pressed,this,[this]{illustration->greeting.pulse(540);});
        connect(start,&QPushButton::clicked,this,[this]{addRule();});
        col->addStretch();col->addWidget(tip("录制 OBS 当前场景，请先确认预览和声音。"));
        return page;
    }
    QWidget *details(){
        auto page=new QWidget;
        auto col=box(page,true,0,15);col->setContentsMargins(28,21,28,0);
        auto h=row(14);badge->setAlignment(Qt::AlignCenter);badge->setFixedSize(52,52);h->addWidget(badge);
        auto labels=new QVBoxLayout;labels->setSpacing(3);
        for(auto l:{headline,subtitle}){l->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);labels->addWidget(l);}
        h->addLayout(labels,1);h->addWidget(live);
        auto remove=button("","clear","trash","#B1BBD0");remove->setToolTip("移除本条规则");h->addWidget(remove);
        connect(remove,&QPushButton::clicked,this,[this]{
            if(index<0||!confirm(this,"移除应用规则？","已有录像不受影响。点击“保存设置”后生效。","移除"))return;
            draft.rules.removeAt(index);if(draft.rules.isEmpty())power->setChecked(false);
            refill(qMin(index,int(draft.rules.size())-1));changed();
        });
        col->addLayout(h);col->addWidget(edit,1);return page;
    }
    void guide(){
        Sheet s(this,"快速上手",480);
        for(auto part:QStringList{"在 OBS 预览中确认画面与音频。这里选择的应用只用来触发录制。","所有应用默认共用统一目录。想存到其他位置时，打开「此应用单独保存」。","想保留精彩片段？在「即刻回放」选模式与时长，按快捷键或点 OBS 底部的「保存片段」。","打开右上角的自动录屏开关，再保存设置。OBS 保持运行即可。","多条规则同时命中时优先前台，再看列表顺序。已有录制不会被抢占。"}){
            auto h=row(13);h->addWidget(symbol("check",mint));h->addWidget(wrapped(part,ink),1);s.col->addLayout(h);
        }
        auto ok=button("知道了","cta");s.col->addWidget(ok);connect(ok,&QPushButton::clicked,&s,&QDialog::accept);s.exec();
    }
    void apiDialog(){
        ApiSheet sheet(this,engine,draft.key);
        if(sheet.exec()==QDialog::Accepted){
            draft.key=sheet.encrypted;clearAlert(edit->api);
            if(draft.key.isEmpty()){
                for(auto &r:draft.rules)if(r.ai)r.enabled=false;
                if(index>=0)edit->load(draft.rules[index],draft.sharedFolder);
            }
            changed();refresh();
        }
    }
    void addRule(){
        Picker p(this);if(p.exec()!=QDialog::Accepted)return;
        bool first=draft.rules.isEmpty();
        draft.rules<<p.choice;refill(int(draft.rules.size())-1);
        edit->select(p.choice.exe.isEmpty()?2:0);
        if(first)toast("打开自动录屏，保存后生效。");
        else changed();
    }
    void refill(int selected){
        QSignalBlocker lock(list);list->clear();index=-1;
        for(auto &r:std::as_const(draft.rules)){
            auto it=new QListWidgetItem(list);it->setSizeHint({200,66});list->setItemWidget(it,new RuleItem(r));
        }
        placeholder->setVisible(!list->count());count->setText(QString::number(list->count()));
        list->setCurrentRow(list->count()?selected:-1);choose(list->currentRow());
    }
    void choose(int i){
        index=i;content->setCurrentIndex(i<0?0:1);
        if(i>=0){edit->load(draft.rules[i],draft.sharedFolder);updateHead();}
        updateRows();
    }
    void updateRows(){
        for(int i=0;i<list->count();++i){
            auto widget=static_cast<RuleItem*>(list->itemWidget(list->item(i)));
            auto &r=draft.rules[i];widget->rule=r;widget->choose(index==i);
            auto win=engine->snapshot.match(r);widget->matched=win.pid;
            widget->group=r.group(win.title);widget->update();
        }
    }
    void updateHead(){
        if(index<0)return;
        auto &r=draft.rules[index];auto win=engine->snapshot.match(r);
        auto group=r.group(win.title);auto hue=tintText(accent(group));
        auto label=r.label();headline->setText(headline->fontMetrics().elidedText(label.isEmpty()?"新应用":label,Qt::ElideRight,345));
        subtitle->setText(subtitle->fontMetrics().elidedText((r.exe.isEmpty()?"按窗口标题":r.exe)+"    ·    "+group,Qt::ElideMiddle,370));
        badge->setPixmap(iconMap(group,hue,28));badge->setStyleSheet("background:"+alpha(hue,34).name(QColor::HexArgb)+";border-radius:14px;");
        bool measuring=engine->owned&&engine->active==r.id&&!engine->session.kbps&&!r.kbps&&
            engine->session.fps==r.fps&&r.mode!=Rule::ReplayOnly;
        if(!r.kbps||measuring!=edit->measuring){edit->measuring=measuring;edit->refreshEstimate();}
        const bool liveReplay=engine->replay.live()&&engine->replay.rule.id==r.id;
        edit->setOutputPolicy(look.matchCanvas,liveReplay?engine->replay.useMkv():look.replayMkv);
        auto base=edit->previewPath(r,group);
        auto preview=replayDirectory(base);
        bool other=liveReplay&&engine->replay.folder!=preview;
        edit->replay->showDirectory(other?engine->replay.folder:preview,other);
        edit->replay->refresh(engine->replay,r,draft.enabled);
        live->setText(engine->active==r.id?(engine->replay.only()?"●  正在缓存":engine->replay.live()?"●  录制与回放":"●  正在录制"):!r.enabled?"已暂停":win.pid?"●  本地匹配":"等待应用");
        live->setStyleSheet(QString("font-size:13px;padding:4px 9px;border-radius:6px;color:%1;background:%2;")
            .arg(engine->active==r.id?pick("#AE2B48","#FF9BA9"):win.pid?sea():minor(),engine->active==r.id?pick("#FFE6EA","#40252D"):win.pid?selectedFill():pick("#EAF0F4","#222B39")));
    }
    void toast(QString message,bool ok=true){
        toastUntil=engine->clock.elapsed()+4500;
        status->setStyleSheet("color:"+(ok?sea():tintText("#FFAE98"))+";font-size:13px;");
        status->setText(message);status->setToolTip(message);
    }
    void changed(){if(populated){toastUntil=0;refresh();}}
    bool dirty()const{return draft.data()!=engine->cfg.data();}
    void refresh(){
        if(audio.master&&audio.muted())audio.silence();
        volumeInfo->setText(look.hdr?"HDR 自动":"");
        updateRows();updateHead();connection->setText(draft.key.isEmpty()?"未配置":"已配置");
        edit->keyStatus->setText(draft.key.isEmpty()?"未配置密钥":"已配置密钥");
        bool active=engine->cfg.enabled;
        marker->setStyleSheet("border-radius:4px;background:"+(active?sea():minor())+";");
        if(engine->clock.elapsed()>=toastUntil){
            status->setStyleSheet("font-size:13px;color:"+minor()+";");
            QString hint=dirty()?"更改尚未保存":engine->summary();
            if(!dirty()&&index>=0&&hint.size()<22)hint+="    ·    OBS 当前场景";
            status->setText(hint);status->setToolTip(hint);
        }
    }
    bool commit(){
        for(auto spin:edit->findChildren<QSpinBox*>())spin->interpretText();
        if(draft.enabled&&draft.rules.isEmpty()){warnField(add,true);toast("请先添加一个应用。",false);return false;}
        if(!draft.sharedFolder.isEmpty()&&!validRoot(draft.sharedFolder)){
            if(!draft.rules.isEmpty()){
                if(index<0)list->setCurrentRow(0);
                edit->resetAlerts();edit->select(0);warnField(edit->folder);
                toast("统一目录无效。请选择绝对路径，或留空跟随 OBS。",false);return false;
            }
            draft.sharedFolder=engine->cfg.sharedFolder;
        }
        for(int i=0;i<draft.rules.size();++i){
            auto &r=draft.rules[i];Rule::Issue issue;
            auto error=r.error(&issue);
            if(error.isEmpty()&&r.ai&&r.enabled&&draft.key.isEmpty()){
                error="请先在连接设置中填写 DeepSeek API Key。";issue=Rule::Issue::Key;
            }
            if(!error.isEmpty()){
                list->setCurrentRow(i);edit->resetAlerts();edit->mark(issue);
                toast(error,false);return false;
            }
        }
        edit->resetAlerts();
        if(!engine->apply(draft)){SoundBank::hit(Cue::Error);toast("无法写入 OBS 插件配置目录。",false);return false;}
        auto current=engine->find(engine->active);
        if(engine->owned&&current&&engine->rec.base!=recordingDirectory(*current,draft.sharedFolder,obsFolder(),engine->sessionGroup)){
            refresh();toast("已保存。当前录像仍在原目录，新位置下次开录生效。");return true;
        }
        refresh();toast(draft.enabled?"设置已保存，开始检测应用。":"已保存。自动录屏开关当前关闭。");
        return true;
    }
    void discard(){draft=engine->cfg;populated=false;power->setChecked(draft.enabled);refill(0);populated=true;close();}
    void closeEvent(QCloseEvent *ev)override{
        if(!engine->ending&&dirty()&&!confirm(this,"放弃未保存的更改？","已经保存的规则会继续生效。","放弃更改")){ev->ignore();return;}
        engine->refresh={};engine->watchUI=false;ev->accept();deleteLater();
    }
    void mousePressEvent(QMouseEvent *ev)override{
        if(ev->position().y()<64&&windowHandle())windowHandle()->startSystemMove();
    }
    void keyPressEvent(QKeyEvent *ev)override{
        if(ev->matches(QKeySequence::Save))commit();
        else if(ev->key()==Qt::Key_Escape)close();
        else QWidget::keyPressEvent(ev);
    }
};
}
