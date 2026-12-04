#pragma once
#include <QWidget>
#include <QVector>
namespace banapig {
// Passive renderer; shares the panel's bounded snapshots and never samples.
class OverviewTrafficChart final : public QWidget {
public:
    explicit OverviewTrafficChart(QWidget* parent=nullptr);
    void setCompact(bool enabled){compact_=enabled;update();}
    void setSeries(const QVector<qreal>& proxy,const QVector<qreal>& tunnel);
protected:
    void paintEvent(QPaintEvent*) override;
private:
    bool compact_=false;
    QVector<qreal> proxy_,tunnel_;
};
}
