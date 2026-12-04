// CONTRACT owner=ui layer=ui
// invariant: only redacted bounded log rows reach the display and exports
// forbidden: storing raw core logs or confusing paused display with stopped collection
// lifecycle: view lifetime owns subscriptions; clear and pause preserve explicit source scope
// tests: log_commands_ui, log_pause_clear_ui
// spec: docs/architecture.md
#include "LogPanel.h"
#include <QTimer>
#include <QHideEvent>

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
#include <QDir>
#include <QEvent>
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

namespace banapig {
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
    auto* panel = new QWidget;
    auto* logLayout = new QVBoxLayout(panel);
    logLayout->setContentsMargins(0, 0, 0, 0);
    logLayout->setSpacing(UiTheme::Spacing2);
    layout->addWidget(panel, 1);

    search_ = new QLineEdit;
    search_->setObjectName(tunnel ? "tunnelLogSearch" : "logSearch");
    search_->setPlaceholderText("搜索日志…");
    search_->setAccessibleName("搜索日志");
    search_->setClearButtonEnabled(true);
    actions->addWidget(search_);

    // 级别只表达「日志级别」这一个事实：来源由本实例在构造时固定，选择具体级别不再改订阅或
    // 隐藏 WireGuard 行（隧道页把未带级别标记的事件按「信息」归级，级别下拉对两页同样生效）。
    // 下拉需要可见标签：此前只有 tooltip/可访问名，看得见控件的人都不知道它在筛哪一维（P5）。
    auto* levelGroup = new QWidget;
    levelGroup->setObjectName(tunnel ? "tunnelLogLevelGroup" : "logLevelGroup");
    auto* levelRow = new QHBoxLayout(levelGroup);
    levelRow->setContentsMargins(0, 0, 0, 0);
    levelRow->setSpacing(UiTheme::InlineGap1);
    auto* levelLabel = new QLabel(QStringLiteral("级别"), levelGroup);
    levelLabel->setObjectName(tunnel ? "tunnelLogLevelLabel" : "logLevelLabel");
    levelLabel->setProperty("secondary", true);
    levelLabel->setAccessibleName(QStringLiteral("日志级别"));
    filter_ = new CompactComboBox(levelGroup);
    filter_->setObjectName(tunnel ? "tunnelLogLevelFilter" : "logLevelFilter");
    filter_->setAccessibleName("日志级别筛选");
    filter_->setAccessibleDescription("只筛选本页来源，不改变内核日志订阅");
    filter_->setToolTip("只筛选本页来源的日志级别；不改变内核日志订阅");
    for (const auto& pair : QList<QPair<QString, QString>>{{"全部", "all"}, {"调试", "debug"}, {"信息", "info"}, {"警告", "warning"}, {"错误", "error"}})
        filter_->addItem(pair.first, pair.second);
    levelLabel->setBuddy(filter_);
    levelRow->addWidget(levelLabel);
    levelRow->addWidget(filter_);
    actions->addWidget(levelGroup);

    pause_ = button("暂停显示");
    pause_->setObjectName(tunnel ? "tunnelPauseLogs" : "pauseLogs");
    pause_->setCheckable(true);
    pause_->setToolTip("冻结当前视图并停止详细日志流；恢复后继续接收");
    actions->addWidget(pause_);

    auto* more = new MenuPushButton("日志选项");
    more->setObjectName(tunnel ? "tunnelLogOptionsButton" : "logOptionsButton");
    actions->addWidget(more);
    menu_ = new QMenu(more);
    menu_->setObjectName(tunnel ? "tunnelLogOptionsMenu" : "logOptionsMenu");
    more->setMenu(menu_);
    if(!tunnel){
        debugCapture_=menu_->addAction("临时采集调试日志");debugCapture_->setObjectName("captureDebugLogs");debugCapture_->setCheckable(true);
        debugCapture_->setToolTip("最多10分钟；暂停、离开日志页或运行上下文改变后结束，不改常规日志设置");
        debugTimer_=new QTimer(this);debugTimer_->setObjectName("debugLogCaptureTimer");debugTimer_->setSingleShot(true);debugTimer_->setInterval(10*60*1000);
        auto* stop=new QToolButton;stop->setObjectName("stopDebugLogCapture");stop->setDefaultAction(debugCapture_);actions->addWidget(stop);stop->hide();
        connect(debugCapture_,&QAction::toggled,this,[this,stop](bool enabled){
            debugCapture_->setText(enabled?"结束调试采集":"临时采集调试日志");stop->setVisible(enabled);
            if(enabled){debugGeneration_=controller_->state().generation;debugTimer_->start();}else debugTimer_->stop();
            applyStream();
        });
        connect(debugTimer_,&QTimer::timeout,this,[this]{debugCapture_->setChecked(false);});
        menu_->addSeparator();
    }

    // 唯一所有权：导出/目录/清空/暂停/回到最新只在这里定义，两个实例复用同一实现。
    export_ = new QAction("导出诊断…", this);
    export_->setObjectName(tunnel ? "tunnelExportDiagnostics" : "exportDiagnostics");
    export_->setToolTip("导出控制器记录的全部来源（代理核心/隧道/应用/错误）最近日志；已脱敏，不含订阅配置或连接快照");
    auto* exportButton = new QToolButton;
    exportButton->setObjectName(tunnel ? "tunnelExportDiagnosticsButton" : "exportDiagnosticsButton");
    exportButton->setAccessibleName(QStringLiteral("导出脱敏诊断（全部来源）"));
    exportButton->setToolButtonStyle(Qt::ToolButtonTextOnly);
    exportButton->setDefaultAction(export_);
    // 可见文案必须写明范围：导出的是控制器全部来源，不只是本页来源（P2 复核③）。
    exportButton->setText("导出诊断…");
    actions->addWidget(exportButton);
    connect(export_, &QAction::triggered, this, [this] {
        const auto path = QFileDialog::getSaveFileName(this, "导出全部来源的脱敏日志",
            QDir::homePath() + "/Banapig-diagnostics.json", "JSON (*.json)");
        if (!path.isEmpty()) controller_->exportDiagnostics(path);
    });

    logLayout->addWidget(toolbar);
    view_ = new QPlainTextEdit;
    view_->setObjectName(tunnel ? "tunnelLogView" : "logView");
    view_->setAccessibleName(tunnel ? QStringLiteral("隧道日志内容") : QStringLiteral("代理日志内容"));
    view_->setReadOnly(true);
    view_->setProperty("readingSurface",true);
    view_->setLineWrapMode(QPlainTextEdit::NoWrap);
    view_->setMaximumBlockCount(2000);
    logLayout->addWidget(view_, 1);
    renderTimer_=new QTimer(this);renderTimer_->setSingleShot(true);renderTimer_->setInterval(100);
    connect(renderTimer_,&QTimer::timeout,this,[this]{if(active_&&isVisible())refresh();});

    auto* wrap = menu_->addAction("自动换行");
    wrap->setObjectName(tunnel ? "tunnelWrapLogs" : "wrapLogs");
    wrap->setCheckable(true);
    connect(wrap, &QAction::toggled, view_, [this](bool enabled) {
        const auto cursor = view_->textCursor();
        view_->setLineWrapMode(enabled ? QPlainTextEdit::WidgetWidth : QPlainTextEdit::NoWrap);
        view_->setTextCursor(cursor);
    });
    menu_->addSeparator();
    auto* copyAction = menu_->addAction("复制选中");
    copyAction->setEnabled(false);
    connect(view_, &QPlainTextEdit::copyAvailable, copyAction, &QAction::setEnabled);
    connect(copyAction, &QAction::triggered, view_, &QPlainTextEdit::copy);
    clear_ = menu_->addAction("清空视图");
    clear_->setObjectName(tunnel ? "tunnelClearLogView" : "clearLogView");
    clear_->setToolTip("只清除本页来源的内存日志，不影响另一来源或磁盘日志；未暂停时新日志继续出现");
    menu_->addSeparator();
    directory_ = menu_->addAction("日志目录");
    view_->setToolTip("仅日志页可见时接收日志；最多保留 2000 行。");
    connect(directory_, &QAction::triggered, this, [this] { openDirectory(controller_->dataRoot() + "/logs"); });

    // 空/无匹配/未连接/已暂停/刚清空彼此区分，不再用一块空白面板顶替状态（状态呈现规格：禁止空表格）。
    empty_ = new QLabel(view_->viewport());
    empty_->setObjectName(tunnel ? "tunnelLogEmptyState" : "logEmptyState");
    empty_->setAccessibleName(QStringLiteral("日志空态说明"));
    empty_->setWordWrap(true);
    empty_->setTextFormat(Qt::PlainText);
    empty_->setAttribute(Qt::WA_TransparentForMouseEvents);
    auto* placeholder = new QVBoxLayout(view_->viewport());
    placeholder->setContentsMargins(UiTheme::Spacing4, UiTheme::Spacing4, UiTheme::Spacing4, 0);
    placeholder->addWidget(empty_);
    emptyAction_ = button("查看运行状态");
    emptyAction_->setObjectName(tunnel ? "tunnelLogEmptyAction" : "logEmptyAction");
    placeholder->addWidget(emptyAction_, 0, Qt::AlignLeft);
    connect(emptyAction_, &QPushButton::clicked, this, [this] {
        if (!search_->text().isEmpty() || filter_->currentData().toString() != "all") {
            search_->clear(); filter_->setCurrentIndex(filter_->findData("all"));
        } else emit runPageRequested();
    });
    placeholder->addStretch();
    empty_->hide();

    // 回到最新是浮层胶囊：贴在文本视口右下角，不占工具条骨架行，收起/显示都不改变页面几何。
    follow_ = button("回到最新");
    follow_->setObjectName(tunnel ? "tunnelFollowLatestLogs" : "followLatestLogs");
    follow_->setAccessibleName(QStringLiteral("回到最新"));
    follow_->setToolTip("滚动到最新记录");
    follow_->setParent(view_->viewport());
    follow_->hide();
    view_->viewport()->installEventFilter(this);
    connect(follow_, &QPushButton::clicked, this, &LogPanel::followLatest);

    connect(view_->verticalScrollBar(), &QScrollBar::valueChanged, this, [this] { updateFollowVisibility(); });
    connect(controller_, &AppController::stateChanged, this, &LogPanel::refresh);
    connect(search_, &QLineEdit::textChanged, this, &LogPanel::refresh);
    connect(filter_, &QComboBox::currentIndexChanged, this, [this] { refresh(); });
    connect(pause_, &QPushButton::toggled, this, [this](bool paused) {
        paused_ = paused;
        if(paused&&debugCapture_)debugCapture_->setChecked(false);
        pause_->setText(paused ? "恢复显示" : "暂停显示");
        pausedLines_ = paused ? controller_->diagnostics()->lines() : QStringList{};
        applyStream();
        refresh();
    });
    connect(clear_, &QAction::triggered, this, [this] {
        cleared_ = true;
        pausedLines_.clear();
        controller_->clearLogView(area_ == WorkspaceArea::Tunnel ? "tunnel" : "proxy");
        refresh();
    });
}

QString LogPanel::levelOfLine(const QString& line) {
    const auto level = Diagnostics::levelOf(line);
    // 未带级别标记的来源行（WireGuard 事件、部分内核输出）按「信息」呈现；否则级别下拉会像旧实现
    // 那样「选任何具体级别都把隧道页清空」。
    return level.isEmpty() || level == QStringLiteral("app") ? QStringLiteral("info") : level;
}

bool LogPanel::matchesSource(const QString& line) const {
    const auto group = QStringView(line).sliced(qMin(qsizetype{20}, line.size()));
    if (area_ == WorkspaceArea::Tunnel) return group.startsWith(u"[wireguard] ");
    // 代理页只收代理核心来源；应用/错误/隧道行属于其他来源，导出时才按「全部来源」一并带走。
    return group.startsWith(u"[core] ") || group.startsWith(u"[core-log] ");
}

bool LogPanel::matches(const QString& line) const {
    if (!line.contains(search_->text(), Qt::CaseInsensitive)) return false;
    if (!matchesSource(line)) return false;
    const auto level = filter_->currentData().toString();
    return level == QStringLiteral("all") || levelOfLine(line) == level;
}

bool LogPanel::streamWanted() const {
    // 隧道页的 WireGuard 行由应用侧写入模型，不依赖内核日志流；代理页才需要内核流。
    return active_ && isVisible() && !paused_ && area_ == WorkspaceArea::Proxy;
}

void LogPanel::applyStream() {
    if (area_ == WorkspaceArea::Proxy) {
        controller_->setDiagnosticsLevel(debugCapture_&&debugCapture_->isChecked()?QStringLiteral("debug"):QStringLiteral("all"));
    }
    controller_->setDiagnosticsVisible(streamWanted());
}

void LogPanel::setActive(bool active) {
    active_ = active;
    if(!active&&debugCapture_)debugCapture_->setChecked(false);
    if (active_) for (const auto& line:controller_->diagnostics()->lines())
        if (matchesSource(line)) { cleared_=false; break; }
    applyStream();
    if (active_) refresh();
}

void LogPanel::refresh() {
    if(debugCapture_){
        if(debugCapture_->isChecked()&&(!controller_->state().ready||controller_->state().generation!=debugGeneration_||controller_->state().exiting))debugCapture_->setChecked(false);
        debugCapture_->setEnabled(streamWanted()&&controller_->state().ready&&!controller_->state().exiting);
    }
    export_->setEnabled(!controller_->state().busy && !controller_->state().exiting);
    export_->setToolTip(controller_->state().exiting ? "正在退出" : controller_->state().busy ? "操作进行中" :
        "导出全部来源的脱敏日志，不含配置或连接快照");
    const auto& all = paused_ ? pausedLines_ : controller_->diagnostics()->lines();
    QStringList filtered;
    for (const auto& line : all) if (matches(line)) filtered.append(line);
    updateEmptyState();
    if (filtered != displayed_) {
        bool prefix = filtered.size() >= displayed_.size();
        for (int i = 0; prefix && i < displayed_.size(); ++i) prefix = filtered[i] == displayed_[i];
        if (prefix) {
            const int before = displayed_.size();
            for (int i = before; i < filtered.size(); ++i) appendToView(filtered[i]);
        } else {
            rebuildView(filtered);
        }
    }
    updateFollowVisibility();
}

void LogPanel::appendLine(const QString& line) {
    if (!active_ || !matchesSource(line)) return;
    if (!paused_) cleared_ = false;
    if (paused_) return;
    // Render the bounded model in batches, including its priority eviction; never keep discarded debug rows alive in a second buffer.
    if(!renderTimer_->isActive())renderTimer_->start();
}

void LogPanel::appendToView(const QString& line) {
    if (empty_) empty_->hide();
    if (emptyAction_) emptyAction_->hide();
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
}

void LogPanel::rebuildView(const QStringList& lines) {
    displayed_ = lines;
    auto* scroll = view_->verticalScrollBar();
    const int position = scroll->value();
    const bool follow = position == scroll->maximum() && !view_->textCursor().hasSelection();
    view_->setPlainText(lines.join('\n'));
    scroll->setValue(follow ? scroll->maximum() : position);
}

void LogPanel::updateEmptyState() {
    if (!empty_) return;
    const auto& all = paused_ ? pausedLines_ : controller_->diagnostics()->lines();
    bool anySource = false, anyMatch = false;
    for (const auto& line : all) {
        if (!matchesSource(line)) continue;
        anySource = true;
        if (matches(line)) { anyMatch = true; break; }
    }
    const bool filtered = !search_->text().isEmpty() || filter_->currentData().toString() != QStringLiteral("all");
    QString title, detail;
    if (!anyMatch) {
        if (paused_) {
            title = "已暂停";
            detail = cleared_ ? "视图已清空，恢复显示后继续接收"
                              : filtered ? "当前筛选没有匹配的日志；恢复显示后继续接收" : "恢复显示后继续接收";
        } else if (anySource && filtered) {
            title = "没有匹配的日志";
            detail = "请调整搜索或级别";
        } else if (cleared_) {
            title = "视图已清空";
            detail = "新日志会继续出现；磁盘日志未删除";
        } else if (area_ == WorkspaceArea::Tunnel) {
            // 「未连接」与「已连接但还没有事件」是两种结论，不能共用一句「还没有隧道日志」。
            const auto tunnel = controller_->tunnelLink();
            const bool connected = tunnel && tunnel->active();
            title = "暂无日志";
            detail = connected ? "连接建立后这里记录 WireGuard 事件" : "连接隧道后这里记录 WireGuard 事件";
        } else if (!controller_->state().ready) {
            title = "暂无日志";
            detail = "启动内核后才会收到代理日志";
        } else {
            title = "暂无日志";
            detail = "内核输出出现后这里会记录";
        }
    }
    empty_->setText(anyMatch ? QString() : title);
    empty_->setToolTip(detail);
    empty_->setVisible(!anyMatch);
    emptyAction_->setVisible(!anyMatch && filtered);
    emptyAction_->setText(filtered ? "重置筛选" : "查看运行状态");
}

void LogPanel::updateFollowVisibility() {
    if (!follow_) return;
    const bool history = view_->verticalScrollBar()->value() < view_->verticalScrollBar()->maximum();
    follow_->setEnabled(history);
    follow_->setVisible(history);
    if (history) { positionFollow(); follow_->raise(); }
}

void LogPanel::positionFollow() {
    if (!follow_ || !view_) return;
    follow_->adjustSize();
    const auto area = view_->viewport()->rect().adjusted(
        UiTheme::Spacing3, UiTheme::Spacing3, -UiTheme::Spacing3, -UiTheme::Spacing3);
    follow_->move(area.right() - follow_->width(), area.bottom() - follow_->height());
}

bool LogPanel::eventFilter(QObject* watched, QEvent* event) {
    if (watched == view_->viewport() && (event->type() == QEvent::Resize || event->type() == QEvent::Show))
        positionFollow();
    return QWidget::eventFilter(watched, event);
}
void LogPanel::hideEvent(QHideEvent* event){
    QWidget::hideEvent(event);renderTimer_->stop();if(debugCapture_)debugCapture_->setChecked(false);applyStream();
}

void LogPanel::followLatest() {
    auto cursor = view_->textCursor();
    cursor.clearSelection();
    view_->setTextCursor(cursor);
    auto* scroll = view_->verticalScrollBar();
    scroll->setValue(scroll->maximum());
    updateFollowVisibility();
}

} // namespace banapig
