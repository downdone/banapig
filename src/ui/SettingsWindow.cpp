#include "SettingsWindow.h"
#include "UiText.h"
#include "UiTheme.h"
#include "common/TranslationScope.h"
#include <QBoxLayout>
#include <QListWidget>
#include <QSignalBlocker>

namespace banapig {
SettingsWindow::SettingsWindow(QWidget* parent,const QList<Section>& sections)
    : QDialog(parent,Qt::Window|Qt::WindowTitleHint|Qt::WindowSystemMenuHint|Qt::WindowCloseButtonHint),
      sections_(sections) {
    setObjectName("settingsWindow");
    UiText::set(this,"windowTitle",localized("Navigation","Settings"));
    setAttribute(Qt::WA_StyledBackground);
    auto* layout=new QHBoxLayout(this);
    layout->setContentsMargins(0,0,0,0);
    layout->setSpacing(0);
    categories_=new QListWidget(this);
    categories_->setObjectName("settingsWindowCategories");
    UiText::set(categories_,"accessibleName",localized("Navigation","Settings"));
    categories_->setFixedWidth(UiTheme::SidebarWidth);
    categories_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    categories_->setUniformItemSizes(true);
    categories_->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    layout->addWidget(categories_);
    auto* body=new QWidget(this);
    content_=new QVBoxLayout(body);
    content_->setContentsMargins(UiTheme::ContentInset,UiTheme::ContentTop,UiTheme::ContentInset,UiTheme::ContentTop);
    layout->addWidget(body,1);
    for (const auto& section:sections_) categories_->addItem(section.title.render());
    const auto refresh=[this] {
        for (int index=0;index<sections_.size();++index) {
            auto* item=categories_->item(index);
            item->setText(sections_[index].title.render());
            item->setToolTip(item->text());
            item->setIcon(UiIcons::navigation(sections_[index].glyph,UiIcons::NavigationTone::Blue));
            item->setSizeHint(QSize(0,qMax(UiTheme::RowStandard,categories_->fontMetrics().height()+UiTheme::Spacing2)));
        }
    };
    refresh();
    (new TranslationScope(this))->bind(this,refresh);
    connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,this,refresh);
    connect(categories_,&QListWidget::currentRowChanged,this,[this](int index) {
        if (index<0||index>=sections_.size()||!sections_[index].target) return;
        showSection(index);
        if (sectionSelected) sectionSelected(sections_[index].target);
    });
    setMinimumSize(UiTheme::SidebarWidth+design::ShadowrocketStyle::taskColumnMinWidth+UiTheme::ContentInset*2,
                   design::ShadowrocketStyle::selectionWindow.bodyHeight+UiTheme::TopbarHeight);
    resize(design::ShadowrocketStyle::selectionWindow.width,design::ShadowrocketStyle::listEditorWindow.bodyHeight+UiTheme::TopbarHeight);
}

void SettingsWindow::mount(QWidget* directory) {
    content_->addWidget(directory);
    showSection(categories_->currentRow());
    directory->show();
}

void SettingsWindow::selectSection(QWidget* target) {
    const QSignalBlocker guard(categories_);
    for (int index=0;index<sections_.size();++index) {
        const auto& section=sections_[index].target;
        if (section&&(section==target||section->isAncestorOf(target))) {
            categories_->setCurrentRow(index);
            if (isVisible()) showSection(index);
            return;
        }
    }
}

void SettingsWindow::showSection(int index) {
    if (index<0) return;
    for (int row=0;row<sections_.size();++row)
        if (auto* section=sections_[row].target.data()) section->setVisible(row==index);
}

void SettingsWindow::restoreDirectory() {
    for (const auto& entry:sections_)
        if (entry.target) entry.target->show();
}
}
