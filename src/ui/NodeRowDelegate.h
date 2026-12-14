#include <QCoreApplication>
#pragma once
#include "UiTheme.h"
#include "UiIcons.h"
#include "NodePresentation.h"
#include "NodeRowModel.h"
#include "UiHairline.h"

namespace banapig {
// The roomy layout stacks metadata. Other densities share a single baseline.
class NodeRowDelegate final : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex&) const override {
        const int title=QFontMetrics(option.font).height();
        const int caption=QFontMetrics(UiTheme::rowCaptionFont(option.font)).height();
        const int gap=UiTheme::densitySpacing().rowGap;
        if (stacked()) return {10,qMax(UiTheme::NodeRowHeight+gap,title+caption+gap)};
        return {10,qMax(UiTheme::TableRow+gap-UiTheme::SpacingLineTight,qMax(title,caption)+UiTheme::Spacing1)};
    }
    static bool stacked() { return UiTheme::densitySpacing().rowGap>UiTheme::Spacing1; }
    static QRect contentRect(QRect row) { return row; }
    static QRect infoRect(const QRect& row) { return {contentRect(row).right()-38,row.top()+(row.height()-qMin(row.height(),UiTheme::MinimumTarget))/2,UiTheme::MinimumTarget,qMin(row.height(),UiTheme::MinimumTarget)}; }
    static QRect delayRect(const QRect& row) { return {contentRect(row).right()-108,row.top()+3,62,row.height()-6}; }
    void paint(QPainter* p, const QStyleOptionViewItem& option, const QModelIndex& index) const override {
        p->save(); p->setRenderHint(QPainter::Antialiasing);
        const QRect rect=option.rect;
        if (index.data(NodeRowModel::RowKind).toInt()==0) { paintHeader(p,option,index); p->restore(); return; }
        const bool current=index.data(NodeRowModel::IsCurrent).toBool();
        const bool hovered=option.state.testFlag(QStyle::State_MouseOver);
        const bool highlighted=option.state.testFlag(QStyle::State_Selected);
        if (hovered || highlighted) p->fillRect(rect,QColor(highlighted?UiTheme::Selection:UiTheme::Hover));
        UiHairline::bottom(p,rect,46,QColor(UiTheme::Separator));
        const int icon=design::ShadowrocketStyle::icons.nav;
        const QRect badge(rect.left()+(46-icon)/2,rect.center().y()-icon/2,icon,icon);
        const auto name=index.data(Qt::DisplayRole).toString();
        NodePresentation::icon(name,index.data(NodeRowModel::IsNestedGroup).toBool()).paint(p,badge);
        auto small=UiTheme::rowCaptionFont(option.font);
        const auto latency=index.data(NodeRowModel::LatencyText).toString();
        auto color=QColor(UiTheme::Secondary);
        bool numeric=false; const int ms=latency.section(' ',0,0).toInt(&numeric);
        if (numeric) color=QColor(ms<=300?UiTheme::Success:UiTheme::Warning);
        if (index.data(NodeRowModel::DelayFailed).toBool()) color=QColor(UiTheme::Error);
        if (const auto* view=qobject_cast<const QListView*>(option.widget); view&&view->property("nodeTestEnabled").toBool()&&view->property("nodeDelayHover").toString()==name) {
            p->setPen(Qt::NoPen); p->setBrush(QColor(UiTheme::Control)); p->drawRoundedRect(delayRect(rect),UiTheme::ControlRadius,UiTheme::ControlRadius);
        }
        p->setFont(small); p->setPen(color);
        p->drawText(delayRect(rect).adjusted(3,0,-3,0),Qt::AlignRight|Qt::AlignVCenter,latency.isEmpty()?QStringLiteral("—"):latency);
        // The independent details action must be discoverable without hover.
        UiIcons::icon(UiIcons::Glyph::Info,UiTheme::Brand).paint(p,glyphRect(rect));
        const int left=rect.left()+46, width=qMax(0,delayRect(rect).left()-left-(current?30:8));
        auto title=option.font; title.setWeight(current ? UiTheme::EmphasisWeight : QFont::Normal); p->setFont(title); p->setPen(QColor(UiTheme::Ink));
        const auto sub=index.data(NodeRowModel::IsAutoGroup).toBool()?localized("Nodes","Automatic routing · manual switching unavailable").render():index.data(NodeRowModel::Subtitle).toString();
        drawPair(p,rect,left,width,title,small,name,sub,current);
        if (option.state.testFlag(QStyle::State_HasFocus)&&option.widget&&option.widget->property("keyboardFocus").toBool()) { p->setPen(QPen(QColor(UiTheme::Focus),UiTheme::EmphasisStroke)); p->setBrush(Qt::NoBrush); p->drawRoundedRect(rect.adjusted(1,1,-1,-1),UiTheme::nestedRadius(UiTheme::ControlRadius,UiTheme::SpacingLineTight),UiTheme::nestedRadius(UiTheme::ControlRadius,UiTheme::SpacingLineTight)); }
        p->restore();
    }
private:
    static QRect glyphRect(const QRect& row) {
        const int side=design::ShadowrocketStyle::icons.nav;
        QRect icon(0,0,side,side);
        icon.moveCenter(infoRect(row).center());
        return icon;
    }
    static void drawPair(QPainter* p,const QRect& row,int left,int width,const QFont& title,const QFont& caption,
                         const QString& name,const QString& detail,bool checked) {
        const QFontMetrics main(title),sub(caption);
        const bool two=stacked();
        const int gap=UiTheme::Spacing2;
        const int reserve=two||detail.isEmpty()?0:qMin(width/3,sub.horizontalAdvance(detail)+gap);
        const auto visible=main.elidedText(name,Qt::ElideRight,qMax(0,width-reserve));
        const int end=left+main.horizontalAdvance(visible);
        const int top=row.top()+(row.height()-main.height()-(two?sub.height():0))/2;
        p->setFont(title);
        p->setPen(QColor(UiTheme::Ink));
        p->drawText(left,top+main.ascent(),visible);
        const int mark=design::ShadowrocketStyle::icons.body;
        if (checked) UiIcons::icon(UiIcons::Glyph::Check,UiTheme::Brand).paint(p,
            QRect(end+UiTheme::Spacing1,top+(main.height()-mark)/2,mark,mark));
        const int x=two?left:end+gap+(checked?mark+UiTheme::Spacing1:0);
        const int room=two?width:qMax(0,left+width-end-gap);
        p->setFont(caption);
        p->setPen(QColor(UiTheme::Secondary));
        p->drawText(x,top+main.height()+(two?sub.ascent():-main.descent()),sub.elidedText(detail,Qt::ElideRight,room));
    }
    static void paintHeader(QPainter* p,const QStyleOptionViewItem& option,const QModelIndex& index) {
        const auto rect=contentRect(option.rect); p->fillRect(option.rect,QColor(UiTheme::Surface)); UiHairline::bottom(p,option.rect,46,QColor(UiTheme::Separator));
        UiIcons::icon(index.data(NodeRowModel::GroupCollapsed).toBool()?UiIcons::Glyph::ChevronRight:UiIcons::Glyph::ChevronDown,UiTheme::Brand).paint(p,QRect(rect.left()+12,rect.center().y()-10,20,20));
        auto title=option.font; title.setWeight(UiTheme::EmphasisWeight);
        const auto source=index.data(NodeRowModel::SourceName).toString();
        drawPair(p,rect,rect.left()+46,qMax(0,rect.width()-175),title,UiTheme::rowCaptionFont(option.font),
                 source.isEmpty()?index.data().toString():source,index.data(NodeRowModel::SourceStamp).toString(),false);
        p->drawText(rect.adjusted(0,0,-46-UiTheme::MinimumTarget-UiTheme::Spacing1,0),Qt::AlignRight|Qt::AlignVCenter,index.data(NodeRowModel::GroupNote).toString());
        UiIcons::icon(UiIcons::Glyph::Settings,UiTheme::Brand).paint(p,glyphRect(rect));
    }
};
}
