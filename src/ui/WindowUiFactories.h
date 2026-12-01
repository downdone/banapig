#pragma once
#include "UiTheme.h"
#include "ChevronToolButton.h"

namespace banapig::WindowParts {
struct ProfileSetupCopy {
    QString title;
    QString action;
};
inline ProfileSetupCopy profileSetupCopy(bool hasProfiles) {
    return hasProfiles ? ProfileSetupCopy{"还未使用配置","选择配置"}
                       : ProfileSetupCopy{"还没有配置","导入配置"};
}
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
    control->setProperty("buttonTier", buttonTierName(tier));
    if (tier == ButtonTier::Primary) control->setProperty("primary", true);
    if (tier == ButtonTier::Quiet) control->setProperty("quiet", true);
    // 高度/内距/圆角由 QSS 的 [buttonTier] 规则按 MinimumTarget/Spacing/Radius token 给出；
    // 工厂不再逐处 setFixedHeight，避免调用点各自维护尺寸。
}
inline QPushButton* button(const QString& text, ButtonTier tier = ButtonTier::Secondary) {
    auto* b = new QPushButton(text);
    applyButtonTier(b, tier);
    return b;
}
inline QPushButton* button(const QString& text, QLayout* layout, ButtonTier tier = ButtonTier::Secondary) {
    auto* b = button(text, tier);
    layout->addWidget(b);
    return b;
}
// 对话框与弹窗内距（规范 §4）：对话框 上12 右16 下12 左16；弹窗/菜单 8 四边。
inline void dialogInsets(QLayout* layout) {
    if (layout) layout->setContentsMargins(UiTheme::Spacing3, UiTheme::Spacing4, UiTheme::Spacing3, UiTheme::Spacing4);
}
inline void popupInsets(QLayout* layout) {
    if (layout) layout->setContentsMargins(UiTheme::Spacing2, UiTheme::Spacing2, UiTheme::Spacing2, UiTheme::Spacing2);
}
// 安静图标按钮：32×32 命中区 + body 档图标（规范 §5.1 第三档）。
inline QPushButton* quietButton(const QIcon& icon, const QString& accessibleName, QLayout* layout = nullptr) {
    auto* b = button(QString(), ButtonTier::Quiet);
    b->setProperty("iconOnly", true);
    b->setIcon(icon);
    b->setIconSize(QSize(design::ShadowrocketStyle::icons.body, design::ShadowrocketStyle::icons.body));
    b->setAccessibleName(accessibleName);
    b->setToolTip(accessibleName);
    if (layout) layout->addWidget(b);
    return b;
}
inline QToolButton* actionButton(QAction* action, QLayout* layout, const QString& name) {
    auto* control = new ChevronToolButton; control->setObjectName(name); control->setToolButtonStyle(Qt::ToolButtonTextOnly); control->setDefaultAction(action); layout->addWidget(control); return control;
}
// 空态（R7/U19）：说明与操作是同一个视觉单元，随视口居中，避免按钮贴底。
inline QLabel* emptyState(QAbstractItemView* table, const QString& text, bool nearTop=false) {
    auto* label = new QLabel(text, table->viewport()); label->setObjectName("emptyState"); label->setWordWrap(true); label->setAlignment(Qt::AlignCenter); label->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum); label->setAttribute(Qt::WA_TransparentForMouseEvents); label->setTextFormat(Qt::PlainText);
    auto* action = new QPushButton(table->viewport()); action->setObjectName("emptyStateAction"); action->setProperty("quiet", true); action->setFocusPolicy(Qt::StrongFocus); action->hide();
    auto* layout = new QVBoxLayout(table->viewport()); layout->setContentsMargins(0,nearTop?28:0,0,0); layout->setSpacing(8);
    if (!nearTop) layout->addStretch(1);
    layout->addWidget(label, 0, Qt::AlignHCenter); layout->addWidget(action, 0, Qt::AlignHCenter); layout->addStretch(1); label->hide();
    return label;
}
// 空态动作按钮；调用方按当前原因设置文案与处理函数。文案为空即整块隐藏。
inline QPushButton* emptyStateAction(QAbstractItemView* table) {
    return table->viewport()->findChild<QPushButton*>("emptyStateAction");
}
inline void setEmptyStateAction(QAbstractItemView* table, const QString& text, const std::function<void()>& run) {
    auto* action = emptyStateAction(table); if (!action) return;
    action->setText(text); action->setVisible(!text.isEmpty());
    QObject::disconnect(action, &QPushButton::clicked, nullptr, nullptr);
    if (!text.isEmpty() && run) QObject::connect(action, &QPushButton::clicked, action, run);
}
inline QString ruleTargetValue(const QComboBox* box) {
    const int index = box->currentIndex();
    return index >= 0 && box->currentText() == box->itemText(index) ? box->itemData(index).toString() : box->currentText().trimmed();
}
inline void openDirectory(const QString& directory) { QDesktopServices::openUrl(QUrl::fromLocalFile(directory)); }
inline void styleTable(QTableView* table) {
    table->setAlternatingRowColors(false); table->setShowGrid(false); table->verticalHeader()->setDefaultSectionSize(UiTheme::TableRow);
    table->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    table->horizontalHeader()->setHighlightSections(false); const auto names=QHash<QString,QString>{{"nodesTable","代理成员列表"},{"profilesTable","订阅列表"},{"connectionsTable","实时连接列表"},{"activeRulesTable","内核规则列表"}}; table->setAccessibleName(names.value(table->objectName(),"数据列表"));
    auto palette = table->palette(); palette.setColor(QPalette::Inactive, QPalette::HighlightedText, palette.color(QPalette::Active, QPalette::HighlightedText)); table->setPalette(palette);
}
inline QFrame* panel() { auto* frame = new QFrame; frame->setObjectName("panel"); UiTheme::applySurface(frame,UiTheme::SurfaceRole::Panel); return frame; }
// K7：配置页的分组标题（原型 .section-heading / .section-title），右侧可挂工具按钮。
inline QWidget* sectionHeading(const QString& title, QLayout* tools = nullptr, QWidget* parent = nullptr) {
    auto* heading = new QWidget(parent); auto* layout = new QHBoxLayout(heading);
    layout->setContentsMargins(UiTheme::SpacingHairline, 0, UiTheme::SpacingHairline, 0); layout->setSpacing(UiTheme::InlineGap2);
    auto* label = new QLabel(title); label->setObjectName("sectionTitle"); layout->addWidget(label);
    layout->addStretch(1);
    if (tools) { auto* holder = new QWidget; holder->setLayout(tools); tools->setContentsMargins(0, 0, 0, 0); layout->addWidget(holder); }
    return heading;
}
}
