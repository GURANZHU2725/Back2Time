#pragma once
#include "replay-page.hpp"
namespace bt {
class Editor:public QWidget{
public:
    QLineEdit *name=field("默认使用应用名称",64),*exe=field("例如 game.exe"),
        *title=field("选填，可以只写不变的关键词",511),*folder=field("跟随 OBS 录像目录",1000),
        *ownFolder=field("请选择此应用的专属目录",1000),*prompt=field("例如：仅在正式对局时录制，等待大厅不录",300);
    Combo *category=new Combo,*ai=new Combo;
    Toggle *on=new Toggle("启用该应用"),*front=new Toggle("仅匹配前台窗口"),*stop=new Toggle("自动停止"),
        *organize=new Toggle("按分类和应用分目录"),*separate=new Toggle("此应用单独保存");
    QWidget *ownRow=nullptr;
    QVariantAnimation reveal;
    QLabel *fpsLabel=nullptr;
    bool steady=false,mkv=true;
    QLabel *formats=textLabel("",12,mint,550);
    QSpinBox *kbps=amount(0,300000,"  kbps"),*fps=amount(0,240,"  FPS"),*delay=amount(1,3600,"  秒");
    QLabel *location=textLabel("",12,dim),*estimate=textLabel("",12,dim),*aiNotice=wrapped(""),
        *promptTitle=textLabel("录制条件",13,dim),*keyStatus=textLabel("",13,dim);
    QSpinBox *minutes=amount(1,1440," 分钟"),*reference=amount(200,300000," kbps");
    QLabel *calcLabel=textLabel("试算时长",13,ink,500),*referenceLabel=textLabel("码率",13,ink,500);
    QLabel *sizeTitle=textLabel("",14,ink,600),*sizeNumber=textLabel("",19,mint,650),*basis=textLabel("",12,dim);
    Action *editDuration=button("设置回放时长","ghost","replay",mint);
    bool measuring=false;
    QList<QPushButton*> presets;
    QStackedWidget *pages=new QStackedWidget;
    ReplayPage *replay=new ReplayPage;
    QList<QPushButton*> tabs;
    QPushButton *api,*check;
    std::function<void()> edited;
    bool loading=false;
    Editor(){
        exe->setObjectName("processName");folder->setObjectName("saveFolder");kbps->setObjectName("bitrate");
        separate->setObjectName("separateFolder");ownFolder->setObjectName("appFolder");
        location->setProperty("pathPreview",true);formats->setProperty("outputFormat",true);
        connect(title,&QLineEdit::textEdited,this,[this]{if(exe->text().trimmed().isEmpty())clearAlert(exe);});
        auto b=box(this,true,0,20);auto nav=row(4);
        int idx=0;
        for(auto &s:QStringList{"录制设置","即刻回放","触发条件","AI 识别"}){
            auto t=button(s,"tab",QStringList{"tune","replay","focus","spark"}[idx],idx==3?lavender:idx==1?mint:dim);
            t->setCheckable(true);t->setObjectName("tab");tabs<<t;nav->addWidget(t);
            connect(t,&QPushButton::clicked,this,[this,idx]{
                select(idx);
                for(auto l:pages->currentWidget()->findChildren<QLabel*>())if(l->property("btSvg").isValid())
                    static_cast<Symbol*>(l)->motion.pulse(390);
            });idx++;
        }
        nav->addStretch();nav->addWidget(textLabel("启用规则",13,dim));nav->addSpacing(5);nav->addWidget(on);
        b->addLayout(nav);b->addWidget(pages,1);pages->addWidget(recordPage());pages->addWidget(replay);pages->addWidget(matchPage());pages->addWidget(aiPage());select(0);
        connect(ai,&QComboBox::currentIndexChanged,this,[this]{clearAlert(api);clearAlert(prompt);});
        auto trigger=[this]{if(!loading){updateView();if(edited)edited();}};
        replay->changed=trigger;
        for(auto l:{name,exe,title,folder,ownFolder,prompt})connect(l,&QLineEdit::textChanged,this,trigger);
        for(auto t:{on,front,stop,organize,separate})connect(t,&Toggle::toggled,this,trigger);
        for(auto n:{kbps,fps,delay})connect(n,&QSpinBox::valueChanged,this,trigger);
        for(auto cmb:{category,ai})connect(cmb,&QComboBox::currentIndexChanged,this,trigger);
    }
    void select(int index){
        for(int i=0;i<tabs.size();++i)tabs[i]->setChecked(i==index);
        auto before=pages->currentIndex()!=index?Transition::capture(pages):QPixmap();
        pages->setCurrentIndex(index);
        if(!before.isNull())new Transition(pages,before,{},false);
    }
    QWidget *sizeCard(){
        auto card=panel("hero");auto h=box(card,false,12,7);
        h->setContentsMargins(15,10,14,10);
        h->addWidget(symbol("disk",mint,23));h->addSpacing(1);
        auto col=new QVBoxLayout;col->setSpacing(3);
        auto top=row(7);top->addWidget(sizeTitle);top->addWidget(sizeNumber);top->addStretch();
        col->addLayout(top);col->addWidget(basis);h->addLayout(col,1);
        sizeNumber->setProperty("estimateRole","file");basis->setProperty("estimateRole","basis");
        estimate->setProperty("estimateRole","hour");
        minutes->setObjectName("estimateMinutes");minutes->setFixedWidth(105);minutes->setValue(30);
        minutes->setAccessibleName("预估录制时长");minutes->setToolTip("试算 1 至 1440 分钟的文件大小，不会自动停录。");
        reference->setObjectName("referenceKbps");reference->setFixedWidth(127);reference->setValue(6000);reference->setSingleStep(500);
        reference->setAccessibleName("试算用视频码率");reference->setToolTip("仅供试算。调整参考码率不会改变录制画质。");
        for(auto s:{minutes,reference}){
            s->setKeyboardTracking(true);
            connect(s,&QSpinBox::valueChanged,this,[this]{if(!loading)refreshEstimate();});
        }
        h->addWidget(referenceLabel);h->addWidget(reference);h->addWidget(calcLabel);h->addWidget(minutes);
        h->addWidget(editDuration);
        connect(editDuration,&QPushButton::clicked,this,[this]{select(1);});
        return card;
    }
    void refreshEstimate(){
        Rule r;write(r);
        auto s=estimateSize(r,reference->value(),measuring);
        const bool clip=r.mode==Rule::ReplayOnly,sample=s.source==SizeEstimate::Sample;
        const bool invalid=r.kbps>0&&r.kbps<200;
        const int seconds=clip?r.seconds:minutes->value()*60;
        const bool missing=clip&&r.seconds<5;
        const int cap=replayLimitMB();
        const bool capped=clip&&!missing&&s.limited(seconds,cap);
        referenceLabel->setVisible(sample);reference->setVisible(sample);
        calcLabel->setVisible(!clip);minutes->setVisible(!clip);editDuration->setVisible(clip);
        editDuration->setText(missing?"设置回放时长":QString("回放 %1 秒").arg(r.seconds));
        calcLabel->setText(sample?"时长":"试算时长");
        sizeTitle->setText(clip?"每段回放":r.mode==Rule::Both?"全程录像":sample?"试算大小":"预计文件大小");
        sizeNumber->setText(missing||invalid?"—":capped?SizeEstimate::format(double(cap)*1048576.):s.file(seconds));
        QString info;
        if(invalid)info="请输入有效的视频码率";
        else if(missing)info="请先选择回放时长";
        else if(capped)info="按缓存上限试算，片段可能较短";
        else if(sample)info="示例码率，不更改 OBS";
        else if(s.source==SizeEstimate::Live)info="按本次录制的平均输出估算";
        else if(s.tracks)info=QString("含 %1 条音轨 · 音频 %2 kbps").arg(s.tracks).arg(s.audio);
        else info="仅估算视频，不含音频";
        if(r.mode==Rule::Both&&!invalid&&r.seconds>=5&&!sample&&!s.limited(r.seconds,cap))
            info+=QString("   ·   回放约 %1 / 段").arg(s.file(r.seconds));
        basis->setText(info);
        QString total=clip?"仅保存回放时写入":invalid?"请检查视频码率":
            QString("%1%2 / 小时").arg(sample?"试算约 ":"预计 ").arg(s.file(3600));
        estimate->setText(total);
        QString hint=info+"。实际文件大小受画面内容、音频和封装影响。";
        if(!clip)hint+="试算时长不会改变停录时间。";
        sizeNumber->setToolTip(hint);basis->setToolTip(hint);estimate->setToolTip(hint);
        replay->showEstimate(r,s);
    }
    QWidget *recordPage(){
        auto page=new QWidget;auto body=box(page,true,0,15);
        auto card=panel();auto b=box(card,true,0,14);
        auto h=row();h->addWidget(symbol("display",mint,20));h->addWidget(textLabel("录制画质",16,ink,620));
        h->addStretch();h->addWidget(estimate);b->addLayout(h);
        kbps->setKeyboardTracking(true);kbps->setSingleStep(500);kbps->setSpecialValueText("跟随 OBS");fps->setSpecialValueText("跟随 OBS");
        for(auto sp:{kbps,fps})sp->setToolTip("直接输入数值。填 0 可恢复为跟随 OBS。");
        auto quick=row(12);int i=0;
        for(auto &label:QStringList{"跟随 OBS","日常  ·  30 FPS","游戏  ·  60 FPS"}){
            auto p=new Preset(label,i);quick->addWidget(p,1);presets<<p;
            connect(p,&QPushButton::clicked,this,[this,i]{
                loading=true;kbps->setValue(i==0?0:i==1?6000:20000);fps->setValue(i*30);loading=false;
                updateView();if(edited)edited();
            });i++;
        }
        b->addLayout(quick);
        auto fields=row(16);input(fields,"视频码率",kbps);auto fpsCol=input(fields,"录制帧率",fps);
        fpsLabel=qobject_cast<QLabel*>(fpsCol->itemAt(0)->widget());
        b->addLayout(fields);
        kbps->setToolTip("非零值使用 CBR，输入 0 跟随 OBS。");
        body->addWidget(card);body->addWidget(sizeCard());
        card=panel();b=box(card,true,0,10);
        h=row();h->addWidget(symbol("folder",mint,20));h->addWidget(textLabel("保存位置",16,ink,620));
        h->addWidget(formats);h->addStretch();h->addWidget(textLabel("此应用单独保存",13));h->addWidget(separate);
        b->addLayout(h);
        auto directoryRow=[this](QString title,QLineEdit *input,bool own){
            auto rowWidget=new QWidget;
            auto path=box(rowWidget,false,0,9);
            auto label=textLabel(title,13,own?mint:dim,500);label->setFixedWidth(57);
            auto browse=button("浏览","button","folder");
            browse->setAccessibleName("选择"+title);input->setAccessibleName(title);
            path->addWidget(label);path->addWidget(input,1);path->addWidget(browse);
            connect(browse,&QPushButton::clicked,this,[this,input,title]{
                auto start=folderValue(input->text());
                if(!validRoot(start))start=sharedPath();
                if(!validRoot(start))start=obsFolder();
                auto dir=QFileDialog::getExistingDirectory(this,"选择"+title,start);
                if(!dir.isEmpty())input->setText(QDir::toNativeSeparators(dir));
            });
            return rowWidget;
        };
        folder->setToolTip("所有未开启单独保存的应用共用。留空时跟随 OBS 录像目录。");
        separate->setToolTip("打开后，只有这个应用改用专属目录。");
        b->addWidget(directoryRow("统一目录",folder,false));
        ownRow=directoryRow("专属目录",ownFolder,true);ownRow->hide();b->addWidget(ownRow);
        reveal.setDuration(185);reveal.setEasingCurve(QEasingCurve::OutCubic);
        connect(&reveal,&QVariantAnimation::valueChanged,this,[this](const QVariant &v){
            ownRow->setFixedHeight(v.toInt());
        });
        connect(&reveal,&QVariantAnimation::finished,this,[this]{ownRow->setVisible(separate->isChecked());});
        connect(separate,&QAbstractButton::toggled,this,[this](bool checked){
            clearAlert(ownFolder);
            showOwnRow(checked,!loading&&isVisible()&&!reduceMotion);
        });
        auto sort=row();sort->addWidget(textLabel("按分类和应用归档",13));sort->addStretch();sort->addWidget(organize);
        b->addLayout(sort);location->setMinimumWidth(0);location->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
        b->addWidget(location);
        body->addWidget(card);body->addStretch();
        return page;
    }
    void showOwnRow(bool checked,bool animate){
        reveal.stop();
        int from=ownRow->isHidden()?0:ownRow->height(),to=checked?40:0;
        if(!animate||from==to){
            ownRow->setFixedHeight(to);ownRow->setVisible(checked);return;
        }
        ownRow->setFixedHeight(from);ownRow->show();
        reveal.setStartValue(from);reveal.setEndValue(to);reveal.start();
    }
    QString sharedPath()const{return folderValue(folder->text());}
    void setOutputPolicy(bool keep,bool useMkv){
        steady=keep;mkv=useMkv;
        if(replay->mkv!=mkv)replay->formatHint(mkv);
    }
    QString previewPath(const Rule &r,const QString &group){
        auto base=recordingDirectory(r,sharedPath(),obsFolder(),group);
        auto destination=QDir::toNativeSeparators(r.mode==Rule::ReplayOnly?replayDirectory(base):base);
        QString info=destination.isEmpty()?(r.separateFolder?"请选择有效的专属目录":"请选择有效的统一目录"):destination;
        location->setText("保存到   "+location->fontMetrics().elidedText(info,Qt::ElideMiddle,qMax(225,width()-76)));
        location->setToolTip(destination);formats->setText(formatCaption(r.mode,mkv));
        VideoInfo vi{};
        auto caption=QString("录制帧率");
        if(steady&&r.fps&&obs_get_video_info(&vi)&&vi.den){
            auto cfg=obs_frontend_get_profile_config();
            auto type=value(cfg,advanced(cfg)?"AdvOut":"SimpleOutput","RecFormat2");
            if(framePlan(vi,r,type=="hybrid_mp4"||type=="hybrid_mov",steady).inherited)
                caption+="    ·    游戏优先，实际 "+QString::number(double(vi.num)/vi.den,'g',5)+" FPS";
        }
        if(fpsLabel)fpsLabel->setText(caption);
        return base;
    }
    QWidget *matchPage(){
        auto page=new QWidget;auto body=box(page,true,0,14);auto card=panel();auto b=box(card,true,0,14);
        category->addItems(QStringList{"自动识别"}+categories);
        auto h=row();h->addWidget(symbol("focus",mint,20));h->addWidget(textLabel("目标窗口",16,ink,620));
        h->addStretch();check=button("检查匹配","sub","search",mint);check->setFixedHeight(32);h->addWidget(check);b->addLayout(h);
        auto fields=row(14);input(fields,"显示名称",name,3);input(fields,"应用分类",category,2);b->addLayout(fields);
        fields=row(14);input(fields,"进程名",exe);input(fields,"标题包含",title);b->addLayout(fields);
        switchRow(b,"仅匹配前台窗口","",front);title->setToolTip("进程名和标题都填写时，需要同时匹配。");
        body->addWidget(card);body->addSpacing(4);body->addWidget(line());body->addSpacing(4);
        card=panel();b=box(card,true,0,15);
        switchRow(b,"目标离开后自动停录","",stop);
        auto bar=row();bar->addWidget(textLabel("停止延时",13,dim));bar->addStretch();
        delay->setFixedWidth(128);bar->addWidget(delay);b->addLayout(bar);
        body->addWidget(card);body->addStretch();return page;
    }
    QWidget *aiPage(){
        auto page=new QWidget;auto body=box(page,true,0,14);
        auto card=panel("hero");auto b=box(card,true,18,13);
        auto h=row();h->addWidget(symbol("spark",lavender,22));h->addWidget(textLabel("DeepSeek",17,ink,650));h->addWidget(keyStatus);
        h->addStretch();api=button("连接设置");h->addWidget(api);b->addLayout(h);
        b->addWidget(wrapped("本地匹配后，由 AI 判断是否录制。"));body->addWidget(card);body->addSpacing(4);body->addWidget(line());body->addSpacing(4);
        card=panel();b=box(card,true,0,12);
        ai->addItems({"关闭，仅本地匹配","只发进程名和窗口标题","发送标题和前台窗口截图"});
        input(b,"识别模式",ai,0);b->addWidget(promptTitle);b->addWidget(prompt);
        b->addWidget(aiNotice);body->addWidget(card);
        body->addWidget(tip("需填写进程名。识别失败时不会开录。","shield"));body->addStretch();
        return page;
    }
    void mark(Rule::Issue issue){
        using I=Rule::Issue;QWidget *w=nullptr;int tab=0;
        switch(issue){
        case I::Target: case I::Exe:tab=2;w=exe;break;
        case I::Bitrate:w=kbps;break;
        case I::Fps:w=fps;break;
        case I::Folder:w=ownFolder;break;
        case I::Delay:tab=2;w=delay;break;
        case I::Length:tab=1;w=replay->length;break;
        case I::Mode:tab=1;w=replay->shortcut;break;
        case I::Prompt:tab=3;w=prompt;break;
        case I::Key:tab=3;w=api;break;
        default:return;
        }
        select(tab);
        warnField(w);
    }
    void resetAlerts(){
        for(auto w:findChildren<QWidget*>())clearAlert(w);
    }
    void load(const Rule &r,const QString &shared){
        resetAlerts();measuring=false;
        loading=true;
        name->setText(r.name);exe->setText(r.exe);title->setText(r.title);prompt->setText(r.prompt);
        folder->setText(QDir::toNativeSeparators(shared));ownFolder->setText(QDir::toNativeSeparators(r.folder));
        separate->setChecked(r.separateFolder);showOwnRow(r.separateFolder,false);
        category->setCurrentIndex(categories.indexOf(r.category)+1);ai->setCurrentIndex(r.ai);
        on->setChecked(r.enabled);front->setChecked(r.front);stop->setChecked(r.stop);organize->setChecked(r.organize);
        kbps->setValue(r.kbps);fps->setValue(r.fps);delay->setValue(r.delay);replay->load(r);loading=false;updateView();
    }
    void write(Rule &r)const{
        r.name=name->text().trimmed();r.exe=exe->text().trimmed();r.title=title->text().trimmed();
        r.separateFolder=separate->isChecked();r.folder=folderValue(ownFolder->text());r.prompt=prompt->text().trimmed();
        r.category=categories.value(category->currentIndex()-1);r.ai=ai->currentIndex();
        r.enabled=on->isChecked();r.front=front->isChecked();r.stop=stop->isChecked();r.organize=organize->isChecked();
        r.kbps=kbps->value();r.fps=fps->value();r.delay=delay->value();replay->write(r);
    }
    void updateView(){
        Rule r;write(r);
        for(int i=0;i<3;i++)presets[i]->setChecked(r.fps==i*30&&r.kbps==(i==0?0:i==1?6000:20000));
        refreshEstimate();
        replay->updateView(r,previewPath(r,r.group()));
        stop->setEnabled(r.mode!=Rule::ReplayOnly);
        stop->setToolTip(r.mode==Rule::ReplayOnly?"只回放会在目标离开并超过延时后自动清空缓存。":"");
        delay->setEnabled(r.stop||r.mode==Rule::ReplayOnly);
        prompt->setEnabled(r.ai>0);
        aiNotice->setText(QStringList{"窗口信息仅在本机处理。","启用后会向 DeepSeek 发送所选应用的进程名、标题和录制条件。按 API 用量计费。",
            "仅在前台匹配。窗口截图、标题、进程名和录制条件将发往 DeepSeek，可能含隐私信息。按 API 用量计费。"}[qBound(0,r.ai,2)]);
    }
};
}
