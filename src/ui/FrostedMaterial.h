#pragma once
#include <QWidget>
class QPainter;class QRectF;
namespace banapig::FrostedMaterial {
// One bounded, cached color plane; never captures the desktop or blurs foreground text.
void paint(QPainter&,const QRectF&,int radius,bool sidebar=false);
int cachedBytes();
class Surface final:public QWidget {
public:using QWidget::QWidget;
protected:void paintEvent(QPaintEvent*)override;
};
}
