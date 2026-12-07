#pragma once

#include "UiText.h"
#include <QCoreApplication>
#include "PopupShell.h"
#include "UiIcons.h"
#include "UiTheme.h"
#include <QFrame>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QVBoxLayout>
#include <functional>

namespace banapig {

// Searchable choices are a popup panel, not a command menu with an embedded form.
// Size and anchor are final before show(), so the first painted frame is rounded.
// P2.7：开合/外点/Esc/焦点归还/描边圆角全部走 PopupShell；这里只声明内容与空态。
class GroupPickerPopup final : public PopupShell {
public:
    explicit GroupPickerPopup(QWidget* anchor) : PopupShell(anchor) {
        setObjectName("groupPickerPopup");
        setAttribute(Qt::WA_DeleteOnClose);
        query_ = new QLineEdit(this);
        query_->setObjectName("groupSearch");
        UiText::set(query_,"placeholderText",localized("GroupPickerPopup","Search proxy groups"));
        body()->addWidget(query_);
        choices_ = new QListWidget(this);
        choices_->setObjectName("groupChoices");
        choices_->setFrameShape(QFrame::NoFrame);
        choices_->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
        choices_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        choices_->setIconSize(QSize(design::ShadowrocketStyle::icons.nav,
                                    design::ShadowrocketStyle::icons.nav));
        body()->addWidget(choices_);
        // 过滤后没有任何可见项时必须给出提示，而不是留一块空白（M2）。
        empty_ = UiText::label(localized("GroupPickerPopup","No matching proxy groups"), this);
        empty_->setObjectName("groupPickerEmpty");
        empty_->setAlignment(Qt::AlignCenter);
        empty_->setProperty("secondary", true);
        empty_->hide();
        body()->addWidget(empty_);
        setFocusTarget(query_);
        connect(query_, &QLineEdit::textChanged, choices_, [this](const QString& text) {
            int visible = 0;
            for (int row = 0; row < choices_->count(); ++row) {
                auto* item = choices_->item(row);
                const bool matches = item->text().contains(text, Qt::CaseInsensitive);
                item->setHidden(!matches);
                visible += matches;
            }
            const bool noMatch = !text.trimmed().isEmpty() && visible == 0;
            empty_->setVisible(noMatch);
            choices_->setVisible(!noMatch);
            if (visible) for (int row = 0; row < choices_->count(); ++row)
                if (!choices_->item(row)->isHidden()) { choices_->setCurrentRow(row); break; }
            // 空态与列表互斥：按当前可见内容重定高度，避免空态提示下方留下底部空白。
            refit();
        });
        const auto choose = [this](QListWidgetItem* item) {
            if (!item) return;
            if (chosen) chosen(item->data(Qt::UserRole).toString());
            close();
        };
        connect(choices_, &QListWidget::itemClicked, this, choose);
        connect(choices_, &QListWidget::itemActivated, this, choose);
        connect(query_, &QLineEdit::returnPressed, this, [this, choose] {
            for (int row = 0; row < choices_->count(); ++row)
                if (!choices_->item(row)->isHidden()) { choose(choices_->item(row)); break; }
        });
    }

    std::function<void(const QString&)> chosen;

    void addChoice(const QString& name, bool current) {
        auto* item = new QListWidgetItem(name, choices_);
        item->setData(Qt::UserRole, name);
        item->setSizeHint(QSize(0, UiTheme::MenuRowHeight));
        if (current) {
            item->setIcon(UiIcons::icon(UiIcons::Glyph::Check, UiTheme::Brand));
            choices_->setCurrentItem(item);
        }
    }

protected:
    QSize measurePopup(const QRect& available) override {
        const int rows = qMin(8, qMax(1, choices_->count()));
        const int listHeight = rows * UiTheme::MenuRowHeight + UiTheme::Spacing1;
        choices_->setFixedHeight(qMin(listHeight,
                                      qMax(UiTheme::PopupMinListHeight,
                                           available.height() - UiTheme::PopupScreenReserve)));
        // 布局 sizeHint 不反映子控件的 setFixedHeight；这里逐项累加，空态与列表互斥时
        // 高度恰好等于当前可见内容，不会为空态预留底部空白。
        const auto margins = body()->contentsMargins();
        int height = margins.top() + margins.bottom() + query_->sizeHint().height();
        if (!choices_->isHidden()) height += body()->spacing() + choices_->height();
        if (!empty_->isHidden()) height += body()->spacing() + empty_->sizeHint().height();
        return QSize(UiTheme::PopupMaxWidth, height);
    }

private:
    QLineEdit* query_ = nullptr;
    QListWidget* choices_ = nullptr;
    QLabel* empty_ = nullptr;
};

} // namespace banapig