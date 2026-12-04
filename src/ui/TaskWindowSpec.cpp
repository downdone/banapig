#include "TaskWindowSpec.h"
#include "UiTheme.h"
#include <QLayout>
#include <QScrollArea>
namespace banapig {
QPoint taskWindowPosition(const QSize& frame,const QRect& available,const QPoint& preferred) {
    return {qBound(available.left(),preferred.x(),qMax(available.left(),available.right()-frame.width()+1)),
        qBound(available.top(),preferred.y(),qMax(available.top(),available.bottom()-frame.height()+1))};
}
TaskWindowSize taskWindowSize(TaskWindowKind kind,const QSize& available,int fontLineHeight,int naturalContentHeight) {
    using namespace design::ShadowrocketStyle;
    const auto spec=kind==TaskWindowKind::Message?messageWindow:kind==TaskWindowKind::ListEditor?listEditorWindow:kind==TaskWindowKind::TextEditor?textEditorWindow:kind==TaskWindowKind::Selection?selectionWindow:formWindow;
    const QSize limit(qMax(UiTheme::MinimumTarget,available.width()-UiTheme::Spacing6),qMax(UiTheme::MinimumTarget,available.height()-UiTheme::Spacing6));
    const int header=qMax(taskWindowHeader,fontLineHeight+UiTheme::Spacing2);
    const int body=qMax(spec.bodyHeight,fontLineHeight*(kind==TaskWindowKind::Message?6:10));
    const int maximumHeight=body+header+UiTheme::ControlHeight+UiTheme::Spacing6;
    const bool natural=(kind==TaskWindowKind::Form||kind==TaskWindowKind::Message||kind==TaskWindowKind::Selection)&&naturalContentHeight>=0;
    // Finite tasks fit known content; the role body budget is an initial size, not a clipping cap.
    const int height=natural?qMax(header+UiTheme::ControlHeight*3,naturalContentHeight+header+UiTheme::Spacing5):maximumHeight;
    const QSize desired(qMin(spec.width,spec.maximumWidth),height);
    return {desired.boundedTo(limit),QSize(spec.minimumWidth,header+UiTheme::ControlHeight*3).boundedTo(limit)};
}
int taskContentHeight(QWidget* editor,int contentWidth) {
    auto* layout=editor->layout();if(!layout)return -1;
    layout->activate();
    int height=layout->hasHeightForWidth()?layout->totalHeightForWidth(contentWidth):layout->sizeHint().height();
    for(auto* scroll:editor->findChildren<QScrollArea*>()) {
        if(!scroll->widget()||!scroll->isVisibleTo(editor))continue;
        bool nested=false;for(auto* ancestor=scroll->parentWidget();ancestor&&ancestor!=editor;ancestor=ancestor->parentWidget())
            if(qobject_cast<QScrollArea*>(ancestor)){nested=true;break;}
        if(nested)continue;
        auto* body=scroll->widget();auto* bodyLayout=body->layout();if(bodyLayout)bodyLayout->activate();
        const auto margins=layout->contentsMargins();
        const int width=qMax(UiTheme::MinimumTarget,contentWidth-margins.left()-margins.right()-scroll->frameWidth()*2);
        const int bodyHeight=bodyLayout&&bodyLayout->hasHeightForWidth()?bodyLayout->totalHeightForWidth(width):body->sizeHint().height();
        // QScrollArea默认hint只是视口占位，不代表内部表单；正文只计一次，长内容仍受角色预算限制。
        height+=qMax(0,bodyHeight+scroll->frameWidth()*2-scroll->sizeHint().height());
    }
    return height;
}
QString taskWindowHeading(const QString& task,const QString& context) {
    if(context.isEmpty()||task==context)return task;
    if(task.isEmpty())return context;
    return task+QStringLiteral(" · ")+context;
}
}
