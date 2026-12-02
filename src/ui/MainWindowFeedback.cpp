// CONTRACT owner=ui layer=ui
// invariant: visible feedback belongs to the command and destination that produced it
// forbidden: consuming unrelated receipts or turning failed work into a success banner
// lifecycle: page ownership and bounded receipts survive navigation without replaying commands
// tests: feedback_routing_tests, status_bar_tests
// spec: docs/architecture.md
#include "ProxyProfilesPage.h"
#include "app/AppController.h"
#include "MainWindow.h"
#include "FeedbackSync.h"
#include "StatusSentence.h"
#include "ViewIds.h"
#include "ProxyConnectionsPage.h"
#include "domain/RuleDraft.h"
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QMimeData>
#include <QDialog>
#include <QDialogButtonBox>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QCloseEvent>
#include <QComboBox>
#include <QDateTime>
#include <QDesktopServices>
#include <QFileDialog>
#include <QFormLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStackedWidget>
#include <QStatusBar>
#include <QTableView>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QFrame>
#include <QStyle>
#include <QShortcut>
#include <QMenu>
#include <QScrollArea>
#include <QAction>
#include <QScrollBar>
#include <QPainter>
#include <QPainterPath>
#include <QGridLayout>
#include <QTabWidget>
#include <QToolButton>
#include <QTabBar>
#include <QStyledItemDelegate>
#include <QStyleHints>
#include <QStyleOptionButton>
#include <QFocusEvent>
#include <QMouseEvent>
#include <QResizeEvent>
#include <QHelpEvent>
#include <QToolTip>
#include <QKeyEvent>
#include <functional>
#include <algorithm>

namespace banapig {
using namespace WindowParts;
namespace {
// 语义色只在不同档位之间切换时才重新抛光样式，避免每条回执都触发一次 QSS 重算。
void setHintTone(QLabel* label, const QString& tone) {
    if (!label || label->property("tone").toString() == tone) return;
    label->setProperty("tone", tone);
    label->style()->unpolish(label);
    label->style()->polish(label);
}
} // namespace
void MainWindow::routeOperationFeedback(bool ok, const QString& message, OperationId id) {
    // 页面级结果落到所属页面，不写全局状态栏（P4.1 反馈路由）。目标页此刻不可见时先把
    // 文案连同 tone 缓存进 pageFeedback_/pageFeedbackTone_，切回该页即可见，因此不会因为
    // 「用户当时不在这页」而丢失——也不会在重放时丢掉失败/成功的语义色。
    const auto target = feedbackTarget(id);
    // 前缀只有 statusNoticeText 一个来源：这里不再复制「操作未完成 · 」字面量。
    const auto text = ok && id==OperationId::ConnectionViewSave
        ? QString("显示偏好已保存") : statusNoticeText(ok, message);
    const auto tone = feedbackTone(ok);
    switch (id) {
    case OperationId::RulesSave:
        // 保存回执由真正的编辑任务承接，只读页刷新已持久化镜像。
        if (ok) { refreshRuleMirror(); if (route_.view == ViewIds::Rules) controller_->refreshRules(); }
        break;
    case OperationId::SettingsApply:
        settingsApplying_ = false;
        // 结论统一由下面的 setPageFeedback(6, ...) 写进 settingsFeedback_，这里只收尾应用态。
        break;
    case OperationId::ProxyToggle:
        // 必须先扩到下标 0 再写：pageFeedback_ 首次使用时是空的，operator[] 越界是未定义行为。
        while (pageFeedback_.size() < 1) pageFeedback_.append(QString());
        while (pageFeedbackTone_.size() < 1) pageFeedbackTone_.append(QString());
        pageFeedback_[0] = ok ? QString() : text;
        pageFeedbackTone_[0] = ok ? QString() : tone;
        break;
    default: break;
    }
    auto* homeUpdate=findChild<QToolButton*>("nodeUpdateProfile");
    const bool fromHome=id==OperationId::ProfileUpdate && homeUpdate && homeUpdate->property("pendingProfileUpdate").toBool();
    if (fromHome) homeUpdate->setProperty("pendingProfileUpdate",false);
    if (target.kind == FeedbackTarget::PageHint && !fromHome) {
        // 只有真正拥有结果行的页面（订阅/连接/设置）把成功也留在页面上，避免「成功即静默」；
        // 首页控制区只在失败时占用提示行，规则编辑回执由任务自身承接。
        const bool keepSuccess = target.page == 1 || target.page == 4 || target.page == 6;
        const bool discard = ok && !keepSuccess;
        // page6 的设置条保留自己的失败前缀：它是「应用失败」而不是跨页的「操作未完成」。
        const auto pageText = discard ? QString()
            : (target.page == 6 && !ok) ? QStringLiteral("应用失败：") + message : text;
        setPageFeedback(target.page, pageText, discard ? QString() : tone);
        // 设置页的成功回执沿用「最近操作」段的 3s 自动清除，避免动作条长期挂着「操作完成」。
        if (ok && target.page == 6) feedbackTimer_.start();
    } else {
        // 跨页操作：仍进「最近操作」段，成功随时间消失，失败保留。
        QString notice=message;
        if (fromHome && ok) {
            const auto active=controller_->state().activeProfile;
            const auto& profiles=controller_->profiles();
            const bool pending=std::any_of(profiles.cbegin(),profiles.cend(),[&active](const Profile& profile) {
                return profile.id==active && profile.candidate!=profile.active;
            });
            notice=pending?"更新待应用，可在配置页查看":"已检查更新，当前版本无需应用";
        }
        message_->setText(statusNoticeText(ok, notice)); message_->setToolTip(!ok && !statusCategoryHint_.isEmpty() ? notice+"\n"+statusCategoryHint_ : notice);
        feedbackTimer_.stop(); recentFeedback_ = ok; feedbackError_ = ok ? QString() : message; noticeOperation_ = id;
        if (ok) feedbackTimer_.start();
    }
    updateState(); updateActions();
}
void MainWindow::setPageFeedback(int page, const QString& text, const QString& tone) {
    if (page < 0) return;
    const auto storedTone = text.isEmpty() ? QString() : tone;
    if (!text.isEmpty() && tone=="error" && !statusCategoryHint_.isEmpty()) pageRecoveryHints_.insert(page,statusCategoryHint_); else pageRecoveryHints_.remove(page);
    while (pageFeedbackTone_.size() <= page) pageFeedbackTone_.append(QString());
    pageFeedbackTone_[page] = storedTone;
    if (page == 6) {
        // page6 的文案唯一来源仍是 settingsFeedback_：updateState 要用它区分「正在应用」
        // 与「最近一次应用结论」，因此只把 tone 并行缓存在这里，不复制第二份文案。
        settingsFeedback_ = text;
    } else {
        while (pageFeedback_.size() <= page) pageFeedback_.append(QString());
        pageFeedback_[page] = text;
    }
    applyPageFeedback(page, text, storedTone);
}
QString MainWindow::pageFeedbackTone(int page) const {
    return page >= 0 && page < pageFeedbackTone_.size() ? pageFeedbackTone_.at(page) : QString();
}
void MainWindow::applyPageFeedback(int page, const QString& text, const QString& tone) {
    const auto shownTone = text.isEmpty() ? QString() : tone;
    const auto details = !text.isEmpty() && shownTone=="error" && !pageRecoveryHints_.value(page).isEmpty() ? text+"\n"+pageRecoveryHints_.value(page) : text;
    switch (page) {
    case 0:
        if (!homeControlHint_) return;
        homeControlHint_->setText(text); homeControlHint_->setToolTip(details); homeControlHint_->setVisible(!text.isEmpty());
        homeControlHint_->setAccessibleName(text.isEmpty() ? QString() : QString("代理开关结果：") + text);
        // 首页控制区沿用既有的 state 属性（QSS #homeControlHint[state="error"]）。
        if (homeControlHint_->property("state").toString() != (shownTone.isEmpty() ? QStringLiteral("idle") : shownTone)) {
            homeControlHint_->setProperty("state", shownTone.isEmpty() ? QStringLiteral("idle") : shownTone);
            homeControlHint_->style()->unpolish(homeControlHint_);
            homeControlHint_->style()->polish(homeControlHint_);
        }
        break;
    case 1:
        // 统一走配置页 setFeedback，避免直接改 hint 导致旧语义色滞留。
        if (proxyProfilesPage_) proxyProfilesPage_->setFeedback(profileImport_?QString():text, shownTone, details);
        break;
    case 4:
        // 连接页的结论行由 ProxyConnectionsPage 持有，这里只借它多带一句操作结论及其 tone；
        // 采样状态本身仍由页面 refresh() 负责，两者不互相覆盖。
        if (proxyConnectionsPage_) proxyConnectionsPage_->setFeedback(text, shownTone, details);
        break;
    case 6:
        if (!settingsDraftHint_) return;
        settingsDraftHint_->setText(text);
        settingsDraftHint_->setToolTip(details);
        setHintTone(settingsDraftHint_, shownTone);
        break;
    default:
        break;
    }
}
} // namespace banapig