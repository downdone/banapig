#pragma once

#include "UiText.h"
#include <QCoreApplication>
#include "PopupShell.h"
#include "UiTheme.h"
#include "WindowUiFactories.h"
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

namespace banapig {

// Persistent controls in a transient surface: hiding the popup never resets filters.
// P2.7：壳统一 Esc/外点/焦点；这里只补两条被复核指出的行为：
// - 页脚「重置筛选」是唯一的重置入口（不再只能逐项手动改回）。
// - 失效的筛选值不再静默回落到「全部」，而是在弹层内留下可见归因。
class NodeFilterPopup final : public PopupShell {
public:
    explicit NodeFilterPopup(QWidget* anchor) : PopupShell(anchor) {
        setObjectName("nodeFilterPopup");
        auto* heading = UiText::label(localized("NodeFilterPopup","Filter nodes"), this);
        heading->setProperty("secondary", true);
        body()->addWidget(heading);
        notice_ = new QLabel(this);
        notice_->setObjectName("nodeFilterNotice");
        notice_->setProperty("secondary", true);
        notice_->setWordWrap(true);
        notice_->setTextFormat(Qt::PlainText);
        notice_->hide();
        body()->addWidget(notice_);
        footerHost_ = new QWidget(this);
        footer_ = new QVBoxLayout(footerHost_);
        footer_->setContentsMargins(0, 0, 0, 0);
        footer_->setSpacing(UiTheme::SpacingHairline);
        body()->addWidget(footerHost_);
    }

    // 字段按加入顺序排在标题之后、页脚之前；首个字段就是打开后的焦点目标。
    void addField(QWidget* field) {
        if (!field) return;
        body()->insertWidget(body()->count() - 1, field);
        if (!focusTarget()) setFocusTarget(field);
    }

    QPushButton* addFooterAction(const QString& title, const QString& name) {
        auto* action = WindowParts::button(title, WindowParts::ButtonTier::Secondary);
        action->setObjectName(name);
        action->setAccessibleName(title);
        footer_->addWidget(action);
        return action;
    }

    // 失效值归因：例如地区列表刷新后当前筛选值已不存在，已回到「全部」。
    // 空列表清除提示；可见时立即重定高度，避免裁掉提示或页脚。
    void reportDroppedFilters(const QStringList& labels) {
        if (labels.isEmpty()) {
            clearNotice();
            return;
        }
        UiText::set(notice_,"text",localized("NodeFilterPopup","Some filter values are no longer available; showing all: %1").arg(labels.join(QStringLiteral(", "))));
        notice_->show();
        refit();
    }
    void clearNotice() {
        if (notice_->isHidden()) return;
        notice_->hide();
        refit();
    }

protected:
    QSize measurePopup(const QRect& available) override {
        body()->activate();
        const QSize hint = body()->sizeHint();
        // 提示文字会换行：先定宽，再按 heightForWidth 取真实高度，避免长提示被裁掉。
        const int width = qMin(qMax(UiTheme::SettingFieldWidth, hint.width()),
                               qMin(UiTheme::PopupMaxWidth, available.width()));
        int height = hint.height();
        if (body()->hasHeightForWidth())
            height = qMax(height, body()->heightForWidth(width));
        return QSize(width, height);
    }

private:
    QLabel* notice_ = nullptr;
    QWidget* footerHost_ = nullptr;
    QVBoxLayout* footer_ = nullptr;
};

} // namespace banapig