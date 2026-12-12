#pragma once
#include "domain/Types.h"
namespace banapig { class AppController; }
#include <QSystemTrayIcon>
#include <QMenu>
#include <QElapsedTimer>
#include <QTimer>
#include <QPointer>
#include "Route.h"

namespace banapig {
class TrayController : public QObject {
    Q_OBJECT
public:
    explicit TrayController(AppController* controller, QObject* parent = nullptr);
    ~TrayController() override;
    bool available() const { return available_; }
    static QIcon icon();
    static QString appearance(const AppState& state);
    static QIcon statusIcon(const AppState& state);
    static QString statusTooltip(const AppState& state, const Settings& settings, const QString& profileName = QString());
    QString activeProfileName() const;
    QString visualKey() const { return visualKey_; }
    qint64 measureMenuPreparation();
    // 只读访问器：容器绑定与诊断需要拿到菜单本体（它不在窗口树里）。
    QMenu* menu() const { return const_cast<QMenu*>(&menu_); }
signals:
    void exitRequested();
    void showWindow();
    void showPage(int index);
    void showRoute(Route route);
    void showSettingsTask(const QString& task);
protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
private:
    void rebuildMenu();
    void updateState();
    void refreshPresentation();
    void updateGroupMenu();
    AppController* controller_;
    QSystemTrayIcon tray_;
    QMenu menu_;
    bool available_;
    QString visualKey_;
    QTimer clickTimer_;
    QElapsedTimer doubleClick_;
    QTimer groupDwell_;
    QPointer<QMenu> activeGroupMenu_;
    bool autoTestGroups_ = true;
    QHash<QString, QIcon> menuIcons_;
};
}
