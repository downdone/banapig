#include "UiTheme.h"
#include <QLayout>
#include "domain/Validation.h"
#include "design/ShadowrocketStyleSheet.h"
#include <QColor>
#include <QApplication>
#include <QStyleHints>
#include <QAccessibilityHints>
#include <QPointer>
#include <QStyle>
#include <QFont>
#include <QWidget>
#include <QFontDatabase>
#include <QTimer>

namespace banapig::UiTheme {
namespace { QPointer<AppearanceNotifier> changes; bool dark=false,high=false,installed=false; QString preferred="system"; int percent=100;
class TextRoleBinding final : public QObject {
public:
    explicit TextRoleBinding(QWidget* widget):QObject(widget),widget_(widget){widget->installEventFilter(this);}
protected:
    bool eventFilter(QObject*,QEvent* event) override {
        if(event->type()==QEvent::Polish||event->type()==QEvent::Show||event->type()==QEvent::StyleChange||
           (event->type()==QEvent::FontChange&&widget_->font()!=textFont(static_cast<TextRole>(widget_->property("_banapigTextRole").toInt())))) {
            if(!pending_){pending_=true;QTimer::singleShot(0,this,[this]{
                pending_=false;
                // Qt parent/style polish can restore a cached font after the role was assigned.
                const auto desired=textFont(static_cast<TextRole>(widget_->property("_banapigTextRole").toInt()));
                if(widget_->font()!=desired)widget_->setFont(desired);
            });}
        }
        return false;
    }
private:
    QWidget* widget_;bool pending_=false;
};
void updatePreferred() { const auto* hints=qApp->styleHints(); const bool high=hints->accessibility()->contrastPreference()==Qt::ContrastPreference::HighContrast; const auto scheme=high||preferred=="system"?hints->colorScheme():preferred=="dark"?Qt::ColorScheme::Dark:Qt::ColorScheme::Light; applyAppearance(scheme,high); }
}
AppearanceNotifier* notifier() { if (!changes) changes=new AppearanceNotifier(qApp); return changes; }
bool isDark() { return dark; }
bool highContrast() { return high; }
namespace { int densityLevel=0; }
DensitySpacing densitySpacing() {
    if (densityLevel<0) return {Spacing1,Spacing1,SpacingLineTight,InlineGap1,Spacing1,Spacing1};
    if (densityLevel>0) return {Spacing3,InlineGap2,InlineGap1,InlineGap2,Spacing3,Spacing2};
    return {Spacing2,InlineGap1,Spacing1,Spacing2,InlineGap1,InlineGap1};
}
void bindSpacing(QLayout* layout,LayoutRhythm rhythm) {
    const auto apply=[layout,rhythm] {
        const auto d=densitySpacing();
        layout->setSpacing(rhythm==LayoutRhythm::Sections?d.sections:d.rowGap);
        if (rhythm==LayoutRhythm::Panel)
            layout->setContentsMargins(PanelInset,d.cardPadding,PanelInset,d.cardPadding);
    };
    QObject::connect(notifier(),&AppearanceNotifier::changed,layout,apply);
    apply();
}
int textScale() { return percent; }
int controlVisualHeight() { return qMax(design::ShadowrocketStyle::controlVisualHeight,QFontMetrics(bodyFont()).height()+design::ShadowrocketStyle::controlTextPadding); }
int controlHeight() { return qMax(ControlHeight,controlVisualHeight()+Spacing1); }
int controlInset() { return (controlHeight()-controlVisualHeight())/2; }
QFont bodyFont() {
auto font=QFontDatabase::systemFont(QFontDatabase::GeneralFont);
#ifdef Q_OS_WIN
font.setFamilies({QStringLiteral("Microsoft YaHei UI"),QStringLiteral("Segoe UI"),font.family()});
#elif defined(Q_OS_MACOS)
font.setFamilies({QStringLiteral("PingFang SC"),font.family()});
#endif
font.setPointSizeF(BodyPoints*percent/100.0);
font.setWeight(QFont::Normal);
font.setStyleHint(QFont::SansSerif);
return font;
}
QFont textFont(TextRole role) {
    auto result=bodyFont();
    qreal points=BodyPoints;
    switch (role) {
    case TextRole::Caption: points=CaptionPoints; break;
    case TextRole::Section: points=SectionPoints; break;
    case TextRole::DialogTitle: points=DialogPoints; break;
    case TextRole::PageTitle: points=TitlePoints; break;
    case TextRole::Metric: points=ValuePoints; break;
    case TextRole::Code: result=QFontDatabase::systemFont(QFontDatabase::FixedFont); break;
    case TextRole::WindowTitle: case TextRole::Emphasis: case TextRole::Body: break;
    }
    result.setPointSizeF(points*percent/100.0);
    result.setWeight(role==TextRole::Section||role==TextRole::DialogTitle||role==TextRole::PageTitle||role==TextRole::Metric||role==TextRole::WindowTitle||role==TextRole::Emphasis?EmphasisWeight:QFont::Normal);
    return result;
}
QFont rowCaptionFont(QFont) { return textFont(TextRole::Caption); }
void applyTextRole(QWidget* widget,TextRole role) {
    if (!widget) return;
    static const char* names[]{"body","caption","section","dialogTitle","pageTitle","metric","code","windowTitle","emphasis"};
    widget->setProperty("textRole",QString::fromLatin1(names[int(role)]));
    widget->setProperty("_banapigTextRole",int(role));
    if (!widget->property("_banapigTextRoleBound").toBool()) {
        widget->setProperty("_banapigTextRoleBound",true);
      new TextRoleBinding(widget);
        QObject::connect(notifier(),&AppearanceNotifier::changed,widget,[widget] {
            widget->setFont(textFont(static_cast<TextRole>(widget->property("_banapigTextRole").toInt())));
        });
    }
    widget->style()->unpolish(widget); widget->style()->polish(widget);
    // QSS unpolish may restore its cached pre-role font; the semantic role wins last.
    widget->setFont(textFont(role));
}
void applySurface(QWidget* widget,SurfaceRole role) {
    if (!widget) return;
    static const char* names[]{"panel","card","inset"};
    widget->setProperty("surfaceRole",QString::fromLatin1(names[int(role)]));
    widget->setAttribute(Qt::WA_StyledBackground);
    widget->style()->unpolish(widget); widget->style()->polish(widget);
}
QFont navigationFont(bool active) {
    // 一级导航与正文同字号：导航与页面正文共用字号及缩放。
    auto font=bodyFont();
    font.setWeight(active?EmphasisWeight:QFont::Normal);
    return font;
}
QFont brandFont() {
    // 品牌字：与正文同族、同缩放，仅字号更大；字重统一为 平台强调字重（与标题一致），
    // 不再用合成 Bold/可变轴（当前随包字体是静态实例，没有 wght 轴）。
    auto font=bodyFont();
    font.setPointSizeF(design::ShadowrocketStyle::brandPoints*percent/100.0);
    font.setWeight(EmphasisWeight);
    return font;
}
QFont badgeFont() {
    // 徽标文字画在 24×18、4x 缩放的固定像素画布上，必须用像素字号；字号来自
    // design::ShadowrocketStyle::typography.badgePixelSize，不随 textScale 漂移（零视觉变化）。
    QFont font=bodyFont();
    font.setPixelSize(design::ShadowrocketStyle::typography.badgePixelSize);
    font.setWeight(EmphasisWeight);
    return font;
}
void setPreferences(const QString& appearance,int scale,int density) {
    if (!validAppearance(appearance,scale)||density < -1||density > 1) return;
    const bool appearanceChanged=preferred!=appearance||percent!=scale;
    const bool densityChanged=densityLevel!=density;
    preferred=appearance;
    percent=scale;
    densityLevel=density;
    if (!installed) install();
    else if (appearanceChanged) updatePreferred();
    else if (densityChanged) refreshAppearanceBindings();
}
void applyAppearance(Qt::ColorScheme scheme,bool highContrast) {
    dark=scheme==Qt::ColorScheme::Dark;
    high=highContrast;
    const auto& c=design::ShadowrocketStyle::colors(dark,highContrast);
    Window=c.window; Sidebar=c.sidebar; Surface=c.surface;
    Ink=c.ink; Secondary=c.secondary; Disabled=c.disabled;
    Border=c.border; Separator=c.separator; Brand=c.brand; Selection=c.selection;
    Primary=c.primary; OnPrimary=c.onPrimary; Hover=c.hover; Focus=c.focus;
    Control=c.control; Pressed=c.pressed; PrimaryPressed=c.primaryPressed;
    Success=c.success; Warning=c.warning; Error=c.error; Track=c.track;
    SwitchOn=c.switchOn; ArtworkSurface=c.artworkSurface;
    qApp->setFont(bodyFont());
    qApp->setPalette(palette());
    // 诊断开关：量化 QSS 解析 + 逐控件 polish 的耗时（BANAPIG_STAGE_NO_STYLESHEET=1）。
    if (qEnvironmentVariableIntValue("BANAPIG_STAGE_NO_STYLESHEET") == 0) qApp->setStyleSheet(styleSheet());
    qApp->style()->setObjectName("banapig-refined"); emit notifier()->changed();
    for (auto* widget:QApplication::topLevelWidgets()) widget->update();
}
void refreshAppearanceBindings() { emit notifier()->changed(); }
void install() {
    if (installed) return;
    installed=true;
    qApp->setFont(bodyFont());
    const auto update=[] { updatePreferred(); };
    QObject::connect(qApp->styleHints(),&QStyleHints::colorSchemeChanged,notifier(),[update] { update(); });
    QObject::connect(qApp->styleHints()->accessibility(),&QAccessibilityHints::contrastPreferenceChanged,notifier(),[update] { update(); });
    update();
}
QPalette palette() {
    QPalette colors;
    colors.setColor(QPalette::Window,QColor(Window));
    colors.setColor(QPalette::Base,QColor(Surface));
    colors.setColor(QPalette::AlternateBase,QColor(Window));
    colors.setColor(QPalette::PlaceholderText,QColor(Secondary));
    colors.setColor(QPalette::Link,QColor(Focus));
    colors.setColor(QPalette::LinkVisited,QColor(Focus));
    colors.setColor(QPalette::ToolTipBase,QColor(Surface));
    colors.setColor(QPalette::ToolTipText,QColor(Ink));
    colors.setColor(QPalette::WindowText,QColor(Ink));
    colors.setColor(QPalette::Text,QColor(Ink));
    colors.setColor(QPalette::Button,QColor(Surface));
    colors.setColor(QPalette::ButtonText,QColor(Ink));
    colors.setColor(QPalette::Mid,QColor(Track));
    colors.setColor(QPalette::Highlight,QColor(Selection));
    colors.setColor(QPalette::HighlightedText,QColor(Ink));
    colors.setColor(QPalette::Disabled,QPalette::Text,QColor(Disabled));
    colors.setColor(QPalette::Disabled,QPalette::ButtonText,QColor(Disabled));
    return colors;
}
QString styleSheet() {
    QString sheet=design::ShadowrocketStyle::templateStyleSheet();
    sheet.replace("@EmphasisWeight",QString::number(int(EmphasisWeight)));
    const auto& headings=dark?design::ShadowrocketStyle::headingColorsDark:design::ShadowrocketStyle::headingColorsLight;
    sheet.replace("@HeadingBlue",high?Ink:headings[0]);
    sheet.replace("@HeadingPurple",high?Ink:headings[1]);
    sheet.replace("@HeadingOrange",high?Ink:headings[2]);
    sheet.replace("@HeadingGray",high?Ink:headings[3]);
    sheet.replace("@HeadingPink",high?Ink:headings[4]);
#ifdef Q_OS_MACOS
    sheet.replace("@MonoFamily","\"Menlo\", \"PingFang SC\"");
#else
    sheet.replace("@MonoFamily",QString('"')+QFontDatabase::systemFont(QFontDatabase::FixedFont).family()+QString('"'));
#endif
    const auto points=[](qreal value) { return QString::number(value*percent/100.0,'f',2)+"pt"; };
    sheet.replace("@CaptionPoints",points(CaptionPoints));
    sheet.replace("@BodyPoints",points(BodyPoints));
    sheet.replace("@DialogPoints",points(DialogPoints));
    sheet.replace("@SectionPoints",points(SectionPoints));
    sheet.replace("@ValuePoints",points(ValuePoints));
    sheet.replace("@TitlePoints",points(TitlePoints));
    // 卡片/摘要卡的结构边框在四套外观下都必须是真实 1px：浅色与高对比都不再回落 none/transparent。
    sheet.replace("@PanelBorder",QString::number(BorderStroke)+"px solid "+Border);
    sheet.replace("@SummaryBorder",Border);
    sheet.replace("@StrokeOutline",QString::number(BorderStroke)+"px");
    sheet.replace("@ProfileCardBorder",QString::number(design::ShadowrocketStyle::profileCardBorder)+"px");
    sheet.replace("@ProfileCurrentBorder",QString::number(design::ShadowrocketStyle::profileCardCurrentBorder)+"px");
    sheet.replace("@RadiusTab",QString::number(nestedRadius(ControlRadius,SpacingHairline)));
    sheet.replace("@RadiusSmall",QString::number(design::ShadowrocketStyle::radius.small));
    sheet.replace("@RadiusControl",QString::number(design::ShadowrocketStyle::radius.control));
    sheet.replace("@RadiusRow",QString::number(design::ShadowrocketStyle::radius.control));
    sheet.replace("@RadiusMenu",QString::number(design::ShadowrocketStyle::radius.menu));
    sheet.replace("@RadiusGroup",QString::number(design::ShadowrocketStyle::radius.menu));
    sheet.replace("@RadiusPanel",QString::number(design::ShadowrocketStyle::radius.panel));
    const auto& optical=design::ShadowrocketStyle::opticalSpacing;
    sheet.replace("@Space1",QString::number(Spacing1)+"px")
        .replace("@Space2",QString::number(Spacing2)+"px")
        .replace("@Space3",QString::number(Spacing3)+"px")
        .replace("@Space4",QString::number(Spacing4)+"px")
        .replace("@Space5",QString::number(Spacing5)+"px")
        .replace("@Space6",QString::number(Spacing6)+"px")
        // 光学补偿间距（非 4 网格）：取值来自 design::ShadowrocketStyle::opticalSpacing，
        // 只把 QSS 里的数字改为具名 token，不改设计值；4 的倍数仍必须用 @Space1..@Space6。
        .replace("@SpaceOpticalHairline",QString::number(optical.hairline)+"px")
        .replace("@SpaceOpticalText",QString::number(optical.text)+"px")
        .replace("@SpaceOpticalCompact",QString::number(optical.compact)+"px")
        .replace("@SpaceOpticalTight",QString::number(optical.tight)+"px")
        .replace("@SpaceOpticalRow",QString::number(optical.row)+"px")
        .replace("@SpaceOpticalInset",QString::number(optical.inset)+"px")
        .replace("@SpaceOpticalSeparatorInset",QString::number(optical.separatorInset)+"px")
        // hairline 补偿（原门禁白名单值 2）：1px 描边/分隔旁的亚像素内距，不再写裸数字。
        .replace("@SpaceHairline",QString::number(SpacingHairline)+"px")
        // 行尾图标预留宽度由图标档位推导：22 = icons.large，26 = icons.large + Space1。
        .replace("@TrailingGlyphInset",QString::number(design::ShadowrocketStyle::icons.large)+"px")
        .replace("@TrailingActionInset",QString::number(design::ShadowrocketStyle::icons.large+Spacing1)+"px")
        .replace("@ControlInnerHeight",QString::number(controlHeight()-2)+"px")
        .replace("@ControlMinimum",QString::number(controlVisualHeight()-2)+"px")
        .replace("@ButtonMinimum",QString::number(controlVisualHeight()-2)+"px")
        .replace("@ControlVisualInset",QString::number(controlInset())+"px")
        .replace("@IconButtonMinimum",QString::number(MinimumTarget-2-2*controlInset())+"px")
        .replace("@IconButtonWidthMinimum",QString::number(MinimumTarget-2)+"px")
        .replace("@MinimumTarget", QString::number(MinimumTarget))
        .replace("@ControlPaddingX", QString::number(design::ShadowrocketStyle::geometry.panelInset - 2) + QStringLiteral("px"));
    // QSS 控件尺寸：数值由 design::ShadowrocketStyle::controlMetrics 拥有，样式表只引用 token。
    const auto& metrics=design::ShadowrocketStyle::controlMetrics;
    sheet.replace("@MenuIndicatorWidth",QString::number(metrics.menuIndicatorWidth)+"px")
        .replace("@ScrollBarThickness",QString::number(metrics.scrollBarThickness)+"px")
        .replace("@ScrollBarHandleMinimum",QString::number(metrics.scrollBarHandleMinimum)+"px")
        .replace("@TabLabelMinimumHeight",QString::number(metrics.tabLabelMinimumHeight)+"px")
        .replace("@DialogActionMinimumWidth",QString::number(metrics.dialogActionMinimumWidth)+"px")
        .replace("@QuickSubmitMinimumWidth",QString::number(metrics.quickSubmitMinimumWidth)+"px")
        .replace("@ImportActionMinimumWidth",QString::number(metrics.importActionMinimumWidth)+"px")
        .replace("@ModeButtonMinimumWidth",QString::number(metrics.modeButtonMinimumWidth)+"px");
    sheet.replace("@NavButtonInnerHeight",QString::number(SidebarItemHeight-2)+"px");
    // Qt's QPushButton style adds its vertical padding to min-height.
    sheet.replace("@RowStandard",QString::number(RowStandard)+"px")
        .replace("@SettingRowHeight",QString::number(SettingRowHeight)+"px");
    const QColor fill(Primary),down(PrimaryPressed);
    sheet.replace("@PrimaryHover",QColor((fill.red()+down.red())/2,(fill.green()+down.green())/2,(fill.blue()+down.blue())/2).name());
    sheet.replace("@PrimaryPressed",PrimaryPressed);
    sheet.replace("@Control",Control); sheet.replace("@Pressed",Pressed);
    sheet.replace("@ArtworkSurface",ArtworkSurface);
    sheet.replace("@OnPrimary",OnPrimary);
    sheet.replace("@Primary",Primary);
    sheet.replace("@Separator",Separator);
    sheet.replace("@Disabled",Disabled);
    sheet.replace("@Hover",Hover);
    sheet.replace("@Focus",Focus);
    sheet.replace("@Track",Track);
    sheet.replace("@Window",Window);
    sheet.replace("@Sidebar",Sidebar);
    sheet.replace("@Surface",Surface);
    sheet.replace("@Ink",Ink);
    sheet.replace("@Secondary",Secondary);
    sheet.replace("@Border",Border);
    sheet.replace("@Brand",Brand);
    sheet.replace("@Selection",Selection);
    sheet.replace("@ProfileActiveFill",design::ShadowrocketStyle::scheduleFill(dark));
    sheet.replace("@Success",Success);
    sheet.replace("@Error",Error);
    sheet.replace("@Warning",Warning);
    return sheet;
}
}
