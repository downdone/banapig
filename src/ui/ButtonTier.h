#pragma once
#include <QAbstractButton>
#include <QStyle>
#include <QVariant>

namespace banapig::WindowParts {
// S2：按钮三档（规范 §5.1）。工厂负责高度/内距/圆角/图标尺寸，调用点只表达档位与文本/图标。
enum class ButtonTier { Primary, Secondary, Quiet };
inline const char* buttonTierName(ButtonTier tier) {
    switch (tier) {
    case ButtonTier::Primary: return "primary";
    case ButtonTier::Quiet: return "quiet";
    case ButtonTier::Secondary: break;
    }
    return "secondary";
}
// 把档位落到控件上：primary/quiet 复用既有 QSS 属性选择器，高度取 MinimumTarget token。
inline void applyButtonTier(QAbstractButton* control, ButtonTier tier) {
    if (!control) return;
    if (tier==ButtonTier::Primary && control->property("danger").toBool()) tier=ButtonTier::Secondary;
    const auto name=buttonTierName(tier);
    if(control->property("buttonTier").toString()==name&&control->property("primary").toBool()==(tier==ButtonTier::Primary)&&control->property("quiet").toBool()==(tier==ButtonTier::Quiet)&&!control->property("visualPrimary").toBool())return;
    control->setProperty("buttonTier",name);
    // Role changes replace the old visual state rather than accumulating flags.
    control->setProperty("primary",tier==ButtonTier::Primary);control->setProperty("quiet",tier==ButtonTier::Quiet);control->setProperty("visualPrimary",false);
    control->style()->unpolish(control);control->style()->polish(control);control->updateGeometry();control->update();
}
}
