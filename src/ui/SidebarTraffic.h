#pragma once
#include "OverviewTrafficChart.h"
#include <QToolButton>

namespace banapig {
class SidebarTraffic final : public QToolButton {
public:
    explicit SidebarTraffic(QWidget* parent);
    void setCompact(bool compact, int rowHeight);
    void setReadings(bool tunnel, QString title, QString up, QString down, QString daily, QString dailyDetails);
    void setTrends(const QVector<TrafficChartSample>& proxy,const QVector<TrafficChartSample>& tunnel);

protected:
    void paintEvent(QPaintEvent*) override;

private:
    bool compact_=false, tunnel_=false;
    QVector<TrafficChartSample> proxyTrend_, tunnelTrend_;
    QString title_, up_, down_, daily_;
};
}
