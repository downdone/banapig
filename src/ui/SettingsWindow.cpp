#include "SettingsWindow.h"
#include "ReadingFrame.h"
#include "UiText.h"
#include "UiTheme.h"
#include "common/TranslationScope.h"
#include <QBoxLayout>
#include <algorithm>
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
    categories_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    categories_->setWordWrap(true);
    categories_->setTextElideMode(Qt::ElideNone);
    categories_->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    layout->addWidget(categories_);
    auto* body=new QWidget(this);
    content_=new QVBoxLayout(body);
    layout->addWidget(body,1);
    for (const auto& section:sections_) categories_->addItem(section.title.render());
    const auto refresh=[this] {
        namespace style=design::ShadowrocketStyle;
        const auto density=UiTheme::densitySpacing();
        const QFontMetrics metrics(categories_->font());
        int labelWidth=0;
        for (int index=0;index<sections_.size();++index) {
            auto* item=categories_->item(index);
            item->setText(sections_[index].title.render());
            item->setToolTip(item->text());
            item->setIcon(UiIcons::navigation(sections_[index].glyph,UiIcons::NavigationTone::Blue));
            labelWidth=qMax(labelWidth,metrics.horizontalAdvance(item->text()));
        }
        const int categoryChrome=style::navigationIconSlot+style::navigationIconGap+UiTheme::Spacing6;
        const int categoryWidth=qBound(style::narrowSidebarWidth,labelWidth+categoryChrome,UiTheme::SidebarWidth);
        categories_->setFixedWidth(categoryWidth);
        // Measure wrapped translations before setting each row's click target.
        const QRect labelBounds(0,0,categoryWidth-categoryChrome,0);
        for (int index=0;index<categories_->count();++index) {
            auto* item=categories_->item(index);
            const int labelHeight=metrics.boundingRect(labelBounds,Qt::TextWordWrap,item->text()).height();
            item->setSizeHint(QSize(0,qMax(UiTheme::settingsDirectoryRowHeight(),labelHeight+density.rowGap)));
        }
        const int inset=UiTheme::ContentInset+density.sections-UiTheme::Spacing2;
        content_->setContentsMargins(inset,density.sections,inset,density.sections);
    };
    refresh();
    (new TranslationScope(this))->bind(this,refresh);
    connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,this,refresh);
    connect(categories_,&QListWidget::currentRowChanged,this,[this](int index) {
        if (index<0||index>=sections_.size()||!sections_[index].target) return;
        showSection(index);
        if (sectionSelected) sectionSelected(sections_[index].target);
    });
    namespace style=design::ShadowrocketStyle;
    setMinimumSize(UiTheme::SidebarWidth+style::taskColumnMinWidth+UiTheme::ContentInset*2,style::settingsWindowMinimumHeight);
    resize(style::settingsWindowWidth,style::settingsWindowHeight);
}

void SettingsWindow::mount(ReadingFrame* directory) {
    directory_=directory;
    content_->addWidget(directory);
    showSection(categories_->currentRow());
    directory->show();
}

void SettingsWindow::selectSection(QWidget* target) {
    const QSignalBlocker guard(categories_);
    for (int index=0;index<sections_.size();++index) {
        const auto& group=sections_[index];
        auto matches=[target](const QPointer<QWidget>& item) { return item&&(item==target||item->isAncestorOf(target)); };
        if (matches(group.target)||std::any_of(group.related.cbegin(),group.related.cend(),matches)) {
            categories_->setCurrentRow(index);
            if (isVisible()) showSection(index);
            return;
        }
    }
}

void SettingsWindow::showSection(int index) {
    if (index<0) return;
    namespace style=design::ShadowrocketStyle;
    if (directory_) directory_->setReadingWidth(sections_[index].shortSection?style::settingsShortReadingWidth:style::settingsReadingWidth);
    for (int row=0;row<sections_.size();++row) {
        if (auto* section=sections_[row].target.data()) section->setVisible(row==index);
        for (const auto& item:sections_[row].related) if (item) item->setVisible(row==index);
    }
}

void SettingsWindow::restoreDirectory() {
    if (directory_) directory_->setReadingWidth(design::ShadowrocketStyle::settingsContentMaximumWidth);
    directory_=nullptr;
    for (const auto& entry:sections_) {
        if (entry.target) entry.target->show();
        for (const auto& item:entry.related) if (item) item->show();
    }
}
}
