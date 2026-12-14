#include "UiIcons.h"
#include "WidgetStyle.h"
#include "FrostedMaterial.h"
#include "ThemedIcon.h"
#include "design/ShadowrocketStyle.h"
#include "UiTheme.h"
#include <QApplication>
#include <QComboBox>
#include <QFrame>
#include <QListView>
#include <QMenu>
#include <QHeaderView>
#include <QTableView>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QProxyStyle>
#include <QStyledItemDelegate>
#include <QStyleFactory>
#include <QStyleOptionMenuItem>
#include <QStyleOptionSpinBox>
#include <QToolTip>
#include <QHelpEvent>
#include <QScreen>
#include <QAbstractSpinBox>
#include <QLineEdit>
#include <QFocusEvent>
#include <QPushButton>
#include <QToolButton>
#include <QKeyEvent>
#include <QDialog>
#include <QDialogButtonBox>
#include <QSpinBox>
#include <QDoubleSpinBox>
#include "FormField.h"
#include "ValueWheelPolicy.h"
#include <QWheelEvent>
#include <QTimer>

namespace banapig {
namespace {
int menuLeadingWidth(const QStyleOptionMenuItem& item) {
    return item.menuHasCheckableItems||item.maxIconWidth>0?design::ShadowrocketStyle::icons.body+UiTheme::Spacing2:0;
}
int menuTrailingWidth(const QStyleOptionMenuItem& item) {
    const auto parts=item.text.split('\t');
    return design::ShadowrocketStyle::menuEdgeInset+
        (item.menuItemType==QStyleOptionMenuItem::SubMenu?design::ShadowrocketStyle::icons.nav+UiTheme::Spacing1:0)+
        (parts.size()>1?QFontMetrics(item.font).horizontalAdvance(parts.last())+design::ShadowrocketStyle::menuShortcutGap:0);
}

class InputSource final : public QObject {
public:
    explicit InputSource(QObject* parent):QObject(parent) { qApp->installEventFilter(this); }
protected:
    bool eventFilter(QObject* watched,QEvent* event) override {
        auto* widget=qobject_cast<QWidget*>(watched); if (!widget) return false;
        if(event->type()==QEvent::Wheel&&filterValueWheel(widget,static_cast<QWheelEvent*>(event)))return true;
        if(event->type()==QEvent::Polish||event->type()==QEvent::Show||event->type()==QEvent::FontChange||event->type()==QEvent::StyleChange) {
            const auto role=widget->property("_fieldWidthRole");
            if(role.isValid()) {
                if(event->type()==QEvent::FontChange||event->type()==QEvent::StyleChange) {
                    if(!widget->property("_fieldSizingScheduled").toBool()) {
                        widget->setProperty("_fieldSizingScheduled",true);
                        QTimer::singleShot(0,widget,[widget]{widget->setProperty("_fieldSizingScheduled",false);applyFieldWidth(widget,static_cast<FieldWidth>(widget->property("_fieldWidthRole").toInt()));});
                    }
                } else applyFieldWidth(widget,static_cast<FieldWidth>(role.toInt()));
            }
            else if(qobject_cast<QSpinBox*>(widget)||qobject_cast<QDoubleSpinBox*>(widget)) {
                bool tableEditor=false;for(auto* parent=widget->parentWidget();parent;parent=parent->parentWidget())if(qobject_cast<QAbstractItemView*>(parent)){tableEditor=true;break;}
                if(!tableEditor)applyFieldWidth(widget,FieldWidth::Short);
            }
        }
        const auto mark=[](QWidget* target,bool keyboard) {
            if (!target) return;
            QList<QWidget*> controls{target};
            if (auto* spin=qobject_cast<QAbstractSpinBox*>(target)) if (auto* editor=spin->findChild<QLineEdit*>()) controls.append(editor);
            for (auto* owner=target->parentWidget();owner;owner=owner->parentWidget()) if (owner->focusProxy()==target||qobject_cast<QAbstractSpinBox*>(owner)) controls.append(owner);
            for (auto* control:controls) if (control->property("keyboardFocus").toBool()!=keyboard) {
                control->setProperty("keyboardFocus",keyboard);
                if (control->property("focusStylePending").toBool()) continue;
                control->setProperty("focusStylePending",true);
                QMetaObject::invokeMethod(control,[guard=QPointer<QWidget>(control)] {
                    if (!guard) return; guard->setProperty("focusStylePending",false);
                    guard->style()->unpolish(guard);
                    if (guard) { guard->style()->polish(guard); guard->update(); }
                },Qt::QueuedConnection);
            }
        };
        if (event->type()==QEvent::MouseButtonPress) {
            keyboard_=false;mark(widget,false);mark(QApplication::focusWidget(),false);
            // Restored/programmatic focus may outlive its original target; mouse input ends that keyboard epoch.
            mark(keyboardTarget_,false);keyboardTarget_.clear();
        }
        else if (event->type()==QEvent::KeyPress) {
            keyboard_=true; mark(QApplication::focusWidget(),true);
            const auto* key=static_cast<QKeyEvent*>(event);
            auto* button=qobject_cast<QPushButton*>(widget);
            if ((key->key()==Qt::Key_Return||key->key()==Qt::Key_Enter)&&button&&button->hasFocus()&&!button->autoDefault()&&!button->isDefault()) {
                if (button->isEnabled()&&!key->isAutoRepeat()) { if (button->menu()) button->menu()->popup(button->mapToGlobal(QPoint(0,button->height()))); else button->click(); }
                return true;
            }
            // I7：QToolButton（设置齿轮、工作区链接等）默认只响应 Space；导航类按钮补 Return/Enter。
            auto* tool=qobject_cast<QToolButton*>(widget);
            if ((key->key()==Qt::Key_Return||key->key()==Qt::Key_Enter)&&tool&&tool->hasFocus()&&tool->isEnabled()&&!key->isAutoRepeat()) {
                if (tool->menu()) tool->menu()->popup(tool->mapToGlobal(QPoint(0,tool->height()))); else tool->click();
                return true;
            }
        }
        else if (event->type()==QEvent::FocusIn) { const auto reason=static_cast<QFocusEvent*>(event)->reason(); // Qt also reports TabFocusReason when disabling a control moves focus automatically.
            if(reason==Qt::MouseFocusReason)keyboard_=false; mark(widget,keyboard_);keyboardTarget_=keyboard_?widget:nullptr; }
        else if (event->type()==QEvent::FocusOut) mark(widget,false);
        return false;
    }
private:
    bool keyboard_=false;
    QPointer<QWidget> keyboardTarget_;
};
void checkmark(QPainter* painter,const QPointF& center,const QColor& color) {
    UiIcons::paint(*painter,UiIcons::Glyph::Check,QRectF(center-QPointF(7,7),QSizeF(14,14)),color,UiTheme::IconStroke);
}
class PopupSurface final : public QObject {
public:
    explicit PopupSurface(QWidget* widget,QComboBox* combo=nullptr):QObject(widget),combo_(combo) { widget->installEventFilter(this); }
protected:
    bool eventFilter(QObject* watched,QEvent* event) override {
        auto* widget=qobject_cast<QWidget*>(watched);
        if (widget && event->type()==QEvent::Paint && !qobject_cast<QMenu*>(widget)) {
            QPainter painter(widget); painter.setRenderHint(QPainter::Antialiasing);
            const qreal inset=0.5/widget->devicePixelRatioF();
            painter.setPen(QPen(QColor(UiTheme::Border),UiTheme::PopupStroke)); painter.setBrush(QColor(UiTheme::Surface));
            painter.drawRoundedRect(QRectF(widget->rect()).adjusted(inset,inset,-inset,-inset),UiTheme::PopupRadius,UiTheme::PopupRadius);
        }
        if (widget && combo_ && event->type()==QEvent::Show) {
            const QFontMetrics metrics(combo_->font()); int content=120;
            for (int row=0;row<combo_->model()->rowCount(combo_->rootModelIndex());++row) { content=qMax(content,metrics.horizontalAdvance(combo_->model()->index(row,combo_->modelColumn(),combo_->rootModelIndex()).data().toString())+44); if (content>=460) { content=460; break; } }
            auto* screen=QApplication::screenAt(combo_->mapToGlobal(QPoint(0,0))); if (!screen) screen=widget->screen(); const auto available=screen->availableGeometry().adjusted(4,4,-4,-4);
            widget->resize(qMin(available.width(),qMax(combo_->width(),content)),widget->height());
            widget->move(qBound(available.left(),widget->x(),qMax(available.left(),available.right()-widget->width()+1)),qBound(available.top(),widget->y(),qMax(available.top(),available.bottom()-widget->height()+1)));
        }
        if (auto* menu=qobject_cast<QMenu*>(widget); menu && event->type()==QEvent::Show && !menu->property("banapigPopupMeasured").toBool()) {
            auto* screen=QApplication::screenAt(menu->pos()); if (!screen) screen=menu->screen(); const auto available=screen->availableGeometry().adjusted(4,4,-4,-4);
            menu->setMaximumHeight(qMin(720,available.height())); menu->resize(menu->width(),qMin(menu->height(),menu->maximumHeight()));
            menu->move(qBound(available.left(),menu->x(),qMax(available.left(),available.right()-menu->width()+1)),qBound(available.top(),menu->y(),qMax(available.top(),available.bottom()-menu->height()+1)));
        }
        return QObject::eventFilter(watched,event);
    }
private:
    QPointer<QComboBox> combo_;
};
void preparePopup(QWidget* widget,bool menu,QComboBox* combo=nullptr) {
    if (!widget || widget->windowType()!=Qt::Popup || widget->property("banapigPopup").toBool()) return;
    widget->setProperty("banapigPopup",true); widget->setWindowFlags(widget->windowFlags()|Qt::FramelessWindowHint|Qt::NoDropShadowWindowHint); widget->setAttribute(Qt::WA_TranslucentBackground);
    new PopupSurface(widget,combo);
    if (!menu) {
        widget->setObjectName("banapigComboPopup"); widget->setStyleSheet(QString("QAbstractItemView {background:transparent;border:none;outline:none;color:palette(text);} QScrollBar:vertical {width:%2px;background:transparent;} QScrollBar::handle:vertical {background:palette(mid);border-radius:%1px;min-height:%3px;} QScrollBar::add-line:vertical,QScrollBar::sub-line:vertical {height:0;}").arg(design::ShadowrocketStyle::radius.small).arg(design::ShadowrocketStyle::controlMetrics.scrollBarThickness).arg(design::ShadowrocketStyle::controlMetrics.scrollBarHandleMinimum));
    }
}
class ComboItemDelegate final : public QStyledItemDelegate {
public:
    ComboItemDelegate(QComboBox* combo,QObject* parent):QStyledItemDelegate(parent),combo_(combo) {}
    QSize sizeHint(const QStyleOptionViewItem& option,const QModelIndex& index) const override {
        auto size=QStyledItemDelegate::sizeHint(option,index); size.setHeight(UiTheme::MenuRowHeight); size.rwidth()+=28; return size;
    }
    void paint(QPainter* painter,const QStyleOptionViewItem& option,const QModelIndex& index) const override {
        QStyleOptionViewItem item=option; initStyleOption(&item,index); const auto rect=item.rect.adjusted(4,1,-4,-1);
        const bool enabled=item.state.testFlag(QStyle::State_Enabled);
        const bool current=combo_ && index.row()==combo_->currentIndex();
        const bool highlighted=item.state.testFlag(QStyle::State_Selected) || item.state.testFlag(QStyle::State_MouseOver);
        painter->save(); painter->setRenderHint(QPainter::Antialiasing); painter->setPen(Qt::NoPen);
        if ((current || highlighted) && enabled) { painter->setBrush(QColor(current?UiTheme::Selection:UiTheme::Hover)); painter->drawRoundedRect(rect,UiTheme::ControlRadius,UiTheme::ControlRadius); }
        if (current) checkmark(painter,QPointF(rect.left()+11,rect.center().y()),enabled?QColor(UiTheme::Brand):QColor(UiTheme::Disabled));
        painter->setFont(item.font); painter->setPen(enabled?QColor(UiTheme::Ink):QColor(UiTheme::Disabled));
        const auto textRect=rect.adjusted(26,0,-8,0); painter->drawText(textRect,Qt::AlignVCenter|Qt::AlignLeft,item.fontMetrics.elidedText(item.text,Qt::ElideRight,textRect.width())); painter->restore();
    }
    bool helpEvent(QHelpEvent* event,QAbstractItemView* view,const QStyleOptionViewItem& option,const QModelIndex& index) override {
        if (event->type()==QEvent::ToolTip && index.isValid()) { const auto detail=index.data(Qt::ToolTipRole).toString(); QToolTip::showText(event->globalPos(),detail.isEmpty()?index.data().toString():detail,view); return true; }
        return QStyledItemDelegate::helpEvent(event,view,option,index);
    }
private:
    QPointer<QComboBox> combo_;
};
class RefinedStyle final : public QProxyStyle {
public:
    RefinedStyle():QProxyStyle(QStyleFactory::create("Fusion")) { setObjectName("banapig-refined"); }
    int styleHint(StyleHint hint,const QStyleOption* option=nullptr,const QWidget* widget=nullptr,QStyleHintReturn* result=nullptr) const override {
        if (hint==SH_ComboBox_Popup || hint==SH_ComboBox_PopupFrameStyle) return 0;
        if (hint==SH_Menu_Scrollable) return 1;
        return QProxyStyle::styleHint(hint,option,widget,result);
    }
    void polish(QWidget* widget) override {
        QProxyStyle::polish(widget);
        if (auto* combo=qobject_cast<QComboBox*>(widget)) WidgetStyle::prepareCombo(combo);
        if (qobject_cast<QMenu*>(widget)) preparePopup(widget,true);
    }
    int pixelMetric(PixelMetric metric,const QStyleOption* option=nullptr,const QWidget* widget=nullptr) const override {
        // Qt 6.10 adds two pixels to the side-widget height. Use a padded
        // optical canvas; ThemedIcon keeps the visible glyph at the body tier.
        if(metric==PM_LineEditIconSize)return UiTheme::MinimumTarget-UiTheme::SpacingHairline;
        if(metric==PM_LineEditIconMargin)return UiTheme::SpacingHairline;
        if (qobject_cast<const QMenu*>(widget)) { if (metric==PM_MenuPanelWidth) return 5; if (metric==PM_MenuHMargin || metric==PM_MenuVMargin) return 0; if (metric==PM_SmallIconSize) return 18; }
        return QProxyStyle::pixelMetric(metric,option,widget);
    }
    QIcon standardIcon(StandardPixmap icon,const QStyleOption* option=nullptr,const QWidget* widget=nullptr) const override {
        if(icon==SP_LineEditClearButton)return themedIcon(UiIcons::Glyph::Close);
        return QProxyStyle::standardIcon(icon,option,widget);
    }
    QSize sizeFromContents(ContentsType type,const QStyleOption* option,const QSize& size,const QWidget* widget=nullptr) const override {
        if(type==CT_SpinBox)if(const auto* spin=qstyleoption_cast<const QStyleOptionSpinBox*>(option)){
            const int step=spin->buttonSymbols==QAbstractSpinBox::NoButtons?0:UiTheme::controlVisualHeight();
            return {size.width()+2*(step+UiTheme::Spacing2),qMax(UiTheme::controlHeight(),size.height()+UiTheme::Spacing1)};
        }
        if (type==CT_MenuItem) if (const auto* item=qstyleoption_cast<const QStyleOptionMenuItem*>(option)) {
            if (item->menuItemType==QStyleOptionMenuItem::Separator) return QSize(24,9);
            const QFontMetrics metrics(item->font); const auto parts=item->text.split('\t');
            const int width=UiTheme::Spacing3+menuLeadingWidth(*item)+metrics.size(Qt::TextHideMnemonic,parts.first()).width()+menuTrailingWidth(*item);
            return QSize(qBound(UiTheme::ControlHeight*5,width,design::ShadowrocketStyle::mediumFieldWidth*2),qMax(UiTheme::MenuRowHeight,metrics.height()+UiTheme::Spacing2));
        }
        return QProxyStyle::sizeFromContents(type,option,size,widget);
    }
    void drawPrimitive(PrimitiveElement element,const QStyleOption* option,QPainter* painter,const QWidget* widget=nullptr) const override {
        if (element==PE_IndicatorArrowDown || element==PE_IndicatorArrowUp || element==PE_IndicatorArrowLeft || element==PE_IndicatorArrowRight || element==PE_IndicatorHeaderArrow) {
            using G=UiIcons::Glyph;
            auto glyph=element==PE_IndicatorArrowLeft?G::ChevronLeft:element==PE_IndicatorArrowRight?G::ChevronRight:element==PE_IndicatorArrowUp?G::ChevronUp:G::ChevronDown;
            if (element==PE_IndicatorHeaderArrow) {
                const auto* header=qstyleoption_cast<const QStyleOptionHeader*>(option);
                if (!header || header->sortIndicator==QStyleOptionHeader::None) return;
                glyph=header->sortIndicator==QStyleOptionHeader::SortUp?G::ChevronUp:G::ChevronDown;
            }
            const auto arrowInk=widget&&widget->property("primary").toBool()?UiTheme::OnPrimary:UiTheme::Secondary;
            UiIcons::paint(*painter,glyph,option->rect,QColor(option->state.testFlag(State_Enabled)?arrowInk:UiTheme::Disabled),UiTheme::IconStroke);
            return;
        }
        if (element==PE_FrameFocusRect && (!widget || !widget->property("keyboardFocus").toBool())) return;
        if (element==PE_IndicatorCheckBox || element==PE_IndicatorItemViewItemCheck) {
            const bool enabled=option->state.testFlag(State_Enabled),checked=option->state.testFlag(State_On),partial=option->state.testFlag(State_NoChange);
            painter->save(); painter->setRenderHint(QPainter::Antialiasing);
            painter->setPen(QPen(QColor(enabled?(checked||partial?UiTheme::Primary:UiTheme::Secondary):UiTheme::Disabled),UiTheme::BorderStroke));
            painter->setBrush(QColor(checked||partial?(enabled?UiTheme::Primary:UiTheme::Disabled):UiTheme::Surface));
            painter->drawRoundedRect(QRectF(option->rect).adjusted(.5,.5,-.5,-.5),UiTheme::SmallRadius,UiTheme::SmallRadius);
            if (checked) checkmark(painter,option->rect.center(),QColor(UiTheme::OnPrimary));
            else if (partial) { painter->setPen(QPen(QColor(UiTheme::OnPrimary),UiTheme::IconStroke,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin)); UiIcons::paint(*painter,UiIcons::Glyph::Minus,QRectF(option->rect.center()-QPoint(8,8),QSizeF(16,16)),QColor(UiTheme::OnPrimary)); }
            painter->restore(); return;
        }
        if (element==PE_PanelMenu || element==PE_FrameMenu) {
            if (element==PE_PanelMenu) { painter->save(); painter->setRenderHint(QPainter::Antialiasing); const qreal inset=0.5/painter->device()->devicePixelRatioF(); painter->setPen(QPen(QColor(UiTheme::Border),UiTheme::PopupStroke)); painter->setBrush(QColor(UiTheme::Surface)); FrostedMaterial::paint(*painter,QRectF(option->rect).adjusted(inset,inset,-inset,-inset),UiTheme::PopupRadius);painter->setBrush(Qt::NoBrush);painter->drawRoundedRect(QRectF(option->rect).adjusted(inset,inset,-inset,-inset),UiTheme::PopupRadius,UiTheme::PopupRadius); painter->restore(); } return;
        }
        QProxyStyle::drawPrimitive(element,option,painter,widget);
    }
    QRect subControlRect(ComplexControl control,const QStyleOptionComplex* option,SubControl part,const QWidget* widget=nullptr)const override {
        if(control!=CC_SpinBox)return QProxyStyle::subControlRect(control,option,part,widget);
        const auto* spin=qstyleoption_cast<const QStyleOptionSpinBox*>(option);if(!spin)return {};
        const auto body=spin->rect.adjusted(0,UiTheme::controlInset(),0,-UiTheme::controlInset());
        const int step=spin->buttonSymbols==QAbstractSpinBox::NoButtons?0:UiTheme::controlVisualHeight();
        if(part==SC_SpinBoxEditField)return body.adjusted(step+UiTheme::Spacing2,UiTheme::SpacingLineTight,-step-UiTheme::Spacing2,-UiTheme::SpacingLineTight);
        if(part==SC_SpinBoxUp)return step?QRect(body.right()-step+1,body.top(),step,body.height()):QRect{};
        if(part==SC_SpinBoxDown)return step?QRect(body.left(),body.top(),step,body.height()):QRect{};
        return body;
    }
    void drawComplexControl(ComplexControl control,const QStyleOptionComplex* option,QPainter* painter,const QWidget* widget=nullptr)const override {
        if(control!=CC_SpinBox){QProxyStyle::drawComplexControl(control,option,painter,widget);return;}
        const auto* spin=qstyleoption_cast<const QStyleOptionSpinBox*>(option);if(!spin)return;
        const bool enabled=spin->state.testFlag(State_Enabled);
        const bool focus=enabled&&spin->state.testFlag(State_HasFocus)&&widget&&widget->property("keyboardFocus").toBool();
        painter->save();painter->setRenderHint(QPainter::Antialiasing);
        const QRectF body=subControlRect(control,option,SC_SpinBoxFrame,widget);
        const qreal inset=UiTheme::BorderStroke/2;
        painter->setPen(QPen(QColor(focus?UiTheme::Focus:UiTheme::Border),UiTheme::BorderStroke));painter->setBrush(QColor(enabled?UiTheme::Surface:UiTheme::Control));
        painter->drawRoundedRect(body.adjusted(inset,inset,-inset,-inset),UiTheme::ControlRadius,UiTheme::ControlRadius);
        if(spin->buttonSymbols!=QAbstractSpinBox::NoButtons)for(const auto part:{SC_SpinBoxDown,SC_SpinBoxUp}){
            const bool up=part==SC_SpinBoxUp;const auto area=subControlRect(control,option,part,widget);
            const bool available=enabled&&spin->stepEnabled.testFlag(up?QAbstractSpinBox::StepUpEnabled:QAbstractSpinBox::StepDownEnabled);
            if(available&&spin->activeSubControls.testFlag(part)&&(spin->state.testFlag(State_MouseOver)||spin->state.testFlag(State_Sunken))){painter->setPen(Qt::NoPen);painter->setBrush(QColor(spin->state.testFlag(State_Sunken)?UiTheme::Pressed:UiTheme::Hover));painter->drawRoundedRect(QRectF(area).adjusted(inset,inset,-inset,-inset),UiTheme::ControlRadius,UiTheme::ControlRadius);}
            const auto icon=design::ShadowrocketStyle::icons.small;
            UiIcons::paint(*painter,up?UiIcons::Glyph::Plus:UiIcons::Glyph::Minus,QRectF(area.center()-QPoint(icon/2,icon/2),QSize(icon,icon)),QColor(available?UiTheme::Secondary:UiTheme::Disabled),UiTheme::IconStroke);
        }
        painter->restore();
    }
    void drawControl(ControlElement element,const QStyleOption* option,QPainter* painter,const QWidget* widget=nullptr) const override {
        if (element!=CE_MenuItem) { QProxyStyle::drawControl(element,option,painter,widget); return; }
        const auto* item=qstyleoption_cast<const QStyleOptionMenuItem*>(option); if (!item) return;
        const auto rect=item->rect; painter->save(); painter->setRenderHint(QPainter::Antialiasing);
        if (item->menuItemType==QStyleOptionMenuItem::Separator) { painter->setPen(QColor(UiTheme::Separator)); painter->drawLine(rect.left()+8,rect.center().y(),rect.right()-8,rect.center().y()); painter->restore(); return; }
        const bool enabled=item->state.testFlag(State_Enabled),selected=item->state.testFlag(State_Selected); const auto ink=enabled?QColor(UiTheme::Ink):QColor(UiTheme::Disabled);
        // The tick owns the saved value; only the active menu item owns a hover surface.
        if (selected && enabled) { painter->setPen(Qt::NoPen); painter->setBrush(QColor(UiTheme::Hover)); painter->drawRoundedRect(rect.adjusted(1,1,-1,-1),UiTheme::ControlRadius,UiTheme::ControlRadius); }
        const int leading=menuLeadingWidth(*item),icon=design::ShadowrocketStyle::icons.body;
        const int start=rect.left()+UiTheme::Spacing3;
        if (item->checked) checkmark(painter,QPointF(start+icon/2,rect.center().y()),enabled?QColor(UiTheme::Brand):ink);
        else if (!item->icon.isNull()) item->icon.paint(painter,QRect(start,rect.center().y()-icon/2,icon,icon),Qt::AlignCenter,enabled?QIcon::Normal:QIcon::Disabled);
        int left=start+leading;
        const auto parts=item->text.split('\t'); const QFontMetrics metrics(item->font); painter->setFont(item->font);
        const int right=rect.right()+1-menuTrailingWidth(*item);
        if (parts.size()>1) { const int width=metrics.horizontalAdvance(parts.last()); painter->setPen(enabled?QColor(UiTheme::Secondary):ink); painter->drawText(QRect(right+design::ShadowrocketStyle::menuShortcutGap,rect.top(),width,rect.height()),Qt::AlignVCenter|Qt::AlignRight,parts.last()); }
        painter->setPen(ink); painter->drawText(QRect(left,rect.top(),qMax(0,right-left),rect.height()),Qt::AlignVCenter|Qt::AlignLeft|Qt::TextHideMnemonic,metrics.elidedText(parts.first(),Qt::ElideRight,qMax(0,right-left)));
        if (item->menuItemType==QStyleOptionMenuItem::SubMenu) { painter->setPen(QPen(enabled?QColor(UiTheme::Secondary):ink,UiTheme::IconStroke,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin)); const QPointF center(rect.right()-9,rect.center().y()); UiIcons::paint(*painter,UiIcons::Glyph::ChevronRight,QRectF(center-QPointF(6,6),QSizeF(12,12)),enabled?QColor(UiTheme::Secondary):ink,UiTheme::IconStroke); }
        painter->restore();
    }
};
}
void WidgetStyle::install() {
    // Qt's rollout/fade uses a separate rectangular effect window. Draw our
    // translucent rounded popup immediately, including on the first opening.
    QApplication::setEffectEnabled(Qt::UI_AnimateCombo,false);
    QApplication::setEffectEnabled(Qt::UI_AnimateMenu,false);
    QApplication::setEffectEnabled(Qt::UI_FadeMenu,false);
    if (!qApp->property("banapigStyleInstalled").toBool()) {
    // 诊断开关：量化自定义 QProxyStyle 的构建/polish 成本（BANAPIG_STAGE_NO_CUSTOM_STYLE=1）。
    if (qEnvironmentVariableIntValue("BANAPIG_STAGE_NO_CUSTOM_STYLE") == 0) QApplication::setStyle(new RefinedStyle);
    new InputSource(qApp); qApp->setProperty("banapigStyleInstalled",true); }
    UiTheme::install();
}
void WidgetStyle::prepareCombo(QComboBox* combo) {
    if (combo->property("banapigComboPrepared").toBool()) return;
    combo->setProperty("banapigComboPrepared",true); combo->setMaxVisibleItems(10);
    // App-wide repolish may be traversing QApplication::allWidgets(). Replacing
    // the view here would delete a widget still present in that traversal.
    auto* view=combo->view();
    if (auto* list=qobject_cast<QListView*>(view)) { list->setUniformItemSizes(true); list->setSpacing(0); }
    view->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel); view->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff); view->setMouseTracking(true); view->setFrameShape(QFrame::NoFrame);
    view->setItemDelegate(new ComboItemDelegate(combo,view)); preparePopup(view->window(),false,combo);
}
void WidgetStyle::popupMenu(QMenu* menu, const QPoint& globalAnchor, bool alignRight) {
    if (!menu) return;
    menu->ensurePolished();
    auto* screen=QApplication::screenAt(globalAnchor);
    if (!screen) screen=menu->screen();
    if (!screen) screen=QApplication::primaryScreen();
    if (!screen) { menu->popup(globalAnchor); return; }
    const QRect available=screen->availableGeometry().adjusted(4,4,-4,-4);
    menu->setMaximumHeight(qMin(480,available.height()));
    const QSize wanted=menu->sizeHint().boundedTo(available.size());
    menu->resize(wanted);
    const int anchorX=globalAnchor.x()-(alignRight?wanted.width():0);
    const int x=qBound(available.left(),anchorX,qMax(available.left(),available.right()-wanted.width()+1));
    const int below=globalAnchor.y();
    const int above=globalAnchor.y()-wanted.height();
    const int y=below+wanted.height()<=available.bottom()+1 ? below :
        (above>=available.top() ? above : qBound(available.top(),below,available.bottom()-wanted.height()+1));
    menu->setProperty("banapigPopupMeasured",true);
    menu->popup(QPoint(x,y));
}
}
