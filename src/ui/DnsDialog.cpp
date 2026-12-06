#include <QCoreApplication>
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
#include "common/TranslationScope.h"
#include <QSignalBlocker>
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
    auto* viewRow=new QHBoxLayout; auto* viewTitle=new QLabel(QCoreApplication::translate("Dns","Current DNS")); viewTitle->setObjectName("dnsViewTitle"); viewRow->addWidget(viewTitle); viewRow->addStretch(); auto* views = WindowParts::button(QCoreApplication::translate("Dns","Views…"), WindowParts::ButtonTier::Quiet); views->setObjectName("dnsViews"); viewRow->addWidget(views); layout->addLayout(viewRow);
    tabs_=new DnsTabs; auto* tabs=tabs_; tabs->setObjectName("dnsTabs"); auto* edit=new QWidget; auto* editLayout=new QVBoxLayout(edit); enabled_=new QCheckBox(QCoreApplication::translate("Dns","Custom DNS")); enabled_->setObjectName("dnsOverrideEnabled"); enabled_->setChecked(savedEnabled_);
    // 初始焦点落在本对话框唯一的开关上；读屏先听到它，Tab 再进编辑区。
    enabled_->setAccessibleDescription(QCoreApplication::translate("Dns","Use source DNS when turned off"));
    editLayout->addWidget(enabled_);
    hint_=new QLabel(QCoreApplication::translate("Dns","Reading current DNS…")); hint_->setObjectName("dnsHint"); hint_->setTextFormat(Qt::PlainText); hint_->setWordWrap(true);
    // P5 错误语义色：读取/保存失败时用既有 QSS 状态色（QLabel[cardState][tone]），
    // 与配置卡同一套 token，失败与普通说明可辨。
    hint_->setProperty("cardState",true);
    editLayout->addWidget(hint_);
    retry_ = WindowParts::button(QCoreApplication::translate("Dns","Reload DNS")); retry_->setObjectName("retryDnsSource"); retry_->hide();
    editLayout->addWidget(retry_,0,Qt::AlignLeft);
    connect(retry_,&QPushButton::clicked,this,&DnsDialog::inspectSource);
    editor_=new QPlainTextEdit; editor_->setObjectName("dnsOverrideEditor"); editor_->setAccessibleName(QCoreApplication::translate("Dns","Custom DNS content")); editor_->setPlaceholderText(QCoreApplication::translate("Dns","For example:\nenable: true\nnameserver:\n  - https://dns.google/dns-query\n\nEnter fields directly without a dns wrapper")); editor_->setPlainText(saved_); fields_=new YamlFormEditor("dns",editor_,this); editLayout->addWidget(fields_,1); inherit_ = WindowParts::button(QCoreApplication::translate("Dns","Use source DNS")); inherit_->setObjectName("resetDnsOverride"); editLayout->addWidget(inherit_,0,Qt::AlignLeft); tabs->addTab(edit,QCoreApplication::translate("Dns","Current DNS"));
    auto* editYaml = WindowParts::button(QString(), WindowParts::ButtonTier::Quiet); editYaml->setObjectName("dnsEditMode");
    viewRow->insertWidget(2,editYaml);
    fields_->useModeButton(editYaml);
    const auto showMode=[tabs,this,editYaml] { editYaml->setVisible(tabs->currentIndex()==0 && enabled_->isChecked()); };
    connect(tabs,&QTabWidget::currentChanged,this,showMode);
    connect(enabled_,&QCheckBox::toggled,this,showMode);
    showMode();
    source_=new QPlainTextEdit; source_->setObjectName("sourceDnsPreview"); source_->setAccessibleName(QCoreApplication::translate("Dns","Source DNS preview")); source_->setReadOnly(true); tabs->addTab(source_,QCoreApplication::translate("Dns","Source DNS")); effective_=new QPlainTextEdit; effective_->setObjectName("effectiveDnsPreview"); effective_->setAccessibleName(QCoreApplication::translate("Dns","Saved configuration")); effective_->setReadOnly(true); tabs->addTab(effective_,QCoreApplication::translate("Dns","Saved configuration"));
    inherited_=new QPlainTextEdit;inherited_->setObjectName("inheritedDnsPreview");inherited_->setReadOnly(true);inherited_->setAccessibleName(QCoreApplication::translate("Dns","Inherited source DNS"));inherited_->setDocument(source_->document());editLayout->insertWidget(3,inherited_,1);
    auto* diagnostic=new QWidget; auto* diagnosticLayout=new QVBoxLayout(diagnostic); auto* row=new QHBoxLayout; name_=new QLineEdit("example.com"); name_->setObjectName("dnsQueryName"); name_->setAccessibleName(QCoreApplication::translate("Dns","DNS test domain")); name_->setMaxLength(253); row->addWidget(name_,1); type_=new CompactComboBox; type_->setObjectName("dnsQueryType"); type_->setAccessibleName(QCoreApplication::translate("Dns","DNS record type")); type_->addItems({"A","AAAA"}); row->addWidget(type_); query_ = WindowParts::button(QCoreApplication::translate("Dns","Resolve")); query_->setObjectName("queryDns"); row->addWidget(query_); diagnosticLayout->addLayout(row); auto* queryNote=new QLabel(QCoreApplication::translate("Dns","Resolves using the active configuration.")); queryNote->setWordWrap(true); diagnosticLayout->addWidget(queryNote); answer_=new QPlainTextEdit; answer_->setObjectName("dnsQueryResult"); answer_->setAccessibleName(QCoreApplication::translate("Dns","DNS results")); answer_->setReadOnly(true); diagnosticLayout->addWidget(answer_,1); tabs->addTab(diagnostic,QCoreApplication::translate("Dns","DNS lookup")); tabs->tabBar()->hide(); layout->addWidget(tabs,1);
    auto* viewMenu=new QMenu(views); viewMenu->setObjectName("dnsViewsMenu"); for (int i=0;i<tabs->count();++i) { auto* action=viewMenu->addAction(tabs->tabText(i)); action->setCheckable(true); action->setChecked(i==0); action->setData(i); connect(action,&QAction::triggered,tabs,[tabs,i] { tabs->setCurrentIndex(i); }); }
    connect(tabs,&QTabWidget::currentChanged,this,[tabs,viewMenu,viewTitle](int index) { viewTitle->setText(tabs->tabText(index)); for (auto* action:viewMenu->actions()) action->setChecked(action->data().toInt()==index); });
    connect(tabs,&QTabWidget::currentChanged,this,[this] { updateActions(); });
    connect(views,&QPushButton::clicked,this,[views,viewMenu] { WidgetStyle::popupMenu(viewMenu,views->mapToGlobal(QPoint(views->width()-viewMenu->sizeHint().width(),views->height()))); });
    auto* actions=new TaskFooter(QDialogButtonBox::Save|QDialogButtonBox::Cancel); save_=actions->button(QDialogButtonBox::Save); save_->setObjectName("saveDnsOverride"); actions->setActionText(QDialogButtonBox::Save,QCoreApplication::translate("Dns","Save DNS")); actions->button(QDialogButtonBox::Cancel)->setText(QCoreApplication::translate("Dns","Cancel")); layout->addWidget(actions);
    connect(fields_,&YamlFormEditor::activityChanged,this,[this] { updateActions(); });
    connect(enabled_,&QCheckBox::toggled,this,[this] { saveError_.clear();updateSourceHint(); updateActions(); }); connect(editor_,&QPlainTextEdit::textChanged,this,[this] { saveError_.clear();updateSourceHint();updateActions(); }); connect(inherit_,&QPushButton::clicked,this,[this] { enabled_->setChecked(false); editor_->clear(); });
    connect(controller_,&AppController::stateChanged,this,[this] { updateActions(); }); connect(actions,&QDialogButtonBox::rejected,this,&QDialog::reject);
    connect(actions,&QDialogButtonBox::accepted,this,[this] { if (saving_) return; saving_=true; claim_.arm(OperationId::DnsSave,this); updateActions(); controller_->updateDnsOverride(id_,editor_->toPlainText(),enabled_->isChecked(),expected_); });
    connect(controller_,&AppController::operationFinished,this,[this](bool ok,const QString& message,OperationId id) { if (!claim_.onFinished(ok,message,id)||!saving_) return; saving_=false; if (ok) accept(); else { saveError_=message;updateSourceHint(); updateActions(); } }); connect(this,&QDialog::finished,this,[this] { claim_.disarm(); });
    connect(query_,&QPushButton::clicked,this,[this] {
        const QPointer<DnsDialog> guard(this);queryResult_.reset();answer_->setPlainText(QCoreApplication::translate("Dns","Querying…"));
        queryToken_=controller_->queryDns(name_->text(),type_->currentText(),[guard](Result result) {
            if (!guard) return; guard->queryToken_=0;
            guard->queryResult_=result;guard->renderAnswer();
            guard->updateActions();
        }); updateActions();
    });
    auto* language=new TranslationScope(this);
    language->bind(this,[this,views,viewTitle,viewMenu,queryNote,actions]{
        views->setText(QCoreApplication::translate("Dns","Views…"));enabled_->setText(QCoreApplication::translate("Dns","Custom DNS"));enabled_->setAccessibleDescription(QCoreApplication::translate("Dns","Use source DNS when turned off"));
        retry_->setText(QCoreApplication::translate("Dns","Reload DNS"));inherit_->setText(QCoreApplication::translate("Dns","Use source DNS"));
        editor_->setAccessibleName(QCoreApplication::translate("Dns","Custom DNS content"));editor_->setPlaceholderText(QCoreApplication::translate("Dns","For example:\nenable: true\nnameserver:\n  - https://dns.google/dns-query\n\nEnter fields directly without a dns wrapper"));
        source_->setAccessibleName(QCoreApplication::translate("Dns","Source DNS preview"));effective_->setAccessibleName(QCoreApplication::translate("Dns","Saved configuration"));inherited_->setAccessibleName(QCoreApplication::translate("Dns","Inherited source DNS"));
        name_->setAccessibleName(QCoreApplication::translate("Dns","DNS test domain"));type_->setAccessibleName(QCoreApplication::translate("Dns","DNS record type"));answer_->setAccessibleName(QCoreApplication::translate("Dns","DNS results"));
        query_->setText(QCoreApplication::translate("Dns","Resolve"));queryNote->setText(QCoreApplication::translate("Dns","Resolves using the active configuration."));
        const QStringList titles{QCoreApplication::translate("Dns","Current DNS"),QCoreApplication::translate("Dns","Source DNS"),QCoreApplication::translate("Dns","Saved configuration"),QCoreApplication::translate("Dns","DNS lookup")};
        {const QSignalBlocker blocker(tabs_);for(int i=0;i<titles.size();++i)tabs_->setTabText(i,titles[i]);}
        for(auto* action:viewMenu->actions())action->setText(titles.value(action->data().toInt()));viewTitle->setText(titles.value(tabs_->currentIndex()));
        actions->setActionText(QDialogButtonBox::Save,QCoreApplication::translate("Dns","Save DNS"));actions->setActionText(QDialogButtonBox::Cancel,QCoreApplication::translate("Dns","Cancel"));updateSourceHint();renderAnswer();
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
    sourceError_.clear();saveError_.clear();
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
    if(!saveError_.isEmpty()){setHint(QCoreApplication::translate("Dns","Could not save DNS: %1").arg(saveError_),QStringLiteral("error"));return;}
    if (!sourceError_.isEmpty()) { setHint(QCoreApplication::translate("Dns","Could not read current DNS: ")+sourceError_,QStringLiteral("error")); return; }
    if (enabled_->isChecked()!=savedEnabled_) setHint(enabled_->isChecked()?QCoreApplication::translate("Dns","Custom DNS will be used after saving"):QCoreApplication::translate("Dns","Source DNS will be used after saving"));
    else if (inspected_) setHint(observedOverridden_?QCoreApplication::translate("Dns","Using custom DNS"):QCoreApplication::translate("Dns","Using source DNS"));
    else setHint(QCoreApplication::translate("Dns","Reading current DNS…"));
}
void DnsDialog::renderAnswer(){
    // Reuse the observed answer; changing language must never repeat a DNS request.
    if(queryToken_){answer_->setPlainText(QCoreApplication::translate("Dns","Querying…"));return;}
    if(!queryResult_)return;const auto& result=*queryResult_;
    if(!result.ok){answer_->setPlainText(result.error);return;}
    QStringList lines{QCoreApplication::translate("Dns","DNS status: ")+QString::number(result.data.value("Status").toInt(-1))};const auto answers=result.data.value("Answer").toArray();
    if(answers.isEmpty())lines.append(QCoreApplication::translate("Dns","No answer records returned"));
    for(int i=0;i<qMin(128,int(answers.size()));++i){const auto row=answers[i].toObject();lines.append(row.value("name").toString().left(253)+"  "+row.value("data").toString().left(512)+"  TTL "+QString::number(row.value("TTL").toInt()));}
    answer_->setPlainText(lines.join('\n'));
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
