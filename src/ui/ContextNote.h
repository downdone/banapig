#pragma once
// CONTRACT owner=ui layer=ui
// invariant: language refresh retains the help expansion and caller-owned content
// forbidden: recreating the note or changing its disclosure during retranslation
// lifecycle: widget-owned TranslationScope skips destroyed help controls
// tests: yaml_forms_tests, workflow_composition_tests
// spec: docs/adr/0095-qt-internationalization.md
#include "ButtonTier.h"
#include <QHBoxLayout>
#include <QCoreApplication>
#include "common/TranslationScope.h"
#include "UiTheme.h"
#include "UiText.h"
#include "UiIcons.h"
#include <QLabel>
#include <QVBoxLayout>
#include <QToolButton>

namespace banapig {
// Keep the decision-relevant sentence visible; longer guidance is requested explicitly.
inline QWidget* contextNote(const QString& summary,const QString& explanation) {
    auto* surface=new QWidget; surface->setObjectName("contextNote");
    auto* row=new QHBoxLayout(surface); row->setContentsMargins(0,0,0,0); row->setSpacing(UiTheme::InlineGap1);
    auto* label=new QLabel(summary); label->setObjectName("contextSummary"); label->setTextFormat(Qt::PlainText); label->setWordWrap(true); label->setProperty("secondary",true); label->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred); row->addWidget(label,1);
    auto* help=new QToolButton; help->setObjectName("contextHelp"); help->setToolButtonStyle(Qt::ToolButtonIconOnly); help->setAutoRaise(true); help->setIconSize(QSize(design::ShadowrocketStyle::icons.body,design::ShadowrocketStyle::icons.body)); help->setIcon(UiIcons::icon(UiIcons::Glyph::Info)); WindowParts::applyButtonTier(help,WindowParts::ButtonTier::Quiet); help->setFixedSize(UiTheme::MinimumTarget,UiTheme::MinimumTarget);  help->setAccessibleDescription(summary); row->addWidget(help,0,Qt::AlignTop);
    QObject::connect(UiTheme::notifier(),&UiTheme::AppearanceNotifier::changed,help,[help]{help->setIcon(UiIcons::icon(UiIcons::Glyph::Info));});
    auto* detail=new QLabel(explanation); detail->setObjectName("contextExplanation"); detail->setTextFormat(Qt::PlainText); detail->setWordWrap(true); detail->setProperty("secondary",true); detail->hide();
    auto* container=new QWidget; auto* column=new QVBoxLayout(container); column->setContentsMargins(0,0,0,0); column->addWidget(surface); column->addWidget(detail);
    help->setCheckable(true); QObject::connect(help,&QToolButton::toggled,detail,&QWidget::setVisible);
    const auto retranslate=[help]{help->setToolTip(QCoreApplication::translate("ContextNote","Usage notes"));help->setAccessibleName(QCoreApplication::translate("ContextNote","Show usage notes"));};
    auto* language=new TranslationScope(container);language->bind(help,retranslate);retranslate();
    return container;
}
inline void setContextNoteText(QWidget* note,const QString& summary,const QString& explanation){
    if(auto* label=note->findChild<QLabel*>("contextSummary"))label->setText(summary);
    if(auto* detail=note->findChild<QLabel*>("contextExplanation"))detail->setText(explanation);
    if(auto* help=note->findChild<QToolButton*>("contextHelp"))help->setAccessibleDescription(summary);
}
inline QWidget* contextNote(LocalizedText summary,LocalizedText explanation){
    auto* note=contextNote(QString(),QString());
    UiText::set(note->findChild<QLabel*>("contextSummary"),"text",summary);
    UiText::set(note->findChild<QLabel*>("contextExplanation"),"text",std::move(explanation));
    UiText::set(note->findChild<QToolButton*>("contextHelp"),"accessibleDescription",std::move(summary));
    return note;
}
}
