#pragma once
#include "UiTheme.h"
#include <QWidget>
#include <QVariant>
namespace banapig {
// Standard Qt controls share UiTheme/QSS. This helper only assigns semantic width roles.
enum class FieldWidth { Short, Medium, Expanding };
inline void applyFieldWidth(QWidget* field,FieldWidth role) {
    if(field->property("_fieldSizing").toBool())return;
    field->setProperty("_fieldSizing",true);field->setProperty("_fieldWidthRole",int(role));
    field->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
    const auto base=role==FieldWidth::Short?design::ShadowrocketStyle::shortFieldWidth:
        role==FieldWidth::Medium?design::ShadowrocketStyle::mediumFieldWidth:QWIDGETSIZE_MAX;
    const auto width=role==FieldWidth::Expanding?QWIDGETSIZE_MAX:qRound(base*UiTheme::textScale()/100.0);
    field->setMaximumWidth(qMax(width,field->minimumSizeHint().width()));
    field->setProperty("_fieldSizing",false);
}
}
