#pragma once
#include <QWidget>
namespace banapig {
class WindowOutline final:public QWidget {
public:
    explicit WindowOutline(QWidget* window);
protected:
    bool eventFilter(QObject*,QEvent*) override;
    void paintEvent(QPaintEvent*) override;
};
}
