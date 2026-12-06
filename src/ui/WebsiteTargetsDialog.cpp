#include "UiText.h"
#include "common/TranslationScope.h"
#include "TaskFooter.h"
#include <QAbstractItemView>
#include "WindowUiFactories.h"
#include "app/AppController.h"
#include "domain/Validation.h"
#include "DialogDraftGuard.h"
#include "WebsiteTargetsDialog.h"
#include <QDialogButtonBox>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

namespace banapig {
WebsiteTargetsDialog::WebsiteTargetsDialog(AppController* controller, QWidget* parent) : TaskDialog(parent), controller_(controller) {
    setTaskWindowKind(TaskWindowKind::ListEditor);
    setAttribute(Qt::WA_DeleteOnClose); setObjectName("websiteTargetsDialog"); UiText::set(this,"windowTitle",localized("WebsiteTargets","Test targets")); auto* layout = new QVBoxLayout(this); WindowParts::dialogInsets(layout); auto* note = UiText::label(localized("WebsiteTargets","Enter HTTPS test URLs.")); note->setWordWrap(true); layout->addWidget(note);
    table_ = WindowParts::table(0,2); table_->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel); table_->setObjectName("websiteTargetsTable"); const auto translateHeaders=[this] {table_->setHorizontalHeaderLabels({localized("WebsiteTargets","Name").render(),localized("WebsiteTargets","HTTPS target URL").render()});};translateHeaders();
    auto* language=new TranslationScope(this);language->bind(this,translateHeaders); table_->verticalHeader()->hide(); table_->setSelectionBehavior(QAbstractItemView::SelectRows); table_->setSelectionMode(QAbstractItemView::SingleSelection); table_->horizontalHeader()->setSectionResizeMode(1,QHeaderView::Stretch); table_->setColumnWidth(0,155); layout->addWidget(table_,1);
    auto* tools = new QHBoxLayout; auto* add = WindowParts::button(localized("WebsiteTargets","Add")); add->setObjectName("addWebsiteTarget"); tools->addWidget(add); auto* remove = WindowParts::button(localized("WebsiteTargets","Delete")); remove->setObjectName("removeWebsiteTarget"); tools->addWidget(remove); auto* up = WindowParts::button(localized("WebsiteTargets","Move up")); tools->addWidget(up); auto* down = WindowParts::button(localized("WebsiteTargets","Move down")); tools->addWidget(down); tools->addStretch(); auto* defaults = WindowParts::button(localized("WebsiteTargets","Restore defaults")); defaults->setObjectName("defaultWebsiteTargets"); tools->addWidget(defaults); layout->addLayout(tools);
    hint_ = new QLabel; hint_->setObjectName("websiteTargetsHint"); hint_->setWordWrap(true); hint_->setTextFormat(Qt::PlainText); layout->addWidget(hint_);
    auto* actions = new TaskFooter(QDialogButtonBox::Save|QDialogButtonBox::Cancel);  layout->addWidget(actions);
    mutations_ = {table_,add,remove,up,down,defaults,actions->button(QDialogButtonBox::Save)};
    load(controller_->websiteTests()->targets());
    const auto initial=definitions(); DialogDraftGuard::protect(this,[this,initial] { return definitions()!=initial; },[this] { return saving_; });
    connect(add,&QPushButton::clicked,this,[this] { if (table_->rowCount()>=24) { UiText::set(hint_,"text",localized("WebsiteTargets","At most 24 targets")); return; } const int row = table_->rowCount(); table_->insertRow(row); auto* name = new QTableWidgetItem(localized("WebsiteTargets","New target").render()); name->setData(Qt::UserRole,"custom-"+newId()); table_->setItem(row,0,name); table_->setItem(row,1,new QTableWidgetItem("https://example.com/")); table_->setCurrentCell(row,0); table_->editItem(name); });
    connect(remove,&QPushButton::clicked,this,[this] { if (table_->currentRow()>=0) table_->removeRow(table_->currentRow()); });
    connect(up,&QPushButton::clicked,this,[this] { moveRow(-1); }); connect(down,&QPushButton::clicked,this,[this] { moveRow(1); }); connect(defaults,&QPushButton::clicked,this,[this] { load(WebsiteTests::defaults()); });
    connect(actions,&QDialogButtonBox::rejected,this,&QDialog::reject);
    connect(actions,&QDialogButtonBox::accepted,this,[this] {
        if (saving_) return;
        auto targets = definitions(); if (targets.isEmpty()) { UiText::set(hint_,"text",localized("WebsiteTargets","Keep at least one target, or restore defaults")); return; }
        const auto valid = WebsiteTests::validateTargets(targets); if (!valid.ok) { UiText::set(hint_,"text",valid.errorMessage()); return; }
        QJsonArray defaults; for (const auto& item : WebsiteTests::defaults()) defaults.append(item.toJson()); if (targets == defaults) targets = {};
        saving_ = true; claim_.arm(OperationId::WebsiteTargetsSave,this); for (auto* control : mutations_) control->setEnabled(false); controller_->updateWebsiteTargets(targets);
    });
    connect(controller_,&AppController::operationFinished,this,[this](bool ok,const QString& message,OperationId id) { if (!claim_.onFinished(ok,message,id)||!saving_) return; saving_ = false; if (ok) accept(); else { for (auto* control : mutations_) control->setEnabled(true); UiText::set(hint_,"text",LocalizedText::literal(message)); } }); connect(this,&QDialog::finished,this,[this] { claim_.disarm(); });
}
void WebsiteTargetsDialog::load(const QList<WebsiteTarget>& targets) {
    table_->setRowCount(0);
    for (const auto& item : targets) { const int row = table_->rowCount(); table_->insertRow(row); auto* name = new QTableWidgetItem(item.name); name->setData(Qt::UserRole,item.id); name->setData(Qt::UserRole+1,item.mark); table_->setItem(row,0,name); table_->setItem(row,1,new QTableWidgetItem(item.url)); }
}
QJsonArray WebsiteTargetsDialog::definitions() const {
    QJsonArray targets; for (int row = 0; row < table_->rowCount(); ++row) { const auto* name = table_->item(row,0); const auto* url = table_->item(row,1); if (!name || !url) return {}; targets.append(WebsiteTarget{name->data(Qt::UserRole).toString(),name->text().trimmed(),url->text().trimmed(),name->data(Qt::UserRole+1).toString()}.toJson()); } return targets;
}
void WebsiteTargetsDialog::moveRow(int delta) {
    const int source = table_->currentRow(), target = source + delta; if (source<0 || target<0 || target>=table_->rowCount() || saving_) return;
    for (int column=0;column<2;++column) { auto* first = table_->takeItem(source,column); auto* second = table_->takeItem(target,column); table_->setItem(source,column,second); table_->setItem(target,column,first); } table_->setCurrentCell(target,0);
}
}
