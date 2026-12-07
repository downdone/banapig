#include "UiText.h"
#include <QCoreApplication>
#include "WindowControls.h"
#include "UiTheme.h"
#include "UiIcons.h"
#include <QEvent>
#include <QHBoxLayout>
#include <QToolButton>
namespace banapig {
WindowControls::WindowControls(QWidget* window,QWidget* parent,WindowControlRole role):QWidget(parent),window_(window) {
    setObjectName("windowControls"); UiText::set(this,"accessibleName",localized("WindowControls","Window controls"));
    auto* row=new QHBoxLayout(this); row->setContentsMargins(0,0,0,0); row->setSpacing(0);
    const auto make=[this,row](const char* name,const LocalizedText& description) {
        auto* button=new QToolButton(this); button->setObjectName(name);
        button->setProperty("windowChromeButton",true); UiText::set(button,"accessibleName",description); UiText::set(button,"toolTip",description);
        button->setFixedSize(UiTheme::MinimumTarget,UiTheme::MinimumTarget);
        button->setIconSize(QSize(design::ShadowrocketStyle::icons.nav,design::ShadowrocketStyle::icons.nav));
        button->setFocusPolicy(Qt::StrongFocus); button->installEventFilter(this); row->addWidget(button); return button;
    };
    minimize_=make("windowMinimize",localized("WindowControls","Minimize")); maximize_=make("windowMaximize",localized("WindowControls","Maximize")); close_=make("windowClose",localized("WindowControls","Close window"));
    minimize_->setVisible(role==WindowControlRole::Main);maximize_->setVisible(role!=WindowControlRole::CompactTask);
    close_->setProperty("destructiveChrome",true);
    connect(minimize_,&QToolButton::clicked,this,[this] { if (window_) window_->showMinimized(); });
    connect(maximize_,&QToolButton::clicked,this,[this] { if (window_) window_->isMaximized()?window_->showNormal():window_->showMaximized(); });
    connect(close_,&QToolButton::clicked,this,[this] { if (window_) window_->close(); });
    if (window_) window_->installEventFilter(this);
    connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,this,&WindowControls::refresh);
    refresh();
}
void WindowControls::refresh() {
    using G=UiIcons::Glyph;
    const auto icon=[&](QToolButton* button,G glyph) {
        const bool hovered=button->property("chromeHovered").toBool();
        button->setIcon(UiIcons::icon(glyph,hovered?(button==close_?UiTheme::OnPrimary:UiTheme::Ink):UiTheme::Secondary));
    };
    icon(minimize_,G::WindowMinimize); icon(maximize_,window_&&window_->isMaximized()?G::WindowRestore:G::WindowMaximize); icon(close_,G::Close);
    const auto action=window_&&window_->isMaximized()?localized("WindowControls","Restore window"):localized("WindowControls","Maximize");
    UiText::set(maximize_,"accessibleName",action); UiText::set(maximize_,"toolTip",action);
}
bool WindowControls::eventFilter(QObject* watched,QEvent* event) {
    if (watched==window_ && event->type()==QEvent::WindowStateChange) refresh();
    if (watched==minimize_||watched==maximize_||watched==close_) {
        if (event->type()==QEvent::Enter||event->type()==QEvent::Leave) {
            watched->setProperty("chromeHovered",event->type()==QEvent::Enter); refresh();
        }
    }
    return QWidget::eventFilter(watched,event);
}
}
