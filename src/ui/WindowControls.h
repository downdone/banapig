#pragma once
#include <QWidget>
#include <QPointer>
class QToolButton;
namespace banapig {
// Window operations only; closing is delegated to the window's existing lifecycle.
class WindowControls final : public QWidget {
public:
    explicit WindowControls(QWidget* window,QWidget* parent=nullptr);
protected:
    bool eventFilter(QObject*,QEvent*) override;
private:
    void refresh();
    QPointer<QWidget> window_;
    QToolButton *minimize_,*maximize_,*close_;
};
}
