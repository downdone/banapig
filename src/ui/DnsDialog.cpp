#include "TaskFooter.h"
// CONTRACT owner=ui layer=ui
// invariant: DNS editor remains bound to its explicit profile and expected version
// forbidden: editing an implicit first profile or replacing a changed source silently
// lifecycle: parent guards load callbacks; draft and operation receipt belong to one object
// tests: dns_tests, settings_dns_ui
// spec: docs/architecture.md
#include "WindowUiFactories.h"
#include "app/AppController.h"
#include "YamlFormEditor.h"
#include "DialogDraftGuard.h"
#include "DnsDialog.h"
#include "CompactComboBox.h"
#include "WidgetStyle.h"
#include <QCheckBox>
#include <QDialogButtonBox>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStyle>
#include <QMenu>
#include <QTabBar>
#include <QTabWidget>
#include <QHBoxLayout>
#include <QVBoxLayout>

namespace banapig {
namespace {
class DnsTabs final : public QTabWidget {
public:
    // Every page scrolls. QTabWidget's default heightForWidth uses the largest
    // preferred page height; Windows treats that as a mandatory client height.
    int heightForWidth(int) const override { return minimumSizeHint().height(); }
};
}
DnsDialog::DnsDialog(AppController* controller, const QString& profileId, QWidget* parent) : TaskDialog(parent), controller_(controller), id_(profileId) {
    setTaskWindowKind(TaskWindowKind::ListEditor);
    Profile profile; for (const auto& item : controller_->profiles()) if (item.id==id_) profile=item; saved_=profile.dnsOverride; savedEnabled_=profile.dnsOverrideEnabled; expected_={{"yaml",profile.dnsOverride},{"enabled",profile.dnsOverrideEnabled},{"candidate",profile.candidate},{"active",profile.active}};
    setAttribute(Qt::WA_DeleteOnClose); setObjectName("dnsDialog"); setProperty("dnsProfileId",id_); setWindowTitle("DNS · "+profile.name); TaskScrolling::declareEditorOwnsScrolling(this);
    auto* layout=new QVBoxLayout(this); WindowParts::dialogInsets(layout);
    auto* viewRow=new QHBoxLayout; auto* viewTitle=new QLabel("当前 DNS"); viewTitle->setObjectName("dnsViewTitle"); viewRow->addWidget(viewTitle); viewRow->addStretch(); auto* views = WindowParts::button("查看…", WindowParts::ButtonTier::Quiet); views->setObjectName("dnsViews"); viewRow->addWidget(views); layout->addLayout(viewRow);
    tabs_=new DnsTabs; auto* tabs=tabs_; tabs->setObjectName("dnsTabs"); auto* edit=new QWidget; auto* editLayout=new QVBoxLayout(edit); enabled_=new QCheckBox("自定义 DNS"); enabled_->setObjectName("dnsOverrideEnabled"); enabled_->setChecked(savedEnabled_);
    // 初始焦点落在本对话框唯一的开关上；读屏先听到它，Tab 再进编辑区。
    enabled_->setAccessibleDescription("关闭时沿用来源 DNS");
    editLayout->addWidget(enabled_);
    hint_=new QLabel("正在读取当前 DNS…"); hint_->setObjectName("dnsHint"); hint_->setTextFormat(Qt::PlainText); hint_->setWordWrap(true);
    // P5 错误语义色：读取/保存失败时用既有 QSS 状态色（QLabel[cardState][tone]），
    // 与配置卡同一套 token，失败与普通说明可辨。
    hint_->setProperty("cardState",true);
    editLayout->addWidget(hint_);
    retry_ = WindowParts::button("重新读取 DNS"); retry_->setObjectName("retryDnsSource"); retry_->hide();
    editLayout->addWidget(retry_,0,Qt::AlignLeft);
    connect(retry_,&QPushButton::clicked,this,&DnsDialog::inspectSource);
    editor_=new QPlainTextEdit; editor_->setObjectName("dnsOverrideEditor"); editor_->setAccessibleName("自定义 DNS 内容"); editor_->setPlaceholderText("例如：\nenable: true\nnameserver:\n  - https://dns.google/dns-query\n\n直接填写字段，不再包裹 dns 层"); editor_->setPlainText(saved_); fields_=new YamlFormEditor("dns",editor_,this); editLayout->addWidget(fields_,1); inherit_ = WindowParts::button("撤销自定义"); inherit_->setObjectName("resetDnsOverride"); editLayout->addWidget(inherit_,0,Qt::AlignLeft); tabs->addTab(edit,"当前 DNS");
    auto* editYaml = WindowParts::button(QString(), WindowParts::ButtonTier::Quiet); editYaml->setObjectName("dnsEditMode");
    viewRow->insertWidget(2,editYaml);
    fields_->useModeButton(editYaml);
    const auto showMode=[tabs,this,editYaml] { editYaml->setVisible(tabs->currentIndex()==0 && enabled_->isChecked()); };
    connect(tabs,&QTabWidget::currentChanged,this,showMode);
    connect(enabled_,&QCheckBox::toggled,this,showMode);
    showMode();
    source_=new QPlainTextEdit; source_->setObjectName("sourceDnsPreview"); source_->setAccessibleName("来源 DNS 预览"); source_->setReadOnly(true); tabs->addTab(source_,"来源 DNS"); effective_=new QPlainTextEdit; effective_->setObjectName("effectiveDnsPreview"); effective_->setAccessibleName("已保存配置预览"); effective_->setReadOnly(true); tabs->addTab(effective_,"已保存配置预览");
    inherited_=new QPlainTextEdit;inherited_->setObjectName("inheritedDnsPreview");inherited_->setReadOnly(true);inherited_->setAccessibleName("当前沿用的来源 DNS");inherited_->setDocument(source_->document());editLayout->insertWidget(3,inherited_,1);
    auto* diagnostic=new QWidget; auto* diagnosticLayout=new QVBoxLayout(diagnostic); auto* row=new QHBoxLayout; name_=new QLineEdit("example.com"); name_->setObjectName("dnsQueryName"); name_->setAccessibleName("解析测试域名"); name_->setMaxLength(253); row->addWidget(name_,1); type_=new CompactComboBox; type_->setObjectName("dnsQueryType"); type_->setAccessibleName("解析记录类型"); type_->addItems({"A","AAAA"}); row->addWidget(type_); query_ = WindowParts::button("解析"); query_->setObjectName("queryDns"); row->addWidget(query_); diagnosticLayout->addLayout(row); auto* queryNote=new QLabel("使用当前配置进行解析。"); queryNote->setWordWrap(true); diagnosticLayout->addWidget(queryNote); answer_=new QPlainTextEdit; answer_->setObjectName("dnsQueryResult"); answer_->setAccessibleName("解析结果"); answer_->setReadOnly(true); diagnosticLayout->addWidget(answer_,1); tabs->addTab(diagnostic,"解析测试"); tabs->tabBar()->hide(); layout->addWidget(tabs,1);
    auto* viewMenu=new QMenu(views); viewMenu->setObjectName("dnsViewsMenu"); for (int i=0;i<tabs->count();++i) { auto* action=viewMenu->addAction(tabs->tabText(i)); action->setCheckable(true); action->setChecked(i==0); action->setData(i); connect(action,&QAction::triggered,tabs,[tabs,i] { tabs->setCurrentIndex(i); }); }
    connect(tabs,&QTabWidget::currentChanged,this,[tabs,viewMenu,viewTitle](int index) { viewTitle->setText(tabs->tabText(index)); for (auto* action:viewMenu->actions()) action->setChecked(action->data().toInt()==index); });
    connect(tabs,&QTabWidget::currentChanged,this,[this] { updateActions(); });
    connect(views,&QPushButton::clicked,this,[views,viewMenu] { WidgetStyle::popupMenu(viewMenu,views->mapToGlobal(QPoint(views->width()-viewMenu->sizeHint().width(),views->height()))); });
    auto* actions=new TaskFooter(QDialogButtonBox::Save|QDialogButtonBox::Cancel); save_=actions->button(QDialogButtonBox::Save); save_->setObjectName("saveDnsOverride"); save_->setText("保存 DNS"); actions->button(QDialogButtonBox::Cancel)->setText("取消"); layout->addWidget(actions);
    connect(fields_,&YamlFormEditor::activityChanged,this,[this] { updateActions(); });
    connect(enabled_,&QCheckBox::toggled,this,[this] { updateSourceHint(); updateActions(); }); connect(editor_,&QPlainTextEdit::textChanged,this,[this] { updateActions(); }); connect(inherit_,&QPushButton::clicked,this,[this] { enabled_->setChecked(false); editor_->clear(); });
    connect(controller_,&AppController::stateChanged,this,[this] { updateActions(); }); connect(actions,&QDialogButtonBox::rejected,this,&QDialog::reject);
    connect(actions,&QDialogButtonBox::accepted,this,[this] { if (saving_) return; saving_=true; claim_.arm(OperationId::DnsSave,this); updateActions(); controller_->updateDnsOverride(id_,editor_->toPlainText(),enabled_->isChecked(),expected_); });
    connect(controller_,&AppController::operationFinished,this,[this](bool ok,const QString& message,OperationId id) { if (!claim_.onFinished(ok,message,id)||!saving_) return; saving_=false; if (ok) accept(); else { setHint(message,QStringLiteral("error")); updateActions(); } }); connect(this,&QDialog::finished,this,[this] { claim_.disarm(); });
    connect(query_,&QPushButton::clicked,this,[this] {
        const QPointer<DnsDialog> guard(this); answer_->setPlainText("查询中…");
        queryToken_=controller_->queryDns(name_->text(),type_->currentText(),[guard](Result result) {
            if (!guard) return; guard->queryToken_=0;
            if (!result.ok) guard->answer_->setPlainText(result.error);
            else { QStringList lines{"DNS 状态码："+QString::number(result.data.value("Status").toInt(-1))}; const auto answers=result.data.value("Answer").toArray(); if (answers.isEmpty()) lines.append("没有返回 Answer 记录"); for (int i=0;i<qMin(128,int(answers.size()));++i) { const auto row=answers[i].toObject(); lines.append(row.value("name").toString().left(253)+"  "+row.value("data").toString().left(512)+"  TTL "+QString::number(row.value("TTL").toInt())); } guard->answer_->setPlainText(lines.join('\n')); }
            guard->updateActions();
        }); updateActions();
    });
    inspectSource(); updateActions();
    // Enter 的默认动作：在解析域名框里回车=点「解析」，而不是触发对话框的保存按钮。
    connect(name_,&QLineEdit::returnPressed,query_,&QPushButton::click);
    DialogDraftGuard::protect(this,[this] { return enabled_->isChecked()!=savedEnabled_ || editor_->toPlainText()!=saved_ || fields_->unapplied(); },[this] { return saving_; }); ensurePolished(); layout->activate(); }
void DnsDialog::showEvent(QShowEvent* event) {
    TaskDialog::showEvent(event);
    // 初始焦点：对话框打开即落在唯一开关上（Tab 再进编辑区），不是「查看…」这类次要按钮。
    // 只在首次显示时放置，之后不覆盖用户已经移动过的焦点。
    if (focusPlaced_) return;
    focusPlaced_=true;
    enabled_->setFocus(Qt::OtherFocusReason);
}
DnsDialog::~DnsDialog() { if (queryToken_) controller_->cancelDnsQuery(queryToken_); }
void DnsDialog::inspectSource() {
    sourceError_.clear();
    retry_->hide();
    updateSourceHint();
    const QPointer<DnsDialog> guard(this);
    controller_->inspectDns(id_,[guard](Result result) {
        if (!guard) return;
        if (!result.ok) {
            guard->sourceError_=result.error;
            guard->retry_->show();
        } else {
            QSet<QString> keys;
            for (const auto& value:result.data.value("source_fields").toArray()) keys.insert(value.toString());
            guard->fields_->setSourceFields(keys);
            guard->source_->setPlainText(result.data.value("source_yaml").toString());
            guard->effective_->setPlainText(result.data.value("effective_yaml").toString());
            guard->inspected_=true;
            guard->observedOverridden_=result.data.value("overridden").toBool();
        }
        guard->updateSourceHint();guard->updateActions();
    });
}
void DnsDialog::setHint(const QString& text,const QString& tone) {
    hint_->setText(text);
    if (hint_->property("tone").toString()==tone) return;
    hint_->setProperty("tone",tone);
    hint_->style()->unpolish(hint_);
    hint_->style()->polish(hint_);
}
void DnsDialog::updateSourceHint() {
    if (!sourceError_.isEmpty()) { setHint("读取当前 DNS 失败："+sourceError_,QStringLiteral("error")); return; }
    if (enabled_->isChecked()!=savedEnabled_) setHint(enabled_->isChecked()?"保存后使用自定义 DNS":"保存后沿用来源 DNS");
    else if (inspected_) setHint(observedOverridden_?"当前使用自定义 DNS":"当前沿用来源 DNS");
    else setHint("正在读取当前 DNS…");
}
void DnsDialog::updateActions() {
    const bool available=!controller_->state().busy&&!controller_->state().exiting&&!saving_;
    const bool dirty=enabled_->isChecked()!=savedEnabled_ || editor_->toPlainText()!=saved_;
    const bool compact=false;
    if (property("compactProfileTask").toBool()!=compact) { setProperty("compactProfileTask",compact); emit compactModeChanged(); }
    inherited_->setVisible(!enabled_->isChecked());
    inherit_->setVisible(enabled_->isChecked()); inherit_->setEnabled(available); save_->setVisible(tabs_->currentIndex()==0); save_->setEnabled(available&&!controller_->state().readOnly&&dirty&&!fields_->unapplied()&&(!enabled_->isChecked()||fields_->readyToStage())); enabled_->setEnabled(available); fields_->setOverrideEnabled(enabled_->isChecked()); fields_->setVisible(enabled_->isChecked()); fields_->setEnabled(available&&enabled_->isChecked()); query_->setEnabled(available&&controller_->state().ready&&controller_->state().activeProfile==id_&&!queryToken_); name_->setEnabled(!queryToken_); type_->setEnabled(!queryToken_);
}
}
