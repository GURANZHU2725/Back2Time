#include <QtWidgets/QtWidgets>
#include "obs.hpp"
#include <windows.h>
// Compiled only for an isolated portable OBS with the qa-portable-only marker.
static QWidget *ui;
static QMainWindow *host;
static void quit(){QTimer::singleShot(200,host,[]{host->close();});}
static bool ok=true;
static void check(bool yes,const char *msg){
    blog(yes?LOG_INFO:LOG_ERROR,"[UI-QA] %s %s",yes?"PASS":"FAIL",msg);
    if(!yes)ok=false;
}
static QPushButton *find(QWidget *w,const QString &name) {
    for(auto p:w->findChildren<QPushButton*>())if(p->text()==name&&p->isVisibleTo(w))return p;
    return nullptr;
}
static void snap(QWidget *w,QString name){
    w->ensurePolished();w->layout()->activate();
    check(w->grab().save("preview-"+name+".png"),name.toUtf8());
}
struct Hide:QObject{
    using QObject::QObject;
    bool eventFilter(QObject *o,QEvent *evt)override{
        if(evt->type()==QEvent::Polish && o->isWidgetType()&&(o->objectName()=="studio"||o->objectName()=="sheet"))
            static_cast<QWidget*>(o)->setAttribute(Qt::WA_DontShowOnScreen);
        return false;
    }
};
static void settle(int ms){
    QEventLoop loop;QTimer::singleShot(ms,&loop,&QEventLoop::quit);loop.exec();
}
static void film(){
    // Only capture our own settings window. The picker is automated but never rendered to the movie.
    auto add=find(ui,"添加第一个应用");
    if(!add){check(false,"expected empty welcome page");quit();return;}
    QDir().mkpath("frames");
    QElapsedTimer elapsed;elapsed.start();
    auto frame=[&](int i,QWidget *sheet=nullptr){
        QPixmap shot=ui->grab();
        if(sheet){
            QPainter p(&shot);
            qreal u=qMin(1.,(i-301)/5.);
            p.fillRect(ui->rect(),QColor(1,9,19,int(140*u)));p.setOpacity(u);
            p.drawPixmap((ui->width()-sheet->width())/2,(ui->height()-sheet->height())/2+int((1-u)*8),sheet->grab());
        }
        if(!shot.save(QString("frames/%1.bmp").arg(i,4,10,QChar('0'))))ok=false;
        auto wait=(i+1)*1000/30-elapsed.elapsed();
        if(wait>0)settle(int(wait));else QApplication::processEvents();
    };
    auto click=[&](QString name){auto p=find(ui,name);check(p,"motion action");if(p)p->animateClick();};
    bool demo=false;
    for(int i=0;i<302;i++){
        qApp->setProperty("previewFrame",i);
        if(i==43){
            // Pulse the replay badge with the same press that opens the picker.
            QTimer::singleShot(160,ui,[]{
                for(auto w:QApplication::topLevelWidgets())if(w->isVisible()&&w->objectName()=="sheet"){
                    auto q=w->findChild<QLineEdit*>();auto manual=find(w,"手动填写");
                    if(q&&manual){q->setText("Blender.exe");manual->click();return;}
                    w->close();return;
                }
            });
            add->animateClick();
        }
        if(!demo&&i>43){
            auto f=ui->findChild<QLineEdit*>("saveFolder");
            if(f&&f->isVisibleTo(ui)){
                f->setText("D:\\Recordings");demo=true;
                snap(ui,"demo-app");
            }
        }
        if(i==64)click("日常  ·  30 FPS");
        if(i==84)click("游戏  ·  60 FPS");
        if(i==104)click("白天");
        if(i==134)click("即刻回放");
        if(i==156)click("只回放");
        if(i==183)click("保存设置");
        if(i==203)snap(ui,"missing-time");
        if(i==226)click("1 分钟");
        if(i==249)click("完整录制＋回放");
        if(i==275)click("夜晚");
        if(i==24)snap(ui,"welcome");
        frame(i);
    }
    auto prefs=find(ui,"全局设置");
    check(demo&&prefs,"preview fixture and sound controls");
    if(prefs){
        qApp->setProperty("previewFrame",302);
        QTimer::singleShot(55,ui,[&]{
            for(auto w:QApplication::topLevelWidgets())if(w->isVisible()&&w->windowTitle()=="全局设置"){
                if(auto tab=find(w,"声音与启动"))tab->click();settle(280);
                auto listen=find(w,"试听");auto login=w->findChild<QAbstractButton*>("loginTray");
                if(!listen||!login){check(false,"preview settings");w->close();return;}
                for(int j=302;j<402;j++){
                    qApp->setProperty("previewFrame",j);
                    if(j==322)listen->animateClick();
                    if(j==344)login->animateClick();
                    if(j==369)snap(w,"tray");
                    if(j==377)login->animateClick();
                    frame(j,w);
                }
                w->close();return;
            }
        });
        prefs->click();
    }
    blog(LOG_INFO,"[UI-QA] 402 animation frames in %lld ms",elapsed.elapsed());
    if(auto b=find(ui,"取消"))b->click();
    if(ok)blog(LOG_INFO,"[UI-QA] complete");quit();
}
#include "qa-picker.hpp"
static void themes(){
    auto day=find(ui,"白天"),night=find(ui,"夜晚"),autoMode=find(ui,"自动");
    QPushButton *settings=nullptr;
    for(auto b:ui->findChildren<QPushButton*>())if(b->accessibleName()=="外观设置")settings=b;
    check(day&&night&&autoMode&&settings,"manual and automatic theme controls");
    if(!day||!night||!autoMode||!settings)return;
    night->click();settle(485);snap(ui,"night");
    auto nightImg=ui->grab().toImage();pickerRows(false);
    day->click();settle(195);snap(ui,"switch");
    auto halfway=ui->grab().toImage();
    settle(320);snap(ui,"day");
    auto dayImg=ui->grab().toImage();pickerRows(true);
    auto quality=find(ui,"游戏  ·  60 FPS");
    check(quality&&quality->height()>=74&&day->height()==32&&find(ui,"保存设置")->height()>=37,"day controls have usable heights");
    check(nightImg!=dayImg&&day->isChecked()&&!night->isChecked(),"day and night render differently");
    BOOL animate=TRUE;SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&animate,0);
    check(!animate||(halfway!=dayImg&&halfway!=nightImg),"intermediate theme animation");
    auto size=ui->size();ui->resize(886,556);settle(75);snap(ui,"compact");ui->resize(size);settle(80);
    QTimer::singleShot(230,ui,[]{
        for(auto w:QApplication::topLevelWidgets())if(w->isVisible()&&w->objectName()=="sheet"){
            snap(w,"schedule");
            auto a=w->findChild<QTimeEdit*>("dayStart"),b=w->findChild<QTimeEdit*>("nightStart");
            auto accept=find(w,"启用自动切换");check(a&&b&&accept,"schedule controls");
            if(!a||!b||!accept){w->close();return;}
            a->setTime(QTime(8,0));b->setTime(QTime(8,0));accept->click();
            check(w->isVisible()&&b->findChild<QWidget*>("btAlert"),"equal times animated and rejected in dialog");
            auto t=QTime::currentTime();
            a->setTime(t.addSecs(7200));b->setTime(t.addSecs(-7200));
            accept->click();return;
        }
    });
    settings->click();settle(490);
    check(autoMode->isChecked()&&ui->styleSheet().contains("#131922"),"automatic mode follows custom schedule");
    autoMode->click();settle(60);
    day->click();settle(480);
}
// Exercise the live timer at a real minute boundary, without changing the OS clock.
static void timedAppearance(){
    QPushButton *settings=nullptr;
    for(auto b:ui->findChildren<QPushButton*>())if(b->accessibleName()=="外观设置")settings=b;
    auto day=find(ui,"白天"),night=find(ui,"夜晚"),automatic=find(ui,"自动");
    auto replay=find(ui,"即刻回放");
    if(!settings||!day||!night||!automatic||!replay){check(false,"timed appearance controls");quit();return;}
    replay->click();
    auto only=find(ui,"只回放");
    auto sec=ui->findChild<QSpinBox*>("replaySeconds");
    if(!only||!sec){check(false,"replay draft");quit();return;}
    only->click();sec->setValue(73);
    settle(450);
    QTime target;
    QTimer::singleShot(130,ui,[&target]{
        for(auto w:QApplication::topLevelWidgets())if(w->isVisible()&&w->objectName()=="sheet"){
            auto a=w->findChild<QTimeEdit*>("dayStart"),b=w->findChild<QTimeEdit*>("nightStart");
            auto accept=find(w,"启用自动切换");
            if(!a||!b||!accept){w->close();return;}
            auto t=QTime::currentTime();
            target=QTime(t.hour(),t.minute()).addSecs(t.second()>=56?120:60);
            a->setTime(target);b->setTime(target.addSecs(3600));accept->click();return;
        }
    });
    settings->click();
    if(!target.isValid()){check(false,"scheduled boundary");quit();return;}
    settle(530);
    check(automatic->isChecked()&&ui->styleSheet().contains("#131922"),"night before boundary");
    blog(LOG_INFO,"[UI-QA] Waiting for local time %s",target.toString("HH:mm").toUtf8().constData());
    QElapsedTimer timer;timer.start();
    while(ui->styleSheet().contains("#131922")&&timer.elapsed()<68500)settle(60);
    int delta=target.msecsTo(QTime::currentTime());
    check(automatic->isChecked()&&!ui->styleSheet().contains("#131922")&&delta>=0&&delta<3000,
          "automatic change within 3s of real minute boundary");
    settle(600);
    check(replay->isChecked()&&only->isChecked()&&sec->value()==73,"unsaved values preserved by timer");
    QTimer::singleShot(110,ui,[]{
        for(auto w:QApplication::topLevelWidgets())if(w->isVisible()&&w->objectName()=="sheet"){
            auto accept=find(w,"保存外观");
            for(auto ctl:w->findChildren<QAbstractButton*>())if(ctl->accessibleName()=="减少动效"&&accept){
                ctl->click();accept->click();return;
            }
            check(false,"reduce motion setting");w->close();return;
        }
    });
    settings->click();night->click();
    check(ui->styleSheet().contains("#131922")&&!ui->findChild<QWidget*>("btTransition"),"reduced motion skips animation overlay");
    if(auto b=find(ui,"取消"))b->click();
    if(ok)blog(LOG_INFO,"[UI-QA] complete");
    quit();
}
static bool alert(QWidget *field){
    return field&&field->findChild<QWidget*>("btAlert",Qt::FindDirectChildrenOnly);
}
static void preferences(bool busy){
    auto options=find(ui,"全局设置");check(options,"preferences button");
    if(!options)return;
    QTimer::singleShot(160,ui,[busy]{
        for(auto w:QApplication::topLevelWidgets())if(w->isVisible()&&w->objectName()=="sheet"){
            auto choice=find(w,"声音与启动");auto color=find(w,"HDR 色彩");auto alert=find(w,"通知");
            auto hdr=w->findChild<QAbstractButton*>("hdr"),mkv=w->findChild<QAbstractButton*>("replayMkv");
            auto steady=w->findChild<QAbstractButton*>("matchCanvas"),saves=w->findChild<QAbstractButton*>("saveBadge");
            auto game=w->findChild<QAbstractButton*>("gameBadge"),play=w->findChild<QAbstractButton*>("badgePlay");
            auto playSave=w->findChild<QAbstractButton*>("previewSave");
            auto sample=w->findChild<QWidget*>("badgeSample");
            auto white=w->findChild<QSpinBox*>("sdrWhite");auto mode=w->findChild<QComboBox*>("whiteMode");
            if(!choice||!color||!alert||!hdr||!mkv||!steady||!saves||!game||!play||!playSave||!sample||!white||!mode){
                check(false,"global preferences controls");w->close();return;
            }
            if(!busy){
                check(!hdr->isChecked()&&mkv->isChecked()&&!steady->isChecked()&&game->isChecked()&&saves->isChecked(),"safe global defaults");
                snap(w,"global");steady->click();mkv->click();settle(220);snap(w,"global-mp4");
                color->click();settle(360);check(!mode->isEnabled()&&hdr->isVisible(),"HDR controls follow master switch");
                hdr->click();settle(320);check(mode->isEnabled()&&!white->isVisible(),"adaptive auto reference");
                snap(w,"hdr");mode->setCurrentIndex(1);settle(260);white->setValue(240);
                check(white->isVisible()&&white->value()==240,"custom white enabled");snap(w,"hdr-manual");
                alert->click();settle(350);
                check(sample->isVisible()&&game->isChecked()&&saves->isChecked(),"notification preview");
                play->click();settle(150);auto a=sample->grab().toImage();settle(500);
                BOOL animate=TRUE;SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&animate,0);
                check(!animate||a!=sample->grab().toImage(),"game arrival animation");
                playSave->click();settle(750);snap(w,"notifications");
                saves->click();check(!playSave->isEnabled()&&play->isEnabled(),"independent save notice control");
                game->click();check(!play->isEnabled()&&!sample->isVisible(),"both popups disabled");
            }
            choice->click();settle(350);
            auto sounds=w->findChild<QAbstractButton*>("uiSound");
            auto slider=w->findChild<QSlider*>("level");
            auto startup=w->findChild<QAbstractButton*>("loginTray");
            auto preview=find(w,"试听");
            bool ready=sounds&&slider&&startup&&preview;
            check(ready,"sound and login widgets");
            if(ready){
                check(!sounds->isChecked()&&!preview->isEnabled(),"disabled sound and preview");
                check(startup->isEnabled()&&!startup->isChecked(),"tray shortcut initially off");
                startup->click();
                check(startup->isChecked(),"startup preview, cancel without changes");
                startup->click();
                sounds->click();settle(250);
                check(preview->isEnabled()!=busy,"preview enabled only outside capture");
                snap(w,busy?"prefs-muted":"prefs");
                slider->setValue(0);check(!preview->isEnabled(),"zero volume mutes preview");
                slider->setValue(31);sounds->click();
            }
            // Always reject: QA writes no shortcuts in the user's Startup folder.
            w->close();return;
        }
    });
    options->click();
}
static void invalidEdits(){
    auto save=find(ui,"保存设置"),target=find(ui,"触发条件"),record=find(ui,"录制设置");
    auto folder=ui->findChild<QLineEdit*>("saveFolder"),exe=ui->findChild<QLineEdit*>("processName");
    auto rate=ui->findChild<QSpinBox*>("bitrate");
    if(!save||!target||!record||!folder||!exe||!rate){check(false,"error test controls");return;}
    auto correctPath=folder->text(),correctExe=exe->text();int good=rate->value();
    folder->setText("folder?");target->click();settle(240);save->click();settle(230);
    check(record->isChecked()&&alert(folder),"path error on recording page");
    snap(ui,"invalid-path");
    folder->setText(correctPath);check(!alert(folder),"path error cleared on edit");
    bool repeated=true;
    for(int i=0;i<10;i++){
        folder->setText("invalid*");
        save->click();settle(27);save->click();settle(18);
        repeated=repeated&&alert(folder)&&!folder->grab().isNull();
        folder->setText(correctPath);settle(10);repeated=repeated&&!alert(folder);
    }
    check(repeated,"20 repeated invalid saves and repaints recovered");
    auto line=rate->findChild<QLineEdit*>();
    if(line){
        // The hidden Qt test window does not always regain focus after a modal
        // sheet. Keep the synthetic key event within the off-screen application.
        if(ui->testAttribute(Qt::WA_DontShowOnScreen)&&!ui->isActiveWindow())QApplication::setActiveWindow(ui);
        rate->setFocus();rate->selectAll();settle(30);
        check(rate->hasFocus(),"offscreen numeric field receives key input");
        QKeyEvent bad(QEvent::KeyPress,Qt::Key_A,Qt::NoModifier,"a");
        QApplication::sendEvent(rate,&bad);settle(65);
        check(rate->value()==good&&alert(rate),"invalid keystroke rejected with feedback");
        settle(950);check(!alert(rate),"rejected keystroke clears automatically");
    }
    rate->setValue(55);save->click();settle(110);check(alert(rate),"invalid bitrate highlighted");
    rate->setValue(good);check(!alert(rate),"invalid bitrate cleared");
    exe->setText("minecraft");save->click();settle(245);
    check(target->isChecked()&&alert(exe),"invalid process routed to target");
    snap(ui,"invalid");exe->setText(correctExe);check(!alert(exe),"process error cleared on edit");
    record->click();settle(200);
}
static QString sizeText(const char *role){
    for(auto label:ui->findChildren<QLabel*>())if(label->property("estimateRole").toString()==role)return label->text();
    return {};
}
static void estimates(){
    auto time=ui->findChild<QSpinBox*>("estimateMinutes");
    auto sample=ui->findChild<QSpinBox*>("referenceKbps");
    auto rate=ui->findChild<QSpinBox*>("bitrate");
    auto obs=find(ui,"跟随 OBS"),game=find(ui,"游戏  ·  60 FPS"),daily=find(ui,"日常  ·  30 FPS");
    if(!time||!sample||!rate||!obs||!game||!daily){check(false,"estimate controls");return;}
    check(sizeText("hour").contains("9.07 GB")&&sizeText("file")=="4.54 GB"&&time->value()==30,"per-hour and 30-minute estimates");
    time->setValue(60);check(sizeText("file")=="9.07 GB"&&rate->value()==20000,"time never changes encoder");
    daily->click();check(sizeText("file")=="2.77 GB","daily preset including audio");
    time->setValue(1);check(sizeText("file")=="46.2 MB","one minute edit in MB");
    rate->setValue(300000);time->setValue(1440);check(sizeText("file")=="3.24 TB","largest setting formats as TB");
    obs->click();time->setValue(60);settle(250);
    check(sample->isVisibleTo(ui)&&sizeText("basis").contains("示例")&&rate->value()==0,"quality mode exposes separate sample bitrate");
    sample->setValue(12000);check(sizeText("file")=="5.40 GB"&&rate->value()==0,"example leaves follow-OBS active");
    snap(ui,"sample");auto original=ui->size();ui->resize(886,556);settle(90);snap(ui,"sample-small");
    auto scroll=ui->findChild<QScrollArea*>();
    auto fits=[&]{return scroll&&scroll->widget()->width()<=scroll->viewport()->width()&&
        time->mapTo(ui,QPoint(time->width(),0)).x()<=ui->width()-35;};
    check(fits(),"narrow width fits sample, duration and full editor");
    time->setValue(444);sample->setValue(295555);settle(75);
    snap(ui,"large-small");check(fits(),"three-digit GB estimate fits at minimum width");
    ui->resize(original);time->setValue(30);sample->setValue(6000);game->click();settle(205);
}
static void rateCase(){
    QFile f("qa-estimate");f.open(QIODevice::ReadOnly);QByteArray type=f.readAll().trimmed();
    auto sample=ui->findChild<QSpinBox*>("referenceKbps");
    if(type=="live"){
        settle(5400);
        check(obs_frontend_recording_active(),"portable real OBS recording in progress");
        check(sizeText("basis").contains("本次录制")&&!sizeText("hour").contains("试算")&&sample&&!sample->isVisibleTo(ui),"received actual byte/frame data from OBS");
        blog(LOG_INFO,"[UI-QA] Live file rate: %s",sizeText("hour").toUtf8().constData());
        auto folder=ui->findChild<QLineEdit*>("saveFolder");
        if(folder)folder->setText("D:\\Recordings");
        snap(ui,"average");
        auto commit=find(ui,"保存设置");
        if(folder&&commit){
            auto next=QDir::cleanPath(QDir::current().absoluteFilePath("../../下次开录"));
            folder->setText(QDir::toNativeSeparators(next));commit->click();settle(180);
            bool message=false;
            for(auto label:ui->findChildren<QLabel*>())if(label->text().contains("下次开录生效"))message=true;
            check(message&&obs_frontend_recording_active(),"current full recording continues with a next-start notice");
        }else check(false,"change folder during recording");
        if(obs_frontend_recording_active())obs_frontend_recording_stop();
        settle(3700);
        check(!obs_frontend_recording_active()&&sample&&sample->isVisibleTo(ui),"stop clears live estimate");
    }else if(type=="profile"){
        check(sizeText("hour").contains("3.67 GB")&&sample&&!sample->isVisibleTo(ui),"simple OBS 8000 plus 160 profile");
    }else if(type=="tracks"){
        check(sizeText("hour").contains("9.13 GB")&&sizeText("basis").contains("288 kbps"),"advanced track 1 and track 3 summed");
        snap(ui,"tracks");
    }else check(false,"estimate fixture");
    if(auto cancel=find(ui,"取消"))cancel->click();
    if(ok)blog(LOG_INFO,"[UI-QA] complete");
    quit();
}
#include "qa-folders.hpp"
#include "qa-preferences.hpp"
#include "qa-history.hpp"
static void exercise(){
    if(!ui){quit();return;}
    if(QFileInfo::exists("qa-history")){historyCase();return;}
    if(QFileInfo::exists("qa-prefs")){policyCase();return;}
    if(QFileInfo::exists("qa-reopen")){reopenFolders();return;}
    if(QFileInfo::exists("qa-estimate")){rateCase();return;}
    if(QFileInfo::exists("qa-timed")){timedAppearance();return;}
    if(QFileInfo::exists("qa-live")){
        preferences(true);
        auto history=ui->findChild<QPushButton*>("historyEntry");
        check(history,"history entry available during live buffer");
        if(history){
            QTimer::singleShot(250,ui,[]{
                auto w=visibleSheet("版本更新");
                check(w,"history opens during active replay");
                if(!w)return;
                auto q=w->findChild<QLineEdit*>("releaseSearch");
                if(q)q->setText("回放");
                settle(1150);
                auto save=host->findChild<QPushButton*>("b2tSaveReplay");
                check(q&&save&&save->isEnabled(),"private replay remains active during search");
                w->close();
            });
            history->click();
        }
        auto tab=find(ui,"即刻回放");check(tab,"live replay page");
        if(!tab){quit();return;}
        tab->click();
        QTimer::singleShot(3900,ui,[]{
            snap(ui,"live");
            auto common=ui->findChild<QLineEdit*>("saveFolder");
            auto commit=find(ui,"保存设置");
            if(common&&commit){
                auto next=QDir::cleanPath(QDir::current().absoluteFilePath("../../切换后"));
                common->setText(QDir::toNativeSeparators(next));commit->click();settle(150);
                auto path=ui->findChild<QLabel*>("replayDirectory");
                check(path&&path->toolTip().contains("切换后"),"new destination reflected by active replay");
            }else check(false,"active destination controls");
            auto save=find(ui,"保存回放");
            check(save&&save->isEnabled(),"live page save enabled");
            if(save)save->click();
            QTimer::singleShot(2700,ui,[]{
                auto cancel=find(ui,"取消");if(cancel)cancel->click();
                if(ok)blog(LOG_INFO,"[UI-QA] complete");
                quit();
            });
        });
        return;
    }
    if(QFileInfo::exists("qa-movie")){film();return;}
    snap(ui,"studio");
    for(auto ctl:ui->findChildren<QWidget*>())if(ctl->isVisibleTo(ui)){
        QString name;
        if(auto b=qobject_cast<QPushButton*>(ctl))name=b->text();
        if(auto b=qobject_cast<QLabel*>(ctl))name=b->text();
        if(auto b=qobject_cast<QSpinBox*>(ctl))name=b->text();
        if(name.isEmpty())continue;
        auto p=ctl->mapTo(ui,QPoint(0,0));
        blog(LOG_INFO,"[Geometry] %s %d,%d %d x %d min %d max %d",name.toUtf8().constData(),p.x(),p.y(),ctl->width(),ctl->height(),ctl->minimumHeight(),ctl->maximumHeight());
    }
    auto list=ui->findChild<QListWidget*>();
    if(!list||!list->count()){
        auto art=ui->findChild<QWidget*>("welcomeArt");check(art,"welcome illustration");
        BOOL motion=TRUE;SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&motion,0);
        if(art&&motion){auto first=art->grab().toImage();settle(260);check(first!=art->grab().toImage(),"animated welcome art");}
        auto add=find(ui,"添加第一个应用");
        check(add,"first run action");
        if(add){
            QTimer::singleShot(350,ui,[]{
                for(auto w:QApplication::topLevelWidgets())if(w->isVisible()&&w->objectName()=="sheet"){
                    auto select=w->findChild<QListWidget*>();
                    check(select&&select->count()>=1,"picker sees synthetic window");
                    if(select)for(int i=0;i<select->count();++i)if(select->item(i)->text().contains("b2t-fixture.exe")){
                        select->setCurrentRow(i);auto b=find(w,"添加应用");if(b){b->click();return;}
                    }
                    w->close();return;
                }
            });
            add->click();
            check(list&&list->count()==1,"window picker added target");
        }
    }else{
        preferences(false);
        themes();
        estimates();
        invalidEdits();
        directoryEdits();
        for(auto title:QStringList{"触发条件","AI 识别","即刻回放","录制设置"}){
            auto b=find(ui,title);
            check(b,"tabs available");
            if(b){b->click();settle(330);snap(ui,title=="触发条件"?"target":title=="AI 识别"?"ai":title=="即刻回放"?"off":"record");}
            if(b&&title=="即刻回放"){
                auto only=find(ui,"只回放"),both=find(ui,"完整录制＋回放"),minute=find(ui,"1 分钟"),save=find(ui,"保存设置");
                auto sec=ui->findChild<QSpinBox*>("replaySeconds");
                auto key=ui->findChild<QComboBox*>("replayShortcut");
                check(only&&both&&minute&&sec&&key&&save&&sec->value()==0&&!sec->isEnabled(),"default full recording with replay off");
                if(only&&both&&minute&&sec&&key&&save){
                    only->click();save->click();
                    bool error=false;
                    for(auto l:ui->findChildren<QLabel*>())if(l->text().contains("请先选择回放时长"))error=true;
                    check(error&&only->isChecked()&&sec->isEnabled(),"duration must be chosen");
                    check(alert(sec),"replay error highlighted");
                    minute->click();check(sec->value()==60&&minute->isChecked()&&!alert(sec),"60 second quick choice clears error");
                    check(sizeText("clip").contains("151 MB")&&sizeText("clip").contains("145 MiB"),"separate file and cache units");
                    both->click();settle(350);snap(ui,"replay");
                    if(auto card=find(ui,"录制设置")){
                        card->click();settle(295);snap(ui,"both-formats");b->click();settle(300);
                    }
                    check(both->height()>=74&&minute->height()>=35,"replay controls have usable heights");
                    if(auto night=find(ui,"夜晚")){night->click();settle(500);snap(ui,"replay-night");}
                    check(both->isChecked()&&sec->value()==60,"theme change preserves replay edits");
                    only->click();sec->setValue(47);key->setCurrentIndex(1);
                    check(!minute->isChecked()&&only->isChecked(),"custom replay duration and shortcut");
                    settle(330);snap(ui,"only");
                    check(sizeText("file")=="118 MB"&&sizeText("hour").contains("仅保存"),"47-second replay-only file estimate");
                    auto record=find(ui,"录制设置");record->click();settle(250);snap(ui,"only-file");
                    auto jump=find(ui,"回放 47 秒");check(jump,"shortcut to clip duration");
                    if(jump){jump->click();settle(250);}
                    check(b->isChecked(),"replay length link opens replay page");
                }
            }
            if(b&&title=="AI 识别"){
                auto api=find(ui,"连接设置");
                check(api,"connection settings entry point");
                if(api){
                    QTimer::singleShot(150,ui,[]{
                        for(auto w:QApplication::topLevelWidgets())if(w->isVisible()&&w->objectName()=="sheet"){
                            snap(w,"connection");
                            auto key=w->findChild<QLineEdit*>();
                            check(key&&key->echoMode()==QLineEdit::Password&&key->text().isEmpty(),"blank masked API key by default");
                            check(find(w,"测试连接")&&find(w,"清除密钥"),"key controls");
                            if(key&&find(w,"确定")){key->setText("short");find(w,"确定")->click();check(alert(key)&&w->isVisible(),"malformed key blocked locally");}
                            w->close();return;
                        }
                    });
                    api->click();
                }
            }
        }
        auto preset=find(ui,"日常  ·  30 FPS");if(preset)preset->click();
        check(preset&&preset->isChecked(),"daily preset");
        if(list->count()>1){list->setCurrentRow(1);list->setCurrentRow(0);}
        check(preset&&preset->isChecked(),"edits preserved across selections");
        auto size=ui->size();
        ui->resize(875,560);QApplication::processEvents();
        auto scroll=ui->findChild<QScrollArea*>();
        check(scroll&&scroll->verticalScrollBar()->maximum()>0,"small window can scroll");
        check(find(ui,"保存设置")&&find(ui,"保存设置")->isVisibleTo(ui),"small window save available");
        ui->resize(size);QApplication::processEvents();
    }
    auto save=find(ui,"保存设置");
    check(save,"save button");if(save)save->click();
    auto close=find(ui,"取消");if(close)close->click();
    if(ok)blog(LOG_INFO,"[UI-QA] complete");
    quit();
}
static void event(obs_frontend_event ev,void*){
    if(ev!=OBS_FRONTEND_EVENT_FINISHED_LOADING || !QFileInfo::exists("qa-portable-only"))return;
    host=static_cast<QMainWindow*>(obs_frontend_get_main_window());
    qApp->installEventFilter(new Hide(host));
    QTimer::singleShot(1100,host,[]{
        check(!host->isVisible()&&QSystemTrayIcon::isSystemTrayAvailable(),"OBS main window minimized to system tray");
        QAction *action=nullptr;
        for(auto a:host->menuBar()->actions())if(a->menu())
            for(auto b:a->menu()->actions())if(b->text().contains("Back2Time"))action=b;
        check(action,"tools menu registered");
        if(!action){quit();return;}
        check(action->isIconVisibleInMenu()&&action->icon().availableSizes().contains(QSize(16,16)),"tools menu icon");
        action->trigger();
        for(auto w:QApplication::topLevelWidgets())if(w->objectName()=="studio")ui=w;
        check(ui,"plugin UI opened");
        check(ui&&ui->windowIcon().availableSizes().contains(QSize(32,32)),"studio window icon");
        QTimer::singleShot(900,host,exercise);
    });
}
extern "C" {
EXPORT void obs_module_set_pointer(obs_module_t*){}
EXPORT uint32_t obs_module_ver(){return OBS_API_VERSION;}
EXPORT bool obs_module_load(){obs_frontend_add_event_callback(event,nullptr);return true;}
}
