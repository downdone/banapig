#include <QCoreApplication>
#include "OverviewAccessCard.h"
#include "DashboardCardButton.h"
#include "UiTheme.h"
#include "UiIcons.h"
#include "WindowUiFactories.h"
#include <QVBoxLayout>
#include <QLabel>
namespace banapig {
OverviewAccessCard::OverviewAccessCard(QString id,QString name,std::function<void()> clicked,QWidget* parent):QWidget(parent),id_(std::move(id)),name_(std::move(name)){
    setObjectName("overviewAccessCard_"+id_);
    auto* outer=new QVBoxLayout(this);outer->setContentsMargins(0,0,0,0);
    button_=new WindowParts::DashboardCardButton;button_->setObjectName("overviewAccessTarget_"+id_);button_->setAutoDefault(false);
    WindowParts::applyButtonTier(button_,WindowParts::ButtonTier::Secondary);outer->addWidget(button_);
    auto* body=new QBoxLayout(QBoxLayout::TopToBottom,button_);body_=body;body->setContentsMargins(UiTheme::Spacing1,UiTheme::Spacing1,UiTheme::Spacing1,UiTheme::Spacing1);body->setSpacing(UiTheme::Spacing1);
    logo_=new QLabel;logo_->setAlignment(Qt::AlignCenter);logo_->setAttribute(Qt::WA_TransparentForMouseEvents);body->addWidget(logo_);
    value_=new QLabel;value_->setObjectName("overviewAccessDelay_"+id_);value_->setTextFormat(Qt::PlainText);value_->setAlignment(Qt::AlignCenter);value_->setAttribute(Qt::WA_TransparentForMouseEvents);value_->setProperty("cardState",true);UiTheme::applyTextRole(value_,UiTheme::TextRole::Caption);body->addWidget(value_);
    const auto redraw=[this]{const int icon=design::ShadowrocketStyle::icons.nav;logo_->setPixmap(UiIcons::service(id_).pixmap(icon,icon));setCompact(compact_);};
    connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,this,redraw);redraw();
    connect(button_,&QPushButton::clicked,this,std::move(clicked));present("—",{},true);
}
void OverviewAccessCard::setCompact(bool enabled){
    compact_=enabled;body_->setDirection(enabled?QBoxLayout::LeftToRight:QBoxLayout::TopToBottom);
    const int icon=design::ShadowrocketStyle::icons.nav;
    const QFontMetrics caption(UiTheme::textFont(UiTheme::TextRole::Caption));
    setMinimumWidth(caption.horizontalAdvance("9999 ms")+(enabled?icon+UiTheme::Spacing1*3:UiTheme::Spacing3*2));
    setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
    button_->setFixedHeight(enabled?UiTheme::controlHeight():qMax(UiTheme::controlHeight(),icon+caption.height()+UiTheme::Spacing2*3));
}
void OverviewAccessCard::present(const QString& text,const QString& tone,bool enabled){
    value_->setText(text);button_->setEnabled(enabled);button_->setToolTip(name_+" · "+text+(tone=="error"?QCoreApplication::translate("OverviewAccessCard","\nClick for recovery options"):QCoreApplication::translate("OverviewAccessCard","\nClick to test")));button_->setAccessibleName(name_+" · "+text);
    if(value_->property("tone").toString()!=tone){value_->setProperty("tone",tone);value_->setProperty("secondary",tone.isEmpty());value_->style()->unpolish(value_);value_->style()->polish(value_);}
}
}
