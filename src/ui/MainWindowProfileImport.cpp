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
#include "ViewIds.h"
#include "WindowUiFactories.h"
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
    const auto refuse=[this](const QString& message) {
        const Route target{ViewIds::ProxyProfiles,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy};
        if (route_!=target) navigate(target);
        if (proxyProfilesPage_) proxyProfilesPage_->setFeedback(message,QStringLiteral("error"));
    };
    if (source.value.isEmpty()) {
        refuse(QStringLiteral("仅支持一个 HTTP/HTTPS 订阅或本地 YAML／CONF 文件"));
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
            refuse(QStringLiteral("仅支持一个 HTTP/HTTPS 订阅或本地 YAML／CONF 文件"));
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
    auto* dialog=new TaskDialog(this); dialog->setAttribute(Qt::WA_DeleteOnClose); dialog->setObjectName("profileBatchDialog"); dialog->setWindowTitle("批量更新订阅"); dialog->resize(600,400); auto* box=new QVBoxLayout(dialog); WindowParts::dialogInsets(box);
    auto* hint=new QLabel; hint->setObjectName("profileBatchStatus"); hint->setWordWrap(true); hint->setTextFormat(Qt::PlainText); box->addWidget(hint);
    auto* table=new QTableWidget(0,3); table->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel); table->setObjectName("profileBatchResults"); table->setHorizontalHeaderLabels({"配置","状态","说明"}); table->horizontalHeader()->setSectionResizeMode(2,QHeaderView::Stretch); table->verticalHeader()->hide(); table->setEditTriggers(QAbstractItemView::NoEditTriggers); box->addWidget(table);
    table->setShowGrid(false);
    table->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft|Qt::AlignVCenter);
    auto* note=new QLabel("更新结果保存为候选。停止后续更新会等待当前项完成；关闭工作区后队列继续。");
    note->setObjectName("profileBatchNote"); note->setWordWrap(true); note->setProperty("secondary",true); box->addWidget(note);
    auto* actions=new QHBoxLayout; auto* run=button(QString("更新 %1 项").arg(ids.size()),actions,ButtonTier::Primary); run->setObjectName("startProfileBatch"); run->setVisible(!monitoring); auto* cancel=button("停止后续更新",actions); cancel->setObjectName("cancelProfileBatch"); actions->addStretch(); auto* close=button("关闭",actions); box->addLayout(actions);
    box->addStretch(1);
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
            const auto stateText=showResults ? (entry.value("ok").toBool()?QString("已检查"):QString("失败")) : QString("待更新");
            const QStringList cells{entry.value("name").toString(),stateText,entry.value("message").toString()};
            for (int column=0;column<cells.size();++column) {
                auto* cell=new QTableWidgetItem(cells[column]);
                if (column==2 && !cells[column].isEmpty())
                    cell->setToolTip("<qt>"+cells[column].toHtmlEscaped()+"</qt>");
                table->setItem(row,column,cell);
            }
        }
        const auto selectionText=scope.selected?QString("所选配置"):QString("全部配置");
        const auto target=QString("%1 · %2 项可更新").arg(selectionText).arg(scope.ids.size())
            +(scope.skipped?QString(" · 跳过 %1 项无来源快照").arg(scope.skipped):QString());
        QString progress;
        if (active && showResults)
            progress=QString("正在更新 · %1 / %2 项完成").arg(rows.size()).arg(status.value("total").toInt())
                +(status.value("cancel_requested").toBool()?" · 等待当前项结束":"");
        else if (showResults)
            progress=QString("已结束 · %1 项处理 · %2 项未开始").arg(rows.size()).arg(status.value("skipped").toInt());
        hint->setText(monitoring?progress:target+(progress.isEmpty()?QString():"\n"+progress));
        run->setEnabled(!monitoring&&!active&&!state.busy&&!state.readOnly&&!state.exiting);
        cancel->setEnabled(active&&showResults&&!status.value("cancel_requested").toBool());
    };
    connect(controller_,&AppController::profileBatchChanged,dialog,refresh);
    connect(controller_,&AppController::stateChanged,dialog,refresh);
    connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,dialog,refresh);
    connect(run,&QPushButton::clicked,dialog,[this,ids] { controller_->updateProfilesBatch(ids); });
    connect(cancel,&QPushButton::clicked,controller_,&AppController::cancelProfileBatch);
    connect(close,&QPushButton::clicked,dialog,&QDialog::close);
    presentTask(dialog);
    refresh();
}

void MainWindow::presentImport(ImportDialog* dialog) {
    QSet<QString> before; for (const auto& profile:controller_->profiles()) before.insert(profile.id);
    for (const auto& profile:controller_->wireGuardProfiles()) before.insert(profile.id);
    dialog->setAttribute(Qt::WA_DeleteOnClose); dialog->bindController(controller_);
    // 导入成功后在各自的配置页定位新对象：mihomo → 代理配置，WireGuard → 隧道配置。
    // 页面回执的归属由 FeedbackSync 的 area 路由决定，不在这里写死视图。
    connect(dialog,&QDialog::accepted,this,[this,before] {
        for (const auto& profile:controller_->profiles()) if (!before.contains(profile.id)) {
            const auto target=feedbackTarget(OperationId::ProfileImport,WorkspaceArea::Proxy);
            navigate(Route{target.page,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy});
            if (proxyProfilesPage_) { proxyProfilesPage_->select(profile.id); proxyProfilesPage_->setFeedback(QStringLiteral("代理配置已导入"),QStringLiteral("success")); }
            return;
        }
        for (const auto& profile:controller_->wireGuardProfiles()) if (!before.contains(profile.id)) {
            navigate(Route{ViewIds::TunnelProfiles,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Tunnel});
            if (tunnelProfilesPage_) tunnelProfilesPage_->select(profile.id);
            return;
        }
    });
    navigate(Route{ViewIds::ProxyProfiles,kNoCategory,HomeAnchor::Control,-1,WorkspaceArea::Proxy});
    profileImport_=dialog;
    dialog->setProperty("guardReject",true);
    connect(dialog,&QDialog::finished,this,[this] {
        profileImport_=nullptr;
        if (proxyProfilesPage_) proxyProfilesPage_->focusImport();
    });
    dialog->open();
}

void MainWindow::openAdvancedImport() {
    if (profileImport_) { profileImport_->raise(); profileImport_->activateWindow(); return; }
    auto* dialog=new ImportDialog(this);
    dialog->setWindowTitle("高级新增配置 · Banapig");
    // 显式类型：在对话框内区分 mihomo 与 WireGuard，WireGuard 走既有预览/保存流程。
    dialog->enableWireGuardImport([this](const QString& path, const QByteArray& pasted) {
        reviewWireGuardImport(path, pasted);
    });
    const auto text=proxyProfilesPage_?proxyProfilesPage_->importText():QString();
    const auto source=classifyImport(text);
    if (!source.value.isEmpty()) dialog->setPrefill(source.value,source.remote);
    else if (isNodeImport(text)) dialog->setNodeLinks(text);
    presentImport(dialog);
}

} // namespace banapig