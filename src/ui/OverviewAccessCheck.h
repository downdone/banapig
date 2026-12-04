#pragma once
// CONTRACT owner=ui layer=ui
// invariant: homepage reports explicit computer-path evidence, never a selected-node test as browser access
// forbidden: implicit checks, OS writes, raw transport errors or duplicated network state
// lifecycle: Controller owns sessions; this container only renders snapshots and routes explicit actions
// tests: access_check_tests, appearance_tests
// spec: docs/adr/0093-overview-quick-controls.md
#include <QWidget>
#include <functional>
class QLabel;
class QPushButton;
class QHBoxLayout;
namespace banapig {
class AppController;
class OverviewAccessCheck final:public QWidget {
public:
    OverviewAccessCheck(AppController* controller,std::function<void()> enableProxy,std::function<void()> chooseNode,std::function<void()> allWebsites,QWidget* parent=nullptr);
private:
    void rebuildTargets();
    void refresh();
    AppController* controller_;
    QHBoxLayout* targets_;
    QLabel* result_;
    QPushButton* cancel_;
    QPushButton* recover_;
    QPushButton* retry_;
    std::function<void()> enableProxy_,chooseNode_;
};
}
