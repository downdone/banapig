#include "ButtonTier.h"
#include "EmptyState.h"
#include "UiTheme.h"
#include <QAbstractItemView>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>
namespace banapig {
QLabel* createEmptyState(QAbstractItemView* view,const QString& text,bool nearTop) {
    auto* label=new QLabel(text,view->viewport());label->setObjectName("emptyState");
    label->setWordWrap(true);label->setAlignment(Qt::AlignCenter);
    label->setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Maximum);
    label->setAttribute(Qt::WA_TransparentForMouseEvents);label->setTextFormat(Qt::PlainText);
    UiTheme::applyTextRole(label,UiTheme::TextRole::Body);
    auto* action=new QPushButton(view->viewport());action->setObjectName("emptyStateAction");
    WindowParts::applyButtonTier(action,WindowParts::ButtonTier::Quiet);action->setFocusPolicy(Qt::StrongFocus);action->hide();
    auto* layout=new QVBoxLayout(view->viewport());layout->setContentsMargins(0,nearTop?UiTheme::Spacing5:0,0,0);layout->setSpacing(UiTheme::Spacing2);
    if(!nearTop)layout->addStretch(1);
    layout->addWidget(label,0,Qt::AlignHCenter);layout->addWidget(action,0,Qt::AlignHCenter);layout->addStretch(1);label->hide();
    return label;
}
}
