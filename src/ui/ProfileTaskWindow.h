#pragma once
// CONTRACT owner=ui layer=ui
// invariant: one object task retains its draft and nested tasks share the same guarded host
// forbidden: submitting business changes or bypassing pending and discard guards
// lifecycle: main-window owned; asynchronous modal window; focus restored on destruction
// tests: ui_components, subscription_cards_ui
// spec: docs/adr/0085-independent-profile-task-windows.md
#include <QDialog>
#include <QPointer>
namespace banapig {
class TaskWorkspace;
class ProfileTaskWindow final : public QDialog {
    Q_OBJECT
public:
    explicit ProfileTaskWindow(QWidget* parent);
    TaskWorkspace* workspace() const { return workspace_; }
    void reject() override;
protected:
    bool eventFilter(QObject*,QEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    void showEvent(QShowEvent*) override;
private:
    TaskWorkspace* workspace_;
    QPointer<QWidget> returnFocus_;
    bool focusPlaced_=false;
};
}
