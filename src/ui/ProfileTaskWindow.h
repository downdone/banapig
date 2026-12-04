#pragma once
// CONTRACT owner=ui layer=ui
// invariant: one object task retains its draft and nested tasks share the same guarded host
// forbidden: submitting business changes or bypassing pending and discard guards
// lifecycle: main-window owned; asynchronous modal window; focus restored on destruction
// tests: ui_components, subscription_cards_ui
// spec: docs/adr/0085-independent-profile-task-windows.md
#include <QDialog>
#include <QPointer>
#include "TaskWindowSpec.h"
namespace banapig {
class TaskWorkspace;
class ProfileTaskWindow final : public QDialog {
    Q_OBJECT
public:
    explicit ProfileTaskWindow(QWidget* parent,TaskWindowKind kind=TaskWindowKind::Form);
    TaskWorkspace* workspace() const { return workspace_; }
    void reject() override;
protected:
    bool eventFilter(QObject*,QEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    void showEvent(QShowEvent*) override;
    void resizeEvent(QResizeEvent*) override;
private:
    TaskWorkspace* workspace_;
    TaskWindowKind windowKind_;
    QPointer<QWidget> returnFocus_;
    QPointer<QWidget> rootContent_;
    bool focusPlaced_=false;
    bool sizingContent_=false,userSized_=false;
    bool contentSizingScheduled_=false;
    QSize automaticSize_;
};
}
