static void pickerRows(bool day){
    auto add=find(ui,"添加应用");check(add,"open application picker");
    if(!add)return;
    QTimer::singleShot(125,ui,[=]{
        for(auto w:QApplication::topLevelWidgets())if(w->isVisible()&&w->objectName()=="sheet"){
            auto list=w->findChild<QListWidget*>("picker");
            auto edit=w->findChild<QLineEdit*>();
            if(!list||!edit){check(false,"picker controls");w->close();return;}
            // Only use synthetic rows in the published screenshots.
            list->clear();
            QList<QPair<QString,QString>> demo{
                {"javaw.exe","Minecraft 1.21 · 生存模式"},
                {"wemeetapp.exe","腾讯会议"},
                {"explorer.exe","我的录像"},
                {"blender.exe","Blender · 剪辑工作区"},
                {"Weixin.exe","微信"},
                {"msedge.exe","网页设计公开课 · 第三讲"},
                {"notepad.exe","课堂笔记"},
                {"long-running-process-name.exe","长标题兼容性测试 · 长标题兼容性测试"}};
            for(auto &row:demo){
                auto item=new QListWidgetItem(row.first+"     "+row.second,list);
                item->setData(Qt::UserRole,row.first);item->setData(Qt::UserRole+1,row.second);
                item->setSizeHint({382,46});
            }
            list->setCurrentRow(0);list->scrollToTop();settle(60);
            auto viewport=list->viewport();
            check(viewport->height()==list->visualItemRect(list->item(5)).bottom()+1,"six complete rows in picker");
            auto hover=list->visualItemRect(list->item(1)).center();
            QMouseEvent move(QEvent::MouseMove,hover,viewport->mapToGlobal(hover),Qt::NoButton,Qt::NoButton,Qt::NoModifier);
            QApplication::sendEvent(viewport,&move);settle(70);
            snap(w,day?"picker-day":"picker-night");
            auto img=viewport->grab().toImage().convertToFormat(QImage::Format_RGB32);
            auto dpi=img.devicePixelRatio();
            bool ink=true;
            for(int row=0;row<6;++row){
                auto rect=list->visualItemRect(list->item(row));
                for(auto pair:{qMakePair(45,200),qMakePair(210,421)}){
                    int count=0;
                    for(int y=(rect.top()+6)*dpi;y<(rect.bottom()-5)*dpi&&y<img.height();++y)
                        for(int x=pair.first*dpi;x<pair.second*dpi&&x<img.width();++x){
                            int pixel=qGray(img.pixel(x,y));
                            if(day?pixel<135:pixel>135)++count;
                        }
                    ink&=count>12;
                }
            }
            check(ink,day?"day readable exe and caption on selection hover normal":"night readable exe and caption on selection hover normal");
            edit->setText("腾讯");settle(50);
            check(list->currentRow()==1&&list->item(0)->isHidden(),"picker filtering and selection");
            edit->clear();w->close();return;
        }
    });
    add->click();
}
