#pragma once
#include <QCoreApplication>
#include "UiTheme.h"
#include "ChevronToolButton.h"
#include "EmptyState.h"
#include "UiText.h"
#include <QTableWidget>
#include <QHeaderView>

namespace banapig::WindowParts {
struct ProfileSetupCopy {
    LocalizedText title;
    LocalizedText action;
};
// Bound by callers through UiText::set: rendering here would freeze the language at call time.
inline ProfileSetupCopy profileSetupCopy(bool hasProfiles) {
    return hasProfiles ? ProfileSetupCopy{localized("ProfileSetup","No profile selected"),localized("ProfileSetup","Select profile")}
                       : ProfileSetupCopy{localized("ProfileSetup","No profiles yet"),localized("ProfileSetup","Import profile")};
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
    const auto name=buttonTierName(tier);
    if(control->property("buttonTier").toString()==name&&control->property("primary").toBool()==(tier==ButtonTier::Primary)&&control->property("quiet").toBool()==(tier==ButtonTier::Quiet)&&!control->property("visualPrimary").toBool())return;
    control->setProperty("buttonTier",name);
    // Role changes replace the old visual state rather than accumulating flags.
    control->setProperty("primary",tier==ButtonTier::Primary);control->setProperty("quiet",tier==ButtonTier::Quiet);control->setProperty("visualPrimary",false);
    control->style()->unpolish(control);control->style()->polish(control);control->updateGeometry();control->update();
}
inline QPushButton* button(const QString& text, ButtonTier tier = ButtonTier::Secondary) {
    auto* b = new QPushButton(text);
    b->setAutoDefault(false);
    applyButtonTier(b, tier);
    return b;
}
inline QPushButton* button(const QString& text, QLayout* layout, ButtonTier tier = ButtonTier::Secondary) {
    auto* b = button(text, tier);
    layout->addWidget(b);
    return b;
}
inline QPushButton* button(LocalizedText value,ButtonTier tier=ButtonTier::Secondary) {
    auto* result=button(QString(),tier);UiText::set(result,"text",std::move(value));return result;
}
inline QPushButton* button(LocalizedText value,QLayout* layout,ButtonTier tier=ButtonTier::Secondary) {
    auto* result=button(std::move(value),tier);layout->addWidget(result);return result;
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
    return createEmptyState(table,text,nearTop);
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
    // This adapter owns row density; QStyle polish must not overwrite scaled rows.
    if(table->verticalHeader()->sectionResizeMode(0)==QHeaderView::Stretch)
        table->verticalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    table->setProperty("tableRole","singleLine");table->setAlternatingRowColors(false); table->setShowGrid(false);
    const auto rows=[table]{table->verticalHeader()->setDefaultSectionSize(qMax(UiTheme::TableRow,table->fontMetrics().height()+UiTheme::Spacing2));};
    rows();if(!table->property("_tableStyleBound").toBool()){table->setProperty("_tableStyleBound",true);QObject::connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,table,rows);}
    table->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    table->horizontalHeader()->setHighlightSections(false); const auto names=QHash<QString,LocalizedText>{{"nodesTable",localized("WindowUiFactories","Proxy member list")},{"profilesTable",localized("WindowUiFactories","Subscription list")},{"connectionsTable",localized("WindowUiFactories","Live connection list")},{"activeRulesTable",localized("WindowUiFactories","Core rule list")}}; UiText::set(table,"accessibleName",names.value(table->objectName(),localized("WindowUiFactories","Data list")));
    auto palette = table->palette(); palette.setColor(QPalette::Inactive, QPalette::HighlightedText, palette.color(QPalette::Active, QPalette::HighlightedText)); table->setPalette(palette);
}
inline QTableWidget* table(int rows,int columns,QWidget* parent=nullptr) {
    auto* result=new QTableWidget(rows,columns,parent);styleTable(result);return result;
}
inline QTableView* tableView(QWidget* parent=nullptr) {
    auto* result=new QTableView(parent);styleTable(result);return result;
}
inline QFrame* panel() { auto* frame = new QFrame; frame->setObjectName("panel"); UiTheme::applySurface(frame,UiTheme::SurfaceRole::Panel); return frame; }
// K7：配置页的分组标题（原型 .section-heading / .section-title），右侧可挂工具按钮。
inline QWidget* sectionHeading(const QString& title, QLayout* tools = nullptr, QWidget* parent = nullptr) {
    auto* heading = new QWidget(parent); auto* layout = new QHBoxLayout(heading);
    layout->setContentsMargins(UiTheme::SpacingHairline, 0, UiTheme::SpacingHairline, 0); layout->setSpacing(UiTheme::InlineGap2);
    auto* label = new QLabel(title); label->setObjectName("sectionTitle");UiTheme::applyTextRole(label,UiTheme::TextRole::Section); layout->addWidget(label);
    layout->addStretch(1);
    if (tools) { auto* holder = new QWidget; holder->setLayout(tools); tools->setContentsMargins(0, 0, 0, 0); layout->addWidget(holder); }
    return heading;
}
}
