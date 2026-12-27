#pragma once
#include "settings-pages.hpp"
#include "history.hpp"
#include "login.h"
namespace bt {
// The Startup folder is inspected only on opening this sheet. Only the explicit
// Save action writes a change, never applying a recording profile or a theme.
inline int loginState(int action){
    auto path=QDir::toNativeSeparators(QCoreApplication::applicationFilePath()).toStdWString();
    auto args=QCoreApplication::arguments();
    const bool portable=args.contains("--portable")||args.contains("-p")||
        QFileInfo::exists(QCoreApplication::applicationDirPath()+"/../../portable_mode.txt");
    return bt_login(nullptr,path.c_str(),portable,action);
}
class OptionsSheet final : public Sheet {
public:
    Appearance prefs;
    CaptureOptions capture;
    HdrOptions hdr;
    NoticeOptions notices;
    OptionsSheet(QWidget *parent,Appearance before,Engine *engine,SoundBank &bank)
        :Sheet(parent,"全局设置",602),prefs(before){
        const int state=loginState(BT_QUERY);
        const bool registered=state==BT_ENABLED;
        Config *cfg=obs_frontend_get_user_config();
        const bool tray=QSystemTrayIcon::isSystemTrayAvailable()&&cfg&&config_get_bool(cfg,"BasicWindow","SysTrayEnabled");
        auto tabs=panel("themeRail");auto bar=box(tabs,false,4,3);
        auto pages=new QStackedWidget;pages->setObjectName("preferencePages");
        col->addWidget(tabs);col->addWidget(pages,1);
        auto nav=new QButtonGroup(this);
        const QStringList titles{"录制与回放","HDR 色彩","通知","声音与启动"};
        const QStringList icons{"record","sun","bell","audio"};
        for(int i=0;i<titles.size();++i){
            auto tab=button(titles[i],"skin",icons[i],mint);
            tab->setCheckable(true);tab->setChecked(!i);
            nav->addButton(tab,i);bar->addWidget(tab,i==2?3:4);
        }
        capture.build(pages,before);hdr.build(pages,before,&engine->rec.hdr);notices.build(pages,before);
        auto soundPage=newPage(pages);
        connect(nav,&QButtonGroup::idClicked,this,[=,this](int i){
            if(pages->currentIndex()==i)return;
            auto old=reduceMotion?QPixmap():Transition::capture(pages);
            pages->setCurrentIndex(i);
            if(i==1)hdr.read();
            if(!old.isNull())new Transition(pages,old,{},false);
        });
        auto heading=[soundPage](QString icon,QString label,Toggle *control){
            auto top=row(10);top->addWidget(symbol(icon,mint,21));top->addWidget(textLabel(label,15,ink,610));
            top->addStretch();top->addWidget(control);soundPage->addLayout(top);
        };
        auto sounds=new Toggle("界面提示音");
        sounds->setObjectName("uiSound");sounds->setProperty("quietButton",true);sounds->setChecked(before.sounds);
        heading("audio","界面提示音",sounds);
        auto panelBox=panel("hero");auto audioLayout=box(panelBox,true,14,6);
        auto volume=row(12);auto level=new QSlider(Qt::Horizontal);
        level->setObjectName("level");level->setAccessibleName("提示音量");level->setRange(0,100);
        level->setSingleStep(1);level->setPageStep(5);level->setValue(before.volume);
        auto percent=textLabel("",14,mint,600);percent->setAlignment(Qt::AlignCenter);percent->setFixedWidth(45);
        auto sample=button("试听","button","play",mint);sample->setProperty("quietButton",true);
        volume->addWidget(level,1);volume->addWidget(percent);volume->addWidget(sample);
        audioLayout->addLayout(volume);
        auto muted=textLabel("",12,dim);audioLayout->addWidget(muted);
        soundPage->addWidget(panelBox);
        auto sync=[=,&bank]{
            auto available=sounds->isChecked();
            level->setEnabled(available);
            percent->setText(QString::number(level->value())+"%");
            sample->setEnabled(available&&level->value()&&!bank.muted());
            muted->setText(bank.muted()?"正在输出或缓存画面，提示音已暂停。":"录制、直播和回放缓存期间自动静音。");
        };
        connect(level,&QSlider::valueChanged,this,sync);
        connect(sounds,&QAbstractButton::toggled,this,sync);
        auto refresh=new QTimer(this);refresh->start(480);
        connect(refresh,&QTimer::timeout,this,sync);sync();
        sample->setToolTip("依次试听选中、关闭、轻按和错误提示音");
        auto preview=[=,&bank](Cue cue){
            if(!bank.play(cue,level->value())&&!bank.muted()&&!bank.master){
                muted->setText("请检查默认音频设备。");refresh->start(2500);
            }
        };
        connect(sample,&QPushButton::clicked,this,[preview,idx=0]()mutable{
            const Cue tones[]{Cue::Select,Cue::Off,Cue::Press,Cue::Error};
            preview(tones[idx]);idx=(idx+1)%4;
        });
        connect(level,&QSlider::sliderReleased,this,[preview]{preview(Cue::Select);});
        soundPage->addWidget(line());
        auto login=new Toggle("登录时启动 OBS");login->setChecked(registered);login->setObjectName("loginTray");
        heading("boot","登录 Windows 时启动 OBS",login);
        bool editable=(state==BT_DISABLED&&tray)||registered;
        login->setEnabled(editable);
        auto note=wrapped("");
        auto updateHint=[=]{
            QString text;
            if(state==BT_CONFLICT)text="已有其他同名快捷方式，已保留原文件。";
            else if(state==BT_FAILED)text="无法读取当前用户的 Windows 启动文件夹。";
            else if(!tray)text="请先在 OBS 的「设置 → 常规」启用系统托盘。";
            else if(login->isChecked())text="登录后 OBS 将收进系统托盘。右键托盘图标可退出。";
            else text="开启后，OBS 登录时自动收进系统托盘。";
            note->setText(text);
        };
        updateHint();connect(login,&QAbstractButton::toggled,this,updateHint);
        soundPage->addWidget(note);
        soundPage->addWidget(tip(engine->cfg.enabled?"按已保存的应用规则录制或缓存 OBS 当前场景。":
           "自动录屏已关闭。请在主界面打开总开关并保存规则。","focus"));
        soundPage->addStretch();
        col->addWidget(line());
        auto footer=row(10);
        auto history=button("更新日志","ghost","auto",mint);history->setObjectName("preferenceHistory");
        history->setToolTip("查看历次更新");
        connect(history,&QPushButton::clicked,this,[this]{showHistory(this);});
        footer->addWidget(history);
        auto noteSave=textLabel("",12,dim);
        auto cancel=button("取消","ghost"),done=button("保存偏好","cta","check");
        footer->addWidget(noteSave,1);footer->addWidget(cancel);footer->addWidget(done);col->addLayout(footer);
        connect(cancel,&QPushButton::clicked,this,&QDialog::reject);done->setDefault(true);
        pages->setMinimumHeight(360);
        auto live=[&bank,level,sounds]{bank.enabled=sounds->isChecked();bank.level=level->value();};
        connect(level,&QSlider::valueChanged,this,live);
        connect(sounds,&QAbstractButton::toggled,this,live);
        connect(this,&QDialog::rejected,this,[&bank,before]{bank.set(before);});
        connect(done,&QPushButton::clicked,this,[=,this,&bank]{
            hdr.white->interpretText();
            prefs.hdr=hdr.enabled->isChecked();prefs.white=hdr.targetWhite();prefs.forceSDR=hdr.compat->isChecked();
            prefs.matchCanvas=capture.steady->isChecked();prefs.replayMkv=capture.mkv->isChecked();
            prefs.gameBadge=notices.game->isChecked();prefs.saveBadge=notices.save->isChecked();
            prefs.sounds=sounds->isChecked();prefs.volume=level->value();
            if(!prefs.save(engine->file)){
                noteSave->setText("无法写入插件偏好。");SoundBank::hit(Cue::Error);return;
            }
            if(editable&&login->isChecked()!=registered){
                int changed=loginState(registered?BT_DISABLE:BT_ENABLE);
                if(changed!=(registered?BT_DISABLED:BT_ENABLED)){
                    before.save(engine->file);
                    nav->button(3)->click();
                    noteSave->setText("无法修改启动项，请检查目录权限。");
                    warnField(login,true);return;
                }
            }
            bank.set(prefs);accept();
        });
    }
};
}
