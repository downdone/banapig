#include "LogPanel.h"

#include "CompactComboBox.h"
#include "MenuPushButton.h"
#include "UiIcons.h"
#include "UiTheme.h"
#include "WindowUiFactories.h"
#include "WrapLayout.h"
#include "app/AppController.h"
#include "diagnostics/Diagnostics.h"

#include <QAction>
#include <QComboBox>
#include <QDateTime>
#include <QDir>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QStyle>
#include <QTextCursor>
#include <QToolButton>
#include <QVBoxLayout>

namespace mlash {
using namespace WindowParts;

LogPanel::LogPanel(AppController* controller, WorkspaceArea area, QWidget* parent)
    : QWidget(parent), controller_(controller), area_(area) {
    const bool tunnel = area_ == WorkspaceArea::Tunnel;
    setObjectName(tunnel ? "tunnelLogPanel" : "proxyLogPanel");
    setAccessibleName(tunnel ? QStringLiteral("隧道日志面板") : QStringLiteral("代理日志面板"));
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(UiTheme::PanelGap);

    auto* toolbar = new QWidget;
    toolbar->setObjectName(tunnel ? "tunnelLogToolbar" : "logToolbar");
    auto* actions = new WrapLayout(toolbar);
    auto* panel = WindowParts::panel();
    auto* logLayout = new QVBoxLayout(panel);
    logLayout->setContentsMargins(UiTheme::Spacing3, UiTheme::Spacing3, UiTheme::Spacing3, UiTheme::Spacing3);
    logLayout->setSpacing(UiTheme::Spacing2);
    layout->addWidget(panel, 1);

    search_ = new QLineEdit;
    search_->setObjectName(tunnel ? "tunnelLogSearch" : "logSearch");
    search_->setPlaceholderText("搜索日志…");
    search_->setAccessibleName("搜索日志");
    search_->setClearButtonEnabled(true);
    actions->addWidget(search_);

    filter_ = new CompactComboBox;
    filter_->setObjectName(tunnel ? "tunnelLogLevelFilter" : "logLevelFilter");
    // 代理页只排除隧道来源，保留应用/错误行；隧道页只有 WireGuard 来源，级别之外不再提供来源项。
    for (const auto& pair : QList<QPair<QString, QString>>{{"全部", "all"}, {"调试", "debug"}, {"信息", "info"}, {"警告", "warning"}, {"错误", "error"}})
        filter_->addItem(pair.first, pair.second);
    actions->addWidget(filter_);

    pause_ = button("暂停显示");
    pause_->setObjectName(tunnel ? "tunnelPauseLogs" : "pauseLogs");
    pause_->setCheckable(true);
    actions->addWidget(pause_);

    auto* more = new MenuPushButton("日志选项");
    more->setObjectName(tunnel ? "tunnelLogOptionsButton" : "logOptionsButton");
    actions->addWidget(more);
    auto* menu = new QMenu(more);
    menu->setObjectName(tunnel ? "tunnelLogOptionsMenu" : "logOptionsMenu");
    more->setMenu(menu);

    auto* exportAction = new QAction("导出脱敏诊断…", this);
    exportAction->setObjectName(tunnel ? "tunnelExportDiagnostics" : "exportDiagnostics");
    auto* exportButton = new QToolButton;
    exportButton->setObjectName(tunnel ? "tunnelExportDiagnosticsButton" : "exportDiagnosticsButton");
    exportButton->setAccessibleName(QStringLiteral("导出脱敏诊断"));
    exportButton->setToolButtonStyle(Qt::ToolButtonTextOnly);
    exportButton->setDefaultAction(exportAction);
    exportButton->setText("导出诊断…");
    actions->addWidget(exportButton);
    connect(exportAction, &QAction::triggered, this, [this] {
        const auto path = QFileDialog::getSaveFileName(this, "导出脱敏诊断（不含订阅配置/连接快照）",
            QDir::homePath() + "/Mlash-diagnostics.json", "JSON (*.json)");
        if (!path.isEmpty()) controller_->exportDiagnostics(path);
    });

    logLayout->addWidget(toolbar);
    view_ = new QPlainTextEdit;
    view_->setObjectName(tunnel ? "tunnelLogView" : "logView");
    view_->setAccessibleName(tunnel ? QStringLiteral("隧道日志内容") : QStringLiteral("代理日志内容"));
    view_->setReadOnly(true);
    view_->setLineWrapMode(QPlainTextEdit::NoWrap);
    view_->setMaximumBlockCount(2000);
    logLayout->addWidget(view_, 1);

    auto* wrap = menu->addAction("自动换行");
    wrap->setObjectName(tunnel ? "tunnelWrapLogs" : "wrapLogs");
    wrap->setCheckable(true);
    connect(wrap, &QAction::toggled, view_, [this](bool enabled) {
        const auto cursor = view_->textCursor();
        view_->setLineWrapMode(enabled ? QPlainTextEdit::WidgetWidth : QPlainTextEdit::NoWrap);
        view_->setTextCursor(cursor);
    });
    menu->addSeparator();
    auto* copyAction = menu->addAction("复制选中");
    copyAction->setEnabled(false);
    connect(view_, &QPlainTextEdit::copyAvailable, copyAction, &QAction::setEnabled);
    connect(copyAction, &QAction::triggered, view_, &QPlainTextEdit::copy);
    auto* clear = menu->addAction("清空视图");
    clear->setObjectName(tunnel ? "tunnelClearLogView" : "clearLogView");
    menu->addSeparator();
    auto* directory = menu->addAction("日志目录");
    view_->setToolTip("仅日志页可见时接收日志；最多保留 2000 行。");

    // 空/无匹配/未就绪不能表现为一块空白面板（状态呈现规格：禁止空表格）。
    empty_ = new QLabel(view_->viewport());
    empty_->setObjectName(tunnel ? "tunnelLogEmptyState" : "logEmptyState");
    empty_->setAccessibleName(QStringLiteral("日志空态说明"));
    empty_->setWordWrap(true);
    empty_->setTextFormat(Qt::PlainText);
    empty_->setAttribute(Qt::WA_TransparentForMouseEvents);
    auto* placeholder = new QVBoxLayout(view_->viewport());
    placeholder->setContentsMargins(UiTheme::Spacing4, UiTheme::Spacing4, UiTheme::Spacing4, 0);
    placeholder->addWidget(empty_);
    placeholder->addStretch();
    empty_->hide();

    follow_ = button("回到最新", WindowParts::ButtonTier::Quiet);
    follow_->setObjectName(tunnel ? "tunnelFollowLatestLogs" : "followLatestLogs");
    follow_->setToolTip("滚动到最新记录");
    actions->addWidget(follow_);
    connect(follow_, &QPushButton::clicked, this, &LogPanel::followLatest);
    connect(view_->verticalScrollBar(), &QScrollBar::valueChanged, this, [this](int value) {
        if (!follow_) return;
        const bool history = value < view_->verticalScrollBar()->maximum();
        follow_->setEnabled(history);
        follow_->setVisible(history);
    });
    follow_->hide();

    connect(search_, &QLineEdit::textChanged, this, &LogPanel::refresh);
    connect(filter_, &QComboBox::currentIndexChanged, this, [this] {
        applyFilterLevel();
        refresh();
    });
    connect(pause_, &QPushButton::toggled, this, [this](bool paused) {
        paused_ = paused;
        pause_->setText(paused ? "恢复显示" : "暂停显示");
        pausedLines_ = paused ? controller_->diagnostics()->lines() : QStringList{};
        controller_->setDiagnosticsVisible(active_ && isVisible() && !paused_);
        refresh();
    });
    connect(clear, &QAction::triggered, this, [this] {
        pausedLines_.clear();
        controller_->clearLogView();
        refresh();
    });
    connect(directory, &QAction::triggered, this, [this] { openDirectory(controller_->dataRoot() + "/logs"); });
}

QString LogPanel::streamLevel() const {
    if (area_ == WorkspaceArea::Tunnel) return QStringLiteral("wireguard");
    return filter_ ? filter_->currentData().toString() : QStringLiteral("all");
}

void LogPanel::setActive(bool active) {
    active_ = active;
    if (active_) applyFilterLevel();
    controller_->setDiagnosticsVisible(active_ && isVisible() && !paused_);
    if (active_) refresh();
}

void LogPanel::applyFilterLevel() {
    if (area_ == WorkspaceArea::Tunnel) {
        controller_->setDiagnosticsLevel(QStringLiteral("wireguard"));
        return;
    }
    controller_->setDiagnosticsLevel(streamLevel());
}

bool LogPanel::matches(const QString& line) const {
    if (!line.contains(search_->text(), Qt::CaseInsensitive)) return false;
    const auto group = QStringView(line).sliced(qMin(qsizetype{20}, line.size()));
    const bool tunnel = group.startsWith(u"[wireguard] ");
    // 来源归属：代理页只代理核心来源（[core]/[core-log]），隧道页只 WireGuard 来源；
    // 应用层消息不属于任何工作区日志页（旧数据页的 Global 形态已随 Data 退役）。
    const bool proxy = group.startsWith(u"[core] ") || group.startsWith(u"[core-log] ");
    if (area_ == WorkspaceArea::Tunnel ? !tunnel : !proxy) return false;
    const auto filter = filter_->currentData().toString();
    return filter == "all" || Diagnostics::levelOf(line) == filter;
}

void LogPanel::refresh() {
    const auto& all = paused_ ? pausedLines_ : controller_->diagnostics()->lines();
    QStringList filtered;
    for (const auto& line : all) if (matches(line)) filtered.append(line);
    updateEmptyState();
    if (filtered == displayed_) return;
    bool prefix = filtered.size() >= displayed_.size();
    for (int i = 0; prefix && i < displayed_.size(); ++i) prefix = filtered[i] == displayed_[i];
    if (prefix) {
        const int before = displayed_.size();
        for (int i = before; i < filtered.size(); ++i) appendToView(filtered[i]);
        return;
    }
    rebuildView(filtered);
}

void LogPanel::appendLine(const QString& line) {
    if (!active_ || paused_ || !view_ || !matches(line)) return;
    updateEmptyState();
    appendToView(line);
}

void LogPanel::appendToView(const QString& line) {
    if (empty_) empty_->hide();
    displayed_.append(line);
    if (displayed_.size() > 2000) displayed_.removeFirst();
    auto* scroll = view_->verticalScrollBar();
    const int position = scroll->value();
    const bool follow = position == scroll->maximum() && !view_->textCursor().hasSelection();
    auto cursor = QTextCursor(view_->document());
    cursor.movePosition(QTextCursor::End);
    if (!view_->document()->isEmpty()) cursor.insertBlock();
    cursor.insertText(line);
    scroll->setValue(follow ? scroll->maximum() : position);
    if (follow_) {
        const bool history = scroll->value() < scroll->maximum();
        follow_->setEnabled(history);
        follow_->setVisible(history);
    }
}

void LogPanel::rebuildView(const QStringList& lines) {
    displayed_ = lines;
    auto* scroll = view_->verticalScrollBar();
    const int position = scroll->value();
    const bool follow = position == scroll->maximum() && !view_->textCursor().hasSelection();
    view_->setPlainText(lines.join('\n'));
    scroll->setValue(follow ? scroll->maximum() : position);
    if (follow_) {
        const bool history = scroll->value() < scroll->maximum();
        follow_->setEnabled(history);
        follow_->setVisible(history);
    }
}

void LogPanel::updateEmptyState() {
    if (!empty_) return;
    const auto& all = paused_ ? pausedLines_ : controller_->diagnostics()->lines();
    bool any = false;
    for (const auto& line : all) if (matches(line)) { any = true; break; }
    QString reason;
    if (any) reason.clear();
    else if (!search_->text().isEmpty() || filter_->currentData() != "all") reason = QString("没有匹配的日志") + QChar(10) + QString("请调整搜索或级别");
    else if (area_ == WorkspaceArea::Tunnel) reason = "还没有隧道日志";
    else if (!controller_->state().ready) reason = QString("代理未就绪") + QChar(10) + QString("启动后才会收到代理日志");
    else if (paused_) reason = QString("已暂停") + QChar(10) + QString("恢复显示后继续接收");
    else reason = QString("还没有日志");
    empty_->setText(reason);
    empty_->setVisible(!reason.isEmpty());
}

void LogPanel::followLatest() {
    auto cursor = view_->textCursor();
    cursor.clearSelection();
    view_->setTextCursor(cursor);
    view_->verticalScrollBar()->setValue(view_->verticalScrollBar()->maximum());
}

} // namespace mlash