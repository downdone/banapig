#include "UiText.h"
#include "OverviewBanner.h"
#include "app/AppController.h"
#include "ActivityTableModel.h"
#include "BrandSignature.h"
#include "UiTheme.h"
#include "WindowUiFactories.h"
#include <QCoreApplication>
#include <QLabel>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QPainter>
#include <QLinearGradient>
#include <QPainterPath>
namespace banapig {
OverviewBanner::OverviewBanner(AppController* controller,QWidget* parent):QWidget(parent),controller_(controller){
    setObjectName("overviewBanner");
    composition_=new QBoxLayout(QBoxLayout::LeftToRight,this);
    composition_->setContentsMargins(UiTheme::Spacing5,UiTheme::Spacing3,UiTheme::Spacing5,UiTheme::Spacing3);
    composition_->setSpacing(UiTheme::Spacing5);
    brand_=new QWidget;auto* identity=new QVBoxLayout(brand_);identity->setContentsMargins(0,0,0,0);identity->setSpacing(UiTheme::Spacing1);
    identity->addWidget(makeBrandSignature(brand_,UiTheme::Spacing5+UiTheme::Spacing4,"overviewWordmark"),0,Qt::AlignLeft);
    auto* version=new QLabel(QStringLiteral("v%1").arg(QStringLiteral(BANAPIG_VERSION)));version->setProperty("secondary",true);UiTheme::applyTextRole(version,UiTheme::TextRole::Caption);auto* baseline=new QHBoxLayout;baseline->addSpacing(UiTheme::Spacing5+UiTheme::Spacing4+UiTheme::Spacing2);baseline->addWidget(version);baseline->addStretch();identity->addLayout(baseline);
    composition_->addWidget(brand_,1);
    stats_=new QWidget;auto* columns=new QHBoxLayout(stats_);columns->setContentsMargins(0,0,0,0);columns->setSpacing(UiTheme::Spacing4);
    const QList<LocalizedText> labels{localized("OverviewBanner","↑ Upload"),localized("OverviewBanner","↓ Download"),localized("OverviewBanner","Proxy memory"),localized("OverviewBanner","Active connections")};
    for(int i=0;i<int(values_.size());++i){auto* column=new QVBoxLayout;column->setSpacing(UiTheme::Spacing1);auto* label=UiText::label(labels[i]);label->setProperty("secondary",true);UiTheme::applyTextRole(label,UiTheme::TextRole::Caption);column->addWidget(label);values_[i]=new QLabel("—");values_[i]->setObjectName("overviewBannerMetric"+QString::number(i));UiTheme::applyTextRole(values_[i],i<2?UiTheme::TextRole::Section:UiTheme::TextRole::Emphasis);column->addWidget(values_[i]);columns->addLayout(column,1);}
    composition_->addWidget(stats_,2);
    UiText::set(values_[0],"toolTip",localized("OverviewBanner","Local proxy upload rate"));UiText::set(values_[1],"toolTip",localized("OverviewBanner","Local proxy download rate"));UiText::set(values_[2],"toolTip",localized("OverviewBanner","Managed proxy process working set; excludes the UI and independent tunnel process"));UiText::set(values_[3],"toolTip",localized("OverviewBanner","Current active local proxy connections"));
    connect(controller_,&AppController::trafficChanged,this,[this]{refresh();});connect(controller_,&AppController::stateChanged,this,[this]{refresh();});connect(controller_->homeMetrics(),&HomeMetrics::changed,this,[this]{refresh();});connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,this,[this]{update();});refresh();
}
void OverviewBanner::paintEvent(QPaintEvent*){
    QPainter painter(this);painter.setRenderHint(QPainter::Antialiasing);const auto colors=UiTheme::overviewColors();
    const QRectF bounds=QRectF(rect()).adjusted(UiTheme::BorderStroke/2,UiTheme::BorderStroke/2,-UiTheme::BorderStroke/2,-UiTheme::BorderStroke/2);
    QPainterPath clip;clip.addRoundedRect(bounds,design::ShadowrocketStyle::radius.panel,design::ShadowrocketStyle::radius.panel);painter.setClipPath(clip);
    QLinearGradient fill(rect().topLeft(),rect().topRight());fill.setColorAt(0,QColor(UiTheme::highContrast()?UiTheme::Surface:colors.cream));fill.setColorAt(0.55,QColor(UiTheme::Surface));fill.setColorAt(1,QColor(UiTheme::highContrast()?UiTheme::Surface:colors.blush));
    painter.fillPath(clip,fill);
    if(!UiTheme::highContrast()){
        // Brand arcs sit behind the identity; metrics retain a quiet surface.
        auto accent=QColor(colors.proxy);accent.setAlphaF(0.07);painter.setPen(QPen(accent,UiTheme::Spacing3));
        const qreal diameter=height()*3;painter.drawEllipse(QRectF(-diameter*0.45,-diameter*0.65,diameter,diameter));
        accent=QColor(colors.tunnel);accent.setAlphaF(0.05);painter.setPen(QPen(accent,UiTheme::Spacing2));painter.drawEllipse(QRectF(-diameter*0.45+UiTheme::Spacing4,-diameter*0.65,diameter,diameter));
    }
    painter.setBrush(Qt::NoBrush);painter.setPen(QPen(QColor(UiTheme::Border),UiTheme::BorderStroke));painter.drawPath(clip);
}
void OverviewBanner::resizeEvent(QResizeEvent* event){
    QWidget::resizeEvent(event);
    const bool stacked=width()<brand_->minimumSizeHint().width()+stats_->minimumSizeHint().width()+UiTheme::Spacing5*3;
    composition_->setDirection(stacked?QBoxLayout::TopToBottom:QBoxLayout::LeftToRight);
    composition_->setContentsMargins(UiTheme::Spacing5,stacked?UiTheme::Spacing2:UiTheme::Spacing3,UiTheme::Spacing5,stacked?UiTheme::Spacing2:UiTheme::Spacing3);
}
void OverviewBanner::refresh(){
    const auto rates=controller_->trafficRates();const auto& metrics=controller_->homeMetrics()->snapshot();
    values_[0]->setText(rates.proxyKnown?ActivityTableModel::formatBytes(rates.proxyUp)+"/s":"—");values_[1]->setText(rates.proxyKnown?ActivityTableModel::formatBytes(rates.proxyDown)+"/s":"—");
    values_[2]->setText(metrics.value("core_working_set").isDouble()?ActivityTableModel::formatBytes(metrics.value("core_working_set").toDouble()):"—");values_[3]->setText(metrics.contains("active_count")?QString::number(metrics.value("active_count").toInt()):"—");
}
}
