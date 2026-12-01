#pragma once

#include "UiTheme.h"
#include "WindowUiFactories.h"
#include <QEvent>
#include <QGuiApplication>
#include <QHideEvent>
#include <QKeyEvent>
#include <QPainter>
#include <QPointer>
#include <QScreen>
#include <QVBoxLayout>
#include <QWidget>

namespace banapig {

// P2.7 共用弹层壳：开合、外点关闭、Esc、焦点归还、Surface/描边、圆角/内距 token、
// 屏幕内夹取与宽度上限。三个弹层只用同一份 paint/eventFilter/几何代码，子类只声明
// 内容尺寸（measurePopup）与焦点目标，不再各自复制这些行为。
//
// 约定：
// - 内容布局由 body() 提供（popupInsets + InlineGap1），子类只往里加控件。
// - 宽度/高度上限一律用 UiTheme token 传入，不在调用点写字面量。
// - Esc 与宿主移动/缩放/隐藏都由壳统一处理；子类不得再覆写 paintEvent/eventFilter/
//   keyPressEvent/hideEvent（它们在本基类里是最终实现）。
class PopupShell : public QWidget {
public:
    enum class AnchorEdge {
        Left,  // 左边对齐锚点（策略组选择、节点筛选）
        Right, // 右边对齐锚点（连接列选择，锚点在工具条右侧）
    };

    PopupShell(QWidget* anchor)
        : QWidget(anchor, Qt::Popup | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint) {
        setAttribute(Qt::WA_TranslucentBackground);
        body_ = new QVBoxLayout(this);
        WindowParts::popupInsets(body_);
        body_->setSpacing(UiTheme::InlineGap1);
    }

    QVBoxLayout* body() const { return body_; }
    // 宽度上限（token，如 UiTheme::PopupMaxWidth / ColumnsPopupWidth）。
    void setWidthCap(int cap) { widthCap_ = cap; }
    // 高度上限（token，如 ColumnsPopupMaxHeight）；<=0 表示只受屏幕限制。
    void setHeightCap(int cap) { heightCap_ = cap; }
    void setAnchorEdge(AnchorEdge edge) { edge_ = edge; }
    // 打开后落焦的控件；为空时落在弹层自身。
    void setFocusTarget(QWidget* target) { focusTarget_ = target; }
    QWidget* focusTarget() const { return focusTarget_.data(); }

    // 按锚点开合：测量 → 按 token/屏幕夹取 → 定位 → show → 落焦。
    void openBelow(QWidget* anchor) {
        if (!anchor || !anchor->isVisible()) return;
        anchor_ = anchor;
        attachHost(anchor);
        const QPoint point = anchor->mapToGlobal(
            QPoint(edge_ == AnchorEdge::Right ? anchor->width() : 0, anchor->height()));
        QScreen* screen = QGuiApplication::screenAt(point);
        if (!screen) screen = anchor->screen();
        if (!screen) screen = QGuiApplication::primaryScreen();
        if (!screen) return;
        const QRect available = screen->availableGeometry().adjusted(
            UiTheme::Spacing1, UiTheme::Spacing1, -UiTheme::Spacing1, -UiTheme::Spacing1);
        lastAvailable_ = available;
        applySize(measurePopup(available), available);
        const int left = edge_ == AnchorEdge::Right ? point.x() - width() : point.x();
        const int x = qBound(available.left(), left,
                             qMax(available.left(), available.right() - width() + 1));
        const int below = point.y() + UiTheme::Spacing1;
        const int above = anchor->mapToGlobal(QPoint(0, 0)).y() - height() - UiTheme::Spacing1;
        const int y = below + height() <= available.bottom() + 1
                          ? below
                          : qMax(available.top(), above);
        move(x, y);
        // Esc 需要从任意子控件（搜索框、下拉、复选框）都能到达壳；焦点控件会先收到事件。
        for (auto* child : findChildren<QWidget*>()) child->installEventFilter(this);
        show();
        body_->activate();
        auto* target = focusTarget_.data();
        if (target && target->isVisible()) target->setFocus(Qt::PopupFocusReason);
        else setFocus(Qt::PopupFocusReason);
    }

protected:
    // 子类按 available 调整内部滚动区高度并返回期望外框尺寸；壳随后按 token/屏幕夹取。
    virtual QSize measurePopup(const QRect& available) = 0;

    // 内容可见性变化（如空态出现/消失）后重新按当前可用区域定尺寸，保持无底部空白。
    void refit() {
        if (!isVisible() || !lastAvailable_.isValid()) return;
        applySize(measurePopup(lastAvailable_), lastAvailable_);
        body_->activate();
        if (pos().y() + height() > lastAvailable_.bottom())
            move(pos().x(), qMax(lastAvailable_.top(), lastAvailable_.bottom() - height() + 1));
    }

    // 以下四项是最终实现：三弹层的开合/外点/Esc/焦点行为必须一致，子类不再各写一份。
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        // 内距与画笔都按设备像素对齐：0.5 设备像素内距 + cosmetic（0 宽）画笔，
        // 描边恒为 1 设备像素（与 WidgetStyle::PopupSurface 同口径）。
        const qreal inset = 0.5 / devicePixelRatioF();
        painter.setPen(QPen(QColor(UiTheme::Border), UiTheme::PopupStroke));
        painter.setBrush(QColor(UiTheme::Surface));
        painter.drawRoundedRect(QRectF(rect()).adjusted(inset, inset, -inset, -inset),
                                UiTheme::PopupRadius, UiTheme::PopupRadius);
    }

    bool eventFilter(QObject* watched, QEvent* event) override {
        if (watched == host_ && isVisible()
            && (event->type() == QEvent::Move || event->type() == QEvent::Resize
                || event->type() == QEvent::Hide
                // 宿主窗口内的按下就是「弹层之外」：Qt::Popup 的原生抓取在不同平台上
                // 未必派发同一事件序列，显式补一条确定性路径（离屏测试也覆盖）。
                || event->type() == QEvent::MouseButtonPress)) {
            close();
        }
        if (isVisible() && event->type() == QEvent::KeyPress
            && static_cast<QKeyEvent*>(event)->key() == Qt::Key_Escape) {
            close();
            return true;
        }
        return QWidget::eventFilter(watched, event);
    }

    void keyPressEvent(QKeyEvent* event) override {
        if (event->key() == Qt::Key_Escape) {
            close();
            event->accept();
            return;
        }
        QWidget::keyPressEvent(event);
    }

    void hideEvent(QHideEvent* event) override {
        QWidget::hideEvent(event);
        // 宿主过滤器保留到换宿主或销毁为止：关闭后再打开同一个宿主不能丢失外点关闭。
        if (anchor_ && anchor_->isVisible()) anchor_->setFocus(Qt::PopupFocusReason);
    }

private:
    void attachHost(QWidget* anchor) {
        auto* host = anchor->window();
        if (host_ == host) return;
        if (host_) host_->removeEventFilter(this);
        host_ = host;
        if (host_) host_->installEventFilter(this);
    }

    void applySize(const QSize& wanted, const QRect& available) {
        const int maxWidth = widthCap_ > 0 ? qMin(widthCap_, available.width()) : available.width();
        int width = wanted.width() > 0 ? wanted.width() : sizeHint().width();
        width = qBound(1, width, maxWidth);
        const int maxHeight = heightCap_ > 0 ? qMin(heightCap_, available.height()) : available.height();
        int height = wanted.height() > 0 ? wanted.height() : sizeHint().height();
        height = qBound(1, height, maxHeight);
        setFixedSize(width, height);
    }

    QVBoxLayout* body_ = nullptr;
    QPointer<QWidget> anchor_;
    QPointer<QWidget> host_;
    QPointer<QWidget> focusTarget_;
    int widthCap_ = UiTheme::PopupMaxWidth;
    int heightCap_ = 0;
    AnchorEdge edge_ = AnchorEdge::Left;
    QRect lastAvailable_;
};

} // namespace banapig