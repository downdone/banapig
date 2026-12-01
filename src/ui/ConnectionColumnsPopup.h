#pragma once

#include "PopupShell.h"
#include <QWidget>

class QCheckBox;
class QFrame;
class QLabel;
class QPushButton;
class QScrollArea;
class QVBoxLayout;

namespace banapig {

// A persistent, bounded chooser. Checking several columns does not close it.
// P2.7：开合/外点/Esc/焦点归还/描边圆角走 PopupShell；页脚动作改为可见的次级按钮，
// 高度预算由内容推导，避免固定高度把页脚裁出可视区。
class ConnectionColumnsPopup final : public PopupShell {
public:
    explicit ConnectionColumnsPopup(QWidget* anchor);
    QCheckBox* addColumn(int id, const QString& title, bool visible, bool required);
    QPushButton* addFooterAction(const QString& title, const QString& name);

protected:
    QSize measurePopup(const QRect& available) override;

private:
    QScrollArea* scroll_ = nullptr;
    QLabel* heading_ = nullptr;
    QFrame* separator_ = nullptr;
    QWidget* footerHost_ = nullptr;
    QWidget* rows_ = nullptr;
    QVBoxLayout* rowsLayout_ = nullptr;
    QVBoxLayout* footer_ = nullptr;
};

} // namespace banapig