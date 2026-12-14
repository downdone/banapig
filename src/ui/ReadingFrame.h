#pragma once
#include <QWidget>
namespace banapig {
// A readable page fills available width up to its semantic ceiling; centering never shrinks it to sizeHint.
class ReadingFrame final:public QWidget {
public:
    ReadingFrame(QWidget* content,int maximumWidth,QWidget* parent=nullptr);
    void setReadingWidth(int maximumWidth);
    QSize minimumSizeHint()const override;
protected:
    void resizeEvent(QResizeEvent* event)override;
private:
    void layoutContent();
    QWidget* content_;int maximumWidth_;
};
}
