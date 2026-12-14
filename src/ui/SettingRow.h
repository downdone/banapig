#pragma once
#include "UiTheme.h"
#include "UiIcons.h"
#include "SettingsIcon.h"
#include "UiHairline.h"
#include "WindowUiFactories.h"
#include <QtWidgets>

namespace banapig::WindowParts {
class SettingRowSurface final : public QWidget {
public:
    using QWidget::QWidget;
protected:
    void paintEvent(QPaintEvent*) override {
        QStyleOption option; option.initFrom(this);
        QPainter painter(this);
        style()->drawPrimitive(QStyle::PE_Widget,&option,&painter,this);
        if (!property("last").toBool()) {
            // Both row families start separators at the measured text axis, including large text.
            const auto* title=findChild<QLabel*>("settingName");
            if(title)UiHairline::bottom(&painter,rect(),title->mapTo(this,QPoint()).x(),QColor(UiTheme::Separator));
        }
    }
};
inline void settingRow(QVBoxLayout* section, const QString& name, const QString& description, QWidget* control,bool stacked=false, const QString& currentValue = QString(), UiIcons::Glyph glyph = UiIcons::Glyph::Settings) {
    auto* row = new SettingRowSurface; row->setObjectName("settingRow"); row->setProperty("settingKey",control->objectName()); row->setProperty("settingSearchName",name); row->setProperty("settingSearchTerms",name+" "+description);
    // 两类设置行共用图标槽；控件本身显示当前值，不在正文重复。
    auto* labels = new QVBoxLayout; labels->setSpacing(UiTheme::SpacingHairline); auto* title = new QLabel(name); title->setObjectName("settingName");title->setWordWrap(true); labels->addWidget(title);
    // 行内「当前值」（原型 05a/05b / 切片 V3）：值不在控件里的那些行（启动页面、TUN 状态、
    // 内核路径…）用一行次要文字说明现状，控件本身仍只负责「改」。
    // 文案为空表示这行的控件已经显示了值（下拉、数字框），不重复。
    QLabel* current = nullptr;
    if (!currentValue.isEmpty()) {
        current = new QLabel(currentValue); current->setObjectName("settingValue");
        current->setProperty("secondary", true); current->setTextFormat(Qt::PlainText);
        current->setMinimumWidth(UiTheme::SettingFieldWidth);
        current->setWordWrap(false); current->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        current->setToolTip(currentValue);
        current->setAccessibleName(QCoreApplication::translate("Settings","%1 current value").arg(name));
        labels->addWidget(current);
    }
    const bool explain=control->property("settingsExplain").toBool();
    if (!description.isEmpty()) { control->setToolTip(control->toolTip().isEmpty()?description:control->toolTip()+"\n"+description); }
    if (explain&&!description.isEmpty()) { auto* detail = new QLabel(description); detail->setObjectName("secondaryText");UiTheme::applyTextRole(detail,UiTheme::TextRole::Caption); detail->setWordWrap(true); detail->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred); labels->addWidget(detail); }
    if (auto* button=qobject_cast<QPushButton*>(control)) applyButtonTier(button, ButtonTier::Quiet);
    if (control->layout()) control->layout()->setSizeConstraint(QLayout::SetMinimumSize);
    control->setAccessibleName(name); control->setAccessibleDescription(description);
    row->setProperty("settingKind",stacked?"stacked":explain?"explained":"single");
    auto* icon = new SettingsIcon(glyph);
    if (stacked) {
        // 双行控件保留布局自然高度；空间不足由所属滚动面承接，不能裁掉输入框。
        row->setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Fixed);
        auto* layout=new QVBoxLayout(row); layout->setSpacing(UiTheme::InlineGap1);
        auto* head=new QHBoxLayout; head->setSpacing(design::ShadowrocketStyle::settingsIconGap); head->addWidget(icon,0,Qt::AlignVCenter); head->addLayout(labels,1);
        layout->addLayout(head); layout->addWidget(control);
    }
    else {
        auto* layout=new QHBoxLayout(row); layout->setSpacing(design::ShadowrocketStyle::settingsIconGap);
        layout->addWidget(icon,0,Qt::AlignVCenter); layout->addLayout(labels,1);
        // 右侧「行尾」：值（若有）+ 控件 + ›。
        auto* trail=new QHBoxLayout; trail->setSpacing(UiTheme::Spacing2); if (current) { labels->removeWidget(current); trail->addWidget(current,0,Qt::AlignVCenter); }
        trail->addWidget(control,0,Qt::AlignVCenter);
        // Form editors use their controls directly; directory chevrons belong to ActionRow only.
        layout->addLayout(trail);
    }
    const auto refresh=[row,stacked] {
        const int padding=UiTheme::settingsDirectoryRowPadding()+(stacked?UiTheme::Spacing1:0);
        row->layout()->setContentsMargins(0,padding,0,padding);
        row->setMinimumHeight(UiTheme::settingsDirectoryRowHeight());
    };
    refresh();
    QObject::connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,row,refresh);
    section->addWidget(row);
}
inline void setSettingRowText(QWidget* control,const QString& name,const QString& description={}) {
    auto* row=dynamic_cast<SettingRowSurface*>(control->parentWidget());if(!row)return;
    row->setProperty("settingSearchName",name);row->setProperty("settingSearchTerms",name+" "+description);
    row->findChild<QLabel*>("settingName")->setText(name);
    if(auto* detail=row->findChild<QLabel*>("secondaryText"))detail->setText(description);
    if(auto* value=row->findChild<QLabel*>("settingValue"))value->setAccessibleName(QCoreApplication::translate("Settings","%1 current value").arg(name));
    control->setAccessibleName(name);control->setAccessibleDescription(description);
    if(!description.isEmpty())control->setToolTip(description);
}
}
