#pragma once
#include "controls.hpp"
#include "history-art.hpp"
namespace bt {
// Only use text from the packaged catalog, never interpolate a query as markup.
inline void markReleaseText(QLabel *label,const QStringList &words){
    if(words.isEmpty())return;
    const QString source=label->text();
    QBitArray hits(source.size());
    for(const auto &w:words){
        if(w.isEmpty())continue;
        qsizetype from=0;
        while((from=source.indexOf(w,from,Qt::CaseInsensitive))!=-1){
            hits.fill(true,from,from+w.size());
            from+=w.size();
        }
    }
    if(!hits.count(true))return;
    QString html;
    for(qsizetype start=0,end=0;start<source.size();start=end){
        const bool on=hits.at(start);
        while(end<source.size()&&hits.at(end)==on)++end;
        if(on)html+="<span style='color:#093C32;background-color:#9FEAD3;font-weight:600'>";
        html+=source.mid(start,end-start).toHtmlEscaped();
        if(on)html+="</span>";
    }
    label->setTextFormat(Qt::RichText);label->setText(html);
    label->setAccessibleName(source);label->setProperty("searchHit",true);
}
class HistorySheet final:public Sheet {
    QLineEdit *query=field("搜索版本或功能",72);
    QLabel *total=textLabel("",13,dim);
    QListWidget *versions=new QListWidget;
    HistoryRail *rail=new HistoryRail(versions);
    QStackedWidget *body=new QStackedWidget;
    QScrollArea *details=new QScrollArea;
    int shown=-1;
    QStringList marked;
    void display(int position,bool animate){
        auto item=versions->item(position);if(!item)return;
        int id=item->data(Qt::UserRole).toInt();
        auto words=releaseTerms(query->text());
        if(id==shown&&words==marked)return;
        shown=id;marked=words;
        auto &release=releases().at(id);
        auto before=animate?Transition::capture(details):QPixmap();
        if(!animate)if(auto layer=details->findChild<QWidget*>("btTransition",Qt::FindDirectChildrenOnly)){
            layer->setObjectName({});layer->hide();layer->deleteLater();
        }
        auto page=new QWidget;page->setProperty("entry",release.version);
        page->setAccessibleName(release.version+" "+release.title+" · "+release.name);
        auto layout=box(page,true,0,0);layout->setContentsMargins(0,0,3,0);
        auto banner=new ReleaseBanner(release,id==0);
        layout->addWidget(banner);layout->addSpacing(23);
        const bool compact=release.notes.size()>3;
        const QStringList hues{mint,"#6EBCFF",lavender,"#F9AA79"};
        int i=0;
        for(const auto &note:release.notes){
            if(i){
                const int pad=compact?10:17;
                layout->addSpacing(pad);layout->addWidget(line());layout->addSpacing(pad);
            }
            auto strip=row(14);strip->setContentsMargins(6,0,6,0);
            auto glyphBox=panel("historyIcon");
            glyphBox->setFixedSize(38,38);
            auto icon=symbol(note.icon,hues[i%hues.size()],20);box(glyphBox,true)->addWidget(icon,0,Qt::AlignCenter);
            strip->addWidget(glyphBox,0,Qt::AlignTop);
            auto content=new QVBoxLayout;content->setSpacing(6);
            auto heading=textLabel(note.heading,15,ink,610);
            markReleaseText(heading,words);content->addWidget(heading);
            auto desc=textLabel(note.detail,14,dim);desc->setWordWrap(true);
            desc->setProperty("entryText",true);markReleaseText(desc,words);content->addWidget(desc);
            strip->addLayout(content,1);layout->addLayout(strip);++i;
        }
        layout->addStretch();
        layout->setSizeConstraint(QLayout::SetMinAndMaxSize);
        details->setWidget(page);page->setAutoFillBackground(false);
        details->verticalScrollBar()->setValue(0);
        if(!before.isNull())new Transition(details,before,{},false);
        rail->pulse.pulse(315);
    }
    void filter(){
        auto words=releaseTerms(query->text());
        int best=0,score=-1;
        {
            QSignalBlocker block(versions);
            versions->clear();
            const auto &all=releases();
            for(int i=0;i<all.size();++i){
                const auto &r=all[i];
                if(!r.matches(words))continue;
                auto item=new QListWidgetItem(r.version+"  "+r.title,versions);
                item->setToolTip(r.name);
                item->setData(Qt::AccessibleTextRole,r.version+" "+r.title+" "+r.name);
                item->setData(Qt::UserRole,i);
                int weight=0;
                for(const auto &w:words){
                    if(r.name.contains(w,Qt::CaseInsensitive))weight+=3;
                    else if(r.title.contains(w,Qt::CaseInsensitive))weight+=2;
                }
                if(weight>score){score=weight;best=versions->count()-1;}
            }
            if(versions->count())versions->setCurrentRow(best);
        }
        int n=versions->count();
        total->setText(words.isEmpty()?QString("%1 个版本").arg(n):QString("匹配 %1 个版本").arg(n));
        body->setCurrentIndex(n?0:1);
        if(n){versions->scrollToItem(versions->item(best));display(best,false);}
        else shown=-1;
    }
    bool eventFilter(QObject *obj,QEvent *e)override{
        if(obj==query&&e->type()==QEvent::KeyPress){
            auto key=static_cast<QKeyEvent*>(e);
            int k=key->key();
            if(k==Qt::Key_Up||k==Qt::Key_Down||k==Qt::Key_Enter||k==Qt::Key_Return){
                int n=versions->count();
                if(n){
                    if(k==Qt::Key_Enter||k==Qt::Key_Return)versions->setFocus(Qt::TabFocusReason);
                    else versions->setCurrentRow(qBound(0,versions->currentRow()+(k==Qt::Key_Up?-1:1),n-1));
                }
                return true;
            }
        }
        return Sheet::eventFilter(obj,e);
    }
    void keyPressEvent(QKeyEvent *e)override{
        if(e->key()==Qt::Key_Escape&&!query->text().isEmpty()){
            query->clear();query->setFocus();e->accept();return;
        }
        Sheet::keyPressEvent(e);
    }
public:
    explicit HistorySheet(QWidget *parent):Sheet(parent,"版本更新",790){
        const int room=parent->screen()->availableGeometry().height()-28;
        setFixedHeight(qBound(410,qMin(parent->height()-22,room),576));
        col->setSpacing(14);
        header->insertWidget(1,total);
        query->setFixedWidth(265);query->setObjectName("releaseSearch");query->setAccessibleName("搜索版本或功能");
        query->setToolTip("搜索更新日志  ·  Ctrl + F");query->setTextMargins(24,0,34,0);
        auto tools=box(query,false);tools->setContentsMargins(12,0,4,0);
        auto mark=symbol("search",dim,17);mark->setAttribute(Qt::WA_TransparentForMouseEvents);
        tools->addWidget(mark);tools->addStretch();
        auto shortcut=new QLabel("Ctrl F");shortcut->setObjectName("chip");shortcut->setFixedSize(44,22);
        shortcut->setAlignment(Qt::AlignCenter);shortcut->setAttribute(Qt::WA_TransparentForMouseEvents);
        tools->addWidget(shortcut);tools->addSpacing(5);
        auto reset=button("","ghost","close");reset->setObjectName("clearHistorySearch");
        reset->setAccessibleName("清空搜索");reset->setToolTip("清空搜索  ·  Esc");reset->hide();
        tools->addWidget(reset);header->insertWidget(3,query);header->setSpacing(13);
        auto find=new QShortcut(QKeySequence::Find,this);
        connect(find,&QShortcut::activated,this,[this]{query->setFocus();query->selectAll();});
        query->installEventFilter(this);
        auto clear=[this]{query->clear();query->setFocus();};
        connect(reset,&QPushButton::clicked,this,clear);
        col->addWidget(line());col->addWidget(body,1);
        auto pane=new QWidget;auto main=box(pane,false,0,19);
        versions->setObjectName("releaseList");versions->setAccessibleName("版本列表");
        versions->setFixedWidth(213);versions->setMouseTracking(true);
        versions->setCursor(Qt::PointingHandCursor);versions->setUniformItemSizes(true);
        versions->setItemDelegate(rail);versions->setSelectionMode(QAbstractItemView::SingleSelection);
        versions->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);versions->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        main->addWidget(versions);
        auto divider=panel("line");divider->setFixedWidth(1);main->addWidget(divider);
        details->setObjectName("releaseContent");details->setAccessibleName("更新内容");
        details->setWidgetResizable(true);details->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        details->setFrameShape(QFrame::NoFrame);details->viewport()->setAutoFillBackground(false);
        main->addWidget(details,1);body->addWidget(pane);
        auto blank=new QWidget;blank->setObjectName("noReleases");
        auto empty=box(blank,true,0,13);empty->addStretch();
        empty->addWidget(symbol("search",mint,36),0,Qt::AlignHCenter);
        empty->addWidget(textLabel("没有找到匹配的版本",17,ink,610),0,Qt::AlignHCenter);
        auto again=button("查看全部版本","sub","auto",mint);empty->addWidget(again,0,Qt::AlignHCenter);
        empty->addStretch();body->addWidget(blank);
        connect(again,&QPushButton::clicked,this,clear);
        connect(query,&QLineEdit::textChanged,this,[=,this](const QString &s){
            shortcut->setVisible(s.isEmpty());reset->setVisible(!s.isEmpty());filter();
        });
        connect(versions,&QListWidget::currentRowChanged,this,[this](int row){
            if(row>=0){SoundBank::hit(Cue::Select);display(row,true);}
        });
        filter();versions->setFocus();
    }
};
inline void showHistory(QWidget *parent){
    HistorySheet history(parent);history.exec();
}
}
