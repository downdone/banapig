#pragma once
#include <QWidget>
namespace banapig {
class OverviewBrandHeader final : public QWidget {
public:
    explicit OverviewBrandHeader(QWidget* parent=nullptr);
protected:
    void paintEvent(QPaintEvent*) override;
};
}
