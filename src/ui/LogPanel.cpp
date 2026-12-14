#include "UiText.h"
#include "common/TranslationScope.h"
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
#include <QRegularExpression>
#include <QSet>

namespace banapig {
using namespace WindowParts;

LogPanel::LogPanel(AppController* controller, WorkspaceArea area, QWidget* parent)
    : QWidget(parent), controller_(controller), area_(area) {
    const bool tunnel = area_ == WorkspaceArea::Tunnel;
    setObjectName(tunnel ? "tunnelLogPanel" : "proxyLogPanel");
    UiText::set(this,"accessibleName",tunnel ? localized("Logs","Tunnel log panel") : localized("Logs","Proxy log panel"));
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    UiTheme::bindSpacing(layout,UiTheme::LayoutRhythm::Sections);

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
    UiText::set(search_,"placeholderText",localized("Logs","Search logs…"));
    UiText::set(search_,"accessibleName",localized("Logs","Search logs"));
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
    auto* levelLabel = UiText::label(localized("Logs","Level"), levelGroup);
    levelLabel->setObjectName(tunnel ? "tunnelLogLevelLabel" : "logLevelLabel");
    levelLabel->setProperty("secondary", true);
    UiText::set(levelLabel,"accessibleName",localized("Logs","Log level"));
    filter_ = new CompactComboBox(levelGroup);
    filter_->setObjectName(tunnel ? "tunnelLogLevelFilter" : "logLevelFilter");
    UiText::set(filter_,"accessibleName",localized("Logs","Log level filter"));
    UiText::set(filter_,"accessibleDescription",localized("Logs","Filter this page only; core log subscriptions are unchanged"));
    UiText::set(filter_,"toolTip",localized("Logs","Filter log levels for this page only; core log subscriptions are unchanged"));
    for (const auto& pair : QList<QPair<QString, QString>>{{localized("Logs","All").render(), "all"}, {localized("Logs","Debug").render(), "debug"}, {localized("Logs","Info").render(), "info"}, {localized("Logs","Warning").render(), "warning"}, {localized("Logs","Error").render(), "error"}})
        filter_->addItem(pair.first, pair.second);
    levelLabel->setBuddy(filter_);
    levelRow->addWidget(levelLabel);
    levelRow->addWidget(filter_);
    actions->addWidget(levelGroup);
    if (!tunnel) {
        proxyType_=new CompactComboBox;
        proxyType_->setObjectName("logProxyTypeFilter");
        UiText::set(proxyType_,"accessibleName",localized("Logs","Proxy type"));
        UiText::set(proxyType_,"toolTip",localized("Logs","Filter by the protocol of the exit node identified in the log and current profile"));
        actions->addWidget(proxyType_);
        refreshProxyTypes();
        connect(proxyType_,&QComboBox::currentIndexChanged,this,&LogPanel::refresh);
        connect(controller_,&AppController::proxiesChanged,this,[this] { refreshProxyTypes(); refresh(); });
    }

    pause_ = button(localized("Logs","Pause display"));
    pause_->setObjectName(tunnel ? "tunnelPauseLogs" : "pauseLogs");
    pause_->setCheckable(true);
    UiText::set(pause_,"toolTip",localized("Logs","Freeze this view and stop detailed log streaming; resume to receive new logs"));
    actions->addWidget(pause_);

    auto* more = new MenuPushButton(QString());UiText::set(more,"text",localized("Logs","Log options"));
    more->setObjectName(tunnel ? "tunnelLogOptionsButton" : "logOptionsButton");
    actions->addWidget(more);
    menu_ = new QMenu(more);
    menu_->setObjectName(tunnel ? "tunnelLogOptionsMenu" : "logOptionsMenu");
    more->setMenu(menu_);
    if(!tunnel){
        debugCapture_=UiText::action(menu_,localized("Logs","Capture debug logs temporarily"));debugCapture_->setObjectName("captureDebugLogs");debugCapture_->setCheckable(true);
        UiText::set(debugCapture_,"toolTip",localized("Logs","Up to 10 minutes. Ends when paused, leaving Logs or changing runtime context; regular log settings are unchanged."));
        debugTimer_=new QTimer(this);debugTimer_->setObjectName("debugLogCaptureTimer");debugTimer_->setSingleShot(true);debugTimer_->setInterval(10*60*1000);
        auto* stop=new QToolButton;stop->setObjectName("stopDebugLogCapture");stop->setDefaultAction(debugCapture_);actions->addWidget(stop);stop->hide();
        connect(debugCapture_,&QAction::toggled,this,[this,stop](bool enabled){
            UiText::set(debugCapture_,"text",enabled?localized("Logs","Stop debug capture"):localized("Logs","Capture debug logs temporarily"));stop->setVisible(enabled);
            if(enabled){debugGeneration_=controller_->state().generation;debugTimer_->start();}else debugTimer_->stop();
            applyStream();
        });
        connect(debugTimer_,&QTimer::timeout,this,[this]{debugCapture_->setChecked(false);});
        menu_->addSeparator();
    }

    // 唯一所有权：导出/目录/清空/暂停/回到最新只在这里定义，两个实例复用同一实现。
    export_ = new QAction(this);UiText::set(export_,"text",localized("Logs","Export diagnostics…"));
    export_->setObjectName(tunnel ? "tunnelExportDiagnostics" : "exportDiagnostics");
    UiText::set(export_,"toolTip",localized("Logs","Export recent redacted logs from all sources: proxy core, tunnel, app and errors. Subscription configurations and connection snapshots are excluded."));
    auto* exportButton = new QToolButton;
    exportButton->setObjectName(tunnel ? "tunnelExportDiagnosticsButton" : "exportDiagnosticsButton");
    UiText::set(exportButton,"accessibleName",localized("Logs","Export redacted diagnostics from all sources"));
    exportButton->setToolButtonStyle(Qt::ToolButtonTextOnly);
    exportButton->setDefaultAction(export_);
    // 可见文案必须写明范围：导出的是控制器全部来源，不只是本页来源（P2 复核③）。
    actions->addWidget(exportButton);
    connect(export_, &QAction::triggered, this, [this] {
        const auto path = QFileDialog::getSaveFileName(this, localized("Logs","Export redacted logs from all sources").render(),
            QDir::homePath() + "/Banapig-diagnostics.json", "JSON (*.json)");
        if (!path.isEmpty()) controller_->exportDiagnostics(path);
    });

    logLayout->addWidget(toolbar);
    view_ = new QPlainTextEdit;
    view_->setObjectName(tunnel ? "tunnelLogView" : "logView");
    UiText::set(view_,"accessibleName",tunnel ? localized("Logs","Tunnel log content") : localized("Logs","Proxy log content"));
    view_->setReadOnly(true);
    view_->setProperty("readingSurface",true);
    view_->setLineWrapMode(QPlainTextEdit::NoWrap);
    view_->setMaximumBlockCount(2000);
    logLayout->addWidget(view_, 1);
    renderTimer_=new QTimer(this);renderTimer_->setSingleShot(true);renderTimer_->setInterval(100);
    connect(renderTimer_,&QTimer::timeout,this,[this]{if(active_&&isVisible())refresh();});

    auto* wrap = UiText::action(menu_,localized("Logs","Wrap lines"));
    wrap->setObjectName(tunnel ? "tunnelWrapLogs" : "wrapLogs");
    wrap->setCheckable(true);
    connect(wrap, &QAction::toggled, view_, [this](bool enabled) {
        const auto cursor = view_->textCursor();
        view_->setLineWrapMode(enabled ? QPlainTextEdit::WidgetWidth : QPlainTextEdit::NoWrap);
        view_->setTextCursor(cursor);
    });
    menu_->addSeparator();
    auto* copyAction = UiText::action(menu_,localized("Logs","Copy selection"));
    copyAction->setEnabled(false);
    connect(view_, &QPlainTextEdit::copyAvailable, copyAction, &QAction::setEnabled);
    connect(copyAction, &QAction::triggered, view_, &QPlainTextEdit::copy);
    clear_ = UiText::action(menu_,localized("Logs","Clear view"));
    clear_->setObjectName(tunnel ? "tunnelClearLogView" : "clearLogView");
    UiText::set(clear_,"toolTip",localized("Logs","Clear in-memory logs for this page only. Other sources and disk logs are unchanged; new logs continue unless paused."));
    menu_->addSeparator();
    directory_ = UiText::action(menu_,localized("Logs","Log folder"));
    UiText::set(view_,"toolTip",localized("Logs","Receive logs while this page is visible; keep up to 2000 lines."));
    connect(directory_, &QAction::triggered, this, [this] { openDirectory(controller_->dataRoot() + "/logs"); });

    // 空/无匹配/未连接/已暂停/刚清空彼此区分，不再用一块空白面板顶替状态（状态呈现规格：禁止空表格）。
    empty_ = new QLabel(view_->viewport());
    empty_->setObjectName(tunnel ? "tunnelLogEmptyState" : "logEmptyState");
    UiText::set(empty_,"accessibleName",localized("Logs","Log empty state"));
    empty_->setWordWrap(true);
    empty_->setTextFormat(Qt::PlainText);
    empty_->setAttribute(Qt::WA_TransparentForMouseEvents);
    auto* placeholder = new QVBoxLayout(view_->viewport());
    placeholder->setContentsMargins(UiTheme::Spacing4, UiTheme::Spacing4, UiTheme::Spacing4, 0);
    placeholder->addWidget(empty_);
    emptyAction_ = button(localized("Logs","View runtime status"));
    emptyAction_->setObjectName(tunnel ? "tunnelLogEmptyAction" : "logEmptyAction");
    placeholder->addWidget(emptyAction_, 0, Qt::AlignLeft);
    connect(emptyAction_, &QPushButton::clicked, this, [this] {
        if (!search_->text().isEmpty() || filter_->currentData().toString() != "all"
            || (proxyType_ && proxyType_->currentIndex()>0)) {
            search_->clear(); filter_->setCurrentIndex(filter_->findData("all"));
            if (proxyType_) proxyType_->setCurrentIndex(0);
        } else emit runPageRequested();
    });
    placeholder->addStretch();
    empty_->hide();

    // 回到最新是浮层胶囊：贴在文本视口右下角，不占工具条骨架行，收起/显示都不改变页面几何。
    follow_ = button(localized("Logs","Jump to latest"));
    follow_->setObjectName(tunnel ? "tunnelFollowLatestLogs" : "followLatestLogs");
    UiText::set(follow_,"accessibleName",localized("Logs","Jump to latest"));
    UiText::set(follow_,"toolTip",localized("Logs","Scroll to the latest record"));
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
        UiText::set(pause_,"text",paused ? localized("Logs","Resume display") : localized("Logs","Pause display"));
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
    auto* language=new TranslationScope(this);language->bind(this,[this]{
        const QSignalBlocker blocker(filter_);
        const QStringList labels{localized("Logs","All").render(),localized("Logs","Debug").render(),localized("Logs","Info").render(),localized("Logs","Warning").render(),localized("Logs","Error").render()};
        for(int index=0;index<labels.size();++index)filter_->setItemText(index,labels[index]);
        refreshProxyTypes();
        updateEmptyState();positionFollow();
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
    if (level != QStringLiteral("all") && levelOfLine(line) != level) return false;
    if (!proxyType_ || proxyType_->currentIndex()==0) return true;
    // Core connection records end with “using group[node]” or “using node”.
    static const QRegularExpression route(QStringLiteral(R"log(\[(?:TCP|UDP)\].*\busing (.+?)"?\s*$)log"));
    auto node=route.match(line).captured(1);
    const auto& proxies=controller_->proxies();
    if (!proxies.contains(node)&&node.endsWith(']')) {
        const auto open=node.lastIndexOf('[');
        if (open>=0) node=node.mid(open+1,node.size()-open-2);
    }
    const auto entry=proxies.value(node).toObject();
    const auto type=entry.value("all").isArray()?QString():entry.value("type").toString();
    return type==proxyType_->currentData().toString();
}

void LogPanel::refreshProxyTypes() {
    if (!proxyType_) return;
    const auto previous=proxyType_->currentData();
    QSet<QString> types;
    const auto& proxies=controller_->proxies();
    for (const auto& value:proxies) {
        const auto node=value.toObject();
        const auto type=node.value("type").toString();
        if (!type.isEmpty()&&!node.value("all").isArray()) types.insert(type);
    }
    auto names=types.values(); names.sort(Qt::CaseInsensitive);
    const QSignalBlocker blocker(proxyType_);
    proxyType_->clear();
    proxyType_->addItem(localized("Logs","All proxy types").render());
    for (const auto& name:names) proxyType_->addItem(name,name);
    proxyType_->addItem(localized("Logs","Unidentified type").render(),QStringLiteral(""));
    proxyType_->setCurrentIndex(previous.isValid()?qMax(0,proxyType_->findData(previous)):0);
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
    UiText::set(export_,"toolTip",controller_->state().exiting ? localized("Logs","Exiting") : controller_->state().busy ? localized("Logs","Operation in progress") :
        localized("Logs","Export redacted logs from all sources, excluding configurations and connection snapshots"));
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
    const bool filtered = !search_->text().isEmpty() || filter_->currentData().toString() != QStringLiteral("all")
        || (proxyType_ && proxyType_->currentIndex()>0);
    QString title, detail;
    if (!anyMatch) {
        if (paused_) {
            title = localized("Logs","Paused").render();
            detail = cleared_ ? localized("Logs","The view is clear; resume display to receive new logs").render()
                              : filtered ? localized("Logs","No logs match the current filter; resume display to receive new logs").render() : localized("Logs","Resume display to receive new logs").render();
        } else if (anySource && filtered) {
            title = localized("Logs","No matching logs").render();
            detail = localized("Logs","Change the search or filters").render();
        } else if (cleared_) {
            title = localized("Logs","View cleared").render();
            detail = localized("Logs","New logs will continue; disk logs were not deleted").render();
        } else if (area_ == WorkspaceArea::Tunnel) {
            // 「未连接」与「已连接但还没有事件」是两种结论，不能共用一句「还没有隧道日志」。
            const auto tunnel = controller_->tunnelLink();
            const bool connected = tunnel && tunnel->active();
            title = localized("Logs","No logs yet").render();
            detail = connected ? localized("Logs","WireGuard events appear here after connecting").render() : localized("Logs","Connect the tunnel to see WireGuard events here").render();
        } else if (!controller_->state().ready) {
            title = localized("Logs","No logs yet").render();
            detail = localized("Logs","Start the core to receive proxy logs").render();
        } else {
            title = localized("Logs","No logs yet").render();
            detail = localized("Logs","Core output will appear here").render();
        }
    }
    empty_->setText(anyMatch ? QString() : title);
    empty_->setToolTip(detail);
    empty_->setVisible(!anyMatch);
    emptyAction_->setVisible(!anyMatch && filtered);
    UiText::set(emptyAction_,"text",filtered ? localized("Logs","Reset filters") : localized("Logs","View runtime status"));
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
