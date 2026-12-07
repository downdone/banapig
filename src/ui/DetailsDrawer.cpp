#include "UiText.h"
#include "DetailsDrawer.h"
#include "UiIcons.h"
#include "UiTheme.h"
#include <QApplication>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QScrollArea>
#include <QStackedWidget>
#include <QToolButton>
#include <QVBoxLayout>

namespace banapig::WindowParts {

DetailsDrawer::DetailsDrawer(QWidget* host) : QFrame(host), host_(host) {
    // objectName 沿用 nodeDetailsDrawer：抽屉是节点/连接详情共用的同一外壳（K3）。
    setObjectName("nodeDetailsDrawer");
    // QFrame 子类要用 QSS 背景必须显式允许样式化背景（H1）。
    setAttribute(Qt::WA_StyledBackground, true);
    setFrameShape(QFrame::NoFrame);
    pageHost_ = host->findChild<QStackedWidget*>("mainPages");
    setFocusPolicy(Qt::StrongFocus);
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(UiTheme::ContentInset, UiTheme::Spacing3, UiTheme::ContentInset, UiTheme::Spacing3);
    outer->setSpacing(0);
    auto* header = new QHBoxLayout;
    header->setSpacing(UiTheme::InlineGap2);
    auto* titles = new QVBoxLayout;
    titles->setSpacing(UiTheme::OpticalInset);
    title_ = new QLabel;
    title_->setObjectName("drawerTitle");
    UiTheme::applyTextRole(title_,UiTheme::TextRole::Section);
    title_->setWordWrap(true);
    subtitle_ = new QLabel;
    subtitle_->setObjectName("drawerSub");
    subtitle_->setWordWrap(true);
    subtitle_->hide();
    titles->addWidget(title_);
    titles->addWidget(subtitle_);
    header->addLayout(titles, 1);
    auto* close = new QToolButton; UiText::set(close,"accessibleName",localized("DetailsDrawer","Close details"));
    close->setObjectName("drawerClose");
    close->setIcon(UiIcons::icon(UiIcons::Glyph::Close));
    UiText::set(close,"toolTip",localized("DetailsDrawer","Close"));
    close->setAutoRaise(true);
    // 抽屉按需创建后长期存在：DPR 变化时必须重设已存的 QIcon 副本。
    QObject::connect(UiTheme::notifier(), &UiTheme::AppearanceNotifier::changed, close,
                     [close] { close->setIcon(UiIcons::icon(UiIcons::Glyph::Close)); });
    connect(close, &QToolButton::clicked, this, &DetailsDrawer::closeDrawer);
    header->addWidget(close, 0, Qt::AlignTop);
    outer->addLayout(header);
    // 标题行与滚动区之间沿用行内间隙档（10）：与「控件组 + 说明」同源，不新开一档。
    outer->addSpacing(UiTheme::InlineGap2);
    auto* scroll = new QScrollArea; scroll->setObjectName("drawerScroll");
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* body = new QWidget;
    body->setMaximumWidth(UiTheme::DrawerContentMaxWidth);
    body->setObjectName("drawerBody");
    body_ = new QVBoxLayout(body);
    body_->setContentsMargins(0, 0, 0, 0);
    body_->setSpacing(0);
    body_->addStretch(1);
    scroll->setWidget(body);
    outer->addWidget(scroll, 1);
    actions_ = new QHBoxLayout;
    actions_->setSpacing(UiTheme::Spacing2);
    actions_->addStretch(1);
    outer->addSpacing(UiTheme::DrawerActionsGap);
    outer->addLayout(actions_);
    hide();
    host_->installEventFilter(this);
}

void DetailsDrawer::setHeader(const QString& title, const QString& subtitle) {
    UiText::set(title_,"text",LocalizedText::literal(title));
    UiText::set(subtitle_,"text",LocalizedText::literal(subtitle));
    subtitle_->setVisible(!subtitle.isEmpty());
}

QLabel* DetailsDrawer::addSection(const QString& title) {
    auto* label = new QLabel(title);
    label->setObjectName("sectionTitle");UiTheme::applyTextRole(label,UiTheme::TextRole::Section);
    label->setContentsMargins(0, UiTheme::InlineGap2, 0, UiTheme::SpacingHairline);
    body_->insertWidget(qMax(0, body_->count() - 1), label);
    return label;
}

void DetailsDrawer::setHeader(LocalizedText title,LocalizedText subtitle) {
    UiText::set(title_,"text",std::move(title));UiText::set(subtitle_,"text",std::move(subtitle));
    subtitle_->setVisible(!subtitle_->text().isEmpty());
}
QLabel* DetailsDrawer::addSection(LocalizedText title) {
    auto* label=addSection(QString());UiText::set(label,"text",std::move(title));return label;
}
QHBoxLayout* DetailsDrawer::addKeyValueRow(LocalizedText key,const QString& value,QLabel** valueLabel) {
    auto* row=addKeyValueRow(QString(),value,valueLabel);
    UiText::set(row->itemAt(0)->widget(),"text",std::move(key));return row;
}
QLabel* DetailsDrawer::addKeyValue(const QString& key, const QString& value) {
    QLabel* valueLabel = nullptr;
    addKeyValueRow(key, value, &valueLabel);
    return valueLabel;
}

QHBoxLayout* DetailsDrawer::addKeyValueRow(const QString& key, const QString& value,
                                           QLabel** valueLabel) {
    auto* row = new QWidget;
    row->setObjectName("drawerKeyValue");
    auto* layout = new QHBoxLayout(row);
    // 光学补偿：键值行上下各 6px，让单行文本在行内垂直居中；6 不在 4 网格，
    // 改成 4 或 8 会改变两行文本的视觉行距，因此作为已改为具名 token（见 UiTheme::InlineGap/Optical*）。
    layout->setContentsMargins(0,UiTheme::InlineGap1,0,UiTheme::InlineGap1);
    layout->setSpacing(UiTheme::InlineGap2);
    auto* keyLabel = new QLabel(key);
    keyLabel->setObjectName("drawerKey");
    // Keep one label axis; translated keys wrap instead of stealing the value column.
    keyLabel->setFixedWidth(UiTheme::DrawerLabelMinWidth);
    keyLabel->setWordWrap(true);
    layout->addWidget(keyLabel);
    auto* valueLabelWidget = new QLabel(value.isEmpty() ? QStringLiteral("—") : value);
    valueLabelWidget->setObjectName("drawerValue");
    valueLabelWidget->setTextFormat(Qt::PlainText);
    valueLabelWidget->setWordWrap(true);
    valueLabelWidget->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    layout->addWidget(valueLabelWidget, 1);
    body_->insertWidget(qMax(0, body_->count() - 1), row);
    if (valueLabel) *valueLabel = valueLabelWidget;
    return layout;
}

QLabel* DetailsDrawer::addHint(const QString& text) {
    auto* hint = new QLabel(text);
    hint->setObjectName("drawerHint");
    hint->setProperty("secondary", true);
    // 复用既有状态色规则（QLabel[cardState][tone]）：只在调用方要求时由 tone 着色，
    // 不在抽屉里写第二套颜色/字号。
    hint->setProperty("cardState", true);
    hint->setWordWrap(true);
    hint->setTextFormat(Qt::PlainText);
    body_->insertWidget(qMax(0, body_->count() - 1), hint);
    return hint;
}

void DetailsDrawer::clearActions() {
    // 动作区永远保留一个前置 stretch：清空后再追加的按钮仍在右侧，和第一次打开一致。
    while (actions_->count() > 0) {
        auto* item = actions_->takeAt(0);
        if (auto* widget = item->widget()) widget->deleteLater();
        delete item;
    }
    actions_->addStretch(1);
}

void DetailsDrawer::clearContent() {
    clearActions();
    while (auto* item = body_->takeAt(0)) {
        if (auto* widget = item->widget()) widget->deleteLater();
        delete item;
    }
    body_->addStretch(1);
    emit contentCleared();
}

void DetailsDrawer::addWidget(QWidget* widget) {
    body_->insertWidget(qMax(0, body_->count() - 1), widget);
}

void DetailsDrawer::open(QWidget* focusOrigin) {
    // 已在打开状态时只刷新内容：焦点来源必须保留最初的打开者，不能记成抽屉内的控件。
    if (!isVisible()) {
        previousFocus_ = focusOrigin ? focusOrigin : QApplication::focusWidget();
        // 右键菜单等弹出窗只是临时焦点：它随后收起，关闭抽屉应回到被它遮挡的主窗口
        // 焦点控件，而不是把即将销毁的 QMenu 当成落点（否则关闭后焦点丢失）。
        if (!previousFocus_ || previousFocus_->window() != host_->window())
            previousFocus_ = host_->window()->focusWidget();
    }
    syncGeometry();
    show();
    raise();
    setFocus();
}

void DetailsDrawer::closeDrawer() {
    hide();
    restorePage();
    if (previousFocus_) previousFocus_->setFocus(Qt::OtherFocusReason);
}

void DetailsDrawer::toggle() {
    isVisible() ? closeDrawer() : open();
}

bool DetailsDrawer::eventFilter(QObject* watched, QEvent* event) {
    if (watched == host_ && isVisible() &&
        (event->type() == QEvent::Resize || event->type() == QEvent::Show))
        syncGeometry();
    return QFrame::eventFilter(watched, event);
}

void DetailsDrawer::keyPressEvent(QKeyEvent* event) {
    if (event->key() == Qt::Key_Escape) {
        closeDrawer();
        return;
    }
    QFrame::keyPressEvent(event);
}

void DetailsDrawer::hideEvent(QHideEvent* event) {
    restorePage();
    QFrame::hideEvent(event);
    // 隐藏即关闭（ADR 0017：连接详情在离开页面/隐藏时关闭）；内容所有者据此释放快照状态。
    emit closed();
}

void DetailsDrawer::restorePage() {
    if (pageHost_) {
        pageHost_->setContentsMargins(UiTheme::ContentInset, UiTheme::ContentTop,
                                      UiTheme::ContentInset, UiTheme::ContentTop);
        pageHost_->show();
    }
}

void DetailsDrawer::syncGeometry() {
    const int top = UiTheme::TopbarHeight + UiTheme::ContentInset;
    const bool wide = host_->width() - 2 * UiTheme::ContentInset >= UiTheme::DrawerStackBreakpoint;
    const int width = wide ? UiTheme::DrawerWidth : host_->width() - 2 * UiTheme::ContentInset;
    const QString mode = wide ? QStringLiteral("side") : QStringLiteral("page");
    if (property("inspectorMode").toString() != mode) {
        // QSS 的属性选择器只在 polish 时求值，模式变化必须重刷（H1）。
        setProperty("inspectorMode", mode);
        style()->unpolish(this);
        style()->polish(this);
        update();
    }
    if (pageHost_) {
        pageHost_->setContentsMargins(UiTheme::ContentInset, UiTheme::ContentTop,
                                      wide ? UiTheme::DrawerWidth + 2 * UiTheme::ContentInset : UiTheme::ContentInset,
                                      UiTheme::ContentTop);
        pageHost_->setVisible(wide);
    }
    setGeometry(host_->width() - UiTheme::ContentInset - width, top, width,
                qMax(1, host_->height() - top - UiTheme::ContentInset - UiTheme::DrawerBottomInset));
}

} // namespace banapig::WindowParts
