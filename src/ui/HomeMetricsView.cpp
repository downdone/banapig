#include "UiText.h"
#include "common/TranslationScope.h"
#include <QCoreApplication>
#include "WindowUiFactories.h"
#include "HomeMetricsView.h"
#include "ActivityTableModel.h"
#include "UiTheme.h"
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QPainter>
#include <QPainterPath>
namespace banapig {
namespace {
class TrafficGraph final : public QWidget {
public:
    const HomeMetrics* metrics;
    explicit TrafficGraph(const HomeMetrics* source) : metrics(source) { setObjectName("homeTrafficGraph");
        const auto applyHeight=[this] { setFixedHeight(qMax(26,QFontMetrics(font()).lineSpacing()*2)); };
        applyHeight(); connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,this,applyHeight); UiText::set(this,"accessibleName",localized("HomeMetricsView","Traffic over the last 60 seconds, upload and download")); }
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this); painter.setRenderHint(QPainter::Antialiasing); const auto& history=metrics->history(); double maximum=1;
        for (const auto& value:history) for (const auto* key:{"upload","download"}) maximum=qMax(maximum,value.toObject().value(key).toDouble());
        for (const auto* key:{"upload","download"}) {
            QPainterPath path; bool segment=false; const auto end=history.isEmpty()?0:history.last().toObject().value("elapsed_ms").toDouble();
            for (int i=0;i<history.size();++i) { const auto row=history[i].toObject(); const auto value=row.value(key); if (!value.isDouble()) { segment=false; continue; } const QPointF point(1+(1-(end-row.value("elapsed_ms").toDouble())/60000)*qMax(1,width()-2),height()-2-value.toDouble()*(height()-4)/maximum); if (segment) path.lineTo(point); else { path.moveTo(point); segment=true; } }
            painter.setPen(QPen(QColor(QString(key)=="upload"?UiTheme::Warning:UiTheme::Brand),UiTheme::IconStroke,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin)); painter.drawPath(path);
        }
    }
};
}
HomeMetricsView::HomeMetricsView(const HomeMetrics* metrics,QWidget* parent) : QFrame(parent),metrics_(metrics) {
    setObjectName("homeMetrics"); setProperty("panel",true); setFrameShape(QFrame::NoFrame); setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Preferred);
    auto* layout=new QVBoxLayout(this); layout->setContentsMargins(UiTheme::ContentInset,UiTheme::Spacing2,UiTheme::ContentInset,UiTheme::Spacing2); layout->setSpacing(4); auto* stats=new QHBoxLayout; stats->setSpacing(UiTheme::InlineGap3); const QList<LocalizedText> names{localized("HomeMetricsView","↑ Upload"),localized("HomeMetricsView","↓ Download"),localized("HomeMetricsView","Active connections"),localized("HomeMetricsView","Core memory")};
    for (int i=0;i<names.size();++i) { auto* column=new QVBoxLayout; column->setSpacing(UiTheme::SpacingHairline); auto* title=UiText::label(names[i]); title->setObjectName("secondaryText");UiTheme::applyTextRole(title,UiTheme::TextRole::Caption); column->addWidget(title); auto* value=new QLabel("—"); value->setObjectName("homeMetric"+QString::number(i)); value->setProperty("metricValue",true);UiTheme::applyTextRole(value,UiTheme::TextRole::Metric); value->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred); UiText::set(value,"accessibleName",names[i]); values_.append(value); column->addWidget(value); stats->addLayout(column,1); } layout->addLayout(stats);
    graph_=new TrafficGraph(metrics); layout->addWidget(graph_); auto* footer=new QHBoxLayout; totals_=new QLabel; totals_->setObjectName("secondaryText");UiTheme::applyTextRole(totals_,UiTheme::TextRole::Caption); totals_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred); footer->addWidget(totals_,1); auto* inspect = WindowParts::button(localized("HomeMetricsView","Website tests ›")); inspect->setObjectName("openOutboundDiagnostics"); connect(inspect,&QPushButton::clicked,this,&HomeMetricsView::inspectRequested); footer->addWidget(inspect); layout->addLayout(footer); // Language changes repaint existing observations; they do not start work.
    auto* language=new TranslationScope(this);language->bind(this,[this]{refresh();});
    connect(metrics,&HomeMetrics::changed,this,[this] { refresh(); }); connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,this,[this] { graph_->update(); }); refresh();
}
void HomeMetricsView::refresh() {
    const auto& snapshot=metrics_->snapshot(); const auto amount=[&](const QString& key,bool rate=false) { const auto value=snapshot.value(key); return value.isDouble()?ActivityTableModel::formatBytes(value.toDouble())+(rate?"/s":""):QString("—"); };
    values_[0]->setText(amount("uploadTotal_rate",true)); values_[1]->setText(amount("downloadTotal_rate",true)); values_[2]->setText(snapshot.contains("active_count")?QString::number(snapshot.value("active_count").toInt()):"—"); values_[3]->setText(amount("core_working_set")); UiText::set(values_[3],"toolTip",localized("HomeMetricsView","Working set of the managed core process; excludes the Banapig UI and subscription quota"));
    const QString detail=QCoreApplication::translate("HomeMetricsView","Total ↑ ")+amount("uploadTotal")+" · ↓ "+amount("downloadTotal")+"  ·  "+(metrics_->sampling()?QCoreApplication::translate("HomeMetricsView","Last 60 seconds · refresh every 2 seconds"):QCoreApplication::translate("HomeMetricsView","Sampled while the overview is visible and the core is ready")); totals_->setText(snapshot.value("uploadTotal").isDouble()||snapshot.value("downloadTotal").isDouble()?QCoreApplication::translate("HomeMetricsView","Total ↑ ")+amount("uploadTotal")+" · ↓ "+amount("downloadTotal"):QString()); graph_->setVisible(metrics_->history().size()>1); totals_->setToolTip(detail+(metrics_->error().isEmpty()?QString():"\n"+metrics_->error())); graph_->update();
}
}
