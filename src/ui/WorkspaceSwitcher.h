#pragma once
#include <QWidget>
#include <QString>
#include <array>
class QToolButton;
class QBoxLayout;
namespace banapig {
enum class WorkspaceTone { Idle, Ready, Busy, Error };
struct WorkspaceActivity { QString text; WorkspaceTone tone=WorkspaceTone::Idle; };
// The switcher owns selection rendering, keyboard traversal and both child choices.
// Callers supply observed read-only activity and handle navigation commands.
class WorkspaceSwitcher final : public QWidget {
public:
    explicit WorkspaceSwitcher(QWidget* parent=nullptr);
    QToolButton* choice(int index) const;
    void setCollapsed(bool collapsed);
    void setState(int index,bool active,const std::array<WorkspaceActivity,2>& activity);
protected:
    void paintEvent(QPaintEvent*) override;
    void changeEvent(QEvent*) override;
private:
    QBoxLayout* segments_;
    std::array<QToolButton*,2> choices_{};
    std::array<WorkspaceActivity,2> activity_{};
    int selected_=0;
    bool collapsed_=false, active_=false;
};
}
