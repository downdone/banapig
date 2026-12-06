#include "UiText.h"
#include "common/TranslationScope.h"
#include "TaskFooter.h"
#include <QAbstractItemView>
#include "WindowUiFactories.h"
#include "app/AppController.h"
#include "GeoDataDialog.h"
#include "TaskSection.h"
#include "WrapLayout.h"
#include "CompactComboBox.h"
#include <QVBoxLayout>
#include <QTableWidget>
#include <QHeaderView>
#include <QPushButton>
#include <QLabel>
#include <QFileDialog>
#include <QDialogButtonBox>
#include <QDateTime>
namespace banapig {
GeoDataDialog::GeoDataDialog(AppController* controller,QWidget* parent) : TaskDialog(parent),controller_(controller) {
    setTaskWindowKind(TaskWindowKind::ListEditor);
    setObjectName("geoDataDialog"); setAttribute(Qt::WA_DeleteOnClose); UiText::set(this,"windowTitle",localized("GeoData","Geo data")); auto* layout=new QVBoxLayout(this); WindowParts::dialogInsets(layout);layout->setAlignment(Qt::AlignTop);
    auto* surface=new TaskSection;layout->addWidget(surface,0,Qt::AlignTop);auto* content=surface->body();
    auto* toolbar=new WrapLayout; file_=new CompactComboBox; file_->setObjectName("geoUpdateFile"); file_->addItems({"country.mmdb","geoip.dat","geosite.dat","asn.mmdb"}); toolbar->addWidget(file_); update_ = WindowParts::button(localized("GeoData","Download update")); update_->setObjectName("updateGeoData");UiText::set(update_,"toolTip",localized("GeoData","Validate and save a default snapshot. The running version stays unchanged; reload the subscription to use it. Custom sources take priority.")); toolbar->addWidget(update_); import_ = WindowParts::button(localized("GeoData","Import local files…")); toolbar->addWidget(import_);  refresh_ = WindowParts::button(localized("GeoData","Refresh list")); toolbar->addWidget(refresh_); content->addLayout(toolbar);
    table_=WindowParts::table(0,5); table_->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel); table_->setObjectName("geoDataTable");table_->setShowGrid(false);table_->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft|Qt::AlignVCenter);  table_->setEditTriggers(QAbstractItemView::NoEditTriggers); table_->setSelectionBehavior(QAbstractItemView::SelectRows); table_->verticalHeader()->hide(); table_->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents); table_->horizontalHeader()->setStretchLastSection(true); content->addWidget(table_,1);table_->hide();
    hint_=new QLabel; hint_->setObjectName("geoDataHint"); hint_->setTextFormat(Qt::PlainText); hint_->setWordWrap(true); content->addWidget(hint_); auto* actions=new TaskFooter(QDialogButtonBox::Close);  layout->addWidget(actions); connect(actions,&QDialogButtonBox::rejected,this,&QDialog::reject);
    connect(refresh_,&QPushButton::clicked,this,&GeoDataDialog::reload); connect(update_,&QPushButton::clicked,this,[this] { writing_=true; claim_.arm(OperationId::GeoUpdate,this); UiText::set(hint_,"text",localized("GeoData","Downloading, validating and saving the default snapshot…")); controller_->updateGeoData(file_->currentText()); updateActions(); });
    connect(import_,&QPushButton::clicked,this,[this] { const auto path=QFileDialog::getExistingDirectory(this,localized("GeoData","Choose Geo data directory").render()); if (path.isEmpty()) return; writing_=true; claim_.arm(OperationId::GeoImport,this); controller_->importGeoData(path); updateActions(); });
    connect(controller_,&AppController::stateChanged,this,&GeoDataDialog::updateActions); connect(this,&QDialog::finished,this,[this] { claim_.disarm(); }); connect(controller_,&AppController::operationFinished,this,[this](bool ok,const QString& error,OperationId id) { if (!claim_.onFinished(ok,error,id)||!writing_) return; writing_=false; if (ok) reload(); else UiText::set(hint_,"text",LocalizedText::literal(error)); updateActions(); }); auto* language=new TranslationScope(this);language->bind(this,[this]{renderInspection();});renderInspection();reload();
}
void GeoDataDialog::updateActions() { const bool editable=!controller_->state().busy&&!controller_->state().exiting&&!controller_->state().readOnly&&!writing_; update_->setEnabled(editable&&!controller_->settings().corePath.isEmpty()); import_->setEnabled(editable); file_->setEnabled(editable); refresh_->setEnabled(!loading_&&!controller_->state().busy); }
void GeoDataDialog::renderInspection() {
    table_->setHorizontalHeaderLabels({localized("GeoData","File").render(),localized("GeoData","Location").render(),localized("GeoData","Size").render(),localized("GeoData","Updated").render(),localized("GeoData","Status").render()});
    if(!inspection_)return;
    const auto& result=*inspection_;
    if(!result.ok){if(!writing_&&!loading_)UiText::set(hint_,"text",result.errorMessage());return;}
    const auto rows=result.data.value("files").toArray();
    for(int i=0;i<rows.size();++i){
        const auto row=rows[i].toObject();const bool active=row.value("scope")=="active";
        const auto date=QDateTime::fromString(row.value("updated_utc").toString(),Qt::ISODate).toLocalTime();
        const QStringList values{row.value("name").toString(),active?localized("GeoData","Running version").render():localized("GeoData","Default snapshot").render(),QString::number(row.value("bytes").toDouble()/(1024*1024),'f',2)+" MiB",date.isValid()?date.toString("MM-dd HH:mm"):localized("GeoData","Unknown").render(),active?localized("GeoData","Version file").render():row.value("hash_matches").toBool()?localized("GeoData","Hash matches").render():localized("GeoData","Unrecorded or changed hash").render()};
        const auto origin=active?localized("GeoData","File in active version").render():row.value("origin").toString();
        for(int col=0;col<values.size();++col){
            auto* item=table_->item(i,col);if(!item)continue;
            item->setText(values[col]);item->setToolTip(localized("GeoData","Source: %1\nSHA-256: %2").arg(origin).arg(row.value("sha256").toString()).render());
        }
    }
    if(writing_||loading_)return;
    UiText::set(hint_,"text",rows.isEmpty()?localized("GeoData","No Geo data yet"):result.data.value("custom_source").toBool()?localized("GeoData","This subscription uses a custom source"):LocalizedText{});
    const auto policy=result.data.value("policy_code").toString();
    UiText::set(hint_,"toolTip",policy=="automatic"?localized("GeoData","Core Geo auto-update is enabled; running files may change automatically"):policy=="manual"?localized("GeoData","Core Geo auto-update is disabled"):policy=="unreadable"?localized("GeoData","Could not read the current Geo policy"):localized("GeoData","No running configuration"));
}
void GeoDataDialog::reload() {
    if(loading_)return;loading_=true;updateActions();const QPointer<GeoDataDialog> guard(this);
    controller_->inspectGeoData([guard](Result result){
        if(!guard)return;guard->loading_=false;guard->inspection_=std::move(result);
        if(guard->inspection_->ok){
            const int count=guard->inspection_->data.value("files").toArray().size();
            guard->table_->setVisible(count>0);guard->table_->setRowCount(count);
            for(int row=0;row<count;++row)for(int col=0;col<guard->table_->columnCount();++col)guard->table_->setItem(row,col,new QTableWidgetItem);
        }
        guard->renderInspection();guard->updateActions();
    });
}
}
