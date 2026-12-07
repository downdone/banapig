#include "UiText.h"
#include "common/TranslationScope.h"
#include "TaskFooter.h"
// CONTRACT owner=ui layer=ui
// invariant: diagnostics target the selected node and classify evidence conservatively
// forbidden: turning a response into guaranteed account access or publishing late results
// lifecycle: owned request is cancelled with the editor and tagged to its run
// tests: outbound_tests, ui_components
// spec: docs/architecture.md
#include <QAbstractItemView>
#include "WindowUiFactories.h"
#include "app/AppController.h"
#include "TaskWorkspace.h"
#include "TaskDialog.h"
#include "OutboundDialog.h"
#include "ContextNote.h"
#include "CompactComboBox.h"
#include <QVBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QPlainTextEdit>
#include <QTextOption>
#include <QDateTime>
#include <QDialogButtonBox>
#include <QTabWidget>
#include <QTableWidget>
#include <QHeaderView>
#include <QSignalBlocker>
#include <QScrollBar>
#include <QApplication>
#include <QClipboard>
#include "UiIcons.h"
#include "UiTheme.h"
namespace banapig {
OutboundDialog::OutboundDialog(AppController* controller,QWidget* parent) : TaskDialog(parent),controller_(controller) {
    setObjectName("outboundDialog"); setAttribute(Qt::WA_DeleteOnClose); UiText::set(this,"windowTitle",localized("Outbound","Exit and service diagnostics")); auto* layout=new QVBoxLayout(this); WindowParts::dialogInsets(layout); layout->addWidget(contextNote(localized("Outbound","Service detection results are indicative only."),localized("Outbound","Manually inspect exit and service region signals. The local core follows current mode and rules, rather than a specified leaf node. Service results use page or API heuristics and do not verify accounts, chat or playback.")));
    auto* row=new QHBoxLayout; route_=new CompactComboBox; route_->setObjectName("outboundRoute"); route_->addItem(QCoreApplication::translate("Outbound","Through local core"),"core"); route_->addItem(QCoreApplication::translate("Outbound","Direct connection"),"direct"); row->addWidget(route_); start_ = WindowParts::button(QString()); start_->setObjectName("startIpProbe"); row->addWidget(start_); cancel_ = WindowParts::button(QString()); row->addWidget(cancel_); row->addStretch(); layout->addLayout(row);
    tabs_=new QTabWidget; tabs_->setObjectName("outboundTabs"); auto* ipPage=new QWidget; auto* ipLayout=new QVBoxLayout(ipPage); value_=new QLabel(QCoreApplication::translate("Outbound","Not checked")); value_->setObjectName("outboundIp"); value_->setProperty("metricValue",true);UiTheme::applyTextRole(value_,UiTheme::TextRole::Metric); value_->setTextFormat(Qt::PlainText); ipLayout->addWidget(value_);
    details_=new QPlainTextEdit; details_->setObjectName("outboundDetails"); details_->setReadOnly(true); ipLayout->addWidget(details_,1); tabs_->addTab(ipPage,QCoreApplication::translate("Outbound","Exit IP")); auto* servicePage=new QWidget; auto* serviceLayout=new QVBoxLayout(servicePage); services_=WindowParts::table(0,4); services_->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel); services_->setObjectName("serviceDiagnosticsTable"); services_->setHorizontalHeaderLabels({QCoreApplication::translate("Outbound","Service"),QCoreApplication::translate("Outbound","Result"),QCoreApplication::translate("Outbound","Region"),QCoreApplication::translate("Outbound","Evidence")}); services_->setEditTriggers(QAbstractItemView::NoEditTriggers); services_->setSelectionBehavior(QAbstractItemView::SelectRows); services_->setSelectionMode(QAbstractItemView::SingleSelection); services_->verticalHeader()->hide(); services_->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents); services_->horizontalHeader()->setSectionResizeMode(3,QHeaderView::Stretch); serviceLayout->addWidget(services_,1); serviceHint_=new QLabel; serviceHint_->setWordWrap(true); serviceLayout->addWidget(serviceHint_); auto* serviceActions=new QHBoxLayout; serviceActions->addStretch(); evidence_ = WindowParts::button(localized("Outbound","View evidence")); evidence_->setObjectName("viewServiceEvidence"); serviceActions->addWidget(evidence_); retest_ = WindowParts::button(localized("Outbound","Retest selected")); serviceActions->addWidget(retest_); serviceLayout->addLayout(serviceActions); connect(evidence_,&QPushButton::clicked,this,&OutboundDialog::showServiceEvidence); connect(services_,&QTableWidget::doubleClicked,this,[this] { showServiceEvidence(); }); tabs_->addTab(servicePage,QCoreApplication::translate("Outbound","Service regions")); layout->addWidget(tabs_,1); auto* actions=new TaskFooter(QDialogButtonBox::Close);  layout->addWidget(actions); connect(actions,&QDialogButtonBox::rejected,this,&QDialog::reject);
    connect(start_,&QPushButton::clicked,this,[this] { const bool core=route_->currentData().toString()=="core"; const bool services=tabs_->currentIndex()==1; // 新一轮检测（整轮服务或出口 IP）从空结果开始，不留上一轮的行。
    clearServiceRows(); retesting_=false; if (services) controller_->startServiceProbe(core); else controller_->startIpProbe(core); }); connect(cancel_,&QPushButton::clicked,this,[this] { clearServiceRows(); retesting_=false; controller_->cancelOutboundDiagnostics(); }); connect(route_,&QComboBox::activated,this,[this] { clearServiceRows(); retesting_=false; controller_->cancelOutboundDiagnostics(); }); connect(tabs_,&QTabWidget::currentChanged,this,&OutboundDialog::updateView); connect(services_,&QTableWidget::itemSelectionChanged,this,[this] { evidence_->setEnabled(services_->currentRow()>=0); const auto& state=controller_->state(); retest_->setEnabled(services_->currentRow()>=0&&!controller_->outboundDiagnostics()->busy()&&!state.busy&&!state.exiting&&(route_->currentData().toString()=="direct"||state.ready)); }); connect(retest_,&QPushButton::clicked,this,[this] { const auto* item=services_->item(services_->currentRow(),0); if (!item) return; // 单项重测：保留其它已完成行，只等这一项的新结果落地。
        retesting_=true; controller_->startServiceProbe(route_->currentData().toString()=="core",item->data(Qt::UserRole).toString()); });
    connect(controller_->outboundDiagnostics(),&OutboundDiagnostics::changed,this,&OutboundDialog::updateView); connect(controller_,&AppController::stateChanged,this,&OutboundDialog::updateView); updateView();
    auto* language=new TranslationScope(this);language->bind(this,[this] {
        {const QSignalBlocker block(route_);route_->setItemText(0,QCoreApplication::translate("Outbound","Through local core"));route_->setItemText(1,QCoreApplication::translate("Outbound","Direct connection"));}
        tabs_->setTabText(0,QCoreApplication::translate("Outbound","Exit IP"));tabs_->setTabText(1,QCoreApplication::translate("Outbound","Service regions"));
        services_->setHorizontalHeaderLabels({QCoreApplication::translate("Outbound","Service"),QCoreApplication::translate("Outbound","Result"),QCoreApplication::translate("Outbound","Region"),QCoreApplication::translate("Outbound","Evidence")});
        const int scroll=services_->verticalScrollBar()->value();const auto cursor=details_->textCursor();const int anchor=cursor.anchor(),position=cursor.position();const int detailScroll=details_->verticalScrollBar()->value();
        refreshPresentation();services_->verticalScrollBar()->setValue(scroll);auto restored=details_->textCursor();const int end=details_->document()->characterCount()-1;restored.setPosition(qMin(anchor,end));restored.setPosition(qMin(position,end),QTextCursor::KeepAnchor);details_->setTextCursor(restored);details_->verticalScrollBar()->setValue(detailScroll);
    });
    // 服务行图标来自异步结果、工具窗可长期停留：DPR 变化时整表重建一次（图标随之重取）。
    QObject::connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,this,&OutboundDialog::updateView);
}
OutboundDialog::~OutboundDialog() { controller_->cancelOutboundDiagnostics(); }
void OutboundDialog::mergeServiceRow(const QJsonValue& row) {
    const auto entry=row.toObject();
    const auto id=entry.value("id").toString();
    auto source=controller_->outboundDiagnostics()->serviceEvidence(id);
    if(source.render().isEmpty())source=LocalizedText::literal(entry.value("evidence").toString());
    serviceSources_.insert(id,std::move(source));
    for (int index=0;index<serviceRows_.size();++index) {
        if (serviceRows_.at(index).toObject().value("id").toString()!=id) continue;
        auto rows=serviceRows_; rows.replace(index,row); serviceRows_=rows;
        return;
    }
    auto rows=serviceRows_; rows.append(row); serviceRows_=rows;
}
void OutboundDialog::clearServiceRows() { serviceRows_=QJsonArray{};serviceSources_.clear(); }
void OutboundDialog::showServiceEvidence() {
    const auto* item=services_->item(services_->currentRow(),0); if (!item) return; const auto id=item->data(Qt::UserRole); const auto result=controller_->outboundDiagnostics()->result(); QJsonObject selected; for (const auto& value:serviceRows_) if (value.toObject().value("id")==id) selected=value.toObject(); if (selected.isEmpty()) for (const auto& value:result.value("services").toArray()) if (value.toObject().value("id")==id) selected=value.toObject(); if (selected.isEmpty()) return;
    if(serviceEvidence_)serviceEvidence_->close();
    const auto source=serviceSources_.value(id.toString());
    const auto render=[selected,result,source] {
const auto known=[](QJsonValue value) { const auto text=value.toVariant().toString(); return text.isEmpty()?QString(QCoreApplication::translate("Outbound","Unknown")):text; };
    const auto status=selected.value("http_status"); const auto label=selected.value("state").toString(); const auto path=result.value("route")=="core"?QString(QCoreApplication::translate("Outbound","Through core · %1 mode")).arg(result.value("mode").toString(QCoreApplication::translate("Outbound","Unknown"))):result.value("route")=="direct"?QString(QCoreApplication::translate("Outbound","Direct")):QString(QCoreApplication::translate("Outbound","Unknown"));
    return QStringList{QCoreApplication::translate("Outbound","Service: ")+known(selected.value("name")),QCoreApplication::translate("Outbound","Result: ")+(label=="supported"?QString(QCoreApplication::translate("Outbound","Appears supported")):label=="restricted"?QString(QCoreApplication::translate("Outbound","Restricted")):QString(QCoreApplication::translate("Outbound","Unknown"))),QCoreApplication::translate("Outbound","Region: ")+known(selected.value("region")),QCoreApplication::translate("Outbound","Evidence: ")+(source.render().isEmpty()?known(selected.value("evidence")):source.render()),QCoreApplication::translate("Outbound","Target URL: ")+known(selected.value("target")),QCoreApplication::translate("Outbound","HTTP status: ")+(status.isDouble()?QString::number(status.toInt()):QString(QCoreApplication::translate("Outbound","Unknown"))),QCoreApplication::translate("Outbound","Sampled (UTC): ")+known(selected.value("measured_utc")),QCoreApplication::translate("Outbound","Request IP: ")+known(selected.value("destination_ip")),QCoreApplication::translate("Outbound","Transport: ")+path,QCoreApplication::translate("Outbound","Chain reported by core: ")+known(result.value("chain")),"", QCoreApplication::translate("Outbound","Page or API heuristics only; accounts, chat and playback are not verified. HTTP 403, timeouts and human verification do not establish a regional restriction.")}.join('\n');
    };const auto text=render();
    auto* dialog=new TaskDialog(this); serviceEvidence_=dialog; dialog->setAttribute(Qt::WA_DeleteOnClose); dialog->setObjectName("serviceEvidenceSnapshot");dialog->setTaskWindowKind(TaskWindowKind::TextEditor); dialog->setWindowTitle(QCoreApplication::translate("Outbound","Service evidence · Snapshot")); auto* layout=new QVBoxLayout(dialog); WindowParts::dialogInsets(layout);  auto* details=new QPlainTextEdit(text); details->setObjectName("serviceEvidenceText"); details->setReadOnly(true); details->setWordWrapMode(QTextOption::WrapAnywhere); details->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff); layout->addWidget(details,1); auto* actions=new TaskFooter(QDialogButtonBox::Close); actions->setActionText(QDialogButtonBox::Close,localized("Outbound","Done")); auto* copy=actions->addButton(QCoreApplication::translate("Outbound","Copy evidence"),QDialogButtonBox::ActionRole); layout->addWidget(actions); connect(actions,&QDialogButtonBox::rejected,dialog,&QDialog::reject); connect(copy,&QPushButton::clicked,dialog,[details] { QApplication::clipboard()->setText(details->toPlainText()); }); auto* language=new TranslationScope(dialog);language->bind(dialog,[dialog,details,copy,render] {
        dialog->setWindowTitle(QCoreApplication::translate("Outbound","Service evidence · Snapshot"));copy->setText(QCoreApplication::translate("Outbound","Copy evidence"));
        const auto cursor=details->textCursor();const int anchor=cursor.anchor(),position=cursor.position();const int scroll=details->verticalScrollBar()->value();
        details->setPlainText(render());auto restored=details->textCursor();const int end=details->document()->characterCount()-1;restored.setPosition(qMin(anchor,end));restored.setPosition(qMin(position,end),QTextCursor::KeepAnchor);details->setTextCursor(restored);details->verticalScrollBar()->setValue(scroll);
    });presentTaskDialog(dialog);
}
void OutboundDialog::updateView() {
    const auto diagnostics=controller_->outboundDiagnostics();const auto& result=diagnostics->result();const bool running=diagnostics->busy();
    if(serviceEvidence_&&(result.isEmpty()||running))serviceEvidence_->close();
    // 单项重测前 prepare() 会清空诊断结果（并先发一次空结果的 changed）；行快照留在对话框里，
    // 只把本轮返回的条目覆盖进去。清空点固定在「新一轮服务检测的第一个空结果」：重测轮次不清，
    // 因此不会因为结果暂时为空就把其它行抹掉，也不会把上一轮的行带进新一轮。
    if (result.value("kind")=="services") {
        const auto incoming=result.value("services").toArray();
        if (running&&incoming.isEmpty()&&!retesting_) clearServiceRows();
        for (const auto& value:incoming) mergeServiceRow(value.toObject());
        // 一轮结束即复位：复位后下一轮（即使由控制器侧发起）重新走清空分支，
        // 否则重测过的对话框会一直把新结果并进上一轮的行里。
        if (!running) retesting_=false;
    }
    else if (!running&&!result.isEmpty()) clearServiceRows();
    refreshPresentation();
}
void OutboundDialog::refreshPresentation() {
    const auto diagnostics=controller_->outboundDiagnostics(); const auto& result=diagnostics->result(); const bool running=diagnostics->busy(); const auto& state=controller_->state(); route_->setEnabled(!running&&!state.busy&&!state.exiting); start_->setEnabled(!running&&!state.busy&&!state.exiting&&(route_->currentData().toString()=="direct"||state.ready)); cancel_->setEnabled(running);
    if (serviceHint_) serviceHint_->setText(running?QCoreApplication::translate("Outbound","Checking · ")+result.value("current_service").toString(QCoreApplication::translate("Outbound","Checking route")):(result.contains("error")?(diagnostics->errorMessage().render().isEmpty()?result.value("error").toString():diagnostics->errorMessage().render()):QString()));
    start_->setText(tabs_->currentIndex()==1?QCoreApplication::translate("Outbound","Check all services"):QCoreApplication::translate("Outbound","Check exit")); cancel_->setText(QCoreApplication::translate("Outbound","Cancel and clear")); retest_->setEnabled(services_->currentRow()>=0&&start_->isEnabled()); evidence_->setEnabled(services_->currentRow()>=0);
    const auto rows=serviceRows_; const QSignalBlocker block(services_); const int selected=services_->currentRow(); if(services_->rowCount()!=rows.size())services_->setRowCount(rows.size()); for (int i=0;i<rows.size();++i) { const auto row=rows[i].toObject(); const auto state=row.value("state").toString(); const QStringList values{row.value("name").toString(),state=="restricted"?QCoreApplication::translate("Outbound","Restricted"):state=="supported"?QCoreApplication::translate("Outbound","Appears supported"):QCoreApplication::translate("Outbound","Unknown"),row.value("region").toString("—"),serviceSources_.value(row.value("id").toString(),LocalizedText::literal(row.value("evidence").toString())).render()}; for (int col=0;col<values.size();++col) { auto* item=services_->item(i,col);if(!item){item=new QTableWidgetItem;services_->setItem(i,col,item);}item->setText(values[col]); item->setToolTip(values[3]+QCoreApplication::translate("Outbound","\nTarget: ")+row.value("target").toString()+QCoreApplication::translate("Outbound","\nTime: ")+row.value("measured_utc").toString()+QCoreApplication::translate("Outbound","\nRoute: ")+result.value("route").toString()+" · "+result.value("mode").toString()+QCoreApplication::translate("Outbound","\nRequest IP: ")+row.value("destination_ip").toString()); if (!col) { item->setData(Qt::UserRole,row.value("id")); item->setIcon(UiIcons::service(row.value("id").toString())); } } } if (selected>=0&&selected<rows.size()&&services_->currentRow()!=selected) services_->selectRow(selected);
    value_->setText(running&&result.value("kind")!="services"?QCoreApplication::translate("Outbound","Checking…"):result.contains("ip")?result.value("ip").toString():result.contains("error")?QCoreApplication::translate("Outbound","No result"):QCoreApplication::translate("Outbound","Not checked"));
    if (result.isEmpty()) { details_->setPlainText(running?QCoreApplication::translate("Outbound","Checking the route and sending the request…"):""); return; }
    const bool core=result.value("route")=="core"; const auto time=QDateTime::fromString(result.value("measured_utc").toString(),Qt::ISODateWithMs).toLocalTime(); QStringList lines{QCoreApplication::translate("Outbound","Target: ")+result.value("target").toString(),QCoreApplication::translate("Outbound","Time: ")+time.toString("yyyy-MM-dd HH:mm:ss"),QCoreApplication::translate("Outbound","Transport: ")+(core?QString(QCoreApplication::translate("Outbound","Through verified managed core 127.0.0.1:%1 · %2 mode")).arg(result.value("mixed_port").toInt()).arg(result.value("mode").toString()):QString(QCoreApplication::translate("Outbound","Direct, without the system proxy")))};
    if (result.contains("error")) lines.append(QCoreApplication::translate("Outbound","Result: ")+(diagnostics->errorMessage().render().isEmpty()?result.value("error").toString():diagnostics->errorMessage().render()));
    else { lines.append(QCoreApplication::translate("Outbound","Region: ")+result.value("country").toString(QCoreApplication::translate("Outbound","Unknown"))+" / "+result.value("region").toString(QCoreApplication::translate("Outbound","Unknown"))); lines.append(QCoreApplication::translate("Outbound","ASN: ")+result.value("asn").toString(QCoreApplication::translate("Outbound","Unknown"))+" · "+result.value("asn_organization").toString()); lines.append(QCoreApplication::translate("Outbound","ISP: ")+result.value("isp").toString(QCoreApplication::translate("Outbound","Unknown"))); lines.append(QCoreApplication::translate("Outbound","Actual destination: ")+result.value("response_host").toString()+" → "+result.value("destination_ip").toString()); if (core) lines.append(QCoreApplication::translate("Outbound","Node chain: ")+result.value("chain").toString()); } details_->setPlainText(lines.join('\n'));
}
}
