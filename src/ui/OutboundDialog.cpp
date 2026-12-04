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
#include <QApplication>
#include <QClipboard>
#include "UiIcons.h"
#include "UiTheme.h"
namespace banapig {
OutboundDialog::OutboundDialog(AppController* controller,QWidget* parent) : TaskDialog(parent),controller_(controller) {
    setObjectName("outboundDialog"); setAttribute(Qt::WA_DeleteOnClose); setWindowTitle("出口与服务诊断"); auto* layout=new QVBoxLayout(this); WindowParts::dialogInsets(layout); layout->addWidget(contextNote("服务检测结果仅供参考。","手动查询出口或服务地区特征；经本地内核时按当前模式/规则分流，不代表指定叶子。服务结果仅为页面/API特征的启发式判断，不验证账号、聊天或实际播放。"));
    auto* row=new QHBoxLayout; route_=new CompactComboBox; route_->setObjectName("outboundRoute"); route_->addItem("经本地内核","core"); route_->addItem("直接连接","direct"); row->addWidget(route_); start_ = WindowParts::button("检测出口"); start_->setObjectName("startIpProbe"); row->addWidget(start_); cancel_ = WindowParts::button("取消"); row->addWidget(cancel_); row->addStretch(); layout->addLayout(row);
    tabs_=new QTabWidget; tabs_->setObjectName("outboundTabs"); auto* ipPage=new QWidget; auto* ipLayout=new QVBoxLayout(ipPage); value_=new QLabel("未检测"); value_->setObjectName("outboundIp"); value_->setProperty("metricValue",true);UiTheme::applyTextRole(value_,UiTheme::TextRole::Metric); value_->setTextFormat(Qt::PlainText); ipLayout->addWidget(value_);
    details_=new QPlainTextEdit; details_->setObjectName("outboundDetails"); details_->setReadOnly(true); ipLayout->addWidget(details_,1); tabs_->addTab(ipPage,"出口 IP"); auto* servicePage=new QWidget; auto* serviceLayout=new QVBoxLayout(servicePage); services_=WindowParts::table(0,4); services_->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel); services_->setObjectName("serviceDiagnosticsTable"); services_->setHorizontalHeaderLabels({"服务","结果","地区","检测依据"}); services_->setEditTriggers(QAbstractItemView::NoEditTriggers); services_->setSelectionBehavior(QAbstractItemView::SelectRows); services_->setSelectionMode(QAbstractItemView::SingleSelection); services_->verticalHeader()->hide(); services_->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents); services_->horizontalHeader()->setSectionResizeMode(3,QHeaderView::Stretch); serviceLayout->addWidget(services_,1); serviceHint_=new QLabel; serviceHint_->setWordWrap(true); serviceLayout->addWidget(serviceHint_); auto* serviceActions=new QHBoxLayout; serviceActions->addStretch(); evidence_ = WindowParts::button("查看依据"); evidence_->setObjectName("viewServiceEvidence"); serviceActions->addWidget(evidence_); retest_ = WindowParts::button("重测所选"); serviceActions->addWidget(retest_); serviceLayout->addLayout(serviceActions); connect(evidence_,&QPushButton::clicked,this,&OutboundDialog::showServiceEvidence); connect(services_,&QTableWidget::doubleClicked,this,[this] { showServiceEvidence(); }); tabs_->addTab(servicePage,"服务地区"); layout->addWidget(tabs_,1); auto* actions=new TaskFooter(QDialogButtonBox::Close); actions->button(QDialogButtonBox::Close)->setText("关闭"); layout->addWidget(actions); connect(actions,&QDialogButtonBox::rejected,this,&QDialog::reject);
    connect(start_,&QPushButton::clicked,this,[this] { const bool core=route_->currentData().toString()=="core"; const bool services=tabs_->currentIndex()==1; // 新一轮检测（整轮服务或出口 IP）从空结果开始，不留上一轮的行。
    clearServiceRows(); retesting_=false; if (services) controller_->startServiceProbe(core); else controller_->startIpProbe(core); }); connect(cancel_,&QPushButton::clicked,this,[this] { clearServiceRows(); retesting_=false; controller_->cancelOutboundDiagnostics(); }); connect(route_,&QComboBox::activated,this,[this] { clearServiceRows(); retesting_=false; controller_->cancelOutboundDiagnostics(); }); connect(tabs_,&QTabWidget::currentChanged,this,&OutboundDialog::updateView); connect(services_,&QTableWidget::itemSelectionChanged,this,[this] { evidence_->setEnabled(services_->currentRow()>=0); const auto& state=controller_->state(); retest_->setEnabled(services_->currentRow()>=0&&!controller_->outboundDiagnostics()->busy()&&!state.busy&&!state.exiting&&(route_->currentData().toString()=="direct"||state.ready)); }); connect(retest_,&QPushButton::clicked,this,[this] { const auto* item=services_->item(services_->currentRow(),0); if (!item) return; // 单项重测：保留其它已完成行，只等这一项的新结果落地。
        retesting_=true; controller_->startServiceProbe(route_->currentData().toString()=="core",item->data(Qt::UserRole).toString()); });
    connect(controller_->outboundDiagnostics(),&OutboundDiagnostics::changed,this,&OutboundDialog::updateView); connect(controller_,&AppController::stateChanged,this,&OutboundDialog::updateView); updateView();
    // 服务行图标来自异步结果、工具窗可长期停留：DPR 变化时整表重建一次（图标随之重取）。
    QObject::connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,this,&OutboundDialog::updateView);
}
OutboundDialog::~OutboundDialog() { controller_->cancelOutboundDiagnostics(); }
void OutboundDialog::mergeServiceRow(const QJsonValue& row) {
    const auto entry=row.toObject();
    const auto id=entry.value("id").toString();
    for (int index=0;index<serviceRows_.size();++index) {
        if (serviceRows_.at(index).toObject().value("id").toString()!=id) continue;
        auto rows=serviceRows_; rows.replace(index,row); serviceRows_=rows;
        return;
    }
    auto rows=serviceRows_; rows.append(row); serviceRows_=rows;
}
void OutboundDialog::clearServiceRows() { serviceRows_=QJsonArray{}; }
void OutboundDialog::showServiceEvidence() {
    const auto* item=services_->item(services_->currentRow(),0); if (!item) return; const auto id=item->data(Qt::UserRole); const auto result=controller_->outboundDiagnostics()->result(); QJsonObject selected; for (const auto& value:serviceRows_) if (value.toObject().value("id")==id) selected=value.toObject(); if (selected.isEmpty()) for (const auto& value:result.value("services").toArray()) if (value.toObject().value("id")==id) selected=value.toObject(); if (selected.isEmpty()) return;
    if (serviceEvidence_) serviceEvidence_->close(); const auto known=[](QJsonValue value) { const auto text=value.toVariant().toString(); return text.isEmpty()?QString("未知"):text; };
    const auto status=selected.value("http_status"); const auto label=selected.value("state").toString(); const auto path=result.value("route")=="core"?QString("经内核 · %1模式").arg(result.value("mode").toString("未知")):result.value("route")=="direct"?QString("直连"):QString("未知");
    const auto text=QStringList{"服务："+known(selected.value("name")),"结果："+(label=="supported"?QString("疑似支持"):label=="restricted"?QString("受限"):QString("未知")),"地区："+known(selected.value("region")),"检测依据："+known(selected.value("evidence")),"目标地址："+known(selected.value("target")),"HTTP 状态："+(status.isDouble()?QString::number(status.toInt()):QString("未知")),"采样时间（UTC）："+known(selected.value("measured_utc")),"实际请求 IP："+known(selected.value("destination_ip")),"传输路径："+path,"核心返回链："+known(result.value("chain")),"", "仅为页面/API特征的启发式结果；不验证账号、聊天或实际播放。HTTP403/超时/人机验证不直接等同地区限制。"}.join('\n');
    auto* dialog=new TaskDialog(this); serviceEvidence_=dialog; dialog->setAttribute(Qt::WA_DeleteOnClose); dialog->setObjectName("serviceEvidenceSnapshot");dialog->setTaskWindowKind(TaskWindowKind::TextEditor); dialog->setWindowTitle("服务检测依据 · 打开时快照"); auto* layout=new QVBoxLayout(dialog); WindowParts::dialogInsets(layout);  auto* details=new QPlainTextEdit(text); details->setObjectName("serviceEvidenceText"); details->setReadOnly(true); details->setWordWrapMode(QTextOption::WrapAnywhere); details->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff); layout->addWidget(details,1); auto* actions=new TaskFooter(QDialogButtonBox::Close); actions->button(QDialogButtonBox::Close)->setText("完成"); auto* copy=actions->addButton("复制依据",QDialogButtonBox::ActionRole); layout->addWidget(actions); connect(actions,&QDialogButtonBox::rejected,dialog,&QDialog::reject); connect(copy,&QPushButton::clicked,dialog,[text] { QApplication::clipboard()->setText(text); }); presentTaskDialog(dialog);
}
void OutboundDialog::updateView() {
    const auto diagnostics=controller_->outboundDiagnostics(); const auto& result=diagnostics->result(); const bool running=diagnostics->busy(); if (serviceEvidence_&&(result.isEmpty()||running)) serviceEvidence_->close(); const auto& state=controller_->state(); route_->setEnabled(!running&&!state.busy&&!state.exiting); start_->setEnabled(!running&&!state.busy&&!state.exiting&&(route_->currentData().toString()=="direct"||state.ready)); cancel_->setEnabled(running);
    if (serviceHint_) serviceHint_->setText(running?"检测进行中 · "+result.value("current_service").toString("确认路径"):(result.contains("error")?result.value("error").toString():QString()));
    start_->setText(tabs_->currentIndex()==1?"检测全部服务":"检测出口"); cancel_->setText("取消并清空"); retest_->setEnabled(services_->currentRow()>=0&&start_->isEnabled()); evidence_->setEnabled(services_->currentRow()>=0);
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
    const auto rows=serviceRows_; const QSignalBlocker block(services_); const int selected=services_->currentRow(); services_->setRowCount(rows.size()); for (int i=0;i<rows.size();++i) { const auto row=rows[i].toObject(); const auto state=row.value("state").toString(); const QStringList values{row.value("name").toString(),state=="restricted"?"受限":state=="supported"?"疑似支持":"未知",row.value("region").toString("—"),row.value("evidence").toString()}; for (int col=0;col<values.size();++col) { auto* item=new QTableWidgetItem(values[col]); item->setToolTip(values[3]+"\n目标："+row.value("target").toString()+"\n时间："+row.value("measured_utc").toString()+"\n路径："+result.value("route").toString()+" · "+result.value("mode").toString()+"\n实际请求地址："+row.value("destination_ip").toString()); if (!col) { item->setData(Qt::UserRole,row.value("id")); item->setIcon(UiIcons::service(row.value("id").toString())); } services_->setItem(i,col,item); } } if (selected>=0&&selected<rows.size()) services_->selectRow(selected);
    value_->setText(running&&result.value("kind")!="services"?"检测中…":result.contains("ip")?result.value("ip").toString():result.contains("error")?"未获得结果":"未检测");
    if (result.isEmpty()) { details_->setPlainText(running?"正在检查路径并发出请求…":""); return; }
    const bool core=result.value("route")=="core"; const auto time=QDateTime::fromString(result.value("measured_utc").toString(),Qt::ISODateWithMs).toLocalTime(); QStringList lines{"目标："+result.value("target").toString(),"时间："+time.toString("yyyy-MM-dd HH:mm:ss"),"传输："+(core?QString("经已确认受控内核 127.0.0.1:%1 · %2模式").arg(result.value("mixed_port").toInt()).arg(result.value("mode").toString()):QString("直连，不使用系统代理"))};
    if (result.contains("error")) lines.append("结果："+result.value("error").toString());
    else { lines.append("地区："+result.value("country").toString("未知")+" / "+result.value("region").toString("未知")); lines.append("ASN："+result.value("asn").toString("未知")+" · "+result.value("asn_organization").toString()); lines.append("ISP："+result.value("isp").toString("未知")); lines.append("实际请求目标："+result.value("response_host").toString()+" → "+result.value("destination_ip").toString()); if (core) lines.append("节点链："+result.value("chain").toString()); } details_->setPlainText(lines.join('\n'));
}
}
