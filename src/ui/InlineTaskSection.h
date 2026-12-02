#pragma once
// CONTRACT owner=ui layer=ui
// invariant: editor_ identifies the only current local draft, not an accepted replacement
// forbidden: replaying a factory while the current editor exists or after the host is gone
// lifecycle: parent-owned editor and timers; accepted replacement is deferred on this host
// tests: flat_workspace_tests
// spec: docs/design/settings-information-architecture.md
#include <QWidget>
#include "UiIcons.h"
#include <QPointer>
#include <QDialog>
#include <functional>
#include "TaskEmbedding.h"
class QLabel;class QVBoxLayout;class QTimer;
namespace banapig {
class SettingsDisclosure;
class InlineTaskSection final:public QWidget,public TaskDismissHost {
    Q_OBJECT
public:
    using Factory=std::function<QDialog*()>;
    InlineTaskSection(const QString& title,const QString& tool,Factory factory,bool collapsible=false,QWidget* parent=nullptr);
    QDialog* revealEditor();
    QDialog* editor()const{return editor_.data();}
    void setSummary(const QString& value);
    void dismissEditor();
    bool handleTaskDismiss()override{dismissEditor();return true;}
private:
    void createEditor();
    void refreshSummary();
    Factory factory_;
    QPointer<QDialog> editor_;
    SettingsDisclosure* disclosure_=nullptr;
    QVBoxLayout* editorLayout_;
    QLabel* receipt_;
    QTimer* receiptTimer_;
    QString summary_;
};
}
