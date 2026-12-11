#pragma once
#include "domain/Types.h"
#include "domain/LocalizedText.h"
#include <functional>
namespace banapig { class AppController; }
#include "TaskDialog.h"
class QLabel; class QTableWidget; class QTextEdit; class QPushButton;
namespace banapig {
QString runningProfileVersion(const AppController& controller);
LocalizedText runningProfileVersionMessage(const AppController& controller);
void confirmProfileVersion(QWidget* parent,LocalizedText action,const Profile& profile,
                           const QString& version,bool discardDraft,std::function<void()> confirmed);
void confirmProfileVersion(QWidget* parent, const QString& action, const Profile& profile,
                           const QString& version, bool discardDraft, std::function<void()> confirmed);

class ProfileChangesDialog final : public TaskDialog {
    Q_OBJECT
public:
    ProfileChangesDialog(AppController* controller,const QString& id,QWidget* parent=nullptr);
    // 唯一静态绑定入口：构造即登记 profile:versions 容器。
    // 配置任务（candidate）与规则源比对两个入口都必须经由这里创建，避免各自绑定漂移。
    static ProfileChangesDialog* create(AppController* controller,const QString& id,QWidget* parent=nullptr);
private:
    void reload();
    void updateActions();
    void showSection(int row);
    void refreshPresentation();
    void confirmApply();
    const Profile* currentProfile() const;

    AppController* controller_;
    QString id_;
    QLabel* versions_;
    QLabel* metadata_;
    QLabel* hint_;
    QTableWidget* table_;
    QTextEdit* details_;
    QPushButton* apply_;
    QPushButton* refresh_;
    QJsonObject report_;
    LocalizedText feedback_;
    bool loading_ = false;
    bool applying_ = false;
};
}
