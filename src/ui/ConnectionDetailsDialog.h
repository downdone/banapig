#pragma once
#include "domain/Types.h"
#include "domain/LocalizedText.h"
#include "OperationClaim.h"
#include <QObject>
#include <QPointer>
class QComboBox; class QLabel; class QPushButton; class QWidget;
namespace banapig {
class AppController;
namespace WindowParts { class DetailsDrawer; }

// P2.6 连接详情 Inspector：内容直接写进右侧 DetailsDrawer（与节点详情同一外壳/同一滚动
// 所有者），不再有 QDialog 包装，也没有第二套 19 字段骨架。
// 文件名保留历史命名（原 QDialog 版本），类名随「去弹窗」改为 Inspector。
// 打开入口仍由连接页的右键/Enter/双击与程序化 connectionDetailsAction 提供。
// CONTRACT owner=ui layer=ui
// invariant: 只展示打开时的不可变快照；定位/预填规则只发 UI 意图，断开走既有命令并回读
// forbidden: 直接改规则/配置；网络或文件写入；在抽屉内再建滚动容器
// lifecycle: 随抽屉内容创建，抽屉关闭或内容清空即释放；不跨页面存活
// tests: connection_view_tests, ui_components, flat_workspace_tests
// spec: docs/design/page-optimization-plan.md
class ConnectionDetailsInspector final : public QObject {
    Q_OBJECT
public:
    ConnectionDetailsInspector(AppController* controller, WindowParts::DetailsDrawer* drawer,
                               QJsonObject row, QString profile, QString version,
                               QObject* parent = nullptr);

    // 规则建议只从实际 host/IP/进程元数据本地生成；CSV/控制字符/接口域等不可安全
    // 预填的值不生成候选，目标无法确认时由调用方留空待选。
    static QJsonArray ruleSuggestions(const QJsonObject& row);

signals:
    void browseRules();
    void browseGroup(const QString& group);
    void createRule(const QJsonObject& suggestion);

private:
    bool contextCurrent() const;
    QString target() const;
    void buildFields();
    void updateContext();
    void setStatus(const QString& text, const QString& tone);
    void addField(const QString& key, LocalizedText label, const QString& value);

    AppController* controller_;
    WindowParts::DetailsDrawer* drawer_;
    QJsonObject row_;
    QString profile_, version_;
    LocalizedText feedback_;
    QString feedbackTone_;
    // 抽屉内容归本对象所有，关闭/清空时先 deleteLater 控件再 deleteLater 本对象；
    // QPointer 保证这两步之间的回执/刷新不会解引用已销毁的控件。
    QPointer<QComboBox> groups_;
    QPointer<QWidget> route_;
    QPointer<QLabel> hint_;
    QPointer<QPushButton> locate_, rule_, disconnect_;
    OperationClaim claim_;
    bool disconnecting_ = false;
    quint64 generation_ = 0;
};

} // namespace banapig