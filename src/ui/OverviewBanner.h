#pragma once
#include <QWidget>
#include <array>
class QLabel;
class QBoxLayout;
namespace banapig {
class AppController;
class OverviewBanner final:public QWidget {
public:
    explicit OverviewBanner(AppController* controller,QWidget* parent=nullptr);
protected:
    void paintEvent(QPaintEvent*)override;
    void resizeEvent(QResizeEvent*)override;
private:
    void refresh();
    QBoxLayout* composition_=nullptr;
    QWidget *brand_=nullptr,*stats_=nullptr;
    AppController* controller_;std::array<QLabel*,4> values_{};
};
}
