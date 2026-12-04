#pragma once
#include <QWidget>
#include <QVector>
#include <QDateTime>
namespace banapig {
struct TrafficChartSample { QDateTime at; qreal bytesPerSecond=0; };
// Passive renderer; shares the panel's bounded snapshots and never samples.
class OverviewTrafficChart final : public QWidget {
public:
    explicit OverviewTrafficChart(QWidget* parent=nullptr);
    void setCompact(bool enabled);
    void setSeries(const QVector<TrafficChartSample>& proxy,const QVector<TrafficChartSample>& tunnel,const QDateTime& sampledAt={});
    QRectF plotRect() const;
    QSize minimumSizeHint() const override;
protected:
    void paintEvent(QPaintEvent*) override;
private:
    QDateTime sampledAt_;
    bool compact_=false;
    QVector<TrafficChartSample> proxy_,tunnel_;
};
}
