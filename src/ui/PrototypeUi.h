#pragma once
#include "ActionRow.h"
#include "UiTheme.h"
#include "UiIcons.h"
#include "ElidedLabel.h"
#include "UiHairline.h"
#include <QPushButton>
#include <QLabel>
#include <QFrame>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QEvent>
#include <QPainter>
#include <QPainterPath>

namespace banapig::PrototypeUi {

inline QVBoxLayout* group(QVBoxLayout* page,const QString& title={}) {
    if (!title.isEmpty()) { page->addSpacing(2); auto* label=new QLabel(title); label->setObjectName("prototypeSection");UiTheme::applyTextRole(label,UiTheme::TextRole::Section); label->setProperty("secondary",true); page->addWidget(label); }
    auto* frame=new QFrame; frame->setObjectName("prototypeGroup"); frame->setProperty("settingSection",title); auto* rows=new QVBoxLayout(frame);
    rows->setContentsMargins(0,0,0,0); rows->setSpacing(0); page->addWidget(frame); return rows;
}
inline ActionRow* row(QVBoxLayout* rows,const QString& name,const QString& title,UiIcons::Glyph glyph,const QString& value={},const QString& subtitle={}) {
    if (rows->count()) if (auto* previous=rows->itemAt(rows->count()-1)->widget()) previous->setProperty("lastRow",false);
    auto* result=new ActionRow(title,glyph,value,subtitle); result->setObjectName(name); result->setProperty("firstRow",rows->count()==0); result->setProperty("lastRow",true); rows->addWidget(result); return result;
}
inline QPushButton* back(QVBoxLayout* page,const QString& name,const QString& text) {
    auto* button=new QPushButton(text);button->setIcon(UiIcons::icon(UiIcons::Glyph::ChevronLeft)); button->setObjectName(name); button->setProperty("backLink",true);
    page->addWidget(button,0,Qt::AlignLeft); return button;
}
}
