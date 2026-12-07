#pragma once
// CONTRACT owner=ui layer=ui
// invariant: closing a focused child task never folds or destroys an outer inline draft
// forbidden: bypassing child draft or in-flight guards during rejection or replacement
// lifecycle: window-owned entries; QWidget parents and QPointers bound callbacks to UI lifetime
// tests: flat_workspace_tests
// spec: docs/design/settings-information-architecture.md
#include <QWidget>
#include <QPointer>
#include <QList>
#include <functional>
#include "TaskEmbedding.h"
#include "domain/LocalizedText.h"
class QTabBar; class QStackedWidget; class QLabel; class QPushButton; class QDialog; class QHBoxLayout; class QShortcut;
namespace banapig {
// 滚动所有权契约（P4.1）：编辑器自管滚动必须在构造时显式声明，任务工作区不再外包
// 一层 taskScroll；未声明的编辑器由工作区提供唯一外层滚动源。禁止“外层滚动 + 编辑器
// 内部再滚动”的双源，也禁止用 240/360/112/130 之类的固定像素上限代替可用高度。
namespace TaskScrolling {
inline constexpr const char* OwnerProperty = "editorOwnsScrolling";
void declareEditorOwnsScrolling(QWidget* editor);
bool editorOwnsScrolling(const QWidget* editor);
}
// One bounded edit workspace in the main content area. Tabs retain their drafts.
class TaskWorkspace final : public QWidget,public TaskDismissHost {
    Q_OBJECT
public:
    bool handleTaskDismiss()override{return false;}
    struct Task { QString key, title; std::function<void()> open; };
    explicit TaskWorkspace(QWidget* parent=nullptr);
    void setDedicatedWindow(QWidget* window,bool compact=false);
    ~TaskWorkspace() override;
    bool configure(const QString& context, const QString& title, const QList<Task>& tasks,
                   std::function<void()> back);
    bool configure(const QString& context,LocalizedText title,const QList<Task>& tasks,std::function<void()> back);
    QWidget* editor(const QString& key) const;
    bool reveal(QWidget* editor);
    void mount(QWidget* editor, const QString& key={}, const QString& title={});
    void select(const QString& key);
    QString context() const { return context_; }
    bool creating() const { return !creatingKey_.isEmpty(); }
    bool canReplace();
    bool canClose(QWidget* editor);
    void clear();
    void note(const QString& text);
    void note(LocalizedText text);
    std::function<void()> requested;
signals:
    void rootContentMounted(QWidget* editor);
private:
    struct Entry { Task task; QPointer<QWidget> editor, surface, owner; };
    void activate(int index);
    void updateHeading(const QString& taskTitle);
    void removeEditor(const QString& key);
    int indexOf(const QString& key) const;
    QString context_, contextTitle_, creatingKey_;
    LocalizedText contextHeading_;
    QList<Entry> entries_;
    QTabBar* tabs_;
    QStackedWidget* panels_;
    QLabel *title_, *hint_;
    QPushButton* back_;
    QShortcut* backShortcut_ = nullptr;
    QHBoxLayout* header_;
    std::function<void()> backAction_;
    bool clearing_=false;
};
void presentTaskDialog(QDialog* dialog);
}
