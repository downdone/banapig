#include "UiText.h"
#include "common/TranslationScope.h"
#include "ProxyConnectionsPage.h"

#include "ConnectionOptions.h"
#include "ElidedLabel.h"
#include "UiTheme.h"
#include "WidgetStyle.h"
#include "WindowUiFactories.h"
#include "WrapLayout.h"
#include "app/AppController.h"
#include "domain/Types.h"

#include <QApplication>
#include <QDateTime>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QItemSelectionModel>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollBar>
#include <QShortcut>
#include <QSignalBlocker>
#include <QStyle>
#include <QTableView>
#include <QTabBar>
#include <QToolButton>
#include <QVBoxLayout>

namespace banapig {
using namespace WindowParts;

ProxyConnectionsPage::ProxyConnectionsPage(AppController* controller, QWidget* parent)
    : QWidget(parent), controller_(controller) {
    setObjectName("proxyConnectionsPage");
    UiText::set(this,"accessibleName",localized("Connections","Proxy connections"));
    buildUi();
    refresh();
    syncState();
    auto* language=new TranslationScope(this);language->bind(this,[this] {refreshPresentation();});
}

void ProxyConnectionsPage::buildUi() {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(UiTheme::PanelGap);
    auto* box = panel();
    auto* content = new QVBoxLayout(box);
    content->setContentsMargins(UiTheme::Spacing3, UiTheme::Spacing3, UiTheme::Spacing3, UiTheme::Spacing3);
    layout->addWidget(box, 1);

    summary_ = new QWidget(box);
    summary_->setObjectName("connectionSummary");
    auto* summary = new QHBoxLayout(summary_);
    summary->setContentsMargins(0, 0, 0, 0);
    stats_ = new ElidedLabel(QCoreApplication::translate("Connections","Traffic —"));
    stats_->setObjectName("connectionStats");
    stats_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    summary->addWidget(stats_, 1);
    pause_ = button(QString());
    pause_->setObjectName("pauseConnections");
    pause_->setCheckable(true);
    UiText::set(pause_,"toolTip",localized("Connections","Pause sampling and keep the current snapshot; resume with a fresh baseline"));
    summary->addWidget(pause_);
    connect(pause_, &QPushButton::clicked, controller_, &AppController::setConnectionsPaused);

    detailsAction_ = new QAction(this);UiText::set(detailsAction_,"text",localized("Connections","Details"));
    detailsAction_->setObjectName("connectionDetailsAction");
    orderAction_ = new QAction(this);UiText::set(orderAction_,"text",localized("Connections","Restore default order"));
    orderAction_->setObjectName("defaultConnectionOrder");
    UiText::set(orderAction_,"toolTip",localized("Connections","Restore the order reported by the core"));
    closeAll_ = new QAction(this);UiText::set(closeAll_,"text",localized("Connections","Disconnect all…"));
    closeAll_->setObjectName("closeAllConnections");
    UiText::set(closeAll_,"toolTip",localized("Connections","Close all active core connections after confirmation"));
    auto* closeAllButton = actionButton(closeAll_, summary, "closeAllConnectionsButton");
    closeAllButton->setProperty("danger", true);
    content->addWidget(summary_);

    connect(detailsAction_, &QAction::triggered, this, [this] { emit detailsRequested(false); });
    connect(orderAction_, &QAction::triggered, this, [this] { if (table_) table_->sortByColumn(-1, Qt::AscendingOrder); });
    connect(closeAll_, &QAction::triggered, this, [this] {
        if (QMessageBox::question(this, QCoreApplication::translate("Connections","Close all active connections"),
                QCoreApplication::translate("Connections","Close all active connections in the core? Requests in progress may be interrupted."),
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes) controller_->closeAllConnections();
    });

    viewTabs_ = new QTabBar;
    viewTabs_->setObjectName("connectionView");
    viewTabs_->setExpanding(false);
    viewTabs_->setDrawBase(false);
    viewTabs_->addTab(QCoreApplication::translate("Connections","Active connections"));
    viewTabs_->addTab(QCoreApplication::translate("Connections","Ended"));
    UiText::set(viewTabs_,"toolTip",localized("Connections","An ended snapshot means this page observed the entry disappear; keep at most 1000 entries and clear them when hidden"));
    auto* searchToolbar = new QWidget;
    searchToolbar->setObjectName("connectionToolbar");
    auto* tools = new WrapLayout(searchToolbar);
    tools->addWidget(viewTabs_);
    tools->addWidget(pause_);
    search_ = new QLineEdit;
    search_->setObjectName("connectionsSearch");
    UiText::set(search_,"accessibleName",localized("Connections","Search active and ended connections"));
    UiText::set(search_,"placeholderText",localized("Connections","Search targets, rules, chains or processes…"));
    search_->setClearButtonEnabled(true);
    tools->addWidget(search_);
    content->addWidget(searchToolbar);

    filter_.setSourceModel(&model_);
    filter_.setFilterKeyColumn(0);
    filter_.setFilterRole(Qt::UserRole + 2);
    filter_.setSortRole(Qt::UserRole + 1);
    filter_.setFilterCaseSensitivity(Qt::CaseInsensitive);
    connect(viewTabs_, &QTabBar::currentChanged, this, &ProxyConnectionsPage::refresh);

    table_ = WindowParts::tableView();
    table_->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    table_->setObjectName("connectionsTable");
    table_->setModel(&filter_);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setSelectionMode(QAbstractItemView::SingleSelection);
    table_->verticalHeader()->hide();
    styleTable(table_);
    table_->setSortingEnabled(true);
    table_->sortByColumn(-1, Qt::AscendingOrder);
    content->addWidget(table_, 1);
    // 初始焦点：进入本页时焦点落到列表（方向键选行、Enter 看详情），不落在底栏按钮上。
    setFocusProxy(table_);

    options_ = new ConnectionOptions(controller_, table_, &filter_, search_, nullptr);
    tools->addWidget(options_);
    options_->addViewAction(orderAction_);
    connect(table_->horizontalHeader(), &QHeaderView::sortIndicatorChanged, orderAction_, [this] { orderAction_->setEnabled(filter_.sortColumn() >= 0); });
    orderAction_->setEnabled(false);
    empty_ = emptyState(table_, QCoreApplication::translate("Connections","No active connections"), true);
    UiText::set(empty_,"accessibleName",localized("Connections","Connection empty state"));
    empty_->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    if (auto* placeholder = table_->viewport()->layout()) {
        placeholder->setContentsMargins(UiTheme::Spacing4, UiTheme::Spacing4, UiTheme::Spacing4, 0);
        placeholder->setAlignment(empty_, Qt::AlignTop);
        placeholder->setAlignment(emptyStateAction(table_), Qt::AlignLeft);
    }
    auto* bottom = new QHBoxLayout;
    hint_ = new ElidedLabel(QCoreApplication::translate("Connections","No active connections"));
    hint_->setObjectName("connectionSamplingStatus");
    hint_->setProperty("secondary", true);
    // P5 错误语义色：采样/搜索失败时这一行用既有 QSS 状态色（QLabel[cardState][tone]）标记，
    // 与配置卡同一套 token；正常情况下仍是次级文字。
    hint_->setProperty("cardState", true);
    hint_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    bottom->addWidget(hint_, 1);
    // P3-A：底栏只留真正可见且有语义的写动作（断开选中）。详情/复制详情由右键菜单、
    // Enter 与双击提供；原来在这里创建后立刻 hide 的 details/copy 按钮已删除。
    closeButton_ = button(localized("Connections","Disconnect selected"), bottom);
    closeButton_->setObjectName("closeSelectedConnection");
    closeButton_->setProperty("danger", true);
    UiText::set(closeButton_,"toolTip",localized("Connections","Close the selected current connection; ended connections do not need to be disconnected"));
    closeButton_->setEnabled(false);
    content->addLayout(bottom);

    auto* inspectKey = new QShortcut(QKeySequence(Qt::Key_Return), table_);
    inspectKey->setContext(Qt::WidgetWithChildrenShortcut);
    connect(inspectKey, &QShortcut::activated, this, [this] { emit detailsRequested(false); });
    connect(table_->selectionModel(), &QItemSelectionModel::selectionChanged, this, &ProxyConnectionsPage::syncState);
    connect(closeButton_, &QPushButton::clicked, this, [this] {
        const auto selected = table_->selectionModel()->selectedRows();
        if (!selected.isEmpty()) controller_->closeConnection(selected.first().data(Qt::UserRole).toString());
    });
    connect(table_, &QTableView::doubleClicked, this, [this] { emit detailsRequested(false); });

    table_->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(table_, &QWidget::customContextMenuRequested, this, &ProxyConnectionsPage::buildContextMenu);

    connect(options_, &ConnectionOptions::searchFeedback, this, [this](const QString& error) { searchError_ = error; refreshPresentation(); });
    connect(search_, &QLineEdit::textChanged, this, &ProxyConnectionsPage::syncState);
    connect(&filter_, &QAbstractItemModel::rowsRemoved, this, &ProxyConnectionsPage::syncState);
    connect(&filter_, &QAbstractItemModel::rowsInserted, this, &ProxyConnectionsPage::syncState);
    connect(&filter_, &QAbstractItemModel::modelReset, this, &ProxyConnectionsPage::syncState);
    connect(table_->horizontalHeader(), &QHeaderView::sortIndicatorChanged, this, [this](int, Qt::SortOrder) { syncState(); });
}

void ProxyConnectionsPage::buildContextMenu(const QPoint& point) {
    const auto index = table_->indexAt(point);
    if (!index.isValid()) return;
    const QString id = index.data(Qt::UserRole).toString();
    if (id.isEmpty()) return;
    for (auto* old : table_->findChildren<QMenu*>("connectionContextMenu")) {
        old->setObjectName({});
        old->close();
    }
    table_->selectRow(index.row());
    auto* menu = new QMenu(table_);
    menu->setObjectName("connectionContextMenu");
    // 采样可能在菜单打开期间替换/重排行；激活时重新定位同一 ID。
    auto* inspect = UiText::action(menu,localized("Connections","Details"));
    connect(inspect, &QAction::triggered, this, [this, id] { if (locateRow(id)) emit detailsRequested(false); });
    auto* duplicate = UiText::action(menu,localized("Connections","Copy details"));
    connect(duplicate, &QAction::triggered, this, [this, id] { if (locateRow(id)) emit detailsRequested(true); });
    menu->addSeparator();
    auto* close = UiText::action(menu,localized("Connections","Disconnect selected"));
    close->setEnabled(closeButton_->isEnabled());
    connect(close, &QAction::triggered, this, [this, id] {
        if (locateRow(id) && closeButton_->isEnabled()) closeButton_->click();
    });
    connect(menu, &QMenu::aboutToHide, menu, &QObject::deleteLater);
    WidgetStyle::popupMenu(menu, table_->viewport()->mapToGlobal(point));
}

bool ProxyConnectionsPage::locateRow(const QString& id) {
    for (int row = 0; row < filter_.rowCount(); ++row)
        if (filter_.index(row, 0).data(Qt::UserRole).toString() == id) {
            table_->selectRow(row);
            return true;
        }
    return false;
}

QString ProxyConnectionsPage::selectedId() const {
    if (!table_ || !table_->selectionModel()) return {};
    const auto rows = table_->selectionModel()->selectedRows();
    return rows.isEmpty() ? QString() : rows.first().data(Qt::UserRole).toString();
}

QJsonObject ProxyConnectionsPage::selectedRow() const {
    if (!table_ || !table_->selectionModel()) return {};
    const auto rows = table_->selectionModel()->selectedRows();
    return rows.isEmpty() ? QJsonObject() : rows.first().data(Qt::UserRole + 3).value<QJsonObject>();
}

QString ProxyConnectionsPage::selectedEvidence() const {
    if (!table_ || !table_->selectionModel()) return {};
    const auto rows = table_->selectionModel()->selectedRows();
    return rows.isEmpty() ? QString() : rows.first().data(Qt::ToolTipRole).toString();
}

void ProxyConnectionsPage::refresh() {
    QString selected = selectedId();
    const auto position = table_->verticalScrollBar()->value();
    const bool closed = viewTabs_->currentIndex() == 1;
    filter_.setDynamicSortFilter(!controller_->connectionsPaused() && !controller_->connectionTotals().value("_paused").toBool());
    model_.setRows(closed ? controller_->closedConnections() : controller_->connections());
    int restorePosition = position;
    if (controller_->connectionsVisible() && returnScroll_ >= 0 && filter_.rowCount() > 0) {
        selected = returnSelection_;
        // 模型重置会延后重算滚动范围；先同步完成表格布局再恢复书签。
        table_->doItemsLayout();
        restorePosition = returnScroll_;
        returnScroll_ = -1;
        returnSelection_.clear();
    }
    for (int row = 0; !selected.isEmpty() && row < filter_.rowCount(); ++row)
        if (filter_.index(row, 0).data(Qt::UserRole).toString() == selected) {
            table_->selectRow(row);
            break;
        }
    table_->verticalScrollBar()->setValue(restorePosition);
    refreshPresentation();
}

void ProxyConnectionsPage::refreshPresentation() {
    const auto error = controller_->connectionError();
    const bool paused = controller_->connectionsPaused();
    {
        const QSignalBlocker block(pause_);
        pause_->setChecked(paused);
        pause_->setText(paused ? QCoreApplication::translate("Connections","Resume refresh") : QCoreApplication::translate("Connections","Pause refresh"));
    }
    {
        const QSignalBlocker block(viewTabs_);
        const auto totals = controller_->connectionTotals();
        const auto count = totals.contains("active_count") ? QString::number(totals.value("active_count").toInt()) : QString("—");
        viewTabs_->setTabText(0, (paused || totals.value("_paused").toBool() ? QString(QCoreApplication::translate("Connections","Snapshot ")) : QString(QCoreApplication::translate("Connections","Active "))) + count);
        viewTabs_->setTabText(1, QString(QCoreApplication::translate("Connections","Ended %1")).arg(controller_->closedConnections().size()));
    }
    updateSummary();
    syncState();
    const auto measured = QDateTime::fromString(controller_->connectionSampleTime(), Qt::ISODateWithMs).toLocalTime();
    // 采样状态与时间分开表达：过期数据必须带「已过期」，不能用旧值冒充当前值。
    const auto totals = controller_->connectionTotals();
    const auto sampling = paused ? QString(QCoreApplication::translate("Connections","Paused"))
        : totals.value("_paused").toBool() ? QString(QCoreApplication::translate("Connections","Resuming…"))
        : !error.isEmpty() ? (controller_->connectionsStale() ? QString(QCoreApplication::translate("Connections","Refresh failed · Showing the previous snapshot")) : QString(QCoreApplication::translate("Connections","Sampling failed")))
        : QString();
    const QString snapshotNotice = !previousPausedAt_.isEmpty() && !controller_->connectionsPaused()
        ? QString(QCoreApplication::translate("Connections","The paused snapshot (%1) has expired. Sampling has resumed; earlier connections may have ended")).arg(previousPausedAt_) : QString();
    QStringList notices;
    const auto status=searchError_.isEmpty()?sampling:QString(QCoreApplication::translate("Connections","Invalid search"));
    if (!status.isEmpty()) notices.append(status);
    if (measured.isValid()) notices.append(QCoreApplication::translate("Connections","Updated at ")+measured.toString("HH:mm:ss"));
    for (const auto& note:{error,feedback_,snapshotNotice}) if (!note.isEmpty()) notices.append(note);
    hint_->setText(notices.join(" · "));
    hint_->setToolTip(feedbackDetails_.isEmpty()?hint_->text():hint_->text()+"\n"+feedbackDetails_);
    // 失败（采样失败/搜索条件无效/操作失败）用错误色，操作成功用成功色；其余保持次级文字。
    const auto hintTone = !searchError_.isEmpty() || !error.isEmpty() ? QStringLiteral("error")
        : feedbackTone_;
    if (hint_->property("tone").toString() != hintTone) {
        hint_->setProperty("tone", hintTone);
        hint_->style()->unpolish(hint_);
        hint_->style()->polish(hint_);
    }
    hint_->setToolTip(hint_->text()
        + (measured.isValid() ? QCoreApplication::translate("Connections","\nLast successful sample: ") + measured.toString("yyyy-MM-dd HH:mm:ss t") : QString())
        + (searchError_.isEmpty() ? QString() : "\n" + searchError_)
        + QCoreApplication::translate("Connections","\nSample times record successful local receipt; totals come from the core. Ended snapshots do not identify why TCP closed. Paused intervals do not imply an end; hidden snapshots are cleared."));
}

void ProxyConnectionsPage::updateSummary() {
    const auto totals = controller_->connectionTotals();
    const auto amount = [&totals](const QString& key, bool rate = false) {
        return totals.value(key).isDouble() ? ActivityTableModel::formatBytes(totals.value(key).toDouble()) + (rate ? "/s" : "") : QString("—");
    };
    stats_->setText(QString(QCoreApplication::translate("Connections","↑ %1  ·  ↓ %2     Uploaded %3  ·  Downloaded %4"))
        .arg(amount("_uploadTotal_rate", true), amount("_downloadTotal_rate", true),
             amount("uploadTotal"), amount("downloadTotal")));
    UiText::set(stats_,"toolTip",localized("Connections","Totals are counted since core startup; rates use consecutive visible snapshots and remain unknown on the first sample or a counter reset"));
}

void ProxyConnectionsPage::syncState() {
    const auto& state = controller_->state();
    const bool idle = !state.busy && !state.exiting && !state.readOnly;
    const bool selected = table_->selectionModel() && !table_->selectionModel()->selectedRows().isEmpty();
    if (closeButton_) closeButton_->setEnabled(idle && state.ready && controller_->connectionsCurrent() && viewTabs_->currentIndex() == 0 && selected);
    if (closeButton_) closeButton_->setVisible(viewTabs_->currentIndex()==0 && filter_.rowCount()>0);
    if (detailsAction_) detailsAction_->setEnabled(selected);
    const auto totals = controller_->connectionTotals();
    const bool hasMetrics = totals.value("uploadTotal").isDouble() || totals.value("downloadTotal").isDouble()
        || totals.value("_uploadTotal_rate").isDouble() || totals.value("_downloadTotal_rate").isDouble();
    const bool canCloseAll = state.ready && controller_->connectionsCurrent() && !controller_->connections().isEmpty() && viewTabs_->currentIndex() == 0;
    if (closeAll_) closeAll_->setEnabled(idle && canCloseAll);
    if (auto* closeAllButton = findChild<QToolButton*>("closeAllConnectionsButton")) closeAllButton->setVisible(canCloseAll);
    if (stats_) stats_->setVisible(hasMetrics);
    if (summary_) summary_->setVisible(hasMetrics || canCloseAll);
    if (pause_) pause_->setEnabled(!state.exiting && state.ready && !state.busy && controller_->connectionsVisible());
    if (!empty_) return;
    empty_->setVisible(filter_.rowCount() == 0);
    const auto setup = profileSetupCopy(!controller_->profiles().isEmpty());
    const bool setupEmpty = controller_->connectionError().isEmpty() && !state.ready && state.activeProfile.isEmpty();
    const QString emptyText = setupEmpty ? QString() : (!controller_->connectionError().isEmpty()
        ? (controller_->connectionsStale() ? QString(QCoreApplication::translate("Connections","Refresh failed · Previous snapshot retained below")) + QChar(10) + QString(QCoreApplication::translate("Connections","See the status bar or Logs for details")) : QString(QCoreApplication::translate("Connections","Unable to read connections")))
        : !state.ready ? (state.activeProfile.isEmpty() ? QString()
            : state.core == CoreState::Starting ? QString(QCoreApplication::translate("Connections","Preparing connection monitoring…"))
            : state.core == CoreState::Running ? QString(QCoreApplication::translate("Connections","Preparing connection monitoring…"))
            : state.core == CoreState::Stopping ? QString(QCoreApplication::translate("Connections","Stopping connection monitoring…")) : QString(QCoreApplication::translate("Connections","No active connections")))
        : model_.rowCount() > 0 ? QString(QCoreApplication::translate("Connections","No matching connections")) + QChar(10) + QString(QCoreApplication::translate("Connections","Adjust the search filters"))
        : viewTabs_->currentIndex() == 1 ? QString(QCoreApplication::translate("Connections","No ended connections"))
        : controller_->connectionsPaused() ? QString(QCoreApplication::translate("Connections","Paused")) + QChar(10) + QString(QCoreApplication::translate("Connections","Resume refresh to continue sampling"))
        : !controller_->connectionsCurrent() ? QString(QCoreApplication::translate("Connections","Reading connections…"))
        : QString(QCoreApplication::translate("Connections","No active connections")));
    UiText::set(empty_,"text",setupEmpty ? setup.title : LocalizedText::literal(emptyText));
    // 连接空态：失败给「查看日志」，无匹配给「清除筛选」，暂停给「恢复刷新」，
    // 未就绪说明缺什么（R7）。已就绪且未暂停时不放死按钮：采样本来就是自动的。
    const bool failed = !controller_->connectionError().isEmpty();
    const bool noMatch = model_.rowCount() > 0;
    const bool paused = controller_->connectionsPaused();
    // 空态标题、按钮与可见性必须来自同一判定：setupEmpty 一旦成立，标题与动作都走 setup 文案。
    const bool needsSetup = setupEmpty;
    if (auto* action = emptyStateAction(table_)) {
        if (action->property("primary").toBool() != needsSetup) {
            action->setProperty("primary", needsSetup);
            action->setProperty("quiet", !needsSetup);
            action->style()->unpolish(action);
            action->style()->polish(action);
        }
    }
    // 空态按钮的共享文案按 LocalizedText 绑定；QString 链只复用刚渲染的文本。
    auto* emptyAction = emptyStateAction(table_);
    if (needsSetup && emptyAction) UiText::set(emptyAction,"text",setup.action);
    const QString text = needsSetup ? (emptyAction ? emptyAction->text() : QString()) : filter_.rowCount() > 0 ? QString() : failed ? QString(QCoreApplication::translate("Connections","View logs"))
        : noMatch ? QString(QCoreApplication::translate("Connections","Clear filters"))
        : paused ? QString(QCoreApplication::translate("Connections","Resume refresh"))
        : QString();
    // 空态按钮随原因改文案：可访问名与文案同源，读屏不能只听到通用"按钮"。
    if (auto* action = emptyStateAction(table_))
        action->setAccessibleName(text.isEmpty() ? QCoreApplication::translate("Connections","Connection empty-state action") : text);
    setEmptyStateAction(table_, text, [this, failed, noMatch, paused] {
        if (failed) emit logRequested();
        else if (noMatch) filter_.setFilterFixedString({});
        // P3-A：暂停态的空态动作必须是真正的刷新——切回未暂停会重启采样并立刻重读一次；
        // 以前这里调的是只刷新代理组的 refresh()，对连接没有任何作用。
        else if (paused) controller_->setConnectionsPaused(false);
        else if (!controller_->state().ready) {
            const auto& current = controller_->state();
            if (current.activeProfile.isEmpty()) emit profileSetupRequested();

        }
    });
}

void ProxyConnectionsPage::setFeedback(const QString& text, const QString& tone, const QString& details) {
    feedback_ = text;
    feedbackDetails_ = !text.isEmpty() && details.startsWith(text+"\n") ? details.mid(text.size()+1) : QString();
    // 文案与 tone 一起缓存：离开再回来由 refresh() 重放，语义色不随重放丢失。
    feedbackTone_ = text.isEmpty() ? QString() : tone;
    refreshPresentation();
}

void ProxyConnectionsPage::rememberBookmark() {
    if (!table_ || !controller_->connectionsVisible()) return;
    previousPausedAt_ = controller_->connectionsPaused() ? controller_->connectionSampleTime() : QString();
    returnScroll_ = table_->verticalScrollBar()->value();
    returnSelection_.clear();
    const auto rows = table_->selectionModel()->selectedRows();
    if (!rows.isEmpty()) returnSelection_ = rows.first().data(Qt::UserRole).toString();
}

void ProxyConnectionsPage::flushPreferences() {
    if (options_) options_->flushPreferences();
}

} // namespace banapig