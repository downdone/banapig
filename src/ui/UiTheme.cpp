#include "UiTheme.h"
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

static QString bundledFontFamily() {
    // 诊断开关：用于量化内置字体常驻成本（MLASH_STAGE_NO_BUNDLED_FONT=1）。
    if (qEnvironmentVariableIntValue("MLASH_STAGE_NO_BUNDLED_FONT") != 0) return {};
    static const QString family=[] {
        // 优先从磁盘加载：把同一份字体从 qrc 改成文件，实测私有字节少约 48 MiB
        //（qrc 路径会让 Qt 与字体引擎各持一份副本）。qrc 保留为兜底。
        const auto fromDisk=[](const QString& path) {
            return path.isEmpty() ? -1 : QFontDatabase::addApplicationFont(path);
        };
        QStringList candidates;
        const auto override=QString::fromLocal8Bit(qgetenv("MLASH_STAGE_FONT_PATH"));
        if (!override.isEmpty()) candidates << override;
        const auto exeDir=QCoreApplication::applicationDirPath();
        candidates << exeDir+"/fonts/NotoSansSC-Regular.ttf";
        int id=-1;
        for (const auto& path:candidates) { id=fromDisk(path); if (id>=0) break; }
        // 找不到独立字体文件时返回空：调用方会退回系统字体列表，界面仍可用。
        return id>=0 ? QFontDatabase::applicationFontFamilies(id).value(0) : QString{};
    }();
    return family;
}

namespace mlash::UiTheme {
namespace { QPointer<AppearanceNotifier> changes; bool dark=false,high=false,installed=false; QString preferred="system"; int percent=100;
void updatePreferred() { const auto* hints=qApp->styleHints(); const bool high=hints->accessibility()->contrastPreference()==Qt::ContrastPreference::HighContrast; const auto scheme=high||preferred=="system"?hints->colorScheme():preferred=="dark"?Qt::ColorScheme::Dark:Qt::ColorScheme::Light; applyAppearance(scheme,high); }
}
AppearanceNotifier* notifier() { if (!changes) changes=new AppearanceNotifier(qApp); return changes; }
bool isDark() { return dark; }
int textScale() { return percent; }
QFont bodyFont() {
    auto font=QFontDatabase::systemFont(QFontDatabase::GeneralFont);
    const auto bundled=bundledFontFamily();
#ifdef Q_OS_MACOS
    font.setFamilies({bundled,".AppleSystemUIFont","Helvetica Neue","PingFang SC"});
#else
    font.setFamilies({bundled,"Microsoft YaHei UI","Segoe UI","Noto Sans CJK SC"});
#endif
    font.setPointSizeF(BodyPoints*percent/100.0); font.setWeight(QFont::Normal); font.setStyleHint(QFont::SansSerif); return font;
}
QFont brandFont() {
    // 品牌字：与正文同族、同缩放，仅字号更大；字重统一为 DemiBold（与标题一致），
    // 不再用合成 Bold/可变轴（当前随包字体是静态实例，没有 wght 轴）。
    auto font=bodyFont();
    font.setPointSizeF(design::ShadowrocketStyle::brandPoints*percent/100.0);
    font.setWeight(QFont::DemiBold);
    return font;
}
QFont badgeFont() {
    // 徽标文字画在 24×18、4x 缩放的固定像素画布上，必须用像素字号；字号来自
    // design::ShadowrocketStyle::typography.badgePixelSize，不随 textScale 漂移（零视觉变化）。
    QFont font=bodyFont();
    font.setPixelSize(design::ShadowrocketStyle::typography.badgePixelSize);
    font.setWeight(QFont::DemiBold);
    return font;
}
void setPreferences(const QString& appearance,int scale) { if (!validAppearance(appearance,scale)) return; if (preferred==appearance&&percent==scale) { if (!installed) install(); return; } preferred=appearance; percent=scale; if (!installed) install(); else updatePreferred(); }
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
    SwitchOn=c.switchOn;
    qApp->setFont(bodyFont());
    qApp->setPalette(palette());
    // 诊断开关：量化 QSS 解析 + 逐控件 polish 的耗时（MLASH_STAGE_NO_STYLESHEET=1）。
    if (qEnvironmentVariableIntValue("MLASH_STAGE_NO_STYLESHEET") == 0) qApp->setStyleSheet(styleSheet());
    qApp->style()->setObjectName("mlash-refined"); emit notifier()->changed();
    for (auto* widget:QApplication::topLevelWidgets()) widget->update();
}
void refreshAppearanceBindings() { emit notifier()->changed(); }
void install() {
    if (installed) return;
    installed=true;
#ifdef Q_OS_MACOS
    QFontDatabase::setApplicationFallbackFontFamilies(QChar::Script_Han,{bundledFontFamily(),"PingFang SC","Heiti SC"});
#else
    QFontDatabase::setApplicationFallbackFontFamilies(QChar::Script_Han,{bundledFontFamily(),"Microsoft YaHei UI","Microsoft YaHei","Noto Sans CJK SC"});
#endif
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
    sheet.replace("@PanelBorder",high?QString("1px solid ")+Border:QStringLiteral("none"));
    sheet.replace("@SummaryBorder",high?QString(Border):QStringLiteral("transparent"));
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
        .replace("@ControlMinimum",QString::number(ControlHeight-8)+"px")
        .replace("@ButtonMinimum",QString::number(MinimumTarget-2)+"px")
        .replace("@MinimumTargetContent", QString::number(MinimumTarget - 4))
        .replace("@MinimumTargetPaddingY", QStringLiteral("1px"))
        .replace("@MinimumTarget", QString::number(MinimumTarget))
        .replace("@ControlPaddingX", QString::number(design::ShadowrocketStyle::geometry.panelInset - 2) + QStringLiteral("px"));
    sheet.replace("@NavButtonInnerHeight",QString::number(SidebarItemHeight-2)+"px");
    // Qt's QPushButton style adds its vertical padding to min-height.
    sheet.replace("@HomeControlRowMinimum",QString::number(RowHeight+2)+"px");
    sheet.replace("@SettingRowHeight",QString::number(SettingRowHeight)+"px");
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