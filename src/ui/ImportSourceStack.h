#pragma once
#include <QStackedWidget>
namespace banapig {
// Hidden source forms must not dictate the current source's height.
class ImportSourceStack final : public QStackedWidget {
public:
    ImportSourceStack() { connect(this,&QStackedWidget::currentChanged,this,[this] { fitCurrent(); }); }
    void fitCurrent() {
        for (int i=0;i<count();++i) widget(i)->setSizePolicy(QSizePolicy::Ignored,i==currentIndex()?QSizePolicy::Preferred:QSizePolicy::Ignored);
        updateGeometry();
    }
    QSize sizeHint() const override { return sourceSize(false); }
    QSize minimumSizeHint() const override { return sourceSize(true); }
private:
    QSize sourceSize(bool minimum) const {
        const auto* page=currentWidget(); const auto content=page?(minimum?page->minimumSizeHint():page->sizeHint()):QSize();
        return content.expandedTo(QSize(0,0));
    }
};
}
