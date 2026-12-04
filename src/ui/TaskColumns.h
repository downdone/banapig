#pragma once
#include <QWidget>
class QBoxLayout;
namespace banapig {
// Two related task regions share a responsive composition, never independent page breakpoints.
class TaskColumns final : public QWidget {
    Q_OBJECT
public:
    TaskColumns(QWidget* first,QWidget* second,QWidget* parent=nullptr);
    bool sideBySide() const;
signals:
    void columnsChanged();
protected:
    void resizeEvent(QResizeEvent*) override;
private:
    QBoxLayout* columns_;
};
}
