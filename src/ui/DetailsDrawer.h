#pragma once
#include <QtWidgets>
#include "domain/LocalizedText.h"

namespace banapig::WindowParts {

// K3：右侧详情抽屉（原型 .drawer）。它是主窗口上的定位覆盖层，不是独立弹窗：
// 贴右缘、随窗口缩放、Esc 关闭。节点详情、配置详情共用同一外壳，内容由调用方填。
// P2.6：连接详情也写进同一外壳（不再用 QDialog 塞进抽屉），内容由调用方按
// 「分区标题 + 键值行 + 说明 + 底部动作」填；滚动所有权只属于这里的 drawerScroll。
class DetailsDrawer final : public QFrame {
    Q_OBJECT
public:
    explicit DetailsDrawer(QWidget* host);

    void setHeader(const QString& title, const QString& subtitle = QString());
    void setHeader(LocalizedText title, LocalizedText subtitle = {});
    // 分区标题（复用 #sectionTitle 既有字号/字重规则，不新增样式）。
    QLabel* addSection(const QString& title);
    QLabel* addSection(LocalizedText title);
    QLabel* addKeyValue(const QString& key, const QString& value);
    // 同上，但返回行布局与值标签，供调用方在行尾追加自己的动作（例如复制原值）。
    QHBoxLayout* addKeyValueRow(const QString& key, const QString& value,
                                QLabel** valueLabel = nullptr);
    QHBoxLayout* addKeyValueRow(LocalizedText key,const QString& value,QLabel** valueLabel=nullptr);
    QLabel* addHint(const QString& text);
    QHBoxLayout* actions() const { return actions_; }
    void clearActions();
    void clearContent();
    void addWidget(QWidget* widget);
    // focusOrigin：关闭后要归还焦点的来源控件。连接详情必须显式传连接表——右键菜单
    // 打开时焦点在弹出菜单上，程序化 action 也可能从搜索框触发，都不能记成来源。
    // 传 nullptr 时沿用打开瞬间的焦点控件（节点详情等既有调用）。
    void open(QWidget* focusOrigin = nullptr);
    void closeDrawer();
    void toggle();

signals:
    // 抽屉真正关闭（Esc/关闭钮/切页/宿主隐藏）后发出；内容方应释放自己的状态。
    void closed();
    // clearContent() 完成后发出；上一份内容的所有者据此释放自己。
    void contentCleared();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void hideEvent(QHideEvent* event) override;

private:
    void restorePage();
    void syncGeometry();

    QWidget* host_;
    QPointer<QStackedWidget> pageHost_;
    QPointer<QWidget> previousFocus_;
    QLabel* title_ = nullptr;
    QLabel* subtitle_ = nullptr;
    QVBoxLayout* body_ = nullptr;
    QHBoxLayout* actions_ = nullptr;
};

} // namespace banapig::WindowParts