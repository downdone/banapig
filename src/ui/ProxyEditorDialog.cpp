#include <QCoreApplication>
#include "FormLayout.h"
#include "TaskFooter.h"
// CONTRACT owner=ui layer=ui
// invariant: node edits preserve explicit object identity and reference impact preview
// forbidden: logging node credentials or bypassing candidate validation
// lifecycle: draft guard protects source text and owned async completion
// tests: proxy_edits_tests, workflow_depth_tests
// spec: docs/architecture.md
#include <QAbstractItemView>
#include "WindowUiFactories.h"
#include <QScrollBar>
#include "app/AppController.h"
#include "TaskWorkspace.h"
#include "TaskDialog.h"
#include "YamlFormEditor.h"
#include "DialogDraftGuard.h"
#include "ProxyEditorDialog.h"
#include "ProxyDefinitionDialog.h"
#include "common/TranslationScope.h"
#include <QSignalBlocker>
#include "ContextNote.h"
#include "NodeLinksEditor.h"
#include "ElidedLabel.h"
#include "UiTheme.h"
#include "UiIcons.h"
#include "WrapLayout.h"
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QAction>
#include <QMenu>
#include <QToolButton>
#include <QTabWidget>
#include <QVBoxLayout>
#include <QSet>
#include <QPainter>
#include <QStyledItemDelegate>
namespace banapig {
namespace {
enum class EntryEditState {Unchanged,Edited,Removed};
QString editStateLabel(EntryEditState state){
    return state==EntryEditState::Removed?QCoreApplication::translate("ProxyEdits","Removed"):state==EntryEditState::Edited?QCoreApplication::translate("ProxyEdits","Edited"):QString();
}
class EntryRowDelegate final : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    void paint(QPainter* painter,const QStyleOptionViewItem& option,const QModelIndex& index) const override {
        painter->save(); painter->setRenderHint(QPainter::Antialiasing);
        const auto row=option.rect; const bool selected=option.state.testFlag(QStyle::State_Selected);
        const bool hovered=option.state.testFlag(QStyle::State_MouseOver);
        painter->fillRect(row,QColor(selected?UiTheme::Selection:hovered?UiTheme::Hover:UiTheme::Surface));
        if (selected) {
            painter->setPen(QPen(QColor(UiTheme::Brand),UiTheme::EmphasisStroke,Qt::SolidLine,Qt::RoundCap));
            painter->drawLine(row.left()+5,row.center().y()-5,row.left()+5,row.center().y()+5);
        }
        painter->setPen(QColor(UiTheme::Separator)); painter->drawLine(row.left()+48,row.bottom(),row.right()-12,row.bottom());
        const auto* list=qobject_cast<const QListWidget*>(option.widget);
        const auto glyph=list&&list->objectName()=="editableGroups"?UiIcons::Glyph::Layers:UiIcons::Glyph::Globe;
        const QRect emblem(row.left()+14,row.top()+(row.height()-24)/2,24,24);
        painter->setPen(Qt::NoPen); painter->setBrush(QColor(selected?UiTheme::Surface:UiTheme::Control)); painter->drawRoundedRect(emblem,UiTheme::ControlRadius,UiTheme::ControlRadius);
        UiIcons::icon(glyph,UiTheme::Secondary).paint(painter,emblem.adjusted(5,5,-5,-5));
        const auto editState=static_cast<EntryEditState>(index.data(Qt::UserRole+1).toInt());const auto status=editStateLabel(editState);
        auto font=option.font; font.setWeight(UiTheme::EmphasisWeight); painter->setFont(font); painter->setPen(QColor(UiTheme::Ink));
        const int statusWidth=status.isEmpty()?0:QFontMetrics(font).horizontalAdvance(status)+UiTheme::Spacing4;
        const int right=status.isEmpty()?row.right()-18:row.right()-statusWidth-UiTheme::Spacing2;
        const auto name=index.data(Qt::UserRole).toString();
        painter->drawText(QRect(row.left()+50,row.top(),qMax(1,right-row.left()-50),row.height()),Qt::AlignVCenter,
                          QFontMetrics(font).elidedText(name,Qt::ElideRight,qMax(1,right-row.left()-50)));
        if (!status.isEmpty()) { painter->setPen(QColor(editState==EntryEditState::Removed?UiTheme::Error:UiTheme::Brand));
            painter->drawText(QRect(row.right()-statusWidth,row.top(),statusWidth-UiTheme::Spacing2,row.height()),Qt::AlignRight|Qt::AlignVCenter,status); }
        if (option.state.testFlag(QStyle::State_HasFocus) && list && list->property("keyboardFocus").toBool()) {
            painter->setPen(QPen(QColor(UiTheme::Focus),UiTheme::EmphasisStroke));
            painter->setBrush(Qt::NoBrush);
            painter->drawRoundedRect(row.adjusted(2,2,-2,-2),UiTheme::ControlRadius,UiTheme::ControlRadius);
        }
        painter->restore();
    }
};
class EntriesListWidget final : public QListWidget {
public:
    using QListWidget::QListWidget;
protected:
    void paintEvent(QPaintEvent* event) override {
        QListWidget::paintEvent(event);
        for (int row=0;row<count();++row) if (!item(row)->isHidden()) return;
        QPainter painter(viewport());
        painter.setPen(palette().color(QPalette::PlaceholderText));
        painter.drawText(viewport()->rect().adjusted(16,16,-16,-16),Qt::AlignCenter|Qt::TextWordWrap,
                         property("emptyHint").toString());
    }
};
}
ProxyEditorDialog::ProxyEditorDialog(AppController* controller,const QString& id,QWidget* parent):TaskDialog(parent),controller_(controller),id_(id) {
    setTaskWindowKind(TaskWindowKind::ListEditor);
    const bool running=controller->state().ready&&controller->state().activeProfile==id;
    QString name; bool pending=false; for (const auto& profile:controller->profiles()) if (profile.id==id) { saved_=draft_=profile.proxyEdits; sourceExpected_={{"candidate",profile.candidate},{"active",profile.active}}; name=profile.name; editVersion_=running?profile.active:profile.candidate; pending=profile.active!=profile.candidate; }
    setAttribute(Qt::WA_DeleteOnClose); setObjectName("proxyEditorDialog"); TaskScrolling::declareEditorOwnsScrolling(this); setWindowTitle(QCoreApplication::translate("ProxyEdits","Nodes and groups · ")+name); auto* layout=new QVBoxLayout(this); WindowParts::dialogInsets(layout);  layout->setSpacing(UiTheme::InlineGap2);
    auto* note=new QLabel(QCoreApplication::translate("ProxyEdits","Changes take effect after saving and validation")); note->setObjectName("proxyEditScope"); note->setProperty("secondary",true); note->setToolTip(running?(pending?QCoreApplication::translate("ProxyEdits","Editing the running version; pending updates are preserved."):QCoreApplication::translate("ProxyEdits","Editing the running version; saving reloads it.")):QCoreApplication::translate("ProxyEdits","Editing the saved version; activate it after saving.")); layout->addWidget(note);
    tabs_=new QTabWidget; nodes_=new EntriesListWidget; groups_=new EntriesListWidget; nodes_->setObjectName("editableNodes"); groups_->setObjectName("editableGroups");
    nodes_->setProperty("emptyHint",QCoreApplication::translate("ProxyEdits","Reading nodes…")); groups_->setProperty("emptyHint",QCoreApplication::translate("ProxyEdits","Reading groups…"));
    for (auto* view:{nodes_,groups_}) { view->setAlternatingRowColors(false);
        // 长列表逐像素滚动 + 固定行高，避免刷新时行高重算与跳顶（M5）。
        view->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
        view->setUniformItemSizes(true); view->setSpacing(0); view->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff); view->setTextElideMode(Qt::ElideRight); view->setItemDelegate(new EntryRowDelegate(view)); }
    tabs_->setObjectName("proxyEditorTabs"); tabs_->addTab(nodes_,QCoreApplication::translate("ProxyEdits","Nodes")); tabs_->addTab(groups_,QCoreApplication::translate("ProxyEdits","Groups"));
    auto* row=new QHBoxLayout; row->setSpacing(8); search_=new QLineEdit; search_->setObjectName("proxyEntrySearch"); search_->setPlaceholderText(QCoreApplication::translate("ProxyEdits","Search nodes or groups")); search_->setClearButtonEnabled(true); row->addWidget(search_,1);
    add_ = WindowParts::button(QCoreApplication::translate("ProxyEdits","Add…"), WindowParts::ButtonTier::Primary); add_->setObjectName("addProxyEntry"); row->addWidget(add_);
    edit_ = WindowParts::button(QCoreApplication::translate("ProxyEdits","Edit")); edit_->setObjectName("editProxyEntry"); row->addWidget(edit_);
    auto* more=new QToolButton; more->setObjectName("proxyEntryMore"); more->setText(QCoreApplication::translate("ProxyEdits","More")); more->setPopupMode(QToolButton::InstantPopup); auto* menu=new QMenu(more); more->setMenu(menu); row->addWidget(more);
    import_=menu->addAction(QCoreApplication::translate("ProxyEdits","Import node links…")); import_->setObjectName("importNodeLinks"); remove_=menu->addAction(QCoreApplication::translate("ProxyEdits","Remove selected…")); remove_->setObjectName("removeProxyEntry"); restore_=menu->addAction(QCoreApplication::translate("ProxyEdits","Restore selected")); restore_->setObjectName("restoreProxyEntry"); menu->addSeparator(); reset_=menu->addAction(QCoreApplication::translate("ProxyEdits","Use source definitions")); reset_->setObjectName("resetProxyEdits");
    layout->addLayout(row);
    readStatus_=new QFrame(this);
    readStatus_->setObjectName("proxyReadStatus");
    auto* readLayout=new QHBoxLayout(readStatus_);
    readLayout->setContentsMargins(12,8,12,8);
    readFeedback_=new QLabel;
    readFeedback_->setObjectName("proxyReadFeedback");
    readFeedback_->setTextFormat(Qt::PlainText);
    readFeedback_->setWordWrap(true);
    readLayout->addWidget(readFeedback_,1);
    retry_ = WindowParts::button(QCoreApplication::translate("ProxyEdits","Reload"));
    retry_->setObjectName("retryProxyEntries");
    retry_->setAutoDefault(false);
    readLayout->addWidget(retry_,0,Qt::AlignVCenter);
    layout->addWidget(readStatus_);
    layout->addWidget(tabs_,1);
    hint_=new QLabel(QCoreApplication::translate("ProxyEdits","Reading source nodes…")); hint_->setObjectName("proxyEditorHint"); hint_->setTextFormat(Qt::PlainText); hint_->setWordWrap(true); layout->addWidget(hint_);
    connect(retry_,&QPushButton::clicked,this,&ProxyEditorDialog::loadEntries);
    auto* actions=new TaskFooter(QDialogButtonBox::Save|QDialogButtonBox::Cancel); actions->button(QDialogButtonBox::Cancel)->setText(QCoreApplication::translate("ProxyEdits","Cancel")); save_=actions->button(QDialogButtonBox::Save); actions->setActionText(QDialogButtonBox::Save,QCoreApplication::translate("ProxyEdits","Save and validate")); save_->setObjectName("saveProxyEdits"); actions->button(QDialogButtonBox::Cancel)->setText(QCoreApplication::translate("ProxyEdits","Cancel")); layout->addWidget(actions);
    connect(actions,&QDialogButtonBox::rejected,this,&QDialog::reject); connect(actions,&QDialogButtonBox::accepted,this,[this] { if (!sourceCurrent()) { updateActions(); return; } saving_=true; updateActions(); controller_->updateProxyEdits(id_,draft_,saved_,sourceExpected_); });
    connect(controller,&AppController::operationFinished,this,[this](bool ok,const QString& message) { if (!saving_) return; saving_=false; if (ok) accept(); else { showFeedback([message]{return message;}); updateActions(); } }); connect(controller,&AppController::stateChanged,this,[this] { updateActions(); });
    connect(add_,&QPushButton::clicked,this,[this] { edit(true); }); connect(edit_,&QPushButton::clicked,this,[this] { edit(false); });
    connect(import_,&QAction::triggered,this,&ProxyEditorDialog::importLinks);
    connect(remove_,&QAction::triggered,this,&ProxyEditorDialog::previewRemoval);
    connect(restore_,&QAction::triggered,this,[this] { if (!list()->currentItem()) return; const auto name=list()->currentItem()->data(Qt::UserRole).toString(); auto entries=draft_.value(key()).toObject(); entries.remove(name); change(key(),entries); const auto removeKey=key()=="nodes"?"remove_nodes":"remove_groups"; auto removed=draft_.value(removeKey).toArray(); for (int i=removed.size()-1;i>=0;--i) if (removed[i].toString()==name) removed.removeAt(i); change(removeKey,removed); refresh(); });
    connect(reset_,&QAction::triggered,this,&ProxyEditorDialog::resetDraft); connect(tabs_,&QTabWidget::currentChanged,this,[this] { filterEntries(); updateActions(); }); connect(search_,&QLineEdit::textChanged,this,&ProxyEditorDialog::filterEntries);
    for (auto* view:{nodes_,groups_}) { connect(view,&QListWidget::itemSelectionChanged,this,[this] { updateActions(); }); connect(view,&QListWidget::itemDoubleClicked,this,[this] { if (edit_->isEnabled()) edit(false); }); }
    auto* language=new TranslationScope(this);
    language->bind(this,[this,name,running,pending,note,more,actions]{
        // Retranslate existing items; rebuilding the list would discard selection, scroll and child ownership.
        setWindowTitle(QCoreApplication::translate("ProxyEdits","Nodes and groups · ")+name);
        note->setText(QCoreApplication::translate("ProxyEdits","Changes take effect after saving and validation"));note->setToolTip(running?(pending?QCoreApplication::translate("ProxyEdits","Editing the running version; pending updates are preserved."):QCoreApplication::translate("ProxyEdits","Editing the running version; saving reloads it.")):QCoreApplication::translate("ProxyEdits","Editing the saved version; activate it after saving."));
        {const QSignalBlocker blocker(tabs_);tabs_->setTabText(0,QCoreApplication::translate("ProxyEdits","Nodes"));tabs_->setTabText(1,QCoreApplication::translate("ProxyEdits","Groups"));}
        search_->setPlaceholderText(QCoreApplication::translate("ProxyEdits","Search nodes or groups"));add_->setText(QCoreApplication::translate("ProxyEdits","Add…"));edit_->setText(QCoreApplication::translate("ProxyEdits","Edit"));more->setText(QCoreApplication::translate("ProxyEdits","More"));
        import_->setText(QCoreApplication::translate("ProxyEdits","Import node links…"));remove_->setText(QCoreApplication::translate("ProxyEdits","Remove selected…"));restore_->setText(QCoreApplication::translate("ProxyEdits","Restore selected"));reset_->setText(QCoreApplication::translate("ProxyEdits","Use source definitions"));retry_->setText(QCoreApplication::translate("ProxyEdits","Reload"));
        actions->setActionText(QDialogButtonBox::Save,QCoreApplication::translate("ProxyEdits","Save and validate"));actions->setActionText(QDialogButtonBox::Cancel,QCoreApplication::translate("ProxyEdits","Cancel"));
        readFeedback_->setText(readFailed_?QCoreApplication::translate("ProxyEdits","Could not read profile content\n%1").arg(readError_):QCoreApplication::translate("ProxyEdits","Reading nodes and groups from this profile…"));
        if(feedback_)hint_->setText(feedback_());
        for(auto* view:{nodes_,groups_})for(int i=0;i<view->count();++i){auto* item=view->item(i);item->setData(Qt::AccessibleDescriptionRole,editStateLabel(static_cast<EntryEditState>(item->data(Qt::UserRole+1).toInt())));}
        if(loaded_)filterEntries();else updateActions();
    });
    loadEntries();
    DialogDraftGuard::protect(this,[this] { return draft_!=saved_; },[this] { return saving_||analyzing_; });
}
void ProxyEditorDialog::showFeedback(std::function<QString()> text){
    feedback_=std::move(text);hint_->setText(feedback_());hint_->setVisible(!hint_->text().isEmpty());
}
void ProxyEditorDialog::loadEntries() {
    const bool restoreFocus=retry_->hasFocus();
    loaded_=false;readFailed_=false;readError_.clear();
    readStatus_->show();
    readFeedback_->setText(QCoreApplication::translate("ProxyEdits","Reading nodes and groups from this profile…"));
    retry_->hide();
    tabs_->hide();
    search_->setEnabled(false);
    feedback_={};hint_->clear();
    hint_->hide();
    const QPointer<ProxyEditorDialog> guard(this);
    controller_->inspectProxyEntries(id_,[guard,restoreFocus](Result result) {
        if (!guard) return;
        guard->loaded_=result.ok;
        if (result.ok) {
            guard->source_=result.data;
            guard->nodes_->setProperty("emptyHint",QCoreApplication::translate("ProxyEdits","No nodes in this profile. Add a node or import links."));
            guard->groups_->setProperty("emptyHint",QCoreApplication::translate("ProxyEdits","No groups in this profile. Add a group."));
            guard->refresh();
            guard->readStatus_->hide();
            guard->tabs_->show();
            guard->search_->setEnabled(true);
            if (restoreFocus && guard->isVisible() && guard->window()->isActiveWindow())
                guard->search_->setFocus(Qt::OtherFocusReason);
        } else {
            guard->readFailed_=true;guard->readError_=result.error.left(200);guard->readFeedback_->setText(QCoreApplication::translate("ProxyEdits","Could not read profile content\n%1").arg(guard->readError_));
            guard->retry_->show();
            if (restoreFocus && guard->isVisible() && guard->window()->isActiveWindow())
                guard->retry_->setFocus(Qt::OtherFocusReason);
        }
        guard->updateActions();
    });
    updateActions();
}
QString ProxyEditorDialog::key() const { return tabs_->currentIndex()==0?"nodes":"groups"; }
QListWidget* ProxyEditorDialog::list() const { return tabs_->currentIndex()==0?nodes_:groups_; }
void ProxyEditorDialog::change(const QString& key,const QJsonValue& value) { if ((value.isObject()&&value.toObject().isEmpty())||(value.isArray()&&value.toArray().isEmpty())) draft_.remove(key); else draft_[key]=value; }
void ProxyEditorDialog::refresh() {
    for (auto* view:{nodes_,groups_}) { const auto k=view==nodes_?"nodes":"groups"; const int scroll = view->verticalScrollBar()->value(); const auto previous=view->currentItem()?view->currentItem()->data(Qt::UserRole).toString():QString(); view->clear(); const auto source=source_.value(k).toObject(),edits=draft_.value(k).toObject(); const auto removed=draft_.value(view==nodes_?"remove_nodes":"remove_groups").toArray(); QSet<QString> names; for (auto it=source.begin();it!=source.end();++it) names.insert(it.key()); for (auto it=edits.begin();it!=edits.end();++it) names.insert(it.key()); auto sorted=names.values(); sorted.sort(); for (const auto& name:sorted) { auto* item=new QListWidgetItem(name,view); item->setData(Qt::UserRole,name); const auto state=removed.contains(name)?EntryEditState::Removed:edits.contains(name)?EntryEditState::Edited:EntryEditState::Unchanged;item->setData(Qt::UserRole+1,int(state));item->setData(Qt::AccessibleDescriptionRole,editStateLabel(state)); item->setSizeHint(QSize(0,46)); if (name==previous) view->setCurrentItem(item); } view->verticalScrollBar()->setValue(scroll); }
    filterEntries();
    updateActions();
}
void ProxyEditorDialog::filterEntries() {
    const auto query=search_->text().trimmed();
    for (auto* view:{nodes_,groups_}) for (int row=0;row<view->count();++row) {
        auto* item=view->item(row); item->setHidden(!query.isEmpty()&&!item->data(Qt::UserRole).toString().contains(query,Qt::CaseInsensitive));
    }
    // 空态分两种：真的没有条目 vs 搜索没有匹配（M2）。两者文案必须不同，不能把"没匹配"说成"没有节点"。
    {
        const auto applyHint=[&](QListWidget* view,bool isNodes) {
            int total=view->count(), visible=0;
            for (int row=0;row<total;++row) if (!view->item(row)->isHidden()) ++visible;
            if (visible>0) { view->setProperty("emptyHint",QString()); return; }
            if (!query.isEmpty())
                view->setProperty("emptyHint",isNodes?QCoreApplication::translate("ProxyEdits","No matching nodes. Clear search to show all.")
                                                    :QCoreApplication::translate("ProxyEdits","No matching groups. Clear search to show all."));
            else
                view->setProperty("emptyHint",isNodes?QCoreApplication::translate("ProxyEdits","No nodes in this profile. Add a node or import links.")
                                                    :QCoreApplication::translate("ProxyEdits","No groups in this profile. Add a group."));
        };
        applyHint(nodes_,true);
        applyHint(groups_,false);
    }
    if (list()->currentItem() && list()->currentItem()->isHidden()) list()->setCurrentRow(-1);
    // 列表拥有剩余工作面积；按条目限高会把空白转移到顶部说明。
    nodes_->viewport()->update(); groups_->viewport()->update();
    updateActions();
}
bool ProxyEditorDialog::sourceCurrent() const {
    for (const auto& profile:controller_->profiles()) if (profile.id==id_) return profile.proxyEdits==saved_&&sourceExpected_==QJsonObject{{"candidate",profile.candidate},{"active",profile.active}}&&editVersion_==(controller_->state().ready&&controller_->state().activeProfile==id_?profile.active:profile.candidate);
    return false;
}
void ProxyEditorDialog::updateActions() { const bool fresh=sourceCurrent(); const bool available=loaded_&&fresh&&!saving_&&!analyzing_&&!controller_->state().busy&&!controller_->state().readOnly&&!controller_->state().exiting; if (loaded_&&!fresh&&!saving_) { showFeedback([]{return QCoreApplication::translate("ProxyEdits","The running state or source version changed. Reopen this editor; your draft is preserved.");}); } const bool selected=list()->currentItem(); const auto removed=draft_.value(key()=="nodes"?"remove_nodes":"remove_groups").toArray(); add_->setEnabled(available); import_->setVisible(key()=="nodes"); import_->setEnabled(available&&key()=="nodes"); edit_->setEnabled(available&&selected); remove_->setEnabled(available&&selected&&!removed.contains(list()->currentItem()?list()->currentItem()->data(Qt::UserRole).toString():QString())); restore_->setEnabled(available&&selected); reset_->setEnabled(available&&!draft_.isEmpty()); save_->setEnabled(available&&draft_!=saved_); }
// 「全部沿用订阅」原本只是 `draft_={}`：连同草稿里的拨号链覆盖一起静默消失，
// 用户既不知道丢了什么，也看不出保存按钮为何忽然可用/不可用。这里把拨号链的处置说清楚：
// 重置后生效的节点集合就是订阅静态节点，草稿新增的节点（以及指向它们的覆盖）会一起失效，
// 因此随草稿清除并显式提示；其余覆盖本就不存在（draft_ 清空即可达成订阅原样）。
void ProxyEditorDialog::resetDraft() {
    const auto before=draft_;
    const auto dialers=before.value("dialers").toObject();
    const auto sourceNodes=source_.value("nodes").toObject(),sourceGroups=source_.value("groups").toObject();
    int orphaned=0;
    for (auto it=dialers.begin();it!=dialers.end();++it) {
        const auto target=it.value().toString();
        const bool ownerDraftOnly=!sourceNodes.contains(it.key());
        const bool targetDraftOnly=!target.isEmpty()&&!sourceNodes.contains(target)&&!sourceGroups.contains(target);
        if (ownerDraftOnly||targetDraftOnly) ++orphaned;
    }
    draft_={};
    showFeedback([count=dialers.size(),orphaned,dirty=draft_!=saved_]{
        QString text=QCoreApplication::translate("ProxyEdits","Restored the source nodes and groups");
        if(count){text+=QCoreApplication::translate("ProxyEdits","; cleared dialer overrides: %1").arg(count);if(orphaned)text+=QCoreApplication::translate("ProxyEdits"," (%1 referenced nodes no longer in the draft)").arg(orphaned);}
        text+=dirty?QCoreApplication::translate("ProxyEdits",". Save and validate to apply."):QCoreApplication::translate("ProxyEdits",". No unsaved changes.");return text;
    });
    refresh();
}
void ProxyEditorDialog::importLinks() {
    if (!import_->isEnabled()) return; const auto before=draft_; QStringList names;
    for (const auto* kind:{"nodes","groups"}) { const auto original=source_.value(kind).toObject(),edited=draft_.value(kind).toObject(); names.append(original.keys()); names.append(edited.keys()); }
    auto* dialog=new TaskDialog(this); dialog->setAttribute(Qt::WA_DeleteOnClose); dialog->setObjectName("nodeLinksDialog");dialog->setTaskWindowKind(TaskWindowKind::TextEditor); dialog->setWindowTitle("导入节点链接"); auto* layout=new QVBoxLayout(dialog);
    auto* editor=new NodeLinksEditor(controller_,dialog,names); layout->addWidget(editor,1); auto* feedback=new ElidedLabel("仅新增节点草稿；可在策略组页添加成员，最后保存并校验。"); feedback->setObjectName("stageNodeLinksHint"); feedback->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred); layout->addWidget(feedback);
    auto* actions=new TaskFooter(QDialogButtonBox::Cancel); actions->button(QDialogButtonBox::Cancel)->setText("取消"); auto* stage=actions->addButton("加入草稿",QDialogButtonBox::AcceptRole); stage->setObjectName("stageNodeLinks"); stage->setProperty("primary",true); stage->setEnabled(false); layout->addWidget(actions);
    const auto current=[this,before] { return draft_==before&&sourceCurrent(); };
    const auto update=[this,editor,stage,feedback,current] { const bool fresh=current(); stage->setEnabled(fresh&&editor->ready()&&!controller_->state().busy&&!controller_->state().readOnly&&!controller_->state().exiting); if (!fresh) feedback->setText("来源或父窗口草稿已变化，请返回重新导入；未写入任何节点。"); };
    connect(editor,&NodeLinksEditor::changed,dialog,update); connect(controller_,&AppController::stateChanged,dialog,update);
    connect(actions,&QDialogButtonBox::rejected,dialog,&QDialog::reject);
    connect(actions,&QDialogButtonBox::accepted,dialog,[this,dialog,editor,current,stage,update] {
        update(); if (!stage->isEnabled()||!current()) return; const auto imported=editor->definitions(); auto entries=draft_.value("nodes").toObject(); for (auto it=imported.begin();it!=imported.end();++it) entries[it.key()]=it.value(); change("nodes",entries); refresh(); showFeedback([count=imported.size()]{return QCoreApplication::translate("ProxyEdits","Added %1 node drafts. Add group members, then save and validate to apply.").arg(count);}); dialog->accept();
    });
    DialogDraftGuard::protect(dialog,[editor] { return !editor->text().isEmpty(); },[editor] { return editor->checking(); });
    analyzing_=true; updateActions(); connect(dialog,&QDialog::finished,this,[this] { analyzing_=false; updateActions(); }); presentTaskDialog(dialog); update();
}
void ProxyEditorDialog::previewRemoval() {
    if (!list()->currentItem()||analyzing_) return;
    const auto name=list()->currentItem()->data(Qt::UserRole).toString(),kind=key(); const auto before=draft_; const auto ownDialerNote=kind=="nodes"&&before.value("dialers").toObject().contains(name)?QString(" 同时移除此节点自身的拨号覆盖。"):QString();
    auto* dialog=new TaskDialog(this); dialog->setAttribute(Qt::WA_DeleteOnClose); dialog->setObjectName("proxyRemovalDialog");dialog->setTaskWindowKind(TaskWindowKind::ListEditor); dialog->setWindowTitle("移除影响 · "+name); auto* layout=new QVBoxLayout(dialog); WindowParts::dialogInsets(layout); auto* summary=new QLabel("正在分析当前草稿的静态引用…"); summary->setTextFormat(Qt::PlainText); summary->setWordWrap(true); summary->setObjectName("proxyRemovalSummary"); layout->addWidget(summary);
    auto* references=new QListWidget; references->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel); references->setObjectName("proxyRemovalReferences"); references->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff); references->setTextElideMode(Qt::ElideRight); layout->addWidget(references,1);
    auto* boundary=new QLabel(QString("仅分析静态定义和已保存规则；最终保存仍检查全图并由内核校验。加入草稿不会修改运行配置。")+ownDialerNote); boundary->setTextFormat(Qt::PlainText); boundary->setWordWrap(true); boundary->setObjectName("proxyRemovalBoundary"); layout->addWidget(boundary);
    auto* actions=new TaskFooter(QDialogButtonBox::Cancel); actions->button(QDialogButtonBox::Cancel)->setText("返回调整"); auto* stage=actions->addButton("加入移除草稿",QDialogButtonBox::AcceptRole); stage->setObjectName("stageProxyRemoval"); stage->setEnabled(false); layout->addWidget(actions);
    analyzing_=true; updateActions(); connect(actions,&QDialogButtonBox::rejected,dialog,&QDialog::reject); connect(dialog,&QDialog::finished,this,[this] { analyzing_=false; updateActions(); });
    connect(actions,&QDialogButtonBox::accepted,dialog,[this,dialog,summary,stage,name,kind,before] {
        const bool current=sourceCurrent();
        if (!current||before!=draft_||controller_->state().busy||controller_->state().exiting||controller_->state().readOnly) { summary->setText("来源或保存状态已变化，请返回并重新打开；当前草稿保留。"); stage->setEnabled(false); return; }
        auto entries=draft_.value(kind).toObject(); entries.remove(name); change(kind,entries);
        const auto removeKey=kind=="nodes"?"remove_nodes":"remove_groups"; auto removed=draft_.value(removeKey).toArray(); if (source_.value(kind).toObject().contains(name)&&!removed.contains(name)) removed.append(name); change(removeKey,removed);
        // 拨号链覆盖只能落在当前静态节点上：节点被移除后，它自己的覆盖与指向它的覆盖都必须一起裁剪，
        // 否则保存会被内核校验拒绝（"拨号链只能配置当前静态节点"），把可解释的删除变成难懂的失败。
        if (kind=="nodes") {
            auto dialers=draft_.value("dialers").toObject(); QStringList dropped;
            if (dialers.contains(name)) { dialers.remove(name); dropped.append(name); }
            for (auto it=dialers.begin();it!=dialers.end();) {
                if (it.value().toString()==name) { dropped.append(it.key()); it=dialers.erase(it); }
                else ++it;
            }
            change("dialers",dialers);
            if (!dropped.isEmpty()) {
                showFeedback([name,count=dropped.size()]{return QCoreApplication::translate("ProxyEdits","Removed %1 and cleared %2 dialer overrides referencing removed nodes.").arg(name).arg(count);});
            }
        }
        dialog->accept(); refresh();
    });
    const QPointer<ProxyEditorDialog> owner(this); const QPointer<QDialog> guard(dialog);
    controller_->inspectProxyImpact(id_,before,name,sourceExpected_,[owner,guard,summary,references,boundary,stage,ownDialerNote](Result result) {
        if (!owner||!guard) return;
        if (!result.ok) { summary->setText(result.error); return; }
        const int total=result.data.value("total").toInt(); const bool incomplete=result.data.value("incomplete").toBool();
        summary->setText(total?QString("发现 %1 项静态引用；请调整引用后再保存。%2").arg(total).arg(total>100?"仅显示前100项。":""):incomplete?"尚未发现可识别的静态引用；仍有未覆盖的配置。":"未发现静态引用。");
        for (const auto& value:result.data.value("references").toArray()) { const auto row=value.toObject(); const auto kind=row.value("kind").toString(); const auto text=(kind=="group"?"策略组 · ":kind=="dialer"?"节点拨号上游 · ":"规则 #")+row.value("name").toString(); auto* item=new QListWidgetItem(text,references); item->setToolTip(text); }
        if (incomplete) boundary->setText(QString("部分草稿无法解析，或含隐式包含/复杂规则/子规则/动态Provider；列表仅覆盖可识别的静态引用。最终保存仍由内核校验，运行配置保持。")+ownDialerNote);
        stage->setEnabled(true);
    }); presentTaskDialog(dialog);
}
void ProxyEditorDialog::edit(bool create) {
    if (!create&&!list()->currentItem()) return; const auto k=key(); const auto selected=create?QString():list()->currentItem()->data(Qt::UserRole).toString();
    ProxyDefinitionDraft definition;definition.kind=k;definition.name=selected;definition.creating=create;
    definition.yaml=draft_.value(k).toObject().value(selected).toString(source_.value(k).toObject().value(selected).toString());
    for(const auto& name:source_.value(k).toObject().keys())definition.existingNames.insert(name);for(const auto& name:draft_.value(k).toObject().keys())definition.existingNames.insert(name);
    if(k=="groups"){
        QSet<QString> members{"DIRECT","REJECT","REJECT-DROP","PASS","COMPATIBLE"};
        for(const auto* field:{"nodes","groups"}){const auto original=source_.value(field).toObject(),changed=draft_.value(field).toObject();const auto removed=draft_.value(QString::fromLatin1(field)=="nodes"?"remove_nodes":"remove_groups").toArray();for(auto it=original.begin();it!=original.end();++it)if(!removed.contains(it.key()))members.insert(it.key());for(auto it=changed.begin();it!=changed.end();++it)members.insert(it.key());}
        members.remove(selected);definition.members=members.values();definition.members.sort();for(const auto& value:source_.value("provider_names").toArray())definition.providers.append(value.toString());
    }
    auto* dialog=new ProxyDefinitionDialog(std::move(definition),[this]{return sourceCurrent();},[this,k](const QString& name,const QString& yaml){
        auto entries=draft_.value(k).toObject();entries[name]=yaml;change(k,entries);const auto removeKey=k=="nodes"?"remove_nodes":"remove_groups";auto removed=draft_.value(removeKey).toArray();for(int i=removed.size()-1;i>=0;--i)if(removed[i].toString()==name)removed.removeAt(i);change(removeKey,removed);refresh();
    },this);presentTaskDialog(dialog);
}
}
