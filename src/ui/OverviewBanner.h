#pragma once
#include <QWidget>
#include <array>
class QLabel;
namespace banapig {
class AppController;
class OverviewBanner final:public QWidget {
public:
    explicit OverviewBanner(AppController* controller,QWidget* parent=nullptr);
protected:
    void paintEvent(QPaintEvent*)override;
private:
    void refresh();
    AppController* controller_;std::array<QLabel*,4> values_{};
};
}
