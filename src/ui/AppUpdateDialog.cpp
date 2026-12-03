#include "WindowUiFactories.h"
#include "AppUpdateDialog.h"
#include "app/AppController.h"
#include "MainWindow.h"
#include "WrapLayout.h"
#include "FeedbackSync.h"
#include <QDesktopServices>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QPointer>
#include <QPushButton>
#include <QUrl>
#include <QVBoxLayout>

namespace banapig {
AppUpdateDialog::AppUpdateDialog(AppController* controller,QWidget* parent)
    :TaskDialog(parent),controller_(controller) {
    // P2.3：并入设置「更新与版本」任务。这里只承载更新动作与回执，
    // 不再单独开窗，也不再重复版本行（版本事实只由任务的只读区提供）。
    setObjectName("appUpdateDialog"); setAccessibleName("应用更新");
    // P4.3：更新任务不再拉满整页宽度；按钮行使用自然宽度，不随面板拉伸。

    auto* layout=new QVBoxLayout(this); WindowParts::dialogInsets(layout);  layout->setSpacing(UiTheme::InlineGap2);
    auto* startupWarning=new QLabel(this); startupWarning->setObjectName("appStartupWarning");
    startupWarning->setTextFormat(Qt::PlainText); startupWarning->setWordWrap(true);
    startupWarning->setProperty("cardState",true); startupWarning->setProperty("tone","error");
    const auto syncWarning=[controller,startupWarning] { const auto warning=controller->state().appUpdateWarning;
        const auto tone=controller->state().appUpdateConfirmationFailed?QString("error"):QString("warning");
        if(startupWarning->property("tone").toString()!=tone){startupWarning->setProperty("tone",tone);startupWarning->style()->unpolish(startupWarning);startupWarning->style()->polish(startupWarning);}
        const auto issue=updateWarningPresentation(controller->state());
        startupWarning->setText(issue.title+"\n"+issue.explanation);startupWarning->setToolTip(warning); startupWarning->setVisible(!warning.isEmpty()); };
    connect(controller,&AppController::stateChanged,startupWarning,syncWarning); syncWarning(); layout->addWidget(startupWarning);
    status_=new QLabel("尚未检查更新",this); status_->setWordWrap(true); status_->setAccessibleName("更新状态"); layout->addWidget(status_);
    detail_=new QLabel(this); detail_->hide();
    detail_->setProperty("secondary",true); detail_->setWordWrap(true); detail_->setAccessibleName("更新说明"); layout->addWidget(detail_);
    auto* actions=new WrapLayout; actions->setSpacing(UiTheme::Spacing2); actions->setProperty("updateActionRow",true); layout->addLayout(actions);
    check_ = WindowParts::button("检查更新"); actions->addWidget(check_);
    download_ = WindowParts::button(controller_->managedInstallation()?"下载并安装":"下载并验证"); download_->setEnabled(false); actions->addWidget(download_);
    open_ = WindowParts::button(controller_->managedInstallation()?"重启并更新":"打开候选包"); open_->setEnabled(false); actions->addWidget(open_);
    release_ = WindowParts::button("发行说明"); release_->setEnabled(false); actions->addWidget(release_);
    cancel_ = WindowParts::button("取消"); cancel_->setEnabled(false); actions->addWidget(cancel_);

    for (auto* button:{check_,download_,open_,release_,cancel_}) button->setAutoDefault(false);
    connect(check_,&QPushButton::clicked,this,&AppUpdateDialog::check);
    connect(download_,&QPushButton::clicked,this,&AppUpdateDialog::download);
    connect(open_,&QPushButton::clicked,this,[this] { if (controller_->appUpdateCandidate().value("installed").toBool()) {
        if (auto* main=qobject_cast<MainWindow*>(window()); main && !main->confirmDiscardEdits()) return;
        QPointer<AppUpdateDialog> self(this); controller_->restartAppUpdate([self](Result r) { if(self && !r.ok) self->status_->setText(r.error); });
    } else { const auto path=controller_->appUpdateCandidate().value("path").toString(); if (QFileInfo::exists(path)) QDesktopServices::openUrl(QUrl::fromLocalFile(path)); } });
    connect(release_,&QPushButton::clicked,this,[this] { const auto url=available_.value("release_url").toString(); if (!url.isEmpty()) QDesktopServices::openUrl(QUrl(url)); });
    connect(cancel_,&QPushButton::clicked,this,[this] { if (working_) controller_->cancelAppUpdate(); });
    if (!controller_->appUpdateCandidate().isEmpty()) showCandidate(controller_->appUpdateCandidate());
    syncActionVisibility();
}
AppUpdateDialog::~AppUpdateDialog() { if (working_) controller_->cancelAppUpdate(); }

void AppUpdateDialog::check() {
    working_=true; available_={}; check_->setEnabled(false); download_->setEnabled(false); open_->setEnabled(false); release_->setEnabled(false); cancel_->setEnabled(true);
    status_->setText("正在检查发布版本…");syncActionVisibility();
    QPointer<AppUpdateDialog> self(this);
    controller_->checkAppUpdate([self](Result result) {
        if (!self) return;
        self->working_=false; self->check_->setEnabled(true); self->cancel_->setEnabled(false);self->syncActionVisibility();
        if(self->controller_->appUpdateCandidate().value("installed").toBool()) {self->open_->setEnabled(true);self->syncActionVisibility();}
        if (!result.ok) { self->status_->setText(result.error); return; }
        if (result.data.value("up_to_date").toBool()) { self->status_->setText("当前已是最新可验证版本。"); return; }
        self->available_=result.data;
        self->status_->setText(QString("发现 v%1%2").arg(result.data.value("version").toString(),
            result.data.value("prerelease").toBool()?"（预发布）":""));
        self->download_->setEnabled(true); self->release_->setEnabled(true);self->syncActionVisibility();
    });
}
void AppUpdateDialog::download() {
    working_=true; check_->setEnabled(false); download_->setEnabled(false); cancel_->setEnabled(true);
    status_->setText("正在下载并验证更新包…");syncActionVisibility();
    QPointer<AppUpdateDialog> self(this);
    controller_->downloadAppUpdate([self](Result result) {
        if (!self) return;
        self->working_=false; self->check_->setEnabled(true); self->cancel_->setEnabled(false);self->syncActionVisibility();
        if (!result.ok) { self->status_->setText(result.error); self->download_->setEnabled(!self->available_.isEmpty());self->syncActionVisibility(); return; }
        self->showCandidate(result.data);
    });
}
void AppUpdateDialog::syncActionVisibility() {
    download_->setVisible(download_->isEnabled()||(working_&&!available_.isEmpty()));
    open_->setVisible(open_->isEnabled());release_->setVisible(release_->isEnabled());cancel_->setVisible(working_);
}
void AppUpdateDialog::showCandidate(const QJsonObject& candidate) {
    if (candidate.value("installed").toBool()) { open_->setEnabled(true); status_->setText(QString("v%1 已安装，重启后启用").arg(candidate.value("version").toString())); detail_->hide();syncActionVisibility(); return; }
    const auto path=candidate.value("path").toString();
    open_->setEnabled(!path.isEmpty() && QFileInfo::exists(path));
    status_->setText(QString("v%1 已下载并校验。打开候选包后退出 Banapig，按便携包说明更新。").arg(candidate.value("version").toString()));
    detail_->setText("候选包位于独立更新目录；当前运行版本和内核未被替换。"); detail_->show();syncActionVisibility();
}
}
