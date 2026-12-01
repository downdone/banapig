#pragma once
#include "PopupShell.h"
class QToolButton;
namespace banapig {
// 搜索选项只呈现既有开关；语义、保存和错误由 ConnectionOptions 拥有。
class ConnectionSearchPopup final : public PopupShell {
public:
    explicit ConnectionSearchPopup(QWidget* anchor);
    QToolButton* addOption(const QString& title,const QString& name,const QString& tooltip);
protected:
    QSize measurePopup(const QRect& available) override;
};
}
