#pragma once
#include "controls.hpp"
#include "size-estimate.hpp"

namespace bt {
class ReelMeter:public QWidget {
public:
    int current=0,limit=0;
    bool active=false;
    ReelMeter(){setFixedHeight(16);}
    void paintEvent(QPaintEvent*)override{
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
        double filled=active&&limit>0?qMin(1.,double(current)/limit):0.;
        const int bars=qMax(1,width()/6);
        p.setPen(Qt::NoPen);
        for(int i=0;i<bars;i++){
            int h=i%10==0?15:(i%5==0?11:7);
            double t=(i+1.)/bars;
            p.setBrush(QColor(t<=filled?sea():active?pick("#9EB8BB","#405463"):pick("#B1C3C9","#39475A")));
            p.drawRoundedRect(QRectF(i*width()/bars,(16.-h)/2,3,h),1.5,1.5);
        }
    }
};
class ReplayPage:public QWidget {
    int mode=0;
    QList<QPushButton*> modes,periods;
    QList<int> steps{15,30,60,120,300};
    QLabel *memory=textLabel("",12,dim),*state=textLabel("",13,dim),
        *clock=textLabel("",15,mint,650),*path=textLabel("",12,dim),*helper=wrapped("");
    ReelMeter *meter=new ReelMeter;
public:
    QSpinBox *length=amount(0,1800,"  秒");
    Combo *shortcut=new Combo;
    QPushButton *saveNow=button("保存回放","cta","replay","#153F39");
    std::function<void()> changed;
    ReplayPage(){
        auto body=box(this,true,0,17);
        auto card=panel();auto b=box(card,true,0,14);
        auto head=row();head->addWidget(symbol("replay",mint,21));
        head->addWidget(textLabel("回放模式",16,ink,620));
        head->addStretch();
        b->addLayout(head);
        auto tiles=row(10);
        for(int i=0;i<3;i++){
            auto label=QStringList{"仅完整录制","只回放","完整录制＋回放"}.at(i);
            auto tile=new Preset(label,i+3);
            tile->setAccessibleName(label);tiles->addWidget(tile,1);modes<<tile;
            connect(tile,&QPushButton::clicked,this,[this,i]{mode=i;if(changed)changed();});
        }
        b->addLayout(tiles);body->addWidget(card);
        card=panel();b=box(card,true,0,13);
        auto h=row();h->addWidget(textLabel("保留最近",15,ink,600));h->addStretch();h->addWidget(memory);b->addLayout(h);
        auto times=row(7);
        for(int sec:steps){
            auto btn=button(sec<60?QString::number(sec)+" 秒":QString::number(sec/60)+" 分钟","period");
            btn->setCheckable(true);btn->setMinimumWidth(0);
            btn->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
            times->addWidget(btn,1);periods<<btn;
            connect(btn,&QPushButton::clicked,this,[this,sec,btn]{
                if(length->value()==sec)btn->setChecked(true);
                else length->setValue(sec);
            });
        }
        length->setFixedWidth(138);length->setObjectName("replaySeconds");length->setAccessibleName("自定义回放秒数");
        length->setSpecialValueText("输入秒数");length->setToolTip("输入 5 至 1800 秒，或点选左侧时长");
        times->addWidget(length);b->addLayout(times);
        auto keys=row();keys->addWidget(symbol("keyboard",lavender,20));keys->addWidget(textLabel("保存快捷键",13,ink,550));
        shortcut->addItems(shortcutNames);shortcut->setObjectName("replayShortcut");
        keys->addWidget(shortcut,1);keys->addWidget(saveNow);b->addLayout(keys);
        b->addWidget(helper);body->addWidget(card);
        card=panel("hero");b=box(card,true,16,7);
        h=row();h->addWidget(symbol("auto",mint,18));h->addWidget(state,1);h->addWidget(clock);
        b->addLayout(h);b->addWidget(meter);
        path->setObjectName("replayDirectory");path->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);b->addWidget(path);
        body->addWidget(card);body->addStretch();
        connect(length,&QSpinBox::valueChanged,this,[this]{if(changed)changed();});
        connect(shortcut,&QComboBox::currentIndexChanged,this,[this]{if(changed)changed();});
    }
    void load(const Rule &r){
        mode=r.mode;length->setValue(r.seconds);shortcut->setCurrentIndex(r.shortcut);
    }
    void write(Rule &r)const{r.mode=mode;r.seconds=length->value();r.shortcut=shortcut->currentIndex();}
    void showEstimate(const Rule &r,const SizeEstimate &s){
        int cap=replayLimitMB();
        QString detail;
        if(r.mode==Rule::Full)detail="缓存已关闭";
        else if(r.seconds<5)detail="请选择时长，或输入 5 至 1800 秒";
        else if(r.kbps>0&&r.kbps<200)detail="请检查视频码率";
        else if(s.limited(r.seconds,cap))detail=QString("缓存上限 %1 MiB，片段可能较短").arg(cap);
        else{
            QString prefix=s.source==SizeEstimate::Sample?QString("按 %1 kbps 试算 · ").arg(s.video):
                s.source==SizeEstimate::Live?"按本次均值 · ":"";
            detail=prefix+QString("每段约 %1  ·  缓存约 %2 MiB").arg(s.file(r.seconds)).arg(s.memory(r.seconds));
        }
        memory->setProperty("estimateRole","clip");
        memory->setText(detail);
        memory->setToolTip(r.mode!=Rule::Full&&r.seconds>=5?
            QString("按 %1 秒估算，仅保存片段时写入磁盘。实际大小受关键帧和封装影响。").arg(r.seconds):detail);
    }
    void updateView(const Rule &r,const QString &base){
        bool enabled=mode!=Rule::Full;
        for(int i=0;i<3;i++)modes[i]->setChecked(mode==i);
        for(int i=0;i<steps.size();i++){
            periods[i]->setEnabled(enabled);periods[i]->setChecked(enabled&&r.seconds==steps[i]);
        }
        length->setEnabled(enabled);shortcut->setEnabled(enabled);
        if(!enabled||r.seconds>=5)clearAlert(length);
        formatHint(mkv);showDirectory(replayDirectory(base));
    }
    bool mkv=true;
    void formatHint(bool useMkv){
        mkv=useMkv;
        const QString ext=mkv?"MKV":"MP4";
        helper->setText(mode==Rule::Full?"完整录制不使用回放缓存。":
            mode==Rule::ReplayOnly?"回放保存为 "+ext+"。停止缓存后，未保存的内容会清空。":
            "另存为 "+ext+"，实际时长取决于关键帧。");
    }
    void showDirectory(const QString &folder,bool current=false){
        auto dir=QDir::toNativeSeparators(folder);
        if(dir.isEmpty())dir="请在录制设置中选择保存目录";
        path->setText(QString(current?"本次回放    ":"回放目录    ")+path->fontMetrics().elidedText(dir,Qt::ElideMiddle,449));path->setToolTip(dir);
    }
    void refresh(const Replay &replay,const Rule &r,bool enabled){
        const bool live=replay.live()&&r.id==replay.rule.id;
        int now=live?replay.seconds():0;
        int total=live?replay.rule.seconds:(r.mode==Rule::Full?0:r.seconds);
        meter->current=now;meter->limit=total;meter->active=live;meter->update();
        clock->setText(timeLabel(now)+"   /   "+timeLabel(total));
        saveNow->setEnabled(live&&!replay.saving());
        QString hint=r.mode==Rule::Full?"即刻回放已关闭":!r.enabled?"规则已暂停":!enabled?"自动录屏未开启":"等待应用匹配";
        if(live){
            hint=replay.saving()?"正在保存片段…":"正在缓存  ·  OBS 当前场景";
            if(!replay.keyAvailable()&&replay.rule.shortcut!=4)hint="快捷键被占用，请点「保存回放」";
            if(r.mode!=replay.rule.mode||r.seconds!=total||r.shortcut!=replay.rule.shortcut)
                hint="正在缓存，录制中的更改下次启动生效";
        }
        state->setText(hint);
    }
};
}
