#pragma once
#include <QStackedWidget>
#include <QLayout>
#include <QResizeEvent>
namespace banapig {
// Hidden source forms must not dictate the current source's height.
class ImportSourceStack final : public QStackedWidget {
public:
    ImportSourceStack() { connect(this,&QStackedWidget::currentChanged,this,[this] { fitCurrent(); }); }
    void fitCurrent() {
        for (int i=0;i<count();++i) widget(i)->setSizePolicy(QSizePolicy::Ignored,i==currentIndex()?QSizePolicy::Preferred:QSizePolicy::Ignored);
        if(const auto* page=currentWidget()) {
            const auto* content=page->layout();
            // QWidgetItem asks QStackedLayout directly, so virtual size hints alone cannot exclude hidden pages.
            const int height=content&&content->hasHeightForWidth()?content->totalHeightForWidth(qMax(1,width())):page->sizeHint().height();
            setFixedHeight(qMax(0,height));
        }
        updateGeometry();
    }
    QSize sizeHint() const override { return sourceSize(false); }
    QSize minimumSizeHint() const override { return sourceSize(true); }
protected:
    void resizeEvent(QResizeEvent* event) override { QStackedWidget::resizeEvent(event);fitCurrent(); }
private:
    QSize sourceSize(bool minimum) const {
        const auto* page=currentWidget(); const auto content=page?(minimum?page->minimumSizeHint():page->sizeHint()):QSize();
        return content.expandedTo(QSize(0,0));
    }
};
}
