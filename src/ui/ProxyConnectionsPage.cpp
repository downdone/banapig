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
    setAccessibleName(QStringLiteral("代理连接页"));
    buildUi();
    refresh();
    syncState();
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
    stats_ = new ElidedLabel("流量 —");
    stats_->setObjectName("connectionStats");
    stats_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    summary->addWidget(stats_, 1);
    pause_ = button("暂停刷新");
    pause_->setObjectName("pauseConnections");
    pause_->setCheckable(true);
    pause_->setToolTip("暂停采样并保留阅读快照；恢复后先建立新基线");
    summary->addWidget(pause_);
    connect(pause_, &QPushButton::clicked, controller_, &AppController::setConnectionsPaused);

    detailsAction_ = new QAction("详情", this);
    detailsAction_->setObjectName("connectionDetailsAction");
    orderAction_ = new QAction("恢复默认顺序", this);
    orderAction_->setObjectName("defaultConnectionOrder");
    orderAction_->setToolTip("恢复内核返回的顺序");
    closeAll_ = new QAction("断开全部…", this);
    closeAll_->setObjectName("closeAllConnections");
    closeAll_->setToolTip("关闭内核全部活动连接，需要确认");
    auto* closeAllButton = actionButton(closeAll_, summary, "closeAllConnectionsButton");
    closeAllButton->setProperty("danger", true);
    content->addWidget(summary_);

    connect(detailsAction_, &QAction::triggered, this, [this] { emit detailsRequested(false); });
    connect(orderAction_, &QAction::triggered, this, [this] { if (table_) table_->sortByColumn(-1, Qt::AscendingOrder); });
    connect(closeAll_, &QAction::triggered, this, [this] {
        if (QMessageBox::question(this, "关闭全部活动连接",
                "将关闭内核当前的全部活动连接，正在进行的请求可能中断。继续？",
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes) controller_->closeAllConnections();
    });

    viewTabs_ = new QTabBar;
    viewTabs_->setObjectName("connectionView");
    viewTabs_->setExpanding(false);
    viewTabs_->setDrawBase(false);
    viewTabs_->addTab("活动连接");
    viewTabs_->addTab("已结束");
    viewTabs_->setToolTip("离开快照仅表示本页观察到条目消失；最多保留 1000 条，隐藏后清空");
    auto* searchToolbar = new QWidget;
    searchToolbar->setObjectName("connectionToolbar");
    auto* tools = new WrapLayout(searchToolbar);
    tools->addWidget(viewTabs_);
    tools->addWidget(pause_);
    search_ = new QLineEdit;
    search_->setObjectName("connectionsSearch");
    search_->setAccessibleName(QStringLiteral("搜索活动与已结束连接"));
    search_->setPlaceholderText("搜索目标、规则、链路或进程…");
    search_->setClearButtonEnabled(true);
    tools->addWidget(search_);
    content->addWidget(searchToolbar);

    filter_.setSourceModel(&model_);
    filter_.setFilterKeyColumn(0);
    filter_.setFilterRole(Qt::UserRole + 2);
    filter_.setSortRole(Qt::UserRole + 1);
    filter_.setFilterCaseSensitivity(Qt::CaseInsensitive);
    connect(viewTabs_, &QTabBar::currentChanged, this, &ProxyConnectionsPage::refresh);

    table_ = new QTableView;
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
    empty_ = emptyState(table_, "暂无活动连接", true);
    empty_->setAccessibleName(QStringLiteral("连接空态说明"));
    empty_->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    if (auto* placeholder = table_->viewport()->layout()) {
        placeholder->setContentsMargins(UiTheme::Spacing4, UiTheme::Spacing4, UiTheme::Spacing4, 0);
        placeholder->setAlignment(empty_, Qt::AlignTop);
        placeholder->setAlignment(emptyStateAction(table_), Qt::AlignLeft);
    }
    auto* bottom = new QHBoxLayout;
    hint_ = new ElidedLabel("内核未就绪");
    hint_->setObjectName("connectionSamplingStatus");
    hint_->setProperty("secondary", true);
    // P5 错误语义色：采样/搜索失败时这一行用既有 QSS 状态色（QLabel[cardState][tone]）标记，
    // 与配置卡同一套 token；正常情况下仍是次级文字。
    hint_->setProperty("cardState", true);
    hint_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    bottom->addWidget(hint_, 1);
    // P3-A：底栏只留真正可见且有语义的写动作（断开选中）。详情/复制详情由右键菜单、
    // Enter 与双击提供；原来在这里创建后立刻 hide 的 details/copy 按钮已删除。
    closeButton_ = button("断开选中", bottom);
    closeButton_->setObjectName("closeSelectedConnection");
    closeButton_->setProperty("danger", true);
    closeButton_->setToolTip("关闭所选的当前连接；已结束的连接不需要断开");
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

    connect(options_, &ConnectionOptions::searchFeedback, this, [this](const QString& error) { searchError_ = error; refresh(); });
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
    auto* inspect = menu->addAction("详情");
    connect(inspect, &QAction::triggered, this, [this, id] { if (locateRow(id)) emit detailsRequested(false); });
    auto* duplicate = menu->addAction("复制详情");
    connect(duplicate, &QAction::triggered, this, [this, id] { if (locateRow(id)) emit detailsRequested(true); });
    menu->addSeparator();
    auto* close = menu->addAction("断开选中");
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
    const auto error = controller_->connectionError();
    const bool paused = controller_->connectionsPaused();
    {
        const QSignalBlocker block(pause_);
        pause_->setChecked(paused);
        pause_->setText(paused ? "恢复刷新" : "暂停刷新");
    }
    {
        const QSignalBlocker block(viewTabs_);
        const auto totals = controller_->connectionTotals();
        const auto count = totals.contains("active_count") ? QString::number(totals.value("active_count").toInt()) : QString("—");
        viewTabs_->setTabText(0, (paused || totals.value("_paused").toBool() ? QString("快照 ") : QString("活动 ")) + count);
        viewTabs_->setTabText(1, QString("已结束 %1").arg(controller_->closedConnections().size()));
    }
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
    updateSummary();
    syncState();
    const auto measured = QDateTime::fromString(controller_->connectionSampleTime(), Qt::ISODateWithMs).toLocalTime();
    // 采样状态与时间分开表达：过期数据必须带「已过期」，不能用旧值冒充当前值。
    const auto totals = controller_->connectionTotals();
    const auto sampling = paused ? QString("已暂停")
        : totals.value("_paused").toBool() ? QString("正在恢复…")
        : !error.isEmpty() ? (controller_->connectionsStale() ? QString("刷新失败 · 显示上次快照") : QString("采样失败"))
        : QString();
    const QString snapshotNotice = !previousPausedAt_.isEmpty() && !controller_->connectionsPaused()
        ? QString("原暂停快照（%1）已失效，当前为重新采样；原连接可能已结束").arg(previousPausedAt_) : QString();
    QStringList notices;
    const auto status=searchError_.isEmpty()?sampling:QString("搜索条件无效");
    if (!status.isEmpty()) notices.append(status);
    if (measured.isValid()) notices.append("更新于 "+measured.toString("HH:mm:ss"));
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
        + (measured.isValid() ? "\n上次成功采样：" + measured.toString("yyyy-MM-dd HH:mm:ss t") : QString())
        + (searchError_.isEmpty() ? QString() : "\n" + searchError_)
        + "\n采样时间为本机成功接收时间；累计量来自内核。离开快照不代表TCP断开原因，暂停间隙不推断离开，隐藏后清空。");
}

void ProxyConnectionsPage::updateSummary() {
    const auto totals = controller_->connectionTotals();
    const auto amount = [&totals](const QString& key, bool rate = false) {
        return totals.value(key).isDouble() ? ActivityTableModel::formatBytes(totals.value(key).toDouble()) + (rate ? "/s" : "") : QString("—");
    };
    stats_->setText(QString("↑ %1  ·  ↓ %2     上传 %3  ·  下载 %4")
        .arg(amount("_uploadTotal_rate", true), amount("_downloadTotal_rate", true),
             amount("uploadTotal"), amount("downloadTotal")));
    stats_->setToolTip("累计量来自内核启动至今的计数；速率由连续可见快照差值计算，首次或计数回退为未知");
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
    empty_->setText(!controller_->connectionError().isEmpty()
        ? (controller_->connectionsStale() ? QString("刷新失败 · 下方保留上次快照") + QChar(10) + QString("详情见状态栏或日志页") : QString("连接读取失败"))
        : !state.ready ? (state.activeProfile.isEmpty() ? setup.title
            : state.core == CoreState::Starting ? QString("正在启动内核…")
            : state.core == CoreState::Running ? QString("正在确认内核…")
            : state.core == CoreState::Stopping ? QString("正在停止内核…") : QString("内核未就绪"))
        : model_.rowCount() > 0 ? QString("没有匹配的连接") + QChar(10) + QString("请调整搜索条件")
        : viewTabs_->currentIndex() == 1 ? QString("内核已就绪，暂无已结束的连接")
        : controller_->connectionsPaused() ? QString("已暂停") + QChar(10) + QString("恢复刷新后继续采样")
        : !controller_->connectionsCurrent() ? QString("正在读取连接…")
        : QString("内核已就绪，暂无活动连接"));
    // 连接空态：失败给「查看日志」，无匹配给「清除筛选」，暂停给「恢复刷新」，
    // 未就绪说明缺什么（R7）。已就绪且未暂停时不放死按钮：采样本来就是自动的。
    const bool failed = !controller_->connectionError().isEmpty();
    const bool noMatch = model_.rowCount() > 0;
    const bool paused = controller_->connectionsPaused();
    const bool canStartCore = state.core == CoreState::Stopped || state.core == CoreState::Failed;
    const bool needsSetup = !failed && !noMatch && !state.ready && state.activeProfile.isEmpty();
    if (auto* action = emptyStateAction(table_)) {
        if (action->property("primary").toBool() != needsSetup) {
            action->setProperty("primary", needsSetup);
            action->setProperty("quiet", !needsSetup);
            action->style()->unpolish(action);
            action->style()->polish(action);
        }
    }
    const QString text = filter_.rowCount() > 0 ? QString() : failed ? QString("查看日志")
        : noMatch ? QString("清除筛选")
        : !state.ready ? (needsSetup ? setup.action : canStartCore ? QString("启动内核") : QString())
        : paused ? QString("恢复刷新")
        : QString();
    // 空态按钮随原因改文案：可访问名与文案同源，读屏不能只听到通用"按钮"。
    if (auto* action = emptyStateAction(table_))
        action->setAccessibleName(text.isEmpty() ? QStringLiteral("连接空态操作") : text);
    setEmptyStateAction(table_, text, [this, failed, noMatch, paused] {
        if (failed) emit logRequested();
        else if (noMatch) filter_.setFilterFixedString({});
        // P3-A：暂停态的空态动作必须是真正的刷新——切回未暂停会重启采样并立刻重读一次；
        // 以前这里调的是只刷新代理组的 refresh()，对连接没有任何作用。
        else if (paused) controller_->setConnectionsPaused(false);
        else if (!controller_->state().ready) {
            const auto& current = controller_->state();
            if (current.activeProfile.isEmpty()) emit profileSetupRequested();
            else if (current.core == CoreState::Stopped || current.core == CoreState::Failed) controller_->startCore();
        }
    });
}

void ProxyConnectionsPage::setFeedback(const QString& text, const QString& tone, const QString& details) {
    feedback_ = text;
    feedbackDetails_ = !text.isEmpty() && details.startsWith(text+"\n") ? details.mid(text.size()+1) : QString();
    // 文案与 tone 一起缓存：离开再回来由 refresh() 重放，语义色不随重放丢失。
    feedbackTone_ = text.isEmpty() ? QString() : tone;
    refresh();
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