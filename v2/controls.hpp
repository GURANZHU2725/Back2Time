#pragma once
#include "daylight.hpp"
#include "theme.hpp"
#include "feedback.hpp"
#include "engine.hpp"
namespace bt {
inline QLineEdit *field(QString hint,int limit=255){
    auto edit=new QLineEdit;edit->setFixedHeight(40);edit->setPlaceholderText(hint);edit->setMaxLength(limit);watchInput(edit);return edit;
}
inline QSpinBox *amount(int low,int high,QString suffix){
    auto spin=new QSpinBox;spin->setAttribute(Qt::WA_LayoutUsesWidgetRect);spin->setFixedHeight(40);spin->setRange(low,high);spin->setSuffix(suffix);
    spin->setButtonSymbols(QAbstractSpinBox::NoButtons);spin->setKeyboardTracking(false);watchInput(spin);return spin;
}
inline QBoxLayout *input(QBoxLayout *outer,QString name,QWidget *control,int weight=1){
    auto col=new QVBoxLayout;col->setSpacing(8);col->addWidget(textLabel(name,13,"#B9C6D9",500));col->addWidget(control);
    outer->addLayout(col,weight);return col;
}
inline QBoxLayout *switchRow(QBoxLayout *outer,QString title,QString hint,Toggle *toggle){
    auto h=row(14);auto col=new QVBoxLayout;col->setSpacing(4);
    col->addWidget(textLabel(title,14,ink,550));
    if(!hint.isEmpty())col->addWidget(textLabel(hint,12,dim));
    h->addLayout(col,1);h->addWidget(toggle);outer->addLayout(h);
    return h;
}
inline QLabel *wrapped(QString text,QString color=dim){
    auto label=textLabel(text,13,color);label->setWordWrap(true);return label;
}
inline QFrame *tip(QString text,QString icon="focus"){
    auto card=panel("hint");auto b=box(card,false,13,10);
    b->addWidget(symbol(icon,mint,18));b->addWidget(wrapped(text),1);return card;
}
class Sheet:public QDialog {
public:
    void showEvent(QShowEvent *ev)override{QDialog::showEvent(ev);alignControls(this);adjustSize();}
    QBoxLayout *col;
    QHBoxLayout *header;
    explicit Sheet(QWidget *parent,QString heading,int width=466):QDialog(parent,Qt::Dialog|Qt::FramelessWindowHint){
        setObjectName("sheet");setWindowTitle(heading);setFixedWidth(width);setModal(true);
        setAttribute(Qt::WA_StyledBackground);setStyleSheet(themeStyle());
        col=box(this,true,24,17);
        header=row();header->addWidget(textLabel(heading,19,ink,650));header->addStretch();
        auto x=button("","ghost","close");x->setAccessibleName("关闭");x->setToolTip("关闭");header->addWidget(x);
        connect(x,&QPushButton::clicked,this,&QDialog::reject);
        col->addLayout(header);
    }
    QPushButton *actions(QString label){
        auto footer=row();footer->addStretch();auto cancel=button("取消","ghost"),ok=button(label,"cta");
        footer->addWidget(cancel);footer->addWidget(ok);col->addLayout(footer);
        connect(cancel,&QPushButton::clicked,this,&QDialog::reject);
        ok->setDefault(true);return ok;
    }
    void mousePressEvent(QMouseEvent *ev)override{
        if(ev->position().y()<72&&windowHandle())windowHandle()->startSystemMove();
    }
};
class AppearanceSheet:public Sheet {
public:
    Appearance resultValue;
    AppearanceSheet(QWidget *parent,Appearance current):Sheet(parent,"外观设置",460),resultValue(current){
        auto pair=row(16);
        auto fieldTime=[&](QString label,QString icon,QString key,int mins){
            auto cell=new QVBoxLayout;cell->setSpacing(8);
            auto title=row(7);title->addWidget(symbol(icon,icon=="sun"?"#F9AA79":lavender,18));title->addWidget(textLabel(label,14,ink,550));title->addStretch();
            cell->addLayout(title);
            auto input=new QTimeEdit(Appearance::at(mins));input->setObjectName(key);input->setDisplayFormat("HH:mm");
            input->setAttribute(Qt::WA_LayoutUsesWidgetRect);input->setFixedHeight(42);
            input->setButtonSymbols(QAbstractSpinBox::NoButtons);input->setWrapping(true);input->setAccessibleName(label);watchInput(input);
            input->setToolTip("直接输入时间，或用方向键调整");
            cell->addWidget(input);pair->addLayout(cell,1);return input;
        };
        auto day=fieldTime("白天开始","sun","dayStart",current.sunrise);
        auto night=fieldTime("夜晚开始","moon","nightStart",current.sunset);
        col->addLayout(pair);
        auto note=wrapped("自动模式使用电脑的本地时间。");
        col->addWidget(note);col->addWidget(line());
        auto less=new Toggle("减少动效");less->setChecked(current.reduced);
        switchRow(col,"减少动效","同时遵循 Windows 的动画设置",less);
        auto opts=row(8);auto autoSwitch=button("启用自动切换","sub","cycle",mint);
        auto done=button("保存外观","cta","check");opts->addWidget(autoSwitch);opts->addStretch();opts->addWidget(done);col->addLayout(opts);
        auto finish=[=,this](bool useAuto){
            day->interpretText();night->interpretText();
            resultValue.sunrise=QTime(0,0).secsTo(day->time())/60;
            resultValue.sunset=QTime(0,0).secsTo(night->time())/60;
            resultValue.reduced=less->isChecked();
            if(!resultValue.valid()){note->setText("请为白天和夜晚设置不同的开始时间。");warnField(night);return;}
            if(useAuto)resultValue.mode=Appearance::Auto;
            accept();
        };
        connect(autoSwitch,&QPushButton::clicked,this,[finish]{finish(true);});
        connect(done,&QPushButton::clicked,this,[finish]{finish(false);});
    }
};
inline bool confirm(QWidget* parent,QString title,QString detail,QString accept){
    Sheet sheet(parent,title,422);sheet.col->addWidget(wrapped(detail));
    auto b=sheet.actions(accept);QObject::connect(b,&QPushButton::clicked,&sheet,&QDialog::accept);
    return sheet.exec()==QDialog::Accepted;
}
// OBS can style inactive and hovered item text independently of the sheet.
// Draw all states with the sheet's own colors. Keep native list navigation.
class WindowRows final : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    void paint(QPainter *p,const QStyleOptionViewItem &opt,const QModelIndex &index)const override{
        const bool active=opt.state.testFlag(QStyle::State_Selected);
        const bool hot=opt.state.testFlag(QStyle::State_MouseOver);
        const bool focus=opt.state.testFlag(QStyle::State_HasFocus);
        QString exe=index.data(Qt::UserRole).toString(),title=index.data(Qt::UserRole+1).toString();
        auto group=classify(exe,title);
        p->save();p->setRenderHint(QPainter::Antialiasing);
        const QRect r=opt.rect.adjusted(0,1,-3,-1);
        p->setClipRect(opt.rect,Qt::IntersectClip);
        p->setPen(focus?QPen(alpha(sea(),135),1):QPen(Qt::NoPen));
        p->setBrush(QColor(active?selectedFill():hot?pick("#EAF0F4","#263244"):canvas()));
        p->drawRoundedRect(QRectF(r).adjusted(.5,.5,-.5,-.5),9,9);
        const int cy=r.center().y(),x=r.left()+10;
        const auto color=tintText(accent(group));
        p->setPen(Qt::NoPen);p->setBrush(alpha(color,light?20:30));
        p->drawRoundedRect(QRect(x,cy-13,26,26),7,7);
        p->drawPixmap(x+4,cy-9,iconMap(group,color,18));
        auto draw=[&](int left,int right,QString text,QFont font,QString ink,Qt::TextElideMode mode){
            if(right<=left)return;
            p->setFont(font);p->setPen(QColor(ink));
            auto label=QFontMetrics(font).elidedText(text.simplified(),mode,right-left);
            p->drawText(QRect(left,r.top(),right-left,r.height()),Qt::AlignVCenter|Qt::AlignLeft|Qt::TextSingleLine,label);
        };
        int left=x+36,right=r.right()-32;
        if(!exe.isEmpty()){
            int edge=qMin(left+157,right);
            draw(left,edge,exe,fontAt(14,600,"Segoe UI"),active?sea():fore(),Qt::ElideMiddle);
            left=edge+10;
        }
        draw(left,right,title,fontAt(13,450),active?sea():exe.isEmpty()?fore():minor(),Qt::ElideRight);
        if(active)p->drawPixmap(r.right()-25,cy-9,iconMap("check",sea(),18));
        p->restore();
    }
};
class Picker:public Sheet{
public:
    QListWidget *list=new QListWidget;
    QLineEdit *query=field("搜索窗口、进程名，或直接输入 game.exe");
    QLabel *hint=textLabel("选窗口后可在「触发条件」里补充标题关键词。",12,dim);
    Rule choice;
    Picker(QWidget *parent):Sheet(parent,"添加应用",536){
        auto heading=row(8);heading->addWidget(query,1);
        auto reload=button("刷新");heading->addWidget(reload);
        col->addLayout(heading);
        list->setObjectName("picker");list->setFixedHeight(6*46);list->setTextElideMode(Qt::ElideRight);
        list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        list->setMouseTracking(true);list->setItemDelegate(new WindowRows(list));
        list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
        list->setCursor(Qt::PointingHandCursor);list->setAccessibleName("正在运行的应用");
        col->addWidget(list);col->addWidget(hint);
        auto foot=row(8);auto browse=button("从文件选择","button","folder");
        auto manual=button("手动填写","ghost");auto ok=button("添加应用","cta","plus","#103B30");
        foot->addWidget(browse);foot->addWidget(manual);foot->addStretch();foot->addWidget(ok);col->addLayout(foot);
        connect(query,&QLineEdit::textChanged,this,[this](QString filter){
            int first=-1;
            for(int i=0;i<list->count();++i){
                auto item=list->item(i);bool show=item->text().contains(filter.trimmed(),Qt::CaseInsensitive);
                item->setHidden(!show);if(show&&first<0)first=i;
            }
            list->setCurrentRow(first);
        });
        connect(reload,&QPushButton::clicked,this,[this]{query->clear();populate();});
        connect(browse,&QPushButton::clicked,this,[this]{
            auto path=QFileDialog::getOpenFileName(this,"选择应用",{},"应用程序 (*.exe)");
            if(!path.isEmpty()){choice.exe=QFileInfo(path).fileName();accept();}
        });
        connect(manual,&QPushButton::clicked,this,[this]{
            if(query->text().trimmed().endsWith(".exe",Qt::CaseInsensitive))choice.exe=query->text().trimmed();
            else choice.title=query->text().trimmed();
            if(!choice.exe.isEmpty()&&!choice.error().isEmpty()){hint->setText(choice.error());choice.exe.clear();warnField(query);return;}
            accept();
        });
        auto choose=[this]{
            choice.exe.clear();choice.title.clear();auto item=list->currentItem();
            if(item&&!item->isHidden()){
                choice.exe=item->data(Qt::UserRole).toString();
                if(choice.exe.isEmpty())choice.title=item->data(Qt::UserRole+1).toString();
            }else if(query->text().trimmed().endsWith(".exe",Qt::CaseInsensitive))choice.exe=query->text().trimmed();
            else{hint->setText("请选择一个窗口，或点击“手动填写”。");warnField(query);return;}
            if(auto msg=choice.error();!msg.isEmpty()){hint->setText(msg);warnField(query);return;}
            accept();
        };
        connect(ok,&QPushButton::clicked,this,choose);
        connect(query,&QLineEdit::returnPressed,this,choose);
        connect(list,&QListWidget::itemDoubleClicked,this,[choose](auto){choose();});
        connect(list,&QListWidget::itemClicked,this,[](auto){SoundBank::hit(Cue::Select);});
        populate();
    }
    void populate(){
        list->clear();
        auto snapshot=Snapshot::take();
        for(auto &w:snapshot.windows){
            if(w.title.isEmpty())continue;
            auto item=new QListWidgetItem(w.exe+"     "+w.title,list);
            item->setData(Qt::UserRole,w.exe);item->setData(Qt::UserRole+1,w.title);item->setToolTip(w.title.toHtmlEscaped());
            item->setSizeHint({382,46});
        }
        if(list->count())list->setCurrentRow(0);
        else hint->setText("未发现可选窗口，可从文件选择或手动填写。");
    }
};
class ApiSheet:public Sheet {
public:
    QByteArray encrypted;
    ApiSheet(QWidget *parent,Engine *e,QByteArray current):Sheet(parent,"DeepSeek 连接",490),encrypted(current){
        col->addWidget(tip("测试只发送示例文字，可能产生 API 费用。","shield"));
        auto key=field(current.isEmpty()?"粘贴 sk- 开头的 API Key":"密钥已保存，留空可继续使用",512);
        key->setEchoMode(QLineEdit::Password);input(col,"API Key   ·   仅限当前 Windows 用户",key,0);
        auto link=row();auto check=button("测试连接","button","bolt",mint);
        auto del=button("清除密钥","ghost");del->setEnabled(!current.isEmpty());
        link->addWidget(check);link->addWidget(del);link->addStretch();
        link->addWidget(textLabel("deepseek-flash",12,lavender));col->addLayout(link);
        auto info=wrapped("Windows 加密保管。按应用开启识别。");
        col->addWidget(info);
        auto save=actions("确定");
        connect(del,&QPushButton::clicked,this,[=](){
            encrypted.clear();key->clear();key->setPlaceholderText("粘贴 API Key");
            info->setText("保存后将清除密钥，依赖 AI 的规则会暂停。");del->setEnabled(false);
        });
        connect(check,&QPushButton::clicked,this,[=](){
            if(e->keyTest.valid()){info->setText("正在等待上次测试完成");return;}
            auto bytes=key->text().trimmed().toUtf8();if(bytes.isEmpty())bytes=protect(encrypted,true);
            if(bytes.isEmpty()){info->setText("请先填写密钥");warnField(key);return;}
            if(bytes.contains(' ')||bytes.size()<10){info->setText("密钥格式有误，请检查后重试。");warnField(key);return;}
            info->setText("正在连接 api.deepseek.com …");check->setEnabled(false);
            Rule probe;probe.prompt="这是连接测试，返回 record=false 和 category=其他。";
            QPointer<QLabel> feedback(info);QPointer<QPushButton> ctl(check);
            e->testCallback=[feedback,ctl](QByteArray error){
                if(feedback)feedback->setText(error.isEmpty()?"连接成功，可以使用 DeepSeek。":QString::fromUtf8(error));
                if(ctl)ctl->setEnabled(true);
            };
            e->keyTest=std::async(std::launch::async,request,bytes,probe,Window{});
        });
        connect(save,&QPushButton::clicked,this,[=](){
            auto bytes=key->text().trimmed().toUtf8();
            if(!bytes.isEmpty()){
                if(bytes.contains(' ')||bytes.size()<10){info->setText("密钥格式有误，请检查后重试。");warnField(key);return;}
                encrypted=protect(bytes,false);
                if(encrypted.isEmpty()){info->setText("Windows 无法加密此密钥，未保存。");warnField(key);return;}
            }
            accept();
        });
    }
};
}
