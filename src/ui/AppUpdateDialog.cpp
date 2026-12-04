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
#include <QProgressBar>
#include <QPushButton>
#include <QUrl>
#include <QVBoxLayout>

namespace banapig {
AppUpdateDialog::AppUpdateDialog(AppController* controller,QWidget* parent,UrlOpener opener)
    :TaskDialog(parent),controller_(controller),openUrl_(opener?std::move(opener):UrlOpener(QDesktopServices::openUrl)) {
    // P2.3：并入设置「更新与版本」任务。这里只承载更新动作与回执，
    // 不再单独开窗，也不再重复版本行（版本事实只由任务的只读区提供）。
    setObjectName("appUpdateDialog"); setAccessibleName("应用更新");
    // P4.3：更新任务不再拉满整页宽度；按钮行使用自然宽度，不随面板拉伸。

    auto* layout=new QVBoxLayout(this); WindowParts::dialogInsets(layout);  layout->setSpacing(UiTheme::InlineGap2);
    auto* startupWarning=new QLabel(this); startupWarning->setObjectName("appStartupWarning");
    startupWarning->setTextFormat(Qt::PlainText); startupWarning->setWordWrap(true);
    UiTheme::applyTextRole(startupWarning,UiTheme::TextRole::Caption);startupWarning->setProperty("secondary",true);
    startupWarning->setProperty("cardState",true); startupWarning->setProperty("tone","error");
    const auto syncWarning=[controller,startupWarning] { const auto warning=controller->state().appUpdateWarning;
        const auto tone=controller->state().appUpdateConfirmationFailed?QString("error"):QString();
        if(startupWarning->property("tone").toString()!=tone){startupWarning->setProperty("tone",tone);startupWarning->style()->unpolish(startupWarning);startupWarning->style()->polish(startupWarning);}
        const auto issue=updateWarningPresentation(controller->state());
        startupWarning->setText(controller->state().appUpdateConfirmationFailed?issue.title:QString("存储维护：暂缓自动清理"));startupWarning->setToolTip(warning); startupWarning->setVisible(!warning.isEmpty()); };
    connect(controller,&AppController::stateChanged,startupWarning,syncWarning); syncWarning();
    status_=new QLabel("尚未检查更新",this);status_->setObjectName("appUpdateStatus");status_->setWordWrap(true);status_->setTextFormat(Qt::PlainText);status_->setAccessibleName("更新状态");layout->addWidget(status_);
    progress_=new QProgressBar(this);progress_->setObjectName("appUpdateProgress");progress_->setRange(0,0);progress_->setTextVisible(false);progress_->setAccessibleName("正在准备更新");progress_->hide();layout->addWidget(progress_);
    layout->addWidget(startupWarning);
    detail_=new QLabel(this);detail_->setObjectName("appUpdateDetail");detail_->hide();detail_->setTextFormat(Qt::PlainText);detail_->setTextInteractionFlags(Qt::TextSelectableByMouse|Qt::TextSelectableByKeyboard);detail_->setProperty("secondary",true);detail_->setWordWrap(true);detail_->setAccessibleName("更新说明");layout->addWidget(detail_);
    auto* actions=new WrapLayout;actions->setSpacing(UiTheme::Spacing2);actions->setProperty("updateActionRow",true);layout->addLayout(actions);
    check_=WindowParts::button("检查更新",WindowParts::ButtonTier::Primary);check_->setObjectName("checkApplicationUpdate");actions->addWidget(check_);
    cancel_=WindowParts::button("取消准备");cancel_->setObjectName("cancelApplicationUpdate");cancel_->setEnabled(false);actions->addWidget(cancel_);
    release_=WindowParts::button("发布说明",WindowParts::ButtonTier::Quiet);release_->setObjectName("applicationReleaseNotes");release_->setEnabled(true);actions->addWidget(release_);

    for(auto* button:{check_,release_,cancel_})button->setAutoDefault(false);
    connect(check_,&QPushButton::clicked,this,[this]{if(candidateReady_)openCandidate();else if(!available_.isEmpty())download();else check();});
    connect(release_,&QPushButton::clicked,this,[this] { const auto url=available_.value("release_url").toString("https://github.com/downdone/banapig/releases");if(!openUrl_(QUrl(url)))status_->setText("系统未能打开发行说明，请重试。"); });
    connect(cancel_,&QPushButton::clicked,this,[this] { if (working_) controller_->cancelAppUpdate(); });
    if(const auto version=controller_->availableAppUpdateVersion();!version.isEmpty())available_={{"version",version}};
    if(!available_.isEmpty())status_->setText(QString("发现 v%1").arg(available_.value("version").toString()));
    connect(controller_,&AppController::applicationUpdateAvailable,this,[this](const QString& version){if(working_)return;available_={{"version",version}};status_->setText(QString("发现 v%1").arg(version));syncActionVisibility();});
    connect(controller_,&AppController::applicationUpdatePrepared,this,[this]{available_={};showCandidate(controller_->appUpdateCandidate());});
    if (!controller_->appUpdateCandidate().isEmpty()) showCandidate(controller_->appUpdateCandidate());
    connect(controller_,&AppController::stateChanged,this,&AppUpdateDialog::syncActionVisibility);
    syncActionVisibility();
}
AppUpdateDialog::~AppUpdateDialog() { if (working_) controller_->cancelAppUpdate(); }

void AppUpdateDialog::openCandidate(){
    if(controller_->appUpdateCandidate().value("installed").toBool()){
        if(auto* main=qobject_cast<MainWindow*>(window());main&&!main->confirmDiscardEdits())return;
        QPointer<AppUpdateDialog> self(this);controller_->restartAppUpdate([self](Result result){if(self&&!result.ok)self->status_->setText(result.error);});
    }else{
        const auto path=controller_->appUpdateCandidate().value("path").toString();
        if(!QFileInfo(path).isFile()){showCandidate(controller_->appUpdateCandidate());return;}
        // A rejected shell request does not invalidate the candidate; retry and its location remain available.
        if(!openUrl_(QUrl::fromLocalFile(path))){status_->setText("系统未能打开更新包，可重试或复制下方路径手动打开。");detail_->setText(path);detail_->show();}
        else showCandidate(controller_->appUpdateCandidate());
    }
}
void AppUpdateDialog::check(){
    working_=true;available_={};candidateReady_=false;detail_->hide();
    status_->setText("正在检查发布版本…");syncActionVisibility();
    QPointer<AppUpdateDialog> self(this);
    controller_->checkAppUpdate([self](Result result){
        if(!self)return;self->working_=false;
        if(!result.ok)self->status_->setText(result.error);
        else if(result.data.value("up_to_date").toBool())self->status_->setText("已是最新版本。");
        else{self->available_=result.data;self->status_->setText(QString("发现 v%1%2").arg(result.data.value("version").toString(),result.data.value("prerelease").toBool()?"（预发布）":""));}
        self->syncActionVisibility();
    });
}
void AppUpdateDialog::download(){
    working_=true;status_->setText("正在下载并验证更新包…");syncActionVisibility();
    QPointer<AppUpdateDialog> self(this);
    controller_->downloadAppUpdate([self](Result result){
        if(!self)return;self->working_=false;
        if(!result.ok){self->status_->setText(result.error);self->syncActionVisibility();return;}
        self->available_={};self->showCandidate(result.data);
    });
}
void AppUpdateDialog::syncActionVisibility(){
    cancel_->setVisible(working_);cancel_->setEnabled(working_);progress_->setVisible(working_);const auto& state=controller_->state();check_->setEnabled(!working_&&!state.busy&&!state.exiting&&!state.readOnly);
    // No hidden proxy buttons: one action is derived from the current phase, not other widgets' enabled flags.
    check_->setText(candidateReady_?(controller_->appUpdateCandidate().value("installed").toBool()?QString("立即重启"):QString("打开更新包")):!available_.isEmpty()?QString("下载并准备"):QString("检查更新"));
    release_->setVisible(true);release_->setEnabled(true);
}
void AppUpdateDialog::showCandidate(const QJsonObject& candidate){
    const bool installed=candidate.value("installed").toBool();const auto path=candidate.value("path").toString();
    candidateReady_=installed||(!path.isEmpty()&&QFileInfo(path).isFile());
    status_->setText(candidateReady_?QString("v%1 已准备好%2").arg(candidate.value("version").toString(),installed?"，重启后启用。":"。"):QString("更新包已不存在，请重新检查更新。"));
    detail_->setText("便携版：打开更新包，退出后替换程序；配置保留在原数据目录。");detail_->setVisible(candidateReady_&&!installed);syncActionVisibility();
}
}
