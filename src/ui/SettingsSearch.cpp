#include <QAbstractItemView>
#include "WindowUiFactories.h"
#include "SettingsSearch.h"
#include "SettingsGroup.h"
#include "UiText.h"
#include "common/TranslationScope.h"
#include "UiIcons.h"
#include "UiTheme.h"
#include <QHBoxLayout>
#include <QLineEdit>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QScrollArea>
#include <QKeyEvent>
#include <QRegularExpression>
#include <QStyle>
#include <QApplication>
#include <algorithm>
#include <QStyledItemDelegate>
namespace banapig {
namespace {
class SettingsResultDelegate final : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    void paint(QPainter* painter,const QStyleOptionViewItem& option,const QModelIndex& index) const override {
        QStyleOptionViewItem item(option);
        initStyleOption(&item,index);
        const bool actionable=index.data(Qt::UserRole).toBool();
        if (actionable) item.text=item.fontMetrics.elidedText(item.text,Qt::ElideRight,qMax(0,item.rect.width()-48));
        const auto* style=item.widget?item.widget->style():QApplication::style();
        style->drawControl(QStyle::CE_ItemViewItem,&item,painter,item.widget);
        if (actionable) UiIcons::icon(UiIcons::Glyph::ChevronRight,UiTheme::Secondary)
            .paint(painter,QRect(item.rect.right()-26,item.rect.center().y()-7,14,14));
    }
};
}
void SettingsSearch::remapAnchor(const QString& name,QWidget* anchor) {
    for (auto& entry:entries_) if (entry.anchor&&entry.anchor->property("settingSearchName").toString()==name) {
        entry.anchor=anchor;
        const auto* group=SettingsGroup::owner(anchor);
        const auto section=group?group->property("settingSection").toString():QString();
        entry.title=section.isEmpty()||section==name?name:section+" › "+name;
        entry.terms+=' '+section;
    }
}
SettingsSearch::SettingsSearch(QWidget* catalog,QWidget* parent):QWidget(parent) {
    catalog_=catalog;
    setObjectName("settingsLocator"); auto* layout=new QHBoxLayout(this); layout->setContentsMargins(0,0,0,0); layout->setSpacing(UiTheme::InlineGap1);
    search_=new QLineEdit; search_->setObjectName("settingsSearch"); search_->setAccessibleName(QCoreApplication::translate("Settings","Search settings and features")); search_->setPlaceholderText(QCoreApplication::translate("Settings","Search settings or features")); search_->setMaxLength(80); search_->setClearButtonEnabled(true); search_->setMinimumWidth(160); search_->addAction(UiIcons::icon(UiIcons::Glyph::Search),QLineEdit::LeadingPosition); layout->addWidget(search_,1);
    count_ = WindowParts::button(QCoreApplication::translate("Settings","Find")); count_->setObjectName("settingsSearchResults"); count_->setMinimumWidth(UiTheme::CompactButtonWidth); layout->addWidget(count_);
    resetCatalog();
    auto* language=new TranslationScope(this);language->bind(this,[this]{
        search_->setAccessibleName(QCoreApplication::translate("Settings","Search settings and features"));search_->setPlaceholderText(QCoreApplication::translate("Settings","Search settings or features"));
        if(results_)results_->setAccessibleName(QCoreApplication::translate("Settings","Settings search results"));refresh();
    });
    connect(search_,&QLineEdit::textChanged,this,&SettingsSearch::refresh); connect(count_,&QPushButton::clicked,this,&SettingsSearch::showMatches); search_->installEventFilter(this);
    markTimer_.setSingleShot(true); markTimer_.setInterval(1800); connect(&markTimer_,&QTimer::timeout,this,&SettingsSearch::clearMark);
    refresh();
}
void SettingsSearch::resetCatalog(){
    entries_.clear();if(!catalog_)return;
    // Reindex metadata, never inspect editable values or recreate directory controls.
    for (auto* row:catalog_->findChildren<QWidget*>()) {
        const auto name=row->property("settingSearchName").toString(); if (name.isEmpty()||entries_.size()>=96) continue;
        const auto* group=SettingsGroup::owner(row);
        const auto section=group?group->property("settingSection").toString():QString();
        QString terms=row->property("settingSearchTerms").toString(); for (auto* child:row->findChildren<QWidget*>()) if (!child->objectName().isEmpty()) terms+=' '+child->objectName();
        entries_.append({section.isEmpty()||section==name?name:section+" › "+name,section+" "+name+" "+terms,row,-1});
    }
    refresh();
}
void SettingsSearch::installResults(QWidget* resultsParent,QWidget* taskBody) {
    taskBody_=taskBody;
    results_=new QListWidget(resultsParent); results_->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    results_->setObjectName("settingsInlineResults");
    results_->setAccessibleName(QCoreApplication::translate("Settings","Settings search results"));
    results_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    results_->setUniformItemSizes(true);
    results_->setItemDelegate(new SettingsResultDelegate(results_));
    resultsParent->hide();
    connect(results_,&QListWidget::itemClicked,this,[this](QListWidgetItem* item) { locate(results_->row(item)); });
    results_->installEventFilter(this);
}
void SettingsSearch::addRoute(const QString& title,const QString& terms,int page) { if (entries_.size()>=96) return; entries_.append({title,title+' '+terms,{},page,{},false}); refresh(); }
void SettingsSearch::addRoute(const QString& title,const QString& terms,Route route) { if (entries_.size()>=96) return; entries_.append({title,title+' '+terms,{},-1,route,true}); refresh(); }
void SettingsSearch::addAnchor(const QString& name,const QString& terms,QWidget* anchor) {
    if(!anchor)return;
    // Directory metadata owns visible paths; extra anchors only enrich its keywords.
    for(auto& entry:entries_)if(entry.anchor==anchor){entry.terms+=' '+terms;refresh();return;}
    if(entries_.size()>=96)return;
    const auto* group=SettingsGroup::owner(anchor);
    const auto section=group?group->property("settingSection").toString():QString();
    const auto metadata=anchor->property("settingSearchName").toString();
    const auto label=metadata.isEmpty()?name:metadata;
    const auto title=section.isEmpty()||section==label?label:section+" › "+label;
    entries_.append({title,title+' '+terms,anchor,-1});refresh();
}
void SettingsSearch::clearMark() { markTimer_.stop(); if (!marked_) return; marked_->setProperty("located",false); marked_->style()->unpolish(marked_); marked_->style()->polish(marked_); marked_->update(); marked_=nullptr; }
void SettingsSearch::refresh() {
    clearMark(); matches_.clear(); current_=-1; const auto words=search_->text().trimmed().split(QRegularExpression("\\s+"),Qt::SkipEmptyParts);
    if (!words.isEmpty()) for (int i=0;i<entries_.size();++i) { bool match=true; for (const auto& word:words) if (!entries_[i].terms.contains(word,Qt::CaseInsensitive)) { match=false; break; } if (match) matches_.append(i); }
    if (!words.isEmpty()) {
        // 命中“名称”比只命中“分区”更精确：搜索“外观”应先定位到 Appearance 行本身，而不是同分区任意一行。
        const auto query=search_->text().trimmed();
        std::stable_sort(matches_.begin(),matches_.end(),[this,&query](int a,int b){
            const auto rank=[this,&query](int index){const auto& title=entries_[index].title;
                if(title.compare(query,Qt::CaseInsensitive)==0)return 0;
                if(title.endsWith("› "+query,Qt::CaseInsensitive))return 0;
                if(title.startsWith(query+" ›",Qt::CaseInsensitive))return 1;
                return 2;};
            const auto left=rank(a),right=rank(b);return left==right?a<b:left<right;});
    }
    count_->setText(QCoreApplication::translate("Settings","Items: %1").arg(matches_.size())); count_->setVisible(!words.isEmpty()); count_->setEnabled(!matches_.isEmpty()); count_->setAccessibleName(words.isEmpty()?QCoreApplication::translate("Settings","Enter a keyword to see results"):QCoreApplication::translate("Settings","Matches: %1").arg(matches_.size()));
    // The count button owns the count label and the same three states as the search hint.
    UiText::set(count_,"toolTip",words.isEmpty()?localized("Settings","Search setting names and descriptions; Enter to locate"):matches_.isEmpty()?localized("Settings","No matches. Try DNS, backup, hotkeys or rules"):localized("Settings","Matches: %1; Enter: next; Shift+Enter: previous; click the count to choose").arg(matches_.size()));
    search_->setToolTip(words.isEmpty()?QCoreApplication::translate("Settings","Search setting names and descriptions; Enter to locate"):matches_.isEmpty()?QCoreApplication::translate("Settings","No matches. Try DNS, backup, hotkeys or rules"):QCoreApplication::translate("Settings","Matches: %1; Enter: next; Shift+Enter: previous; click the count to choose").arg(matches_.size()));
    if (words.isEmpty()) dismissMatches(); else showMatches();
}
void SettingsSearch::locate(int match) {
    if (match<0||match>=matches_.size()) return; clearMark(); current_=match; const auto& entry=entries_[matches_[match]];
    const bool focusResult=results_ && results_->hasFocus();
    dismissMatches();
    if (focusResult) search_->setFocus(Qt::OtherFocusReason);
    count_->setAccessibleName(QCoreApplication::translate("Settings","%1 of %2: %3").arg(match+1).arg(matches_.size()).arg(entry.title)); count_->setToolTip(entry.title);
    if (entry.hasRoute) { emit routeRequested(entry.route); return; }
    if (entry.page>=0) { emit pageRequested(entry.page); return; }
    if (!entry.anchor) return;
    const QPointer<QWidget> anchor=entry.anchor; emit anchorRequested(anchor);
    // A navigation guard may reject the target. Do not highlight or scroll a
    // hidden row as though the search had reached it.
    if (!anchor || !anchor->isVisible()) return;
    QTimer::singleShot(0,this,[anchor] { if (!anchor || !anchor->isVisible()) return; for (auto* parent=anchor->parentWidget();parent;parent=parent->parentWidget()) if (auto* scroll=qobject_cast<QScrollArea*>(parent)) { scroll->ensureWidgetVisible(anchor,8,12); break; } });
    marked_=anchor; marked_->setProperty("located",true); marked_->style()->unpolish(marked_); marked_->style()->polish(marked_); marked_->update(); markTimer_.start();
}
void SettingsSearch::showMatches() {
    if (!results_ || search_->text().trimmed().isEmpty()) return;
    results_->clear();
    if (matches_.isEmpty()) {
        auto* empty=new QListWidgetItem(QCoreApplication::translate("Settings","No matching settings. Try another keyword."),results_);
        empty->setFlags(Qt::NoItemFlags);
    }
    for (const int index:matches_) {
        const auto& title=entries_[index].title;
        auto* result=new QListWidgetItem(title,results_);
        result->setData(Qt::UserRole,true);
    }
    results_->ensurePolished();
    const int rowHeight=qMax(results_->fontMetrics().height()+12,results_->sizeHintForRow(0));
    results_->setMaximumHeight(rowHeight*qMin(results_->count(),8)+2*results_->frameWidth());
    taskBody_->hide();
    results_->parentWidget()->show();
}
void SettingsSearch::dismissMatches() {
    if (!results_ || results_->parentWidget()->isHidden()) return;
    results_->parentWidget()->hide();
    taskBody_->show();
}
bool SettingsSearch::eventFilter(QObject* watched,QEvent* event) {
    if (watched==results_ && event->type()==QEvent::KeyPress) {
        const auto key=static_cast<QKeyEvent*>(event)->key();
        if (key==Qt::Key_Return || key==Qt::Key_Enter) {
            locate(results_->currentRow());
            return true;
        }
    }
    if (watched==results_ && event->type()==QEvent::KeyPress && static_cast<QKeyEvent*>(event)->key()==Qt::Key_Escape) {
        search_->clear();
        search_->setFocus();
        return true;
    }
    if (watched==search_&&event->type()==QEvent::KeyPress) { const auto* key=static_cast<QKeyEvent*>(event); if (key->key()==Qt::Key_Return||key->key()==Qt::Key_Enter) { if (!matches_.isEmpty()) locate((current_+(key->modifiers().testFlag(Qt::ShiftModifier)?(current_<0?0:-1):1)+matches_.size())%matches_.size()); return true; } if (key->key()==Qt::Key_Escape) { search_->clear(); return true; } }
    return QWidget::eventFilter(watched,event);
}
void SettingsSearch::hideEvent(QHideEvent* event) { clearMark(); QWidget::hideEvent(event); }
}
