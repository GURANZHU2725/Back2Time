#pragma once
// Portable host only. Check the production dialog through Qt widgets and input events.
static QWidget *visibleSheet(const QString &title){
    for(auto w:QApplication::topLevelWidgets())if(w->isVisible()&&w->windowTitle()==title)return w;
    return nullptr;
}
static void hitKey(QWidget *target,int key,Qt::KeyboardModifiers mods=Qt::NoModifier){
    QKeyEvent down(QEvent::KeyPress,key,mods);QApplication::sendEvent(target,&down);
    QKeyEvent up(QEvent::KeyRelease,key,mods);QApplication::sendEvent(target,&up);
}
// Only render the plugin's Qt dialog. No desktop image or user input.
static void historyPreview(QWidget *w,QListWidget *list,QLineEdit *search,QPushButton *clear){
    QDir().mkpath("history-frames");
    QElapsedTimer clock;clock.start();
    auto choose=[list](int n){
        auto v=list->viewport();
        auto pt=list->visualItemRect(list->item(n)).center();
        QMouseEvent down(QEvent::MouseButtonPress,pt,v->mapToGlobal(pt),Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);
        QMouseEvent up(QEvent::MouseButtonRelease,pt,v->mapToGlobal(pt),Qt::LeftButton,Qt::NoButton,Qt::NoModifier);
        QApplication::sendEvent(v,&down);QApplication::sendEvent(v,&up);
    };
    auto input=[search](QString text){QInputMethodEvent e;e.setCommitString(text);QApplication::sendEvent(search,&e);};
    for(int i=0;i<252;i++){
        if(i==42)choose(1);
        if(i==47)check(list->currentRow()==1,"mouse selects release under pointer");
        if(i==94)search->setFocus();
        if(i==106)input("回");
        if(i==115)input("放");
        if(i==120)check(search->text()=="回放"&&list->currentItem()&&list->currentItem()->text().startsWith("2.1.0"),"IME input selects matching feature");
        if(i==159)hitKey(search,Qt::Key_Up);
        if(i==199)clear->animateClick();
        if(i==209)choose(list->count()-1);
        if(!w->grab().save(QString("history-frames/%1.bmp").arg(i,3,10,QChar('0')))){
            check(false,"write history film frame");break;
        }
        auto delay=(i+1)*1000/30-clock.elapsed();
        if(delay>0)settle(int(delay));else QApplication::processEvents();
    }
    check(list->currentItem()&&list->currentItem()->text().startsWith("1.0.0"),"film ends with first release");
    list->setCurrentRow(0);settle(180);
}
static void historyCase(){
    QFile file("qa-history");
    file.open(QIODevice::ReadOnly);
    const auto expected=QString::fromLatin1(file.readAll().trimmed()).split(',');
    auto opener=ui->findChild<QPushButton*>("historyEntry");
    auto options=find(ui,"全局设置");
    auto day=find(ui,"白天"),night=find(ui,"夜晚");
    auto edit=ui->findChild<QLineEdit*>("saveFolder");
    if(!opener||!options||!day||!night||!edit){check(false,"history entrances");quit();return;}
    check(opener->text().contains(expected.first().section('.',0,1)),"visible studio version matches release");
    const QString draft="D:\\RecordingDraft";
    edit->setText(draft);settle(90);
    bool first=false;
    QTimer::singleShot(140,ui,[&]{
        auto w=visibleSheet("版本更新");
        if(!w){check(false,"show release history from studio");return;}
        first=true;
        auto list=w->findChild<QListWidget*>("releaseList");
        auto q=w->findChild<QLineEdit*>("releaseSearch");
        auto clear=w->findChild<QPushButton*>("clearHistorySearch");
        auto detail=w->findChild<QScrollArea*>("releaseContent");
        auto blank=w->findChild<QWidget*>("noReleases");
        if(!list||!q||!clear||!detail||!blank){check(false,"history widgets");w->close();return;}
        auto version=[&]{return detail->widget()?detail->widget()->property("entry").toString():QString();};
        settle(460);snap(w,"history-night");
        check(list->count()==expected.size()&&version()==expected.first(),"all releases present, newest selected");
        if(list->count()!=expected.size()){w->close();return;}
        if(QFileInfo::exists("qa-history-film"))historyPreview(w,list,q,clear);
        bool right=true,readable=true;
        QSet<QString> names;
        for(int i=0;i<expected.size();++i){
            list->setCurrentRow(i);settle(35);
            if(i==1&&QFileInfo::exists("qa-reduced"))check(!w->findChild<QWidget*>("btTransition"),"reduced motion suppresses release transitions");
            right&=version()==expected[i]&&list->item(i)->text().startsWith(expected[i]);
            for(auto l:detail->widget()->findChildren<QLabel*>())if(l->property("releaseTitle").toBool()){
                names.insert(l->text());
                right&=list->item(i)->text().endsWith(l->text())&&!list->item(i)->toolTip().isEmpty();
                readable&=l->fontMetrics().horizontalAdvance(l->text())<=l->width()+2;
            }
            int lines=0;
            for(auto l:detail->widget()->findChildren<QLabel*>())if(l->property("entryText").toBool()){
                ++lines;
                if(l->width()<=0||l->heightForWidth(l->width())>l->height()+1||l->text().isEmpty()){
                    blog(LOG_ERROR,"[UI-QA] clipped label %s (%dx%d, needed %d)",l->text().toUtf8().constData(),l->width(),l->height(),l->heightForWidth(l->width()));
                    readable=false;
                }
            }
            readable&=lines>=3&&detail->horizontalScrollBar()->maximum()==0;
            if(i==1){settle(535);snap(w,"history-previous-night");}
        }
        check(right,"every selected version matches heading and list");
        check(names.size()==expected.size()&&names.contains("时光成册")&&names.contains("第一帧"),"every release has a distinctive short title");
        check(readable,"release texts have visible, non-elided word wrap");
        settle(520);snap(w,"history-first");
        if(w->testAttribute(Qt::WA_DontShowOnScreen)&&!w->isActiveWindow())QApplication::setActiveWindow(w);
        list->setFocus();settle(35);
        hitKey(list,Qt::Key_F,Qt::ControlModifier);settle(70);
        check(q->hasFocus(),"Ctrl+F moves focus to release search");
        q->setText("1.0");
        check(list->count()==1&&version()=="1.0.0","1.0 does not match 2.1.0");
        q->setText("V2.0");
        check(list->count()==1&&version()=="2.0.0","V2.0 does not match 2.2.0");
        q->setText(" v2.7 ");settle(75);
        check(list->count()==1&&version()=="2.7.0","case-insensitive v prefix and whitespace");
        q->setText("流光溢彩");
        check(list->count()==1&&version()=="2.7.0","search by short Chinese release title");
        q->setText("时光倒流 回放");
        check(list->count()==1&&version()=="2.1.0","combined title and feature search");
        q->setText("ＭＫＶ  hdr");settle(70);
        check(list->count()==1&&version()=="2.7.0","full-width multi-term search in body");
        q->setText("deepSEEK");settle(65);
        check(list->count()==1&&version()=="2.0.0","match note heading without case sensitivity");
        auto hitCount=[&]{
            int count=0;for(auto label:detail->widget()->findChildren<QLabel*>())if(label->property("searchHit").toBool())++count;
            return count;
        };
        check(hitCount()==1,"single highlighted DeepSeek match");
        q->setText("回放");settle(540);
        check(list->count()>1&&version()=="2.1.0","feature names rank first for replay search");
        check(hitCount()>=2,"all occurrences highlighted in selected notes");
        snap(w,"history-search");
        int pos=list->currentRow();
        hitKey(q,Qt::Key_Up);settle(215);
        check(pos>0&&list->currentRow()==pos-1&&version()!="2.1.0","up in search selects previous matched release");
        hitKey(q,Qt::Key_Down);settle(215);
        check(list->currentRow()==pos&&version()=="2.1.0","down in search selects next matched release");
        q->setText("找不到的条目 / <b>");settle(230);
        check(!list->count()&&blank->isVisible()&&clear->isVisible(),"empty results and clear control");
        snap(w,"history-empty");
        auto again=find(w,"查看全部版本");if(again)again->click();
        check(again&&q->text().isEmpty()&&list->count()==expected.size()&&!blank->isVisible(),"reset from empty state");
        for(int j=0;j<20;++j){q->setText(j%2?"游戏":"hdr");list->setCurrentRow(list->count()-1);}
        clear->click();settle(285);
        check(!hitCount(),"clearing the query removes all highlights");
        check(!w->findChild<QWidget*>("btTransition")&&q->text().isEmpty()&&version()==expected.first(),"rapid searches and selection leave current page visible");
        q->setText("2.0");hitKey(q,Qt::Key_Escape);settle(90);
        check(w->isVisible()&&q->text().isEmpty()&&version()==expected.first(),"first Escape clears search");
        hitKey(w,Qt::Key_Escape);settle(55);
        check(!w->isVisible(),"second Escape closes history");
        if(w->isVisible())w->close();
    });
    opener->click();settle(70);check(first&&edit->text()==draft,"history never discards studio edits");
    day->click();settle(560);snap(ui,"history-entry");
    QTimer::singleShot(170,ui,[]{
        auto w=visibleSheet("版本更新");if(!w){check(false,"daylight sheet");return;}
        auto list=w->findChild<QListWidget*>("releaseList");
        settle(540);snap(w,"history-day");
        if(list){list->setCurrentRow(1);settle(550);snap(w,"history-previous");}
        w->close();
    });
    opener->click();
    auto savedSize=ui->size();ui->resize(886,550);settle(90);snap(ui,"history-entry-small");
    QTimer::singleShot(150,ui,[]{
        auto w=visibleSheet("版本更新");if(!w){check(false,"compact sheet");return;}
        auto list=w->findChild<QListWidget*>("releaseList");
        auto detail=w->findChild<QScrollArea*>("releaseContent");
        if(!list||!detail){check(false,"small viewport");w->close();return;}
        list->setCurrentRow(1);settle(540);snap(w,"history-compact");
        check(w->width()<=ui->width()&&w->height()<=ui->height()&&list->verticalScrollBar()->maximum()>0,"compact list scrolls and dialog fits");
        hitKey(list,Qt::Key_End);settle(225);
        check(list->currentRow()==list->count()-1&&detail->widget()->property("entry")=="1.0.0","End reaches original release");
        hitKey(list,Qt::Key_Home);settle(225);
        check(!list->currentRow(),"Home returns to current release");w->close();
    });
    opener->click();ui->resize(savedSize);settle(95);
    QTimer::singleShot(180,ui,[&]{
        auto w=visibleSheet("全局设置");
        if(!w){check(false,"preferences");return;}
        auto go=w->findChild<QPushButton*>("preferenceHistory");
        auto hdr=w->findChild<QAbstractButton*>("hdr");
        auto help=w->findChild<QPushButton*>("whiteHelp");
        auto tab=find(w,"HDR 色彩");
        if(!go||!hdr||!help||!tab){check(false,"preferences link or white help");w->close();return;}
        tab->click();settle(255);help->click();settle(300);
        QLabel *hint=nullptr;
        for(auto l:w->findChildren<QLabel*>())if(l->property("whiteHint").toBool())hint=l;
        check(hint&&hint->text().contains("普通白色")&&!hdr->isChecked(),"white help available with HDR off");
        auto levels=w->findChild<QLabel*>("whiteLevels");
        check(levels&&levels->isVisible()&&levels->text().contains("Windows")&&levels->text().contains("OBS 当前")&&levels->text().contains("尼特"),"live Windows and OBS readings in expanded help");
        hdr->click();settle(330);snap(w,"white-explained");
        check(hint&&hint->text().contains("偏亮")&&hint->height()>=hint->heightForWidth(hint->width())-1,"reference white explanation visible");
        QTimer::singleShot(150,ui,[]{
            auto child=visibleSheet("版本更新");
            check(child,"open history from global preferences");
            if(child)child->close();
        });
        go->click();
        check(w->isVisible()&&hdr->isChecked()&&help->isChecked(),"nested history keeps preference draft and tab");
        help->click();check(hint&&!hint->text().contains("普通白色")&&levels&&!levels->isVisible(),"white help collapses");w->close();
    });
    options->click();settle(70);
    check(edit->text()==draft,"preference draft did not overwrite recording draft");
    if(auto b=find(ui,"取消"))b->click();
    if(ok)blog(LOG_INFO,"[UI-QA] complete");quit();
}
