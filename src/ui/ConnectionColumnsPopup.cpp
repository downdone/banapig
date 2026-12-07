#include "ConnectionColumnsPopup.h"
#include "UiTheme.h"
#include "WindowUiFactories.h"
#include <QCheckBox>
#include <QFrame>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

namespace banapig {

ConnectionColumnsPopup::ConnectionColumnsPopup(QWidget* anchor)
    : PopupShell(anchor) {
    setObjectName("connectionColumnsPopup");
    // 尺寸只来自 token：宽度 280、高度上限 480（规范 §3 规则 4）。
    setWidthCap(UiTheme::ColumnsPopupWidth);
    setHeightCap(UiTheme::ColumnsPopupMaxHeight);
    setAnchorEdge(AnchorEdge::Right);

    heading_ = UiText::label(localized("Connections","Visible columns"), this);
    heading_->setProperty("secondary", true);
    body()->addWidget(heading_);
    scroll_ = new QScrollArea(this);
    scroll_->setObjectName("connectionColumnScroll");
    scroll_->setFrameShape(QFrame::NoFrame);
    scroll_->setWidgetResizable(true);
    scroll_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll_->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    rows_ = new QWidget;
    rows_->setObjectName("connectionColumnRows");
    rowsLayout_ = new QVBoxLayout(rows_);
    rowsLayout_->setContentsMargins(0, 0, 0, 0);
    rowsLayout_->setSpacing(UiTheme::SpacingHairline);
    scroll_->setWidget(rows_);
    body()->addWidget(scroll_);
    auto* separator = new QFrame(this);
    separator->setFrameShape(QFrame::HLine);
    separator_ = separator;
    body()->addWidget(separator);
    footerHost_ = new QWidget(this);
    footer_ = new QVBoxLayout(footerHost_);
    footer_->setContentsMargins(0, 0, 0, 0);
    footer_->setSpacing(UiTheme::SpacingHairline);
    body()->addWidget(footerHost_);
}

QCheckBox* ConnectionColumnsPopup::addColumn(int id, const QString& title, bool visible, bool required) {
    auto* option = new QCheckBox(title, rows_);
    option->setObjectName("connectionColumn" + QString::number(id));
    option->setChecked(visible);
    option->setEnabled(!required);
    option->setMinimumHeight(qMax(UiTheme::MinimumTarget - UiTheme::Spacing1, fontMetrics().height() + UiTheme::Spacing2));
    option->setAccessibleName(title);
    rowsLayout_->addWidget(option);
    // 焦点落在第一个可用列（必需列是禁用的，不能作为初始焦点）。
    if (option->isEnabled() && !focusTarget()) setFocusTarget(option);
    return option;
}

QPushButton* ConnectionColumnsPopup::addFooterAction(const QString& title, const QString& name) {
    // 页脚是动作区，不是说明文字：复用共享次级按钮的表面与边框，保证动作可发现，
    // 并让文字/可访问名同时可见（复核：页脚按钮可见文案缺失）。
    auto* action = WindowParts::button(title, WindowParts::ButtonTier::Secondary);
    action->setObjectName(name);
    action->setAccessibleName(title);
    action->setToolTip(title);
    footer_->addWidget(action);
    return action;
}

QSize ConnectionColumnsPopup::measurePopup(const QRect& available) {
    body()->activate();
    rowsLayout_->activate();
    const int rowsHeight = rows_->sizeHint().height();
    const int cap = qMin(UiTheme::ColumnsPopupMaxHeight, available.height());
    // 布局 sizeHint 不反映子控件的 setFixedHeight，因此「列表之外」的固定开销
    // （内距 + 标题 + 分隔线 + 页脚 + 间距）逐项累加，再由上限反推列表高度：
    // 页脚必须始终留在弹层可视区内，不能被固定高度裁掉。
    const auto margins = body()->contentsMargins();
    const int chrome = margins.top() + margins.bottom() + heading_->sizeHint().height()
                       + separator_->sizeHint().height() + footerHost_->sizeHint().height()
                       + body()->spacing() * 3;
    const int listHeight = qMin(rowsHeight, qMax(0, cap - chrome));
    scroll_->setFixedHeight(listHeight);
    body()->activate();
    return QSize(UiTheme::ColumnsPopupWidth, chrome + listHeight);
}

} // namespace banapig
