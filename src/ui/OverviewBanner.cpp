#include "OverviewBanner.h"
#include "app/AppController.h"
#include "ActivityTableModel.h"
#include "BrandSignature.h"
#include "UiTheme.h"
#include "WindowUiFactories.h"
#include "WrapLayout.h"
#include <QCoreApplication>
#include <QLabel>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QPainter>
#include <QLinearGradient>
namespace banapig {
OverviewBanner::OverviewBanner(AppController* controller,QWidget* parent):QWidget(parent),controller_(controller){
    setObjectName("overviewBanner");auto* outer=new QVBoxLayout(this);outer->setContentsMargins(0,0,0,0);
    auto* panel=new QWidget(this);outer->addWidget(panel);auto* row=new WrapLayout(panel);row->setContentsMargins(UiTheme::Spacing4,UiTheme::SpacingHairline,UiTheme::Spacing4,UiTheme::SpacingHairline);row->setSpacing(UiTheme::Spacing4);
    auto* brand=new QWidget;auto* identity=new QHBoxLayout(brand);identity->setContentsMargins(0,0,0,0);identity->setSpacing(UiTheme::Spacing2);
    identity->addWidget(makeBrandSignature(brand,UiTheme::MinimumTarget,"overviewWordmark"));auto* version=new QLabel(QStringLiteral(BANAPIG_VERSION));version->setProperty("secondary",true);UiTheme::applyTextRole(version,UiTheme::TextRole::Caption);identity->addWidget(version);identity->addStretch(1);brand->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Preferred);row->addWidget(brand);
    auto* stats=new QWidget;auto* columns=new QHBoxLayout(stats);columns->setContentsMargins(0,0,0,0);columns->setSpacing(UiTheme::Spacing4);
    const QStringList labels{"↑ 上传","↓ 下载","代理内存","活跃连接"};
    for(int i=0;i<int(values_.size());++i){auto* column=new QVBoxLayout;column->setSpacing(UiTheme::SpacingHairline);auto* label=new QLabel(labels[i]);label->setProperty("secondary",true);UiTheme::applyTextRole(label,UiTheme::TextRole::Caption);column->addWidget(label);values_[i]=new QLabel("—");values_[i]->setObjectName("overviewBannerMetric"+QString::number(i));UiTheme::applyTextRole(values_[i],UiTheme::TextRole::Emphasis);column->addWidget(values_[i]);columns->addLayout(column);}
    values_[0]->setToolTip("本地代理上传速率");values_[1]->setToolTip("本地代理下载速率");values_[2]->setToolTip("受控代理进程工作集；不包含界面及独立隧道进程");values_[3]->setToolTip("本地代理当前活跃连接数");row->addWidget(stats);
    connect(controller_,&AppController::trafficChanged,this,[this]{refresh();});connect(controller_,&AppController::stateChanged,this,[this]{refresh();});connect(controller_->homeMetrics(),&HomeMetrics::changed,this,[this]{refresh();});connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,this,[this]{update();});refresh();
}
void OverviewBanner::paintEvent(QPaintEvent*){
    QPainter painter(this);painter.setRenderHint(QPainter::Antialiasing);const auto colors=UiTheme::overviewColors();
    QLinearGradient fill(rect().topLeft(),rect().bottomRight());fill.setColorAt(0,QColor(UiTheme::highContrast()?UiTheme::Surface:colors.cream));fill.setColorAt(1,QColor(UiTheme::highContrast()?UiTheme::Surface:colors.blush));
    painter.setBrush(fill);painter.setPen(QPen(QColor(UiTheme::Border),UiTheme::BorderStroke));const auto inset=UiTheme::BorderStroke/2;
    painter.drawRoundedRect(QRectF(rect()).adjusted(inset,inset,-inset,-inset),design::ShadowrocketStyle::radius.panel,design::ShadowrocketStyle::radius.panel);
}
void OverviewBanner::refresh(){
    const auto rates=controller_->trafficRates();const auto& metrics=controller_->homeMetrics()->snapshot();
    values_[0]->setText(rates.proxyKnown?ActivityTableModel::formatBytes(rates.proxyUp)+"/s":"—");values_[1]->setText(rates.proxyKnown?ActivityTableModel::formatBytes(rates.proxyDown)+"/s":"—");
    values_[2]->setText(metrics.value("core_working_set").isDouble()?ActivityTableModel::formatBytes(metrics.value("core_working_set").toDouble()):"—");values_[3]->setText(metrics.contains("active_count")?QString::number(metrics.value("active_count").toInt()):"—");
}
}
