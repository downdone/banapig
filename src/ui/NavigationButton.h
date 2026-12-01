#pragma once
#include <QToolButton>
namespace banapig {
class NavigationButton final : public QToolButton {
public:
    explicit NavigationButton(QWidget* parent=nullptr);
protected:
    void paintEvent(QPaintEvent*) override;
};
}
