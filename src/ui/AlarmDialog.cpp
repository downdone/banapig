#include "AlarmDialog.h"
#include "SettingsDisclosure.h"
#include "UiIcons.h"
#include "WindowUiFactories.h"
#include <QApplication>
#include <QClipboard>
#include <QDialogButtonBox>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QTextEdit>
#include <QVBoxLayout>
namespace banapig {
AlarmDialog::AlarmDialog(const AlarmPresentation& issue,bool readOnly,QWidget* parent):TaskDialog(parent) {
    setObjectName("statusAlarmDialog");setWindowTitle(issue.title);setAttribute(Qt::WA_DeleteOnClose);
    resize(design::ShadowrocketStyle::mediumFieldWidth*2,UiTheme::ControlHeight*(readOnly?12:8));
    TaskScrolling::declareEditorOwnsScrolling(this);
    auto* outer=new QVBoxLayout(this);WindowParts::dialogInsets(outer);
    auto* scroll=new QScrollArea(this);scroll->setFrameShape(QFrame::NoFrame);scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);outer->addWidget(scroll,1);
    auto* panel=new QWidget(scroll);scroll->setWidget(panel);
    auto* body=new QVBoxLayout(panel);body->setContentsMargins(0,0,0,0);body->setSpacing(UiTheme::InlineGap2);
    auto addText=[&](const QString& text){auto* label=new QLabel(text,panel);label->setWordWrap(true);body->addWidget(label);return label;};
    if(readOnly)addText("应用数据无法加载，写入已暂停。请先备份数据目录。");
    addText(issue.explanation)->setObjectName("statusAlarmExplanation");
    auto* detail=new QTextEdit(panel);detail->setObjectName("statusAlarmReason");detail->setAccessibleName("告警原因");
    detail->setPlainText(issue.technical);detail->setReadOnly(true);detail->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    detail->setFixedHeight(detail->fontMetrics().lineSpacing()*(readOnly?3:5)+UiTheme::Spacing3);
    if(readOnly)body->addWidget(detail);
    else {auto* technical=new SettingsDisclosure("技术详情",UiIcons::Glyph::Info,panel);technical->body()->addWidget(detail);body->addWidget(technical);}
    if(readOnly)addText("如果数据来自另一 Windows 账户，请在原账户中打开原始数据并导出密码备份。")->setProperty("secondary",true);
    body->addStretch();
    auto* buttons=new QDialogButtonBox(QDialogButtonBox::Close,this);buttons->button(QDialogButtonBox::Close)->setText("完成");
    auto* copy=buttons->addButton("复制原因",QDialogButtonBox::ActionRole);
    connect(copy,&QPushButton::clicked,this,[reason=issue.technical]{QApplication::clipboard()->setText(reason);});
    if(readOnly){directory_=buttons->addButton("打开数据目录",QDialogButtonBox::ActionRole);directory_->setObjectName("openReadOnlyDataDirectory");}
    else {
        const auto label=issue.target==RecoveryTarget::Updates?QString("更新与版本"):issue.target==RecoveryTarget::Proxy?QString("处理代理设置"):issue.target==RecoveryTarget::Profiles?QString("打开配置页"):issue.target==RecoveryTarget::Network?QString("打开网络设置"):issue.target==RecoveryTarget::Component?QString("检查运行组件"):QString("重新检查运行状态");
        recovery_=buttons->addButton(label,QDialogButtonBox::ActionRole);recovery_->setObjectName("resolveCurrentIssue");
    }
    connect(buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);outer->addWidget(buttons);
}
}
