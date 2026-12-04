#pragma once
// CONTRACT owner=ui layer=ui
// invariant: current node and delay share Controller identity; refresh never starts a probe
// forbidden: using another node result or cancelling a task started elsewhere
// lifecycle: Controller owns network tasks; this row owns only its transient request origin
// tests: overview_readonly_tests, appearance_tests
// spec: docs/adr/0093-overview-quick-controls.md
#include <QWidget>
class QLabel;
class QPushButton;
namespace banapig {
class AppController;
class ElidedLabel;
class OverviewNodeSummary final:public QWidget {
public:
    explicit OverviewNodeSummary(AppController* controller,QWidget* parent=nullptr);
private:
    void refresh();
    AppController* controller_;
    QLabel* latency_;
    ElidedLabel* node_;
    QPushButton* test_;
    QString requestedNode_;
};
}
