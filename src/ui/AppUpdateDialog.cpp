#include <QCoreApplication>
#include "WindowUiFactories.h"
#include "AppUpdateDialog.h"
#include "common/TranslationScope.h"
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
    setObjectName("appUpdateDialog"); setAccessibleName(QCoreApplication::translate("Settings","Application update"));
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
        startupWarning->setText(controller->state().appUpdateConfirmationFailed?issue.explanation:QCoreApplication::translate("Settings","Storage maintenance: automatic cleanup deferred"));startupWarning->setToolTip(warning); startupWarning->setVisible(!warning.isEmpty()); };
    connect(controller,&AppController::stateChanged,startupWarning,syncWarning); syncWarning();
    status_=new QLabel(QCoreApplication::translate("Settings","Not checked yet"),this);status_->setObjectName("appUpdateStatus");status_->setWordWrap(true);status_->setTextFormat(Qt::PlainText);status_->setAccessibleName(QCoreApplication::translate("Settings","Update status"));layout->addWidget(status_);
    progress_=new QProgressBar(this);progress_->setObjectName("appUpdateProgress");progress_->setRange(0,0);progress_->setTextVisible(false);progress_->setAccessibleName(QCoreApplication::translate("Settings","Preparing update"));progress_->hide();layout->addWidget(progress_);
    layout->addWidget(startupWarning);
    detail_=new QLabel(this);detail_->setObjectName("appUpdateDetail");detail_->hide();detail_->setTextFormat(Qt::PlainText);detail_->setTextInteractionFlags(Qt::TextSelectableByMouse|Qt::TextSelectableByKeyboard);detail_->setProperty("secondary",true);detail_->setWordWrap(true);detail_->setAccessibleName(QCoreApplication::translate("Settings","Update details"));layout->addWidget(detail_);
    auto* actions=new WrapLayout;actions->setSpacing(UiTheme::Spacing2);actions->setProperty("updateActionRow",true);layout->addLayout(actions);
    check_=WindowParts::button(QCoreApplication::translate("Settings","Check for updates"),WindowParts::ButtonTier::Primary);check_->setObjectName("checkApplicationUpdate");actions->addWidget(check_);
    cancel_=WindowParts::button(QCoreApplication::translate("Settings","Cancel preparation"));cancel_->setObjectName("cancelApplicationUpdate");cancel_->setEnabled(false);actions->addWidget(cancel_);
    release_=WindowParts::button(QCoreApplication::translate("Settings","Release notes"),WindowParts::ButtonTier::Quiet);release_->setObjectName("applicationReleaseNotes");release_->setEnabled(true);actions->addWidget(release_);

    for(auto* button:{check_,release_,cancel_})button->setAutoDefault(false);
    connect(check_,&QPushButton::clicked,this,[this]{if(candidateReady_)openCandidate();else if(!available_.isEmpty())download();else check();});
    connect(release_,&QPushButton::clicked,this,[this] { const auto url=available_.value("release_url").toString("https://github.com/downdone/banapig/releases");if(!openUrl_(QUrl(url)))setStatus(QT_TRANSLATE_NOOP("Settings","Could not open release notes. Please try again.")); });
    connect(cancel_,&QPushButton::clicked,this,[this] { if (working_) { cancelRequested_=true;controller_->cancelAppUpdate(); } });
    if(const auto version=controller_->availableAppUpdateVersion();!version.isEmpty())available_={{"version",version}};
    if(!available_.isEmpty())setStatus(QT_TRANSLATE_NOOP("Settings","Found v%1"),{available_.value("version").toString()});
    connect(controller_,&AppController::applicationUpdateAvailable,this,[this](const QString& version){if(working_)return;available_={{"version",version}};setStatus(QT_TRANSLATE_NOOP("Settings","Found v%1"),{version});syncActionVisibility();});
    connect(controller_,&AppController::applicationUpdatePrepared,this,[this]{available_={};showCandidate(controller_->appUpdateCandidate());});
    if (!controller_->appUpdateCandidate().isEmpty()) showCandidate(controller_->appUpdateCandidate());
    connect(controller_,&AppController::stateChanged,this,&AppUpdateDialog::syncActionVisibility);
    syncActionVisibility();
    auto* language=new TranslationScope(this);language->bind(this,[this,syncWarning]{
        setAccessibleName(QCoreApplication::translate("Settings","Application update"));status_->setAccessibleName(QCoreApplication::translate("Settings","Update status"));progress_->setAccessibleName(QCoreApplication::translate("Settings","Preparing update"));detail_->setAccessibleName(QCoreApplication::translate("Settings","Update details"));
        cancel_->setText(QCoreApplication::translate("Settings","Cancel preparation"));release_->setText(QCoreApplication::translate("Settings","Release notes"));
        renderStatus();syncActionVisibility();syncWarning();
        if(detailIsInstructions_)detail_->setText(QCoreApplication::translate("Settings","Portable edition: open the package, exit and replace the program; keep the existing data folder"));
    });
}
void AppUpdateDialog::setStatus(const char* source,const QStringList& arguments){
    status_->setToolTip({});
    statusSource_=source;statusArguments_=arguments;renderStatus();
}
void AppUpdateDialog::showFailure(const char* source,const Result& result) {
    setStatus(source);
    const auto reason=controller_->diagnostics()->sanitize(result.errorMessage().renderEnglish()).left(1024);
    if(!reason.isEmpty())status_->setToolTip(QString("<span>%1</span>").arg(reason.toHtmlEscaped()));
}
void AppUpdateDialog::renderStatus(){
    if(!statusSource_)return;auto text=QCoreApplication::translate("Settings",statusSource_);for(const auto& argument:statusArguments_)text=text.arg(argument);status_->setText(text);
}
AppUpdateDialog::~AppUpdateDialog() { if (working_) controller_->cancelAppUpdate(); }

void AppUpdateDialog::openCandidate(){
    if(controller_->appUpdateCandidate().value("installed").toBool()){
        if(auto* main=qobject_cast<MainWindow*>(window());main&&!main->confirmDiscardEdits())return;
        QPointer<AppUpdateDialog> self(this);controller_->restartAppUpdate([self](Result result){if(self&&!result.ok)self->showFailure(QT_TRANSLATE_NOOP("Settings","Could not restart for the update. Try restarting again."),result);});
    }else{
        const auto path=controller_->appUpdateCandidate().value("path").toString();
        if(!QFileInfo(path).isFile()){showCandidate(controller_->appUpdateCandidate());return;}
        // A rejected shell request does not invalidate the candidate; retry and its location remain available.
        if(!openUrl_(QUrl::fromLocalFile(path))){setStatus(QT_TRANSLATE_NOOP("Settings","Could not open the update package. Retry or copy the path below to open it manually."));detailIsInstructions_=false;detail_->setText(path);detail_->show();}
        else showCandidate(controller_->appUpdateCandidate());
    }
}
void AppUpdateDialog::check(){
    working_=true;cancelRequested_=false;available_={};candidateReady_=false;detail_->hide();
    setStatus(QT_TRANSLATE_NOOP("Settings","Checking releases…"));syncActionVisibility();
    QPointer<AppUpdateDialog> self(this);
    controller_->checkAppUpdate([self](Result result){
        if(!self)return;self->working_=false;
        if(!result.ok){
            if(self->cancelRequested_)self->setStatus(QT_TRANSLATE_NOOP("Settings","Update cancelled."));
            else self->showFailure(QT_TRANSLATE_NOOP("Settings","Could not check for updates. Check your connection and try again."),result);
        }
        else if(result.data.value("up_to_date").toBool())self->setStatus(QT_TRANSLATE_NOOP("Settings","You are up to date."));
        else{self->available_=result.data;self->setStatus(result.data.value("prerelease").toBool()?QT_TRANSLATE_NOOP("Settings","Found v%1 (preview)"):QT_TRANSLATE_NOOP("Settings","Found v%1"),{result.data.value("version").toString()});}
        self->syncActionVisibility();
    });
}
void AppUpdateDialog::download(){
    working_=true;cancelRequested_=false;setStatus(QT_TRANSLATE_NOOP("Settings","Downloading and verifying the update…"));syncActionVisibility();
    QPointer<AppUpdateDialog> self(this);
    controller_->downloadAppUpdate([self](Result result){
        if(!self)return;self->working_=false;
        if(!result.ok){
            if(self->cancelRequested_)self->setStatus(QT_TRANSLATE_NOOP("Settings","Update cancelled."));
            else self->showFailure(QT_TRANSLATE_NOOP("Settings","Could not prepare the update. Check your connection and disk space, then retry."),result);
            self->syncActionVisibility();return;
        }
        self->available_={};self->showCandidate(result.data);
    });
}
void AppUpdateDialog::syncActionVisibility(){
    cancel_->setVisible(working_);cancel_->setEnabled(working_);progress_->setVisible(working_);const auto& state=controller_->state();check_->setEnabled(!working_&&!state.busy&&!state.exiting&&!state.readOnly);
    // No hidden proxy buttons: one action is derived from the current phase, not other widgets' enabled flags.
    check_->setText(candidateReady_?(controller_->appUpdateCandidate().value("installed").toBool()?QCoreApplication::translate("Settings","Restart now"):QCoreApplication::translate("Settings","Open update package")):!available_.isEmpty()?QCoreApplication::translate("Settings","Download and prepare"):QCoreApplication::translate("Settings","Check for updates"));
    release_->setVisible(true);release_->setEnabled(true);
}
void AppUpdateDialog::showCandidate(const QJsonObject& candidate){
    const bool installed=candidate.value("installed").toBool();const auto path=candidate.value("path").toString();
    candidateReady_=installed||(!path.isEmpty()&&QFileInfo(path).isFile());
    if(candidateReady_)setStatus(installed?QT_TRANSLATE_NOOP("Settings","v%1 is ready. Restart to use it."):QT_TRANSLATE_NOOP("Settings","v%1 is ready."),{candidate.value("version").toString()});else setStatus(QT_TRANSLATE_NOOP("Settings","The update package is missing. Check for updates again."));
    detailIsInstructions_=candidateReady_&&!installed;detail_->setText(QCoreApplication::translate("Settings","Portable edition: open the package, exit and replace the program; keep the existing data folder"));detail_->setVisible(candidateReady_&&!installed);syncActionVisibility();
}
}
