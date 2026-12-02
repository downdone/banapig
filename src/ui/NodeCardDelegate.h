#pragma once
#include "UiTheme.h"
#include "UiIcons.h"
#include "NodeNameDelegate.h"
#include "SelectionAccent.h"

namespace banapig::WindowParts {
class NodeCardDelegate final : public NodeNameDelegate {
public:
    using NodeNameDelegate::NodeNameDelegate;
    static QRect infoRect(const QRect& card) { return {card.right()-30,card.center().y()-13,26,26}; }
    static QRect delayRect(const QRect& card,const QFont& font,const QString& value) {
        return nodeDelayRect(card.adjusted(0,0,-32,0),font,value);
    }
    QSize sizeHint(const QStyleOptionViewItem&,const QModelIndex&) const override { const auto* view=qobject_cast<QListView*>(parent()); return view?view->gridSize():QSize(300,UiTheme::NodeCardHeight); }
    void paint(QPainter* p,const QStyleOptionViewItem& option,const QModelIndex& index) const override {
        p->save(); p->setRenderHint(QPainter::Antialiasing); const auto rect=option.rect.adjusted(3,3,-5,-5); const bool selected=option.state.testFlag(QStyle::State_Selected); const bool current=index.data(Qt::FontRole).value<QFont>().bold();
        const bool hover=option.state.testFlag(QStyle::State_MouseOver);
        p->setPen(QPen(QColor(UiTheme::Separator),UiTheme::BorderStroke)); p->setBrush(QColor(hover&&!selected&&!current?UiTheme::Hover:UiTheme::Surface)); p->drawRoundedRect(rect,UiTheme::ControlRadius,UiTheme::ControlRadius);
        paintSelectionAccent(*p,QRectF(rect),selected||current);
        nodeIcon(index).paint(p,QRect(rect.left()+14,rect.center().y()-9,24,18)); auto font=option.font; font.setWeight(QFont::Normal); const auto delay=index.siblingAtColumn(2); const auto value=delay.data().toString(); const auto hit=delayRect(rect,font,value);
        const auto name=index.data(Qt::UserRole).toString(); const auto* view=qobject_cast<QListView*>(parent());
        if (view && view->property("nodeTestEnabled").toBool() && view->property("nodeDelayHover").toString()==name) { p->setPen(Qt::NoPen); p->setBrush(QColor(UiTheme::Selection)); p->drawRoundedRect(hit,UiTheme::SmallRadius,UiTheme::SmallRadius); }
        const bool group=index.siblingAtColumn(1).data().toString()=="策略组 ›";
        const auto protocol=group?QStringLiteral("策略组 ›"):index.siblingAtColumn(1).data().toString();
        const auto caption=UiTheme::rowCaptionFont(option.font);
        const int titleHeight=QFontMetrics(font).height(),captionHeight=QFontMetrics(caption).height();
        const int textTop=rect.center().y()-(titleHeight+captionHeight+2)/2;
        const int textWidth=qMax(0,hit.left()-rect.left()-57);
        const QRect titleRect(rect.left()+48,textTop,textWidth,titleHeight);
        const QRect captionRect(rect.left()+48,textTop+titleHeight+2,textWidth,captionHeight);
        font.setWeight(current ? UiTheme::EmphasisWeight : QFont::Normal); p->setFont(font); p->setPen(QColor(UiTheme::Ink));
        p->drawText(titleRect,Qt::AlignLeft|Qt::AlignVCenter,QFontMetrics(font).elidedText((index.data(Qt::UserRole+8).toBool()?QString("★ "):QString())+name,Qt::ElideRight,textWidth));
        p->setFont(caption); p->setPen(QColor(UiTheme::Secondary));
        p->drawText(captionRect,Qt::AlignLeft|Qt::AlignVCenter,QFontMetrics(caption).elidedText(protocol,Qt::ElideRight,textWidth));
        font.setWeight(QFont::Normal); p->setFont(font); const auto brush=delay.data(Qt::ForegroundRole).value<QBrush>(); p->setPen(brush.style()==Qt::NoBrush?QColor(UiTheme::Secondary):brush.color()); p->drawText(hit.adjusted(4,0,-5,0),Qt::AlignRight | Qt::AlignVCenter,value);
        UiIcons::icon(UiIcons::Glyph::Info,UiTheme::Secondary).paint(p,infoRect(rect).adjusted(4,4,-4,-4));
        if (option.state.testFlag(QStyle::State_HasFocus) && view && view->property("keyboardFocus").toBool()) { p->setPen(QPen(QColor(UiTheme::Focus),UiTheme::EmphasisStroke)); p->setBrush(Qt::NoBrush); p->drawRoundedRect(rect.adjusted(2,2,-2,-2),UiTheme::nestedRadius(UiTheme::ControlRadius,UiTheme::SpacingHairline),UiTheme::nestedRadius(UiTheme::ControlRadius,UiTheme::SpacingHairline)); } p->restore();
    }
};
}
