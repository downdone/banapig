#include "WindowUiFactories.h"
// CONTRACT owner=ui layer=ui
// invariant: source scope and version remain bound to the owning profile task
// forbidden: reading profile files in the UI or applying a candidate during refresh
// lifecycle: Controller workers return through guarded widgets; child tasks share the nearest host
// tests: ui_components
// spec: docs/design/banapig-ui-ux-program.md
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
ProvidersDialog::ProvidersDialog(AppController* controller,const QString& id,const QString& kind,QWidget* parent):TaskDialog(parent),controller_(controller) {
    setTaskWindowKind(TaskWindowKind::ListEditor);
    auto* dialog=this;setAttribute(Qt::WA_DeleteOnClose);setObjectName("providersDialog");
    setWindowTitle("规则源与节点源");TaskScrolling::declareEditorOwnsScrolling(this);
    auto* content = new QVBoxLayout(dialog); WindowParts::dialogInsets(content); auto* versions=new CompactComboBox; versions->setObjectName("providerVersion"); versions->addItem("待使用版本",false); versions->addItem("上次使用版本",true); auto* selectors=new QWidget; auto* selectorRow=new WrapLayout(selectors); versions->setAccessibleName("来源版本"); selectorRow->addWidget(versions);
    scope_=new CompactComboBox; scope_->setObjectName("providerScope"); scope_->setAccessibleName("来源范围"); scope_->addItem("全部来源",QString()); scope_->addItem("规则源","rule-providers"); scope_->addItem("节点源","proxy-providers"); setScope(kind); selectorRow->addWidget(scope_); content->addWidget(selectors);
    auto* hint = new QLabel("正在读取…"); hint->setObjectName("providersFeedback"); hint->setTextFormat(Qt::PlainText); hint->setWordWrap(true); content->addWidget(hint);
    auto* table = WindowParts::table(0, 5); table->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel); table->setObjectName("providersTable"); table->setHorizontalHeaderLabels({"名称", "类别", "条目", "快照时间", "状态"}); table->setSelectionBehavior(QAbstractItemView::SelectRows); table->setSelectionMode(QAbstractItemView::SingleSelection); table->setEditTriggers(QAbstractItemView::NoEditTriggers); table->verticalHeader()->hide(); styleTable(table); table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch); table->setColumnWidth(2, 58); table->setColumnWidth(3, 125); content->addWidget(table, 1);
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
            versions->setEnabled(true); guarded->setRowCount(0); guarded->setProperty("providersLoaded",result.ok); if (!result.ok) { guardedHint->setText(result.error); return; }
            for (const auto& value : result.data.value("providers").toArray()) {
                const auto item = value.toObject();
                const int index = guarded->rowCount(); guarded->insertRow(index); const auto stamp = QDateTime::fromString(item.value("updated_utc").toString(), Qt::ISODate).toLocalTime();
                const QStringList cells{item.value("name").toString(), item.value("type")=="orphan"?"未引用":item.value("kind") == "proxy-providers" ? "节点" : "规则", item.contains("count") ? QString::number(item.value("count").toInt()) : "—", stamp.isValid() ? stamp.toString("MM-dd HH:mm:ss") : "—", item.value("status").toString()};
                for (int column = 0; column < cells.size(); ++column) { auto* cell = new QTableWidgetItem(cells[column]); cell->setToolTip(item.value("source_host").toString() + "\nSHA256 " + item.value("sha256").toString() + "\n" + item.value("error").toString()); guarded->setItem(index, column, cell); }
                guarded->item(index,0)->setData(Qt::UserRole+1,item); guarded->item(index, 0)->setData(Qt::UserRole, (item.value("type") == "http"||item.value("type")=="orphan") ? item.value("id").toString() : QString());
            }
            guardedHint->setText(guarded->rowCount() ? "" : "此版本没有对应来源");
        },running);
    };
    const auto filter=[this,table,hint] { const auto kind=scope_->currentData().toString(); int visible=0; QStringList errors; for(int row=0;row<table->rowCount();++row) { const auto data=table->item(row,0)->data(Qt::UserRole+1).toJsonObject(); const bool hidden=!kind.isEmpty()&&data.value("kind").toString()!=kind&&data.value("type")!="orphan"; table->setRowHidden(row,hidden); if(!hidden){++visible;if(!data.value("error").toString().isEmpty())errors.append(data.value("name").toString()+"："+data.value("error").toString());} } if(table->property("providersLoaded").toBool())hint->setText(errors.isEmpty()?(visible?QString():QString("此范围没有对应来源")):errors.join('\n')); };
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
    connect(controller_, &AppController::operationFinished, dialog, [waiting, guardedHint, load, update](bool ok, const QString& message) { if (!*waiting) return; *waiting = false; if (guardedHint) guardedHint->setText(ok ? "更新已就绪，可查看变化并应用。" : message); (*load)(); update(); });
    connect(versions,&QComboBox::currentIndexChanged,dialog,[load,update] { update(); (*load)(); }); connect(compare,&QPushButton::clicked,dialog,[this,id,dialog] { presentTaskDialog(new ProfileChangesDialog(controller_,id,dialog)); }); connect(controller_,&AppController::profilesChanged,dialog,update);
    connect(close, &QPushButton::clicked, dialog, &QDialog::close);
    // The embedded table becomes visible after TaskWorkspace switches panels.
    QTimer::singleShot(0, dialog, [load] { (*load)(); }); update();
}
void ProvidersDialog::setScope(const QString& kind) { scope_->setCurrentIndex(qMax(0,scope_->findData(kind))); }
}
