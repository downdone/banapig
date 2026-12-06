#include "UiText.h"
#include "TaskFooter.h"
#include "AlarmDialog.h"
#include "UiIcons.h"
#include "WindowUiFactories.h"
#include <QApplication>
#include <QClipboard>
#include <QDialogButtonBox>
#include <QLabel>
#include <QPushButton>
#include <QTextEdit>
#include <QVBoxLayout>
namespace banapig {
AlarmDialog::AlarmDialog(const AlarmPresentation& issue,bool readOnly,QWidget* parent):TaskDialog(parent) {
    setTaskWindowKind(TaskWindowKind::Message);
    setObjectName("statusAlarmDialog");UiText::set(this,"windowTitle",issue.titleText());setAttribute(Qt::WA_DeleteOnClose);
    TaskScrolling::declareEditorOwnsScrolling(this);
    auto* outer=new QVBoxLayout(this);WindowParts::dialogInsets(outer);
    // 说明自然换行，只有技术文本滚动，操作区始终在正文之外。
    auto* panel=new QWidget(this);outer->addWidget(panel,1);
    auto* body=new QVBoxLayout(panel);body->setContentsMargins(0,0,0,0);body->setSpacing(UiTheme::InlineGap2);
    auto addText=[&](const QString& text){auto* label=new QLabel(text,panel);label->setWordWrap(true);body->addWidget(label);return label;};
    if(readOnly){auto* label=addText({});UiText::set(label,"text",localized("Alerts","App data could not be loaded. Writes are paused; back up the data folder first."));}
    auto* explanation=addText({});explanation->setObjectName("statusAlarmExplanation");UiText::set(explanation,"text",issue.explanationText());
    auto* detail=new QTextEdit(panel);detail->setObjectName("statusAlarmReason");UiText::set(detail,"accessibleName",localized("Alerts","Alert reason"));
    detail->setPlainText(issue.technical);detail->setReadOnly(true);detail->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    detail->setMinimumHeight(detail->fontMetrics().lineSpacing()*2+UiTheme::Spacing3);
    detail->setMaximumHeight(detail->fontMetrics().lineSpacing()*(readOnly?5:4)+UiTheme::Spacing3);
    detail->setVisible(!issue.technical.isEmpty());body->addWidget(detail);
    if(readOnly){auto* label=addText({});label->setProperty("secondary",true);UiText::set(label,"text",localized("Alerts","If the data belongs to another Windows account, open it in that account and export a password-protected backup."));}
    body->addStretch();
    auto* buttons=new TaskFooter(QDialogButtonBox::Close,this);buttons->setActionText(QDialogButtonBox::Close,localized("Alerts","Done"));
    auto* copy=buttons->addButton(QString(),QDialogButtonBox::ActionRole);UiText::set(copy,"text",localized("Alerts","Copy reason"));
    connect(copy,&QPushButton::clicked,this,[reason=issue.technical]{QApplication::clipboard()->setText(reason);});
    if(readOnly){directory_=buttons->addButton(QString(),QDialogButtonBox::ActionRole);UiText::set(directory_,"text",localized("Alerts","Open data folder"));directory_->setObjectName("openReadOnlyDataDirectory");}
    else {
        const auto label=issue.target==RecoveryTarget::Updates?localized("Alerts","Updates and version"):issue.target==RecoveryTarget::Proxy?localized("Alerts","Resolve proxy settings"):issue.target==RecoveryTarget::Profiles?localized("Alerts","Open Profiles"):issue.target==RecoveryTarget::Network?localized("Alerts","Open network settings"):issue.target==RecoveryTarget::Component?localized("Alerts","Check runtime component"):localized("Alerts","Check runtime status again");
        recovery_=buttons->addButton(QString(),QDialogButtonBox::ActionRole);UiText::set(recovery_,"text",label);recovery_->setObjectName("resolveCurrentIssue");
    }
    connect(buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);outer->addWidget(buttons);
}
}
