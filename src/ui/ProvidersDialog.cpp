// CONTRACT owner=ui layer=ui
// invariant: source scope and version remain bound to the owning profile task
// forbidden: reading profile files in the UI or applying a candidate during refresh
// lifecycle: Controller workers return through guarded widgets; child tasks share the nearest host
// tests: ui_components
// spec: docs/design/banapig-ui-ux-program.md
#include "common/TranslationScope.h"
#include <QSignalBlocker>
#include <QCoreApplication>
#include "UiText.h"
#include "WindowUiFactories.h"
#include "ProvidersDialog.h"
#include "ProviderActionsToolbar.h"
#include "ProviderPolicyDialog.h"
#include "ProfileChangesDialog.h"
#include "CompactComboBox.h"
#include "WrapLayout.h"
#include "app/AppController.h"
#include <QDateTime>
#include <QHeaderView>
#include <QJsonArray>
#include <QLabel>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <memory>
namespace banapig {
using namespace WindowParts;
namespace {
QString providerKind(const QString& type,const QString& kind) {
    return type=="orphan"?QCoreApplication::translate("ProvidersDialog","Not referenced"):kind=="proxy-providers"?QCoreApplication::translate("ProvidersDialog","Nodes"):QCoreApplication::translate("ProvidersDialog","Rules");
}
QString providerStatus(const QString& code) {
    if(code=="inline")return QCoreApplication::translate("ProvidersDialog","Inline");
    if(code=="frozen")return QCoreApplication::translate("ProvidersDialog","Frozen");
    if(code=="missing")return QCoreApplication::translate("ProvidersDialog","Missing snapshot");
    if(code=="invalid")return QCoreApplication::translate("ProvidersDialog","Invalid snapshot");
    if(code=="declaration_mismatch")return QCoreApplication::translate("ProvidersDialog","Declaration mismatch");
    if(code=="hash_mismatch")return QCoreApplication::translate("ProvidersDialog","Hash mismatch");
    return code;
}
}

ProvidersDialog::ProvidersDialog(AppController* controller,const QString& id,const QString& kind,QWidget* parent):TaskDialog(parent),controller_(controller) {
    setTaskWindowKind(TaskWindowKind::ListEditor);
    auto* dialog=this;setAttribute(Qt::WA_DeleteOnClose);setObjectName("providersDialog");
    UiText::set(this,"windowTitle",localized("ProvidersDialog","Rule and node sources"));TaskScrolling::declareEditorOwnsScrolling(this);
    auto* content = new QVBoxLayout(dialog); WindowParts::dialogInsets(content); auto* versions=new CompactComboBox; versions->setObjectName("providerVersion");versions->setSizeAdjustPolicy(QComboBox::AdjustToContents); versions->addItem(QCoreApplication::translate("ProvidersDialog","Pending version"),false); versions->addItem(QCoreApplication::translate("ProvidersDialog","Previous version"),true); auto* selectors=new QWidget; auto* selectorRow=new WrapLayout(selectors); UiText::set(versions,"accessibleName",localized("ProvidersDialog","Source version")); selectorRow->addWidget(versions);
    scope_=new CompactComboBox; scope_->setObjectName("providerScope");scope_->setSizeAdjustPolicy(QComboBox::AdjustToContents); UiText::set(scope_,"accessibleName",localized("ProvidersDialog","Source scope")); scope_->addItem(QCoreApplication::translate("ProvidersDialog","All sources"),QString()); scope_->addItem(QCoreApplication::translate("ProvidersDialog","Rule sources"),"rule-providers"); scope_->addItem(QCoreApplication::translate("ProvidersDialog","Node sources"),"proxy-providers"); setScope(kind); selectorRow->addWidget(scope_); content->addWidget(selectors);
    auto* hint = UiText::label(localized("ProvidersDialog","Reading…")); hint->setObjectName("providersFeedback"); hint->setTextFormat(Qt::PlainText); hint->setWordWrap(true); content->addWidget(hint);
    auto* table = WindowParts::table(0, 5); table->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel); table->setObjectName("providersTable"); table->setHorizontalHeaderLabels({QCoreApplication::translate("ProvidersDialog","Name"), QCoreApplication::translate("ProvidersDialog","Category"), QCoreApplication::translate("ProvidersDialog","Entries"), QCoreApplication::translate("ProvidersDialog","Snapshot time"), QCoreApplication::translate("ProvidersDialog","Status")}); table->setSelectionBehavior(QAbstractItemView::SelectRows); table->setSelectionMode(QAbstractItemView::SingleSelection); table->setEditTriggers(QAbstractItemView::NoEditTriggers); table->verticalHeader()->hide(); styleTable(table); table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch); table->setColumnWidth(2, 58); table->setColumnWidth(3, 125); content->addWidget(table, 1);
    auto* toolbar=new ProviderActionsToolbar;
    using Action=ProviderActionsToolbar::Action;
    auto* reload=toolbar->button(Action::Reload);auto* refresh=toolbar->button(Action::Refresh);auto* policy=toolbar->button(Action::Policy);auto* all=toolbar->button(Action::All);auto* compare=toolbar->button(Action::Compare);
    auto* close=toolbar->closeButtons()->button(QDialogButtonBox::Close);content->insertWidget(content->indexOf(table),toolbar);refresh->setEnabled(false);all->setEnabled(false);

    auto waiting = std::make_shared<bool>(false); const QPointer<QTableWidget> guarded(table); const QPointer<QLabel> guardedHint(hint);
    auto load = std::make_shared<std::function<void()>>();
    *load = [this, id, guarded, guardedHint, versions] {
        if (!guarded) return;
        const bool running=versions->currentData().toBool(); versions->setEnabled(false); guarded->setProperty("providersLoaded",false);
        controller_->inspectProviders(id, [guarded, guardedHint, versions](Result result) {
            if (!guarded || !guardedHint) return;
            versions->setEnabled(true); guarded->setRowCount(0); guarded->setProperty("providersLoaded",result.ok); if (!result.ok) { UiText::set(guardedHint,"text",result.errorMessage()); return; }
            for (const auto& value : result.data.value("providers").toArray()) {
                const auto item = value.toObject();
                const int index = guarded->rowCount(); guarded->insertRow(index); const auto stamp = QDateTime::fromString(item.value("updated_utc").toString(), Qt::ISODate).toLocalTime();
                const QStringList cells{item.value("name").toString(), providerKind(item.value("type").toString(),item.value("kind").toString()), item.contains("count") ? QString::number(item.value("count").toInt()) : "—", stamp.isValid() ? stamp.toString("MM-dd HH:mm:ss") : "—", providerStatus(item.value("status").toString())};
                for (int column = 0; column < cells.size(); ++column) { auto* cell = new QTableWidgetItem(cells[column]); cell->setToolTip(item.value("source_host").toString() + "\nSHA256 " + item.value("sha256").toString() + "\n" + item.value("error").toString()); guarded->setItem(index, column, cell); }
                guarded->item(index,0)->setData(Qt::UserRole+1,item); guarded->item(index, 0)->setData(Qt::UserRole, (item.value("type") == "http"||item.value("type")=="orphan") ? item.value("id").toString() : QString());
            }
            UiText::set(guardedHint,"text",guarded->rowCount()?LocalizedText{}:localized("ProvidersDialog","This version has no matching sources"));
        },running);
    };
    const auto filter=[this,table,hint] { const auto kind=scope_->currentData().toString(); int visible=0; QStringList errors; for(int row=0;row<table->rowCount();++row) { const auto data=table->item(row,0)->data(Qt::UserRole+1).toJsonObject(); const bool hidden=!kind.isEmpty()&&data.value("kind").toString()!=kind&&data.value("type")!="orphan"; table->setRowHidden(row,hidden); if(!hidden){++visible;if(!data.value("error").toString().isEmpty())errors.append(data.value("name").toString()+": "+data.value("error").toString());} } if(table->property("providersLoaded").toBool())UiText::set(hint,"text",errors.isEmpty()?(visible?LocalizedText{}:localized("ProvidersDialog","This scope has no matching sources")):LocalizedText::literal(errors.join('\n'))); };
    auto update = [this, id, table, refresh, policy, all, reload, waiting, versions, compare] {
        const bool available = !controller_->state().busy && !controller_->state().exiting && !controller_->state().readOnly && !versions->currentData().toBool();
        const auto* selected = table->item(table->currentRow(), 0); refresh->setEnabled(available && selected && !table->isRowHidden(table->currentRow()) && selected->data(Qt::UserRole+1).toJsonObject().value("type")=="http"); policy->setEnabled(available&&selected&&!table->isRowHidden(table->currentRow())&&!selected->data(Qt::UserRole).toString().isEmpty());
        bool remote = false; for (int i = 0; i < table->rowCount(); ++i) remote |= !table->isRowHidden(i)&&table->item(i,0)->data(Qt::UserRole+1).toJsonObject().value("type")=="http"; all->setEnabled(available && remote); reload->setEnabled(!*waiting); bool pending=false; for (const auto& profile:controller_->profiles()) if (profile.id==id) pending=!profile.candidate.isEmpty()&&profile.candidate!=profile.active; compare->setEnabled(pending&&!controller_->state().busy&&!controller_->state().exiting);
    };
    connect(table, &QTableWidget::itemSelectionChanged, dialog, update);
    connect(scope_,&QComboBox::currentIndexChanged,dialog,[filter,update] {filter();update();});
    connect(table->model(),&QAbstractItemModel::rowsInserted,dialog,[dialog,filter,update] {QTimer::singleShot(0,dialog,[filter,update]{filter();update();});});
    connect(controller_, &AppController::stateChanged, dialog, update);
    connect(reload, &QPushButton::clicked, dialog, [load] { (*load)(); });
    connect(policy,&QPushButton::clicked,dialog,[this,id,table,dialog,load] { const auto* item=table->item(table->currentRow(),0); if (!item||item->data(Qt::UserRole).toString().isEmpty()) return; auto* editor=new ProviderPolicyDialog(controller_,id,item->data(Qt::UserRole+1).toJsonObject(),dialog); connect(editor,&QDialog::accepted,dialog,[load] { (*load)(); }); presentTaskDialog(editor); });
    connect(refresh, &QPushButton::clicked, dialog, [this, id, table, waiting] { const auto* selected = table->item(table->currentRow(), 0); if (!selected) return; *waiting = true; controller_->refreshProviders(id, selected->data(Qt::UserRole).toString()); });
    connect(all, &QPushButton::clicked, dialog, [this, id, waiting] { const auto kind=scope_->currentData().toString(); *waiting = true; controller_->refreshProviders(id, kind.isEmpty() ? "*" : "kind:" + kind); });
    connect(controller_, &AppController::operationFinished, dialog, [waiting, guardedHint, load, update](bool ok, const QString& message) { if (!*waiting) return; *waiting = false; if (guardedHint) UiText::set(guardedHint,"text",ok?localized("ProvidersDialog","The update is ready; review the changes and apply it."):LocalizedText::literal(message)); (*load)(); update(); });
    connect(versions,&QComboBox::currentIndexChanged,dialog,[load,update] { update(); (*load)(); }); connect(compare,&QPushButton::clicked,dialog,[this,id,dialog] { presentTaskDialog(ProfileChangesDialog::create(controller_,id,dialog)); }); connect(controller_,&AppController::profilesChanged,dialog,update);
    connect(close, &QPushButton::clicked, dialog, &QDialog::close);
    auto* language=new TranslationScope(this);language->bind(this,[this,versions,table,filter] {
        const QSignalBlocker versionBlock(versions),scopeBlock(scope_);
        versions->setItemText(0,QCoreApplication::translate("ProvidersDialog","Pending version"));versions->setItemText(1,QCoreApplication::translate("ProvidersDialog","Previous version"));
        scope_->setItemText(0,QCoreApplication::translate("ProvidersDialog","All sources"));scope_->setItemText(1,QCoreApplication::translate("ProvidersDialog","Rule sources"));scope_->setItemText(2,QCoreApplication::translate("ProvidersDialog","Node sources"));
        table->setHorizontalHeaderLabels({QCoreApplication::translate("ProvidersDialog","Name"),QCoreApplication::translate("ProvidersDialog","Category"),QCoreApplication::translate("ProvidersDialog","Entries"),QCoreApplication::translate("ProvidersDialog","Snapshot time"),QCoreApplication::translate("ProvidersDialog","Status")});
        for(int row=0;row<table->rowCount();++row){const auto item=table->item(row,0)->data(Qt::UserRole+1).toJsonObject();table->item(row,1)->setText(providerKind(item.value("type").toString(),item.value("kind").toString()));table->item(row,4)->setText(providerStatus(item.value("status").toString()));}
        filter();
    });
    // The embedded table becomes visible after TaskWorkspace switches panels.
    QTimer::singleShot(0, dialog, [load] { (*load)(); }); update();
}
void ProvidersDialog::setScope(const QString& kind) { scope_->setCurrentIndex(qMax(0,scope_->findData(kind))); }
}
