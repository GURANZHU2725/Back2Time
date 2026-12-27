// Exercise output routing with the real dialog, without writing to the example drives.
static void directoryEdits(){
    auto list=ui->findChild<QListWidget*>();
    auto common=ui->findChild<QLineEdit*>("saveFolder"),own=ui->findChild<QLineEdit*>("appFolder");
    auto split=ui->findChild<QAbstractButton*>("separateFolder");
    auto replay=ui->findChild<QLabel*>("replayDirectory");
    auto save=find(ui,"保存设置");
    QLabel *dest=nullptr,*formats=nullptr;
    for(auto l:ui->findChildren<QLabel*>()){
        if(l->property("pathPreview").toBool())dest=l;
        if(l->property("outputFormat").toBool())formats=l;
    }
    if(!list||list->count()<3||!common||!own||!split||!dest||!formats||!replay||!save){
        check(false,"storage controls");return;
    }
    auto path=[=]{return QDir::fromNativeSeparators(dest->toolTip());};
    check(!split->isChecked()&&!own->isVisible()&&path()=="D:/Recordings/游戏/Minecraft","default shares one root and archives by app");
    const bool hybrid=QFileInfo::exists("qa-hybrid");
    check(formats->text().contains(hybrid?"MP4":"MKV"),"format reflects OBS profile");
    if(auto rate=ui->findChild<QSpinBox*>("bitrate"))if(auto text=rate->findChild<QLineEdit*>())text->deselect();
    common->setText("D:\\Library");
    list->setCurrentRow(1);
    check(common->text()=="D:\\Library"&&!split->isChecked()&&path()=="D:/Library","common root edits reach other rules immediately");
    split->click();settle(240);save->click();settle(90);
    check(alert(own)&&own->isVisible(),"custom path required only if separate");
    own->setText("bad?");save->click();settle(90);
    check(alert(own),"invalid individual folder rejected");
    own->setText("E:\\Meetings");
    check(!alert(own)&&path()=="E:/Meetings","valid dedicated root selected");
    list->setCurrentRow(0);common->setText("D:\\Recordings");list->setCurrentRow(1);
    check(path()=="E:/Meetings"&&split->isChecked()&&common->text()=="D:\\Recordings","custom root survives changes to global root");
    list->setCurrentRow(0);
    split->click();own->setText("E:\\Games");settle(280);
    check(path()=="E:/Games/游戏/Minecraft","custom folder also honors archive layout");
    check(QDir::fromNativeSeparators(replay->toolTip())=="E:/Games/游戏/Minecraft/即刻回放","custom replay preview follows same base");
    snap(ui,"separate");
    split->click();settle(230);
    check(path()=="D:/Recordings/游戏/Minecraft"&&!own->isVisible(),"turning off restores shared path");
    split->click();settle(220);
    check(own->text()=="E:\\Games"&&path()=="E:/Games/游戏/Minecraft","previous override restored");
    split->click();split->click();split->click();settle(280);
    check(!own->isVisible()&&path()=="D:/Recordings/游戏/Minecraft","fast toggles settle on actual state");
    snap(ui,"shared");
}
static void reopenFolders(){
    auto list=ui->findChild<QListWidget*>();
    auto common=ui->findChild<QLineEdit*>("saveFolder"),own=ui->findChild<QLineEdit*>("appFolder");
    auto split=ui->findChild<QAbstractButton*>("separateFolder");
    if(list&&list->count()>1&&common&&own&&split){
        list->setCurrentRow(0);
        check(QDir::fromNativeSeparators(common->text())=="D:/Recordings"&&!split->isChecked()
              &&!own->isVisibleTo(ui)&&QDir::fromNativeSeparators(own->text())=="E:/Games",
              "restart restored shared root and inactive remembered path");
        list->setCurrentRow(1);settle(250);
        check(split->isChecked()&&own->isVisibleTo(ui)&&QDir::fromNativeSeparators(own->text())=="E:/Meetings",
              "restart restored second app override");
        split->click();common->setText("D:\\Other");
    }else check(false,"storage controls on restart");
    if(auto b=find(ui,"取消"))b->click();
    if(ok)blog(LOG_INFO,"[UI-QA] complete");
    quit();
}
