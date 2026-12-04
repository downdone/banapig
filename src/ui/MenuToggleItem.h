#pragma once
#include <QToolButton>
namespace banapig {
// 菜单勾选是值，焦点是输入位置；二者交给同一个菜单renderer绘制。
class MenuToggleItem final : public QToolButton {
public:
    explicit MenuToggleItem(QWidget* parent=nullptr);
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override { return sizeHint(); }
protected:
    void paintEvent(QPaintEvent*) override;
    bool event(QEvent*) override;
};
}
