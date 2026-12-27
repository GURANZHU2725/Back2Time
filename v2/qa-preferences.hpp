// Only the portable QA driver includes this file. No login switch is touched.
static void policyCase(){
    auto options=find(ui,"全局设置");
    auto day=find(ui,"白天");
    if(!options||!day){check(false,"open global settings");quit();return;}
    day->click();settle(450);
    for(int pass=0;pass<2;pass++){
        QTimer::singleShot(200,ui,[pass]{
            for(auto w:QApplication::topLevelWidgets())if(w->isVisible()&&w->objectName()=="sheet"){
                auto a=w->findChild<QAbstractButton*>("hdr"),m=w->findChild<QAbstractButton*>("replayMkv");
                auto f=w->findChild<QAbstractButton*>("matchCanvas"),s=w->findChild<QAbstractButton*>("saveBadge");
                auto mode=w->findChild<QComboBox*>("whiteMode");auto white=w->findChild<QSpinBox*>("sdrWhite");
                auto src=w->findChild<QLabel*>("hdrSignal"),plan=w->findChild<QLabel*>("hdrPlan");
                auto color=find(w,"HDR 色彩"),notice=find(w,"通知"),preview=w->findChild<QPushButton*>("badgePlay");
                auto accept=find(w,"保存偏好"),cancel=find(w,"取消");
                if(!a||!m||!f||!s||!mode||!white||!src||!plan||!color||!notice||!accept||!cancel||!preview){
                    check(false,"preferences controls available");w->close();return;
                }
                if(pass){
                    check(a->isChecked()&&!m->isChecked()&&f->isChecked()&&!s->isChecked(),"saved state reopens on proper tabs");
                    color->click();settle(400);
                    check(mode->currentIndex()==1&&white->value()==240,"white retained");
                    a->click();m->click();cancel->click();return;
                }
                snap(w,"global-day");
                m->click();f->click();settle(300);snap(w,"global-tuned");
                color->click();settle(370);snap(w,"hdr-off");
                a->click();settle(410);snap(w,"hdr-day");
                check(src->text().contains("HDR 来源")&&plan->text().contains("203"),"HDR input detected with expected SDR conversion");
                mode->setCurrentIndex(1);white->setValue(240);find(w,"重新检测")->click();settle(330);
                check(plan->text().contains("240"),"preview detects 240 nit user override");snap(w,"hdr-dial");
                notice->click();settle(360);snap(w,"notifications-day");
                preview->click();settle(750);snap(w,"notify-game");
                s->click();settle(180);accept->click();return;
            }
            check(false,"settings page shown");
        });
        options->click();settle(260);
    }
    auto tab=find(ui,"即刻回放");
    if(tab){
        tab->click();settle(270);
        if(auto both=find(ui,"完整录制＋回放"))both->click();
        if(auto sec=find(ui,"1 分钟"))sec->click();
        settle(270);
        auto rec=find(ui,"录制设置");if(rec)rec->click();
        settle(350);snap(ui,"policy");
        bool caption=false;
        for(auto l:ui->findChildren<QLabel*>())if(l->property("outputFormat").toBool())caption=l->text().contains("回放 MP4");
        check(caption,"format preference propagates immediately after saving and cancelling later edits");
    }
    if(auto cancel=find(ui,"取消"))cancel->click();
    if(ok)blog(LOG_INFO,"[UI-QA] complete");
    quit();
}
