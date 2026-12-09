#include "TaskFooter.h"
#include <QAbstractItemView>
#include "WindowUiFactories.h"
#include "app/AppController.h"
#include "TaskWorkspace.h"
#include "TaskDialog.h"
#include "DialogDraftGuard.h"
#include "RuleOverlayDialog.h"
#include "RuleCellDelegate.h"
#include "UiTheme.h"
#include "ProviderDefinitionDialog.h"
#include "domain/ProviderEdits.h"
#include <algorithm>
#include <QUrl>
#include <QEvent>
#include <QColor>
#include <QComboBox>
#include <QDialogButtonBox>
#include "RuleBuilderPanel.h"
#include "RuleResultsToolbar.h"
#include "WrapLayout.h"
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSet>
#include <QSignalBlocker>
#include <QSplitter>
#include <QStyle>
#include <QTableWidget>
#include <QStackedWidget>
#include <QVBoxLayout>

namespace banapig {
// P2.1：RuleOverlayDialog 是分流规则的唯一写入口（入口只有订阅卡右键「编辑分流规则…」，
// 连接详情也只是预填同一覆盖层）。规则页只读。写入沿用 expected_ 快照保护：
// 打开时记录 overlay 期望（candidate/active/prepend/append/disabled/provider_edits），
// 保存时由 Controller 比对；期间任何其他窗口先写入都会以「其他窗口」冲突被拒绝，
// 本窗口保留草稿并显示原因，绝不会把旧快照覆盖到新版本上。
RuleOverlayDialog::RuleOverlayDialog(AppController* controller, const QString& profileId, QWidget* parent,const QJsonObject& draft) : TaskDialog(parent), controller_(controller), id_(profileId) {
    setTaskWindowKind(TaskWindowKind::ListEditor);
    setAttribute(Qt::WA_DeleteOnClose); setObjectName("ruleOverlayDialog"); setWindowTitle(tr("Routing rules")); setAccessibleName(tr("Routing rule editor")); Profile profile; for (const auto& item : controller_->profiles()) if (item.id == id_) profile = item; savedDisabled_ = profile.disabledRules;
    savedPrepend_=profile.customRules; savedAppend_=profile.appendRules; expected_=RuleDraft::snapshot(profile); setWindowTitle(tr("Routing rules · ")+profile.name);
    if (draft.contains("expected")) expected_=draft.value("expected").toObject();
    providerEdits_=savedProviderEdits_=profile.ruleProviderEdits;
    auto initial=profile.customRules; if (draft.value("prepend").isArray()&&draft.value("prepend").toArray().size()<=256) { initial.clear(); for (const auto& rule:draft.value("prepend").toArray()) initial.append(rule.toString()); }
    auto* layout = new QVBoxLayout(this); WindowParts::dialogInsets(layout); TaskScrolling::declareEditorOwnsScrolling(this);
    if (draft.value("contextNote").isString()) { auto* origin=new QLabel(draft.value("contextNote").toString().left(512)); origin->setObjectName("ruleDraftOrigin"); origin->setTextFormat(Qt::PlainText); origin->setWordWrap(true); layout->addWidget(origin); }
    auto* body = new QSplitter(Qt::Horizontal,this); body->setObjectName("ruleEditorSplit"); body->setChildrenCollapsible(false);
    auto* entry = new RuleBuilderPanel(body);
    auto* type=entry->type; auto* value=entry->value; auto* target=entry->target;
    value_=value; auto* addFirst=entry->prepend; auto* addLast=entry->append;
    auto* results = new QWidget(body); results->setObjectName("ruleResultsPanel"); results->setMinimumWidth(UiTheme::DrawerLabelMinWidth*3);
    auto* resultsLayout = new QVBoxLayout(results); resultsLayout->setContentsMargins(0,0,0,0);
    auto* toolbar=new RuleResultsToolbar(results); resultsLayout->addWidget(toolbar);
    auto* search=toolbar->search; auto* scope=toolbar->scope;
    tables_ = new QStackedWidget; tables_->setObjectName("ruleTables"); prepend_ = editableTable("prependRulesTable",initial); source_ = WindowParts::table(0,3); source_->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel); source_->setObjectName("sourceRulesTable"); source_->setHorizontalHeaderLabels({tr("Keep"),tr("Source rule"),tr("Status")}); source_->verticalHeader()->hide(); source_->setEditTriggers(QAbstractItemView::NoEditTriggers); source_->setColumnWidth(0,50); source_->setColumnWidth(2,95); source_->horizontalHeader()->setSectionResizeMode(1,QHeaderView::Stretch); append_ = editableTable("appendRulesTable",profile.appendRules);
    tables_->addWidget(prepend_); tables_->addWidget(source_); tables_->addWidget(append_); resultsLayout->addWidget(tables_,1);
    providerDefinitions_=WindowParts::table(0,4); providerDefinitions_->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel); providerDefinitions_->setObjectName("ruleProviderDefinitions"); providerDefinitions_->setHorizontalHeaderLabels({tr("Rule set name"),tr("Declaration"),tr("Behavior / format"),tr("Visible references")}); providerDefinitions_->setEditTriggers(QAbstractItemView::NoEditTriggers); providerDefinitions_->setSelectionBehavior(QAbstractItemView::SelectRows); providerDefinitions_->setSelectionMode(QAbstractItemView::SingleSelection); providerDefinitions_->verticalHeader()->hide(); providerDefinitions_->horizontalHeader()->setSectionResizeMode(0,QHeaderView::Stretch); providerDefinitions_->setColumnWidth(1,105); providerDefinitions_->setColumnWidth(2,145); providerDefinitions_->setColumnWidth(3,90); providerDefinitions_->setShowGrid(false); tables_->addWidget(providerDefinitions_);
    auto* providerBar=new QWidget(results); auto* providerRow=new WrapLayout(providerBar); auto* addProvider = WindowParts::button(tr("Add remote rule set…")); addProvider->setObjectName("addRuleProvider"); auto* editProvider = WindowParts::button(tr("Edit declaration…")); editProvider->setObjectName("editRuleProvider"); auto* removeProvider = WindowParts::button(tr("Remove declaration")); removeProvider->setObjectName("removeRuleProvider"); auto* resetProvider = WindowParts::button(tr("Restore subscription declaration")); resetProvider->setObjectName("resetRuleProvider"); providerActions_={addProvider,editProvider,removeProvider,resetProvider}; for (auto* control:providerActions_) { providerRow->addWidget(control); control->hide(); } resultsLayout->addWidget(providerBar); providerBar->hide();
    connect(providerDefinitions_,&QTableWidget::itemSelectionChanged,this,[this] { updateSave(); });
    connect(addProvider,&QPushButton::clicked,this,[this] { editProviderDefinition(true); }); connect(editProvider,&QPushButton::clicked,this,[this] { editProviderDefinition(false); });
    connect(removeProvider,&QPushButton::clicked,this,[this] { const auto* item=providerDefinitions_->item(providerDefinitions_->currentRow(),0); if (!item) return; const auto name=item->data(Qt::UserRole).toString(); if (sourceProviderDefinitions_.contains(name)) providerEdits_[name]=QJsonValue(QJsonValue::Null); else providerEdits_.remove(name); operationError_.clear(); rebuildProviderDefinitions(); updateSave(); });
    connect(resetProvider,&QPushButton::clicked,this,[this] { const auto* item=providerDefinitions_->item(providerDefinitions_->currentRow(),0); if (!item) return; providerEdits_.remove(item->data(Qt::UserRole).toString()); operationError_.clear(); rebuildProviderDefinitions(); updateSave(); });
    auto* ruleBar=new QWidget(results); auto* row = new WrapLayout(ruleBar); auto* add = WindowParts::button(tr("Add blank row")); add->setObjectName("addOverlayRule"); row->addWidget(add); auto* remove = WindowParts::button(tr("Delete")); row->addWidget(remove); auto* up = WindowParts::button(tr("Move up")); row->addWidget(up); auto* down = WindowParts::button(tr("Move down")); row->addWidget(down); resultsLayout->addWidget(ruleBar);
    body->addWidget(entry); body->addWidget(results); body->setStretchFactor(1,1); body->setSizes({UiTheme::DrawerLabelMinWidth*2+UiTheme::ControlHeight,UiTheme::TaskContentMaxWidth-UiTheme::DrawerLabelMinWidth*2-UiTheme::ControlHeight}); layout->addWidget(body,1);
    hint_ = new QLabel(tr("Reading rule source…")); hint_->setObjectName("ruleOverlayHint"); hint_->setTextFormat(Qt::PlainText); hint_->setWordWrap(true);
    // P5 错误语义色：校验错误/写入失败用既有 QSS 状态色（QLabel[cardState][tone]），
    // 与配置卡同一套 token；正常说明保持次级文字。
    hint_->setProperty("cardState",true);
    layout->addWidget(hint_);
    auto* actions = new TaskFooter(QDialogButtonBox::Save|QDialogButtonBox::Cancel); save_ = actions->button(QDialogButtonBox::Save); actions->setActionText(QDialogButtonBox::Save,tr("Save rules")); save_->setObjectName("saveRuleOverlay"); save_->setEnabled(false); actions->setActionText(QDialogButtonBox::Cancel,tr("Cancel")); layout->addWidget(actions);
    retranslate_=[this,name=profile.name,add,remove,up,down,addProvider,editProvider,removeProvider,resetProvider,actions] {
        setWindowTitle(tr("Routing rules · ")+name); setAccessibleName(tr("Routing rule editor"));
        for(auto* table:{prepend_,append_}) { const QSignalBlocker block(table); table->setHorizontalHeaderLabels({tr("Type"),tr("Match"),tr("Target policy"),tr("Options")}); table->viewport()->update(); }
        source_->setHorizontalHeaderLabels({tr("Keep"),tr("Source rule"),tr("Status")});
        providerDefinitions_->setHorizontalHeaderLabels({tr("Rule set name"),tr("Declaration"),tr("Behavior / format"),tr("Visible references")});
        add->setText(tr("Add blank row")); remove->setText(tr("Delete")); up->setText(tr("Move up")); down->setText(tr("Move down"));
        addProvider->setText(tr("Add remote rule set…")); editProvider->setText(tr("Edit declaration…")); removeProvider->setText(tr("Remove declaration")); resetProvider->setText(tr("Restore subscription declaration"));
        actions->setActionText(QDialogButtonBox::Save,tr("Save rules")); actions->setActionText(QDialogButtonBox::Cancel,tr("Cancel"));
        // Source rows retain their stable status key, never infer it from translated text.
        for(int row=0;row<source_->rowCount();++row) if(auto* status=source_->item(row,2)) status->setText(tr(status->data(Qt::UserRole).toByteArray().constData()));
        if(loaded_) {
            sourceHint_=tr("Source rules: %1%2").arg(sourceRuleCount_).arg(sourceRuleCount_>5000?tr(" · showing the first 5000"):"");
            hint_->setToolTip(tr("Up to 256 added rules and 256 disabled rules. Available rule sets:\n%1").arg(providers_.isEmpty()?tr("None"):providers_.join('\n')));
            // Do not rebuild delegates here: an open cell editor may own an uncommitted draft.
            for(int row=0;row<providerDefinitions_->rowCount();++row) {
                const auto name=providerDefinitions_->item(row,0)->data(Qt::UserRole).toString();
                const bool local=providerEdits_.contains(name),removed=local&&providerEdits_.value(name).isNull();
                providerDefinitions_->item(row,1)->setText(removed?tr("Removed"):local?sourceProviderDefinitions_.contains(name)?tr("Local override"):tr("Added locally"):tr("From subscription"));
                providerDefinitions_->item(row,3)->setToolTip(tr("Only visible RULE-SET references are counted; the core validates all references"));
            }
            updateSave();
        } else hint_->setText(tr("Reading rule source…"));
    };
    mutations_ = {prepend_,source_,append_,add,remove,up,down,save_,addFirst,addLast};
    mutations_.append(providerDefinitions_); mutations_.append(providerActions_);
    // 键盘契约：只有「保存规则」是 Enter 默认动作；行内按钮在 QDialog 里默认 autoDefault，
    // 焦点在表格/下拉时回车会误触删除/上移。输入框里的回车另显式绑到「添加前置规则」。
    for (auto* control:mutations_) if (auto* button=qobject_cast<QPushButton*>(control)) button->setAutoDefault(false);
    save_->setAutoDefault(true);
    connect(value,&QLineEdit::returnPressed,addFirst,&QPushButton::click);
    for (auto* control:mutations_) control->setEnabled(false);
    const auto selected = [this] { return tables_->currentIndex() == 0 ? prepend_ : tables_->currentIndex() == 2 ? append_ : nullptr; };
    const auto appendFromForm=[this,type,value,target,entry,scope](QTableWidget* table,int tab) {
        if (!loaded_ || saving_ || prepend_->rowCount()+append_->rowCount()>=256) return;
        // Display labels are localized; only stable protocol codes may enter the rule draft.
        const QStringList fields{type->currentData().toString(),value->text().trimmed(),target->currentData().toString(),QString()};
        const auto definition=RuleDraft::compose(fields);
        const auto checked=RuleDraft::check({definition},QSet<QString>(targets_.begin(),targets_.end()),QSet<QString>(providers_.begin(),providers_.end()),true,"new_rule");
        if (!checked.ok) { entry->setError(checked.error); value->setFocus(); return; }
        entry->setError({}); appendRule(table,definition); scope->setCurrentIndex(tab);
        table->setCurrentCell(table->rowCount()-1,1); table->scrollToBottom(); value->clear(); value->setFocus();
    };
    connect(addFirst,&QPushButton::clicked,this,[appendFromForm,this] { appendFromForm(prepend_,0); });
    connect(addLast,&QPushButton::clicked,this,[appendFromForm,this] { appendFromForm(append_,2); });
    const auto filterRules=[this,search] {
        const auto query=search->text().trimmed();
        for (auto* table:{prepend_,source_,append_,providerDefinitions_})
            for (int row=0;row<table->rowCount();++row) {
                bool match=query.isEmpty();
                for (int column=0;!match&&column<table->columnCount();++column)
                    match=table->item(row,column)&&table->item(row,column)->text().contains(query,Qt::CaseInsensitive);
                table->setRowHidden(row,!match);
            }
    };
    connect(search,&QLineEdit::textChanged,this,filterRules);
    connect(add,&QPushButton::clicked,this,[this,selected] { auto* table = selected(); if (!table || table->rowCount()+((table==prepend_)?append_:prepend_)->rowCount()>=256) return; appendRule(table,"DOMAIN-SUFFIX,example.com,DIRECT"); table->setCurrentCell(table->rowCount()-1,1); });
    connect(remove,&QPushButton::clicked,this,[selected] { if (auto* table=selected(); table && table->currentRow()>=0) table->removeRow(table->currentRow()); }); connect(up,&QPushButton::clicked,this,[this,selected] { if (auto* table=selected()) moveRow(table,-1); }); connect(down,&QPushButton::clicked,this,[this,selected] { if (auto* table=selected()) moveRow(table,1); });
    connect(scope,&QComboBox::currentIndexChanged,this,[this,add,remove,up,down,filterRules,ruleBar,providerBar](int index) { tables_->setCurrentIndex(index); ruleBar->setVisible(index==0||index==2); providerBar->setVisible(index==3); for (auto* control : {add,remove,up,down}) { control->setVisible(index==0||index==2); control->setEnabled(loaded_&&!saving_); } for (auto* control:providerActions_) control->setVisible(index==3); if (index==3) rebuildProviderDefinitions(); filterRules(); updateSave(); });
    connect(source_,&QTableWidget::itemChanged,this,[this](QTableWidgetItem* item) { if (item->column()!=0) return; operationError_.clear(); const QSignalBlocker block(source_); const auto rule=source_->item(item->row(),1)->text(); for (int row=0;row<source_->rowCount();++row) if (source_->item(row,1)->text()==rule) source_->item(row,0)->setCheckState(item->checkState()); updateSave(); });
    for (auto* table : {prepend_,append_}) { connect(table,&QTableWidget::itemChanged,this,[this] { operationError_.clear(); updateSave(); }); connect(table->model(),&QAbstractItemModel::rowsInserted,this,[this] { operationError_.clear(); updateSave(); }); connect(table->model(),&QAbstractItemModel::rowsRemoved,this,[this] { operationError_.clear(); updateSave(); }); }
    connect(controller_,&AppController::stateChanged,this,[this] { updateSave(); });
    connect(actions,&QDialogButtonBox::rejected,this,&QDialog::reject);
    connect(actions,&QDialogButtonBox::accepted,this,[this] { if (!loaded_ || saving_) return; QStringList disabled; for (int row=0;row<source_->rowCount();++row) if (source_->item(row,0)->checkState()==Qt::Unchecked) disabled.append(source_->item(row,1)->text()); disabled.removeDuplicates(); saving_ = true; for (auto* control : mutations_) control->setEnabled(false); controller_->updateRuleDefinitions(id_,rules(prepend_),rules(append_),disabled,providerEdits_,expected_); });
    connect(controller_,&AppController::operationFinished,this,[this](bool ok,const QString& message) { if (!saving_) return; saving_ = false; if (ok) accept(); else { for (auto* control : mutations_) control->setEnabled(true); operationError_=message; updateSave(); } });
    const QPointer<RuleOverlayDialog> guard(this);
    controller_->inspectRuleSource(id_,[guard,target,filterRules](Result result) {
        if (!guard) return; if (!result.ok) { guard->setHint(result.error,QStringLiteral("error")); return; }
        const QSignalBlocker block(guard->source_); QSet<QString> present;
        const auto add = [&](const QString& rule, bool stale) { const int row = guard->source_->rowCount(); guard->source_->insertRow(row); auto* keep=new QTableWidgetItem; keep->setFlags(Qt::ItemIsEnabled | (rule.size()<=1024?Qt::ItemIsUserCheckable:Qt::NoItemFlags)); keep->setCheckState(guard->savedDisabled_.contains(rule)?Qt::Unchecked:Qt::Checked); guard->source_->setItem(row,0,keep); guard->source_->setItem(row,1,new QTableWidgetItem(rule)); const char* status=stale?QT_TR_NOOP("Not in current source"):rule.size()>1024?QT_TR_NOOP("Too long to edit"):QT_TR_NOOP("Subscription"); auto* statusItem=new QTableWidgetItem(tr(status)); statusItem->setData(Qt::UserRole,QByteArray(status)); guard->source_->setItem(row,2,statusItem); };
        for (const auto& value : result.data.value("rules").toArray()) { const auto rule=value.toString(); present.insert(rule); add(rule,false); }
        for (const auto& rule : guard->savedDisabled_) if (!present.contains(rule)) add(rule,true);
        QStringList names; for (const auto& value : result.data.value("rule_providers").toArray()) names.append(value.toString());
        guard->sourceProviderDefinitions_=result.data.value("source_provider_definitions").toObject();
        guard->sourceRuleCount_=result.data.value("total").toInt();
        guard->providers_=names; for (const auto& value:result.data.value("targets").toArray()) guard->targets_.append(value.toString());
        target->clear();for(const auto& policy:guard->targets_)target->addItem(RuleDraft::policyLabel(policy),policy);target->setCurrentIndex(target->findData("DIRECT"));
        guard->loaded_=true; for (auto* control:guard->mutations_) control->setEnabled(true); guard->rebuildProviderDefinitions(); filterRules(); guard->updateSave();
    });
    DialogDraftGuard::protect(this,[this] { if (!loaded_) return false; QSet<QString> disabled,original(savedDisabled_.begin(),savedDisabled_.end()); for (int row=0;row<source_->rowCount();++row) if (source_->item(row,0)->checkState()==Qt::Unchecked) disabled.insert(source_->item(row,1)->text()); return rules(prepend_)!=savedPrepend_ || rules(append_)!=savedAppend_ || disabled!=original || providerEdits_!=savedProviderEdits_; },[this] { return saving_; });
}
void RuleOverlayDialog::showEvent(QShowEvent* event) {
    TaskDialog::showEvent(event);
    // 初始焦点：打开即可输入规则内容，Tab 再依次到类型/策略/列表；不覆盖用户之后移动的焦点。
    if (focusPlaced_) return;
    focusPlaced_=true;
    value_->setFocus(Qt::OtherFocusReason);
}
void RuleOverlayDialog::changeEvent(QEvent* event) {
    TaskDialog::changeEvent(event);
    if(event->type()==QEvent::LanguageChange&&retranslate_) retranslate_();
}
void RuleOverlayDialog::rebuildProviderDefinitions() {
    auto effective=sourceProviderDefinitions_; for (auto it=providerEdits_.begin();it!=providerEdits_.end();++it) { if (it.value().isNull()) effective.remove(it.key()); else effective[it.key()]=it.value(); } providers_=effective.keys();
    sourceHint_=tr("Source rules: %1%2").arg(sourceRuleCount_).arg(sourceRuleCount_>5000?tr(" · showing the first 5000"):""); hint_->setToolTip(tr("Up to 256 added rules and 256 disabled rules. Available rule sets:\n%1").arg(providers_.isEmpty()?tr("None"):providers_.join('\n')));
    for (auto* table:{prepend_,append_}) for (int column=0;column<4;++column) { auto* previous=table->itemDelegateForColumn(column); table->setItemDelegateForColumn(column,new RuleCellDelegate(column,targets_,providers_,table)); if (previous&&previous->parent()==table&&previous!=table->itemDelegate()) previous->deleteLater(); }
    const auto* selected=providerDefinitions_->item(providerDefinitions_->currentRow(),0); const auto selectedName=selected?selected->data(Qt::UserRole).toString():QString(); QSet<QString> all; for (auto it=sourceProviderDefinitions_.begin();it!=sourceProviderDefinitions_.end();++it) all.insert(it.key()); for (auto it=providerEdits_.begin();it!=providerEdits_.end();++it) all.insert(it.key()); auto names=all.values(); std::sort(names.begin(),names.end());
    QHash<QString,int> uses; const auto count=[&uses](const QString& text) { const auto parts=text.split(','); if (parts.value(0)=="RULE-SET") ++uses[parts.value(1)]; }; for (const auto& text:rules(prepend_)+rules(append_)) count(text); for (int row=0;row<source_->rowCount();++row) if (source_->item(row,0)->checkState()==Qt::Checked) count(source_->item(row,1)->text());
    const QSignalBlocker block(providerDefinitions_); providerDefinitions_->setRowCount(names.size()); for (int row=0;row<names.size();++row) { const auto name=names[row]; const bool local=providerEdits_.contains(name),removed=local&&providerEdits_.value(name).isNull(); const auto definition=local&&!removed?providerEdits_.value(name).toObject():sourceProviderDefinitions_.value(name).toObject(); const QStringList cells{name,removed?tr("Removed"):local?sourceProviderDefinitions_.contains(name)?tr("Local override"):tr("Added locally"):tr("From subscription"),definition.value("behavior").toString()+" / "+definition.value("format").toString("yaml"),QString::number(uses.value(name))}; for (int column=0;column<4;++column) { auto* item=new QTableWidgetItem(cells[column]); item->setData(Qt::UserRole,name); item->setToolTip(column==3?tr("Only visible RULE-SET references are counted; the core validates all references"):QString()); providerDefinitions_->setItem(row,column,item); } if (name==selectedName) providerDefinitions_->setCurrentCell(row,0); } if (providerDefinitions_->currentRow()<0&&providerDefinitions_->rowCount()) providerDefinitions_->setCurrentCell(0,0);
}
void RuleOverlayDialog::editProviderDefinition(bool adding) {
    if (!loaded_||saving_||controller_->state().busy) return; QString name; QJsonObject initial;
    if (!adding) { const auto* item=providerDefinitions_->item(providerDefinitions_->currentRow(),0); if (!item) return; name=item->data(Qt::UserRole).toString(); initial=providerEdits_.value(name).isObject()?providerEdits_.value(name).toObject():sourceProviderDefinitions_.value(name).toObject(); }
    QSet<QString> occupied; for (auto it=sourceProviderDefinitions_.begin();it!=sourceProviderDefinitions_.end();++it) occupied.insert(it.key()); for (auto it=providerEdits_.begin();it!=providerEdits_.end();++it) occupied.insert(it.key());
    auto* dialog=new ProviderDefinitionDialog(name,initial,occupied,targets_,prepend_->rowCount()+append_->rowCount()<256,this); connect(dialog,&QDialog::accepted,this,[this,dialog] { auto next=providerEdits_; next[dialog->providerName()]=dialog->definition(); const auto valid=validateRuleProviderEdits(next); if (!valid.ok) { operationError_=valid.error; updateSave(); return; } providerEdits_=next; operationError_.clear(); if (dialog->addReference()) appendRule(prepend_,"RULE-SET,"+dialog->providerName()+','+dialog->target()); rebuildProviderDefinitions(); updateSave(); }); presentTaskDialog(dialog);
}
QTableWidget* RuleOverlayDialog::editableTable(const QString& name, const QStringList& definitions) {
    auto* table=WindowParts::table(0,4); table->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel); table->setObjectName(name); table->setHorizontalHeaderLabels({tr("Type"),tr("Match"),tr("Target policy"),tr("Options")}); table->verticalHeader()->hide(); table->setSelectionBehavior(QAbstractItemView::SelectRows); table->setSelectionMode(QAbstractItemView::SingleSelection); table->horizontalHeader()->setSectionResizeMode(1,QHeaderView::Stretch); table->setColumnWidth(0,145); table->setColumnWidth(2,120); table->setColumnWidth(3,95); for (const auto& rule : definitions) appendRule(table,rule); return table;
}
void RuleOverlayDialog::appendRule(QTableWidget* table, const QString& definition) {
    const auto cells=RuleDraft::fields(definition); const int row=table->rowCount(); table->insertRow(row); for (int column=0;column<4;++column) table->setItem(row,column,new QTableWidgetItem(cells[column]));
}
QStringList RuleOverlayDialog::rules(QTableWidget* table) const {
    QStringList result; for (int row=0;row<table->rowCount();++row) { QStringList cells; for (int column=0;column<4;++column) cells.append(table->item(row,column)?table->item(row,column)->text().trimmed():QString()); result.append(RuleDraft::compose(cells)); } return result;
}
void RuleOverlayDialog::moveRow(QTableWidget* table, int delta) {
    const int source=table->currentRow(), target=source+delta; if (source<0 || target<0 || target>=table->rowCount() || saving_) return; for (int column=0;column<4;++column) { auto* first=table->takeItem(source,column); auto* second=table->takeItem(target,column); table->setItem(source,column,second); table->setItem(target,column,first); } table->setCurrentCell(target,0); updateSave();
}
void RuleOverlayDialog::setHint(const QString& text,const QString& tone) {
    hint_->setText(text);
    if (hint_->property("tone").toString()==tone) return;
    hint_->setProperty("tone",tone);
    hint_->style()->unpolish(hint_);
    hint_->style()->polish(hint_);
}
void RuleOverlayDialog::updateSave() {
    if (!loaded_ || saving_ || controller_->state().busy || controller_->state().readOnly || controller_->state().exiting) { save_->setEnabled(false); return; }
    if (prepend_->rowCount()+append_->rowCount()>256) { setHint(tr("Prepend and append rules are limited to 256 in total"),QStringLiteral("error")); save_->setEnabled(false); return; }
    for (int i=0;i<providerActions_.size();++i) providerActions_[i]->setEnabled(i==0||providerDefinitions_->currentRow()>=0);
    const QSet<QString> targets(targets_.begin(),targets_.end()),providers(providers_.begin(),providers_.end());
    Result first; for (auto* table:{prepend_,append_}) { const auto checked=RuleDraft::check(rules(table),targets,providers,true,table==prepend_?"custom_rules":"append_rules"); const QSignalBlocker block(table); for (int row=0;row<table->rowCount();++row) for (int column=0;column<4;++column) { auto* cell=table->item(row,column); if (!cell) continue; const bool error=!checked.ok&&row==checked.data.value("row").toInt()-1&&column==checked.data.value("column").toInt(); QColor background(UiTheme::Error); background.setAlpha(error?25:0); cell->setBackground(error?QBrush(background):QBrush()); cell->setToolTip(error?checked.error:QString()); } if (!checked.ok&&first.ok) first=checked; }
    if (!first.ok) { setHint(first.error,QStringLiteral("error")); save_->setEnabled(false); return; }
    setHint(operationError_.isEmpty()?sourceHint_:operationError_,operationError_.isEmpty()?QString():QStringLiteral("error"));
    QSet<QString> disabled, original(savedDisabled_.begin(),savedDisabled_.end()); for (int row=0;row<source_->rowCount();++row) if (source_->item(row,0) && source_->item(row,1) && source_->item(row,0)->checkState()==Qt::Unchecked) disabled.insert(source_->item(row,1)->text());
    save_->setEnabled(rules(prepend_)!=savedPrepend_ || rules(append_)!=savedAppend_ || disabled!=original || providerEdits_!=savedProviderEdits_);
}
}
