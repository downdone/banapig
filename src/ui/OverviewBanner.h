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
    void setShortScreen(bool enabled);
protected:
    void paintEvent(QPaintEvent*)override;
    void resizeEvent(QResizeEvent*)override;
private:
    void refresh();
    QBoxLayout* composition_=nullptr;
    QWidget *brand_=nullptr,*stats_=nullptr;
    QLabel* version_=nullptr;
    AppController* controller_;std::array<QLabel*,3> values_{};
};
}
