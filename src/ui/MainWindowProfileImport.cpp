#include "TaskFooter.h"
#include "app/AppController.h"
#include "TaskDialog.h"
#include "TaskWorkspace.h"
#include "MainWindow.h"
#include "FeedbackSync.h"
#include "ImportDialog.h"
#include "ProfileCardWidget.h"
#include "ProxyProfilesPage.h"
#include "TunnelProfilesPage.h"
#include "UiTheme.h"
#include "UiText.h"
#include "ViewIds.h"
#include "WindowUiFactories.h"
#include "common/TranslationScope.h"
#include "domain/LocalizedText.h"
#include <QtWidgets>

#include "ImportSource.h"
namespace banapig {
using namespace WindowParts;

// P2.4：所有「+ / 拖放 / 高级新增」落点统一到两个配置页：
// 订阅 URL 与 YAML → 代理配置页的导入框；WireGuard CONF → 隧道配置页的既有预览/保存流程。
void MainWindow::addUrl() {
    const Route target{ViewIds::ProxyProfiles,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy};
    // 同页但打开了任务工作区时仍要导航一次：navigate 会收起任务并回到列表，
    // 否则导入框被任务挡住（旧配置页入口同样依赖这一点）。
    const bool insideTask = contentStack_ && contentStack_->currentIndex() != 0;
    if (route_!=target || insideTask) navigate(target);
    if (proxyProfilesPage_) proxyProfilesPage_->focusImport();
}

void MainWindow::importPayload(const QString& input) {
    const auto& state=controller_->state();
    if (state.busy || state.readOnly || state.exiting || findChild<ImportDialog*>()) return;
    const auto text=input.trimmed();
    if (isNodeImport(text)) {
        auto* dialog=new ImportDialog(this);
        dialog->setNodeLinks(text);
        presentImport(dialog);
        return;
    }
    const auto source=classifyImport(text);
    const auto refuse=[this](LocalizedText message) {
        const Route target{ViewIds::ProxyProfiles,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy};
        if (route_!=target) navigate(target);
        if (proxyProfilesPage_) proxyProfilesPage_->setFeedback(message.render(),QStringLiteral("error"));
    };
    if (source.value.isEmpty()) {
        refuse(localized("ProfileImport","Only one HTTP/HTTPS subscription or a local YAML/CONF file is supported"));
        return;
    }
    if (!source.remote) {
        const auto suffix=QFileInfo(source.value).suffix().toLower();
        if (suffix==QStringLiteral("conf")) {
            // 隧道上下文：落到隧道配置页，再走既有预览；不在代理页接受 .conf。
            const Route tunnel{ViewIds::TunnelProfiles,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Tunnel};
            if (route_!=tunnel) navigate(tunnel);
            reviewWireGuardImport(source.value);
            return;
        }
        if (suffix!=QStringLiteral("yaml")&&suffix!=QStringLiteral("yml")) {
            refuse(localized("ProfileImport","Only one HTTP/HTTPS subscription or a local YAML/CONF file is supported"));
            return;
        }
    }
    addUrl();
    if (!proxyProfilesPage_) return;
    proxyProfilesPage_->prefillImport(source.remote?source.value:QDir::toNativeSeparators(source.value));
}

void MainWindow::dragEnterEvent(QDragEnterEvent* event) {
    if (controller_->state().busy || controller_->state().readOnly) return;
    const auto* mime=event->mimeData(); const auto urls=mime->urls();
    if ((mime->hasUrls()&&urls.size()==1) || (!mime->hasUrls()&&mime->hasText()&&mime->text().size()<=4096)) event->acceptProposedAction();
}

void MainWindow::dropEvent(QDropEvent* event) {
    const auto* mime=event->mimeData(); const auto urls=mime->urls(); if (mime->hasUrls()&&urls.size()!=1) return;
    importPayload(mime->hasUrls()?urls.first().toString():mime->text()); event->acceptProposedAction();
}

MainWindow::ProfileBatchScope MainWindow::profileBatchScope() const {
    // 作用域来自代理配置页当前选择；批量更新只针对 mihomo 配置。
    ProfileBatchScope scope;
    if (!proxyProfilesPage_) return scope;
    const auto page=proxyProfilesPage_->batchScope();
    scope.ids=page.ids; scope.skipped=page.skipped; scope.selected=page.selected;
    return scope;
}

void MainWindow::updateProfileBatchAction() {
    if (proxyProfilesPage_) proxyProfilesPage_->syncBatchActions();
}

void MainWindow::showProfileBatch() {
    if (auto* existing=findChild<QDialog*>("profileBatchDialog")) { existing->show(); existing->raise(); return; }
    const auto scope = profileBatchScope();
    const auto openedStatus = controller_->profileBatch();
    const bool monitoring = openedStatus.value("active").toBool();
    if (scope.ids.isEmpty() && !monitoring) return;
    const auto ids = scope.ids;
    const auto scopeIds = QJsonArray::fromStringList(ids);
    const QSet<QString> scopedIds(ids.cbegin(), ids.cend());
    QJsonArray plan;
    for (const auto& profile : controller_->profiles()) {
        if (scopedIds.contains(profile.id)) plan.append(QJsonObject{{"name",profile.name}});
    }
    auto* dialog=new TaskDialog(this); dialog->setAttribute(Qt::WA_DeleteOnClose); dialog->setObjectName("profileBatchDialog");dialog->setTaskWindowKind(TaskWindowKind::ListEditor); UiText::set(dialog,"windowTitle",localized("ProfileImport","Batch update subscriptions")); auto* box=new QVBoxLayout(dialog); WindowParts::dialogInsets(box);
    auto* hint=new QLabel; hint->setObjectName("profileBatchStatus"); hint->setWordWrap(true); hint->setTextFormat(Qt::PlainText); box->addWidget(hint);
    auto* table=WindowParts::table(0,3); table->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel); table->setObjectName("profileBatchResults"); table->horizontalHeader()->setSectionResizeMode(2,QHeaderView::Stretch); table->verticalHeader()->hide(); table->setEditTriggers(QAbstractItemView::NoEditTriggers); box->addWidget(table);
    table->setShowGrid(false);
    table->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft|Qt::AlignVCenter);
    auto* note=new QLabel; UiText::set(note,"text",localized("ProfileImport","Update results are saved as candidates. Stopping the queue waits for the current item; the queue continues after this workspace closes."));
    note->setObjectName("profileBatchNote"); note->setWordWrap(true); note->setProperty("secondary",true); box->addWidget(note);
    auto* actions=new QHBoxLayout; auto* run=WindowParts::button(localized("ProfileImport","Update profiles (%1)").arg(ids.size()),actions,ButtonTier::Primary); run->setObjectName("startProfileBatch"); run->setVisible(!monitoring); auto* cancel=WindowParts::button(localized("ProfileImport","Stop updating remaining profiles"),actions); cancel->setObjectName("cancelProfileBatch"); actions->addStretch(); auto* closeBox=new TaskFooter(QDialogButtonBox::Close);auto* close=closeBox->button(QDialogButtonBox::Close);closeBox->setActionText(QDialogButtonBox::Close,localized("ProfileImport","Close"));actions->addWidget(closeBox); box->addLayout(actions);
    box->addStretch(1);
    const auto renderHeaders=[table] {
        table->setHorizontalHeaderLabels({localized("ProfileImport","Profile").render(),localized("ProfileImport","Status").render(),localized("ProfileImport","Details").render()});
    }; renderHeaders();
    const auto refresh=[this,table,hint,run,cancel,scope,scopeIds,plan,monitoring] {
        const auto status=controller_->profileBatch();
        const auto& state=controller_->state();
        const auto previousIds=status.value("ids").toArray();
        const bool sameScope=std::is_permutation(previousIds.cbegin(),previousIds.cend(),scopeIds.cbegin(),scopeIds.cend());
        const bool active=status.value("active").toBool();
        const bool showResults=monitoring || sameScope;
        const auto rows=showResults?status.value("results").toArray():plan;
        table->setRowCount(rows.size());
        const int rowHeight=qMax(UiTheme::TableRow,table->fontMetrics().height()+8);
        const int planned=showResults?status.value("total").toInt():plan.size();
        table->verticalHeader()->setDefaultSectionSize(rowHeight);
        table->setFixedHeight(table->horizontalHeader()->sizeHint().height()+rowHeight*qBound(1,planned,6)+2*table->frameWidth());
        for (int row=0;row<rows.size();++row) {
            const auto entry=rows[row].toObject();
            const auto stateText=showResults ? (entry.value("ok").toBool()?localized("ProfileImport","Checked"):localized("ProfileImport","Failed")) : localized("ProfileImport","Pending update");
            const QStringList cells{entry.value("name").toString(),stateText.render(),entry.value("message").toString()};
            for (int column=0;column<cells.size();++column) {
                auto* cell=new QTableWidgetItem(cells[column]);
                if (column==2 && !cells[column].isEmpty())
                    cell->setToolTip("<qt>"+cells[column].toHtmlEscaped()+"</qt>");
                table->setItem(row,column,cell);
            }
        }
        const auto selectionText=scope.selected?localized("ProfileImport","Selected profiles"):localized("ProfileImport","All profiles");
        const auto skipped=scope.skipped?localized("ProfileImport"," · %1 skipped: no source snapshot").arg(scope.skipped):LocalizedText{};
        const auto target=localized("ProfileImport","%1 · %2 update-ready%3").arg(selectionText).arg(scope.ids.size()).arg(skipped);
        LocalizedText progress;
        if (active && showResults)
            progress=localized("ProfileImport","Updating · %1 / %2 completed%3").arg(rows.size()).arg(status.value("total").toInt())
                .arg(status.value("cancel_requested").toBool()?localized("ProfileImport"," · waiting for the current item to finish"):LocalizedText{});
        else if (showResults)
            progress=localized("ProfileImport","Finished · %1 processed · %2 not started").arg(rows.size()).arg(status.value("skipped").toInt());
        UiText::set(hint,"text",monitoring?progress:(progress.render().isEmpty()?target:localized("ProfileImport","%1\n%2").arg(target).arg(progress)));
        run->setEnabled(!monitoring&&!active&&!state.busy&&!state.readOnly&&!state.exiting);
        cancel->setEnabled(active&&showResults&&!status.value("cancel_requested").toBool());
    };
    connect(controller_,&AppController::profileBatchChanged,dialog,refresh);
    connect(controller_,&AppController::stateChanged,dialog,refresh);
    connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,dialog,refresh);
    // Locale events re-render the retained queue snapshot; they never restart or clear the queue.
    auto* language=new TranslationScope(dialog); language->bind(dialog,[renderHeaders,refresh] { renderHeaders(); refresh(); });
    connect(run,&QPushButton::clicked,dialog,[this,ids] { controller_->updateProfilesBatch(ids); });
    connect(cancel,&QPushButton::clicked,controller_,&AppController::cancelProfileBatch);
    connect(close,&QPushButton::clicked,dialog,&QDialog::close);
    presentTask(dialog);
    refresh();
}

void MainWindow::presentImport(ImportDialog* dialog) {
    QSet<QString> before; for (const auto& profile:controller_->profiles()) before.insert(profile.id);
    dialog->setAttribute(Qt::WA_DeleteOnClose); dialog->bindController(controller_);
    // 此编辑器仅导入代理配置；结果定位同一配置集合。
    // 页面回执的归属由 FeedbackSync 的 area 路由决定，不在这里写死视图。
    connect(dialog,&QDialog::accepted,this,[this,before] {
        for (const auto& profile:controller_->profiles()) if (!before.contains(profile.id)) {
            if (proxyProfilesPage_) { proxyProfilesPage_->select(profile.id); }
            return;
        }

    });
    navigate(Route{ViewIds::ProxyProfiles,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy});
    profileImport_=dialog;
    if(proxyProfilesPage_)proxyProfilesPage_->setFeedback({});
    dialog->setProperty("guardReject",true);
    connect(dialog,&QDialog::finished,this,[this](int) {
        profileImport_=nullptr;
        if (proxyProfilesPage_) proxyProfilesPage_->focusImport();
    });
    dialog->setWindowModality(Qt::WindowModal);
    dialog->show(); dialog->raise(); dialog->activateWindow();
}

void MainWindow::openAdvancedImport() {
    if (profileImport_) { navigate(Route{ViewIds::ProxyProfiles,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy}); profileImport_->show();profileImport_->raise();profileImport_->activateWindow(); return; }
    auto* dialog=new ImportDialog(this);
    UiText::set(dialog,"windowTitle",localized("ProfileImport","Add proxy configuration"));
    const auto text=proxyProfilesPage_?proxyProfilesPage_->importText():QString();
    const auto source=classifyImport(text);
    if (!source.value.isEmpty()) dialog->setPrefill(source.value,source.remote);
    else if (isNodeImport(text)) dialog->setNodeLinks(text);
    presentImport(dialog);
}

} // namespace banapig