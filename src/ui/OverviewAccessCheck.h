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
class QVBoxLayout;

namespace banapig {
namespace design {struct OverviewLayout;}
class AppController;
class OverviewTargetGrid;
class OverviewAccessCard;
class OverviewAccessCheck final:public QWidget {
public:
    OverviewAccessCheck(AppController* controller,std::function<void()> enableProxy,std::function<void()> chooseNode,std::function<void()> allWebsites,QWidget* parent=nullptr);
    void setShortScreen(bool enabled);
    void setLayoutDensity(const design::OverviewLayout& density);
private:
    void paginate();
    void rebuildTargets();
    void refresh();
    AppController* controller_;
    OverviewTargetGrid* targets_;QVBoxLayout* body_;
    QList<QPair<QString,OverviewAccessCard*>> cards_;
    QString selected_;
    QWidget* pageTools_;QLabel* pageCount_;int pageSize_=24,pageIndex_=0;
    QPushButton* all_;
    std::function<void()> enableProxy_,chooseNode_;
};
}
