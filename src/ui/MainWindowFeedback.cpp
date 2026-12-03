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
#include "ProxyTakeoverDecision.h"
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
#include <utility>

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
void MainWindow::requestProxyEnabled(bool enabled) {
    const auto& state=controller_->state();
    if(state.busy||state.exiting||state.readOnly){updateState();return;}
    if(enabled&&state.activeProfile.isEmpty()){openProfileSetup();updateState();return;}
    bool allowExternal=false;
    if(needsProxyConsent(state,controller_->settings(),enabled)){
        allowExternal=confirmProxyTakeover(this);
        if(!allowExternal){
            if(feedbackCode_=="PROXY_CONSENT_REQUIRED") {
                acknowledgedError_=feedbackError_;acknowledgedGeneration_=state.generation;
                feedbackError_.clear();feedbackCode_.clear();
            }
            updateState();return;
        }
    }
    controller_->setProxyEnabled(enabled,allowExternal);updateState();
}
AlarmPresentation MainWindow::currentAlarmPresentation(bool runtimeOnly) const {
    auto state=controller_->state();
    if(state.generation==acknowledgedGeneration_&&state.lastError==acknowledgedError_)state.lastError.clear();
    if(runtimeOnly)return alarmPresentation(state,controller_->readOnlyReason(),{},OperationId::Unspecified);
    const bool localOwner=feedbackOwnerPage_>=0&&feedbackOwnerPage_==toLegacyPage(route_);
    if(localOwner&&state.lastError==feedbackError_)state.lastError.clear();
    if(!localOwner&&!feedbackError_.isEmpty())state.lastError.clear();
    return alarmPresentation(state,controller_->readOnlyReason(),localOwner?QString():feedbackError_,noticeOperation_,feedbackCode_);
}
void MainWindow::routeOperationFeedback(bool ok, const QString& message, OperationId id) {
    feedbackCode_=std::exchange(classifiedCode_,{});
    feedbackOrigin_=route_;
    if(!controller_->state().busy&&id!=OperationId::Unspecified&&id==operationOriginId_){feedbackOrigin_=operationOrigin_;operationOriginId_=OperationId::Unspecified;}
    // 对象/设置结果按归属呈现，配置集合操作统一走状态栏。目标页不可见时先把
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
    default: break;
    }
    auto* homeUpdate=findChild<QToolButton*>("nodeUpdateProfile");
    const bool fromHome=id==OperationId::ProfileUpdate && homeUpdate && homeUpdate->property("pendingProfileUpdate").toBool();
    if (fromHome) homeUpdate->setProperty("pendingProfileUpdate",false);
    feedbackOwnerPage_=target.kind==FeedbackTarget::PageHint&&target.page!=1&&!fromHome?target.page:-1;
    feedbackError_=ok?QString():message;noticeOperation_=id;
    if (target.kind == FeedbackTarget::PageHint && target.page != 1 && !fromHome) {
        // 只有真正拥有结果行的页面（订阅/连接/设置）把成功也留在页面上，避免「成功即静默」；
        // 首页控制区只在失败时占用提示行，规则编辑回执由任务自身承接。
        const bool keepSuccess = target.page == 4 || target.page == 6;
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
        message_->setText(ok?notice:QString()); message_->setToolTip(!ok && !statusCategoryHint_.isEmpty() ? notice+"\n"+statusCategoryHint_ : notice);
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
    case 1:
        // 集合页不重放操作回执，统一由底部状态栏承接。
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
