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
    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int width) const override;
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;
signals:
    void columnsChanged();
protected:
    void resizeEvent(QResizeEvent*) override;
private:
    QBoxLayout* columns_;
};
}
