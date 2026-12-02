#include "ShadowrocketStyleSheet.h"

namespace banapig::design::ShadowrocketStyle {
QString templateStyleSheet() {
    return QString::fromUtf8(R"(
        /* The application font owns the fallback list; a global QSS family would discard it. */
        QWidget { color: @Ink; }
        QLineEdit, QComboBox, QSpinBox, QAbstractItemView, QTabBar { font-size: @BodyPoints; }
        QWidget#websiteSurface, QWidget#pageSurface, QWidget#mainSurface, QWidget#proxyProfilesPage, QWidget#tunnelProfilesPage { background: @Window; }
        QStackedWidget, QScrollArea { background: transparent; }
        QScrollArea#connectionColumnScroll, QWidget#connectionColumnRows { background: transparent; border: none; }
        QStackedWidget#nodeViews { background: transparent; border-radius: @RadiusMenu; }
        QDialog#importDialog, QDialog#profilePolicyDialog { background: @Window; }
        QDialog#proxyEditorDialog[embeddedTask="true"] { background: @Window; }
        QTabWidget#proxyEditorTabs::pane { background: transparent; border: none; top: 4px; }
        QListWidget#editableNodes, QListWidget#editableGroups { background: @Surface; border: @StrokeOutline solid @Border; border-radius: @RadiusMenu; outline: none; }
        QWidget#importBody { background: transparent; }
        QScrollArea#importScroll { background: transparent; border: none; }
        QLabel#proxyProfileCollectionHeading, QLabel#tunnelProfileCollectionHeading { font-size: @SectionPoints; font-weight: @EmphasisWeight; }
        QLabel#proxyProfileCollectionCount, QLabel#tunnelProfileCollectionCount { color: @Secondary; font-size: @CaptionPoints; padding-left: 4px; }
        /* K1：内容区首行固定 72px（原型 topbar）。左标题/副标题，右状态胶囊与图标钮。 */
        QWidget#topbar { background: @Window; border: none; }
        QToolButton[windowChromeButton="true"] { background: transparent; border: none; border-radius: @RadiusSmall; color: @Secondary; font-size: @BodyPoints; padding: 0; }
        QToolButton[windowChromeButton="true"]:hover { background: @Hover; color: @Ink; }
        QToolButton[windowChromeButton="true"]:pressed { background: @Pressed; }
        QToolButton[destructiveChrome="true"]:hover { background: @Error; color: @OnPrimary; }
        QPushButton[directoryAction="true"] { text-align: left; background: transparent; border: none; border-bottom: @StrokeOutline solid @Separator; border-radius: 0; padding: @Space2 @SpaceOpticalTight; }
        QPushButton[directoryAction="true"]:hover { background: @Hover; }
        QPushButton[directoryAction="true"]:focus[keyboardFocus="true"] { border: @StrokeOutline solid @Focus; border-radius: @RadiusSmall; }
        QLabel#remoteProfileHeading, QLabel#localProfileHeading, QLabel#prototypeSection { padding: 4px 12px 0px 12px; font-weight: @EmphasisWeight; }
        QPushButton[prototypeRow="true"] { text-align: left; background: transparent; border: none; border-radius: 0; padding: 0; }
        QPushButton[taskBack="true"] { background: @Control; color: @Ink; padding: 0; min-width: @ControlInnerHeight; min-height: @ControlInnerHeight; }
        QPushButton[taskBack="true"]:hover { background: @Hover; }
        QPushButton[backLink="true"] { background: transparent; border: none; color: @Primary; padding: @SpaceOpticalText 0; }
        QWidget#settingsSearchStrip { background: @Window; }
        QLineEdit#settingsSearch { min-height: @ControlMinimum; padding-top: @SpaceOpticalText; padding-bottom: @SpaceOpticalText; }
        QPushButton#settingsSearchResults { background: transparent; border: none; color: @Secondary; padding: @SpaceOpticalText @Space1; }
        QPushButton#settingsSearchResults:hover { background: @Hover; color: @Ink; }
        QListWidget#settingsInlineResults { background: @Surface; border: @StrokeOutline solid @Border; border-radius: @RadiusMenu; }
        QListWidget#settingsInlineResults::item { min-height: @SettingRowHeight; padding: 0 12px; border-bottom: @StrokeOutline solid @Separator; }
        QListWidget#settingsInlineResults::item:hover { background: @Hover; }
        QListWidget#settingsInlineResults::item:selected { background: @Selection; color: @Primary; }
        QLabel[caption="true"] { font-size: @CaptionPoints; }
        QToolButton[prototypeIcon="true"] { background: transparent; border: none; padding: 0 @Space1; min-height: @IconButtonMinimum; color: @Primary; }
        QToolButton#browseGroup { color: @Ink; background: @Control; border: none; border-radius: @RadiusControl; padding: 4px 8px; text-align: left; }
        QToolButton#browseGroup:hover { background: @Hover; }
        QToolButton[prototypeIcon="true"]:hover { background: @Hover; }
        QWidget#settingsDirectory, QWidget#profileDetailsPage { background: @Window; }
        QFrame#homeControlSeparator { background: @Separator; border: none; margin-left: @SpaceOpticalSeparatorInset; }
        QLabel#taskTitle { font-size: @DialogPoints; font-weight: @EmphasisWeight; }
        QDialog[embeddedTask="true"] { background: transparent; }
        QLabel#topbarTitle { font-size: @TitlePoints; font-weight: @EmphasisWeight; }
        QLabel#topbarTitle[headingTone="blue"] { color: @HeadingBlue; }
        QLabel#topbarTitle[headingTone="purple"] { color: @HeadingPurple; }
        QLabel#topbarTitle[headingTone="orange"] { color: @HeadingOrange; }
        QLabel#topbarTitle[headingTone="gray"] { color: @HeadingGray; }
        QLabel#topbarTitle[headingTone="pink"] { color: @HeadingPink; }
        QLabel#topbarSubtitle { color: @Secondary; }
        QWidget#topbarStatus { border: @StrokeOutline solid @Border; border-radius: @RadiusControl; background: @Surface; }
        QLabel#topbarDot[state="success"] { color: @Success; }
        QLabel#topbarDot[state="warning"] { color: @Warning; }
        QLabel#topbarDot[state="error"] { color: @Error; }
        QLabel#topbarDot[state="active"] { color: @Primary; }
        QLabel#topbarDot[state="idle"] { color: @Secondary; }
        QLabel#sectionTitle, QLabel#sectionHeading { font-size: @SectionPoints; font-weight: @EmphasisWeight; }
        QLabel#sectionCount { color: @Secondary; }
        QWidget#sidebar { background: @Sidebar; border: none; border-right: @StrokeOutline solid @Separator; }
        QLabel#homeControlTitle { font-weight: 400; }
        QLabel#homeControlValue { color: @Secondary; }
        QLabel#homeControlChevron { color: @Secondary; font-size: @BodyPoints; }
        QPushButton[engineAction="true"]:enabled { color: @Primary; background: @Selection; border-color: @Track; font-weight: @EmphasisWeight; }
        QPushButton[engineAction="true"]:hover:enabled { background: @Hover; }
        QPushButton[engineAction="true"][keyboardFocus="true"]:focus:enabled { border-color: @Focus; }
        QWidget#homeControlRow[first="true"] { border: none; }
        /* K2：第 2 行是按钮（点开浮层菜单），其余两行是普通行；同一套行样式用 property 选中。 */
        QPushButton[controlRow="true"] { background: transparent; border: none; border-radius: @RadiusControl; padding: 0; text-align: left; }
        QPushButton[controlRow="true"]:hover { background: @Hover; }
        QPushButton[controlRow="true"]:pressed { background: @Pressed; }
        QPushButton[controlRow="true"][expanded="true"] { background: @Selection; }
        QPushButton[controlRow="true"][keyboardFocus="true"]:focus { border: @StrokeOutline solid @Focus; }
                QToolButton#homeStatDetails { color: @Primary; }
        QLabel#currentMember { font-size: @BodyPoints; font-weight: @EmphasisWeight; }
        QLabel[secondary="true"] { color: @Secondary; }
        QLabel#secondaryText { color: @Secondary; font-size: @CaptionPoints; }
        QLabel#statusDot[state="success"] { color: @Success; }
        QLabel#statusDot[state="warning"] { color: @Warning; }
        QLabel#statusDot[state="error"] { color: @Error; }
        QLabel#statusDot[state="active"] { color: @Primary; }
        QLabel#statusDot[state="idle"] { color: @Secondary; }
        QLabel#logEmptyState { color: @Secondary; }
        QListView#nodeCards[flat="true"] { border: none; background: transparent; outline: none; }
        QLabel#websiteDelay[state="ok"] { color: @Success; font-weight: @EmphasisWeight; }
        QLabel#websiteDelay[state="failed"] { color: @Error; font-weight: @EmphasisWeight; }
        QLabel#websiteDelay[state="cancelled"] { color: @Secondary; font-weight: @EmphasisWeight; }
        QLabel#websiteDelay[state="untested"] { color: @Secondary; font-weight: @EmphasisWeight; }
        QLabel#websiteDelay[state="pending"] { color: @Primary; font-weight: @EmphasisWeight; }
        QLabel[role="headline"] { font-size: @ValuePoints; font-weight: @EmphasisWeight; }
        QLabel#settingsSubheading { font-size: @BodyPoints; font-weight: @EmphasisWeight; padding-bottom: @SpaceOpticalText; }
        QPushButton#proxyManagement::menu-indicator { image: none; width: 0; height: 0; }
        QLabel#settingName { font-weight: 400; }
        QWidget#settingRow[located="true"] { background: @Selection; border-radius: @RadiusControl; }
        QLabel[summaryTitle="true"] { font-size: @SectionPoints; font-weight: @EmphasisWeight; }
        QPushButton[quiet="true"], QToolButton[quiet="true"] { background: transparent; border-color: transparent; }
        QPushButton[quiet="true"]:hover, QToolButton[quiet="true"]:hover { background: @Hover; }
        QPushButton[quiet="true"]:pressed, QToolButton[quiet="true"]:pressed { background: @Pressed; }
        QPushButton[quiet="true"][keyboardFocus="true"]:focus, QToolButton[quiet="true"][keyboardFocus="true"]:focus { border-color: @Focus; }
        QLabel[summaryMark="true"] { background: @Control; border-radius: @RadiusControl; }
        QLabel#websiteMark[summaryMark="true"] { background: @ArtworkSurface; }
        QLabel#websiteDelay { font-size: @ValuePoints; font-weight: @EmphasisWeight; }
        QLabel[metricValue="true"] { font-size: @ValuePoints; font-weight: @EmphasisWeight; }
        QListWidget#proxyGroups { border: none; background: transparent; outline: none; }
        QFrame#sidebarDivider { background: @Separator; border: none; }
        QListWidget#navigation { border: none; background: transparent; outline: none; }
        QLabel[groupTitle="true"] { padding-left: @Space2; }
        QToolButton#toggleSidebar { min-height: @NavButtonInnerHeight; max-height: @NavButtonInnerHeight; padding: 0; border: @StrokeOutline solid transparent; border-radius: @RadiusControl; }
        QToolButton#nodeSearchToggle:enabled, QToolButton#nodeLocateButton:enabled, QToolButton#nodeToolsButton:enabled { color: @Secondary; }
        QToolButton[navigationItem="true"] { min-height: @RowStandard; max-height: @RowStandard; padding: 0; border: none; background: transparent; }
        QLabel#nodeHeadingTitle { font-size: @SectionPoints; font-weight: @EmphasisWeight; }
        QLabel#nodeHeadingCount { color: @Secondary; font-size: @CaptionPoints; }
        /* 行内按钮：28 内容 + 2 padding + 2 border = 32（最小命中区），恰好放进行高 36 的控件行。 */
QPushButton#homeConnectivityTest { min-height: @MinimumTargetContent; padding: @MinimumTargetPaddingY @ControlPaddingX; }
QPushButton, QToolButton { font-size: @BodyPoints; min-height: @ControlMinimum; padding: 0 @Space3; border: @StrokeOutline solid transparent; border-radius: @RadiusControl; background: @Control; }
        QToolButton { min-height: @IconButtonMinimum; padding: 0 @Space2; }
        /* S2：按钮三档（规范 §5.1）。档位由 WindowParts::button 声明；这里只用 token 给
           高度/内距/轮廓：内容 34 + 上下描边 = 36（ControlHeight），主动作水平16。 */
        QPushButton[buttonTier="primary"] { min-height: @ButtonMinimum; padding: 0 @Space4; }
        QPushButton[buttonTier="secondary"] { min-height: @ButtonMinimum; padding: 0 @Space3; border-color: @Track; }
        QPushButton[buttonTier="quiet"] { min-height: @ButtonMinimum; padding: 0 @Space2; }
        QPushButton[buttonTier="quiet"][iconOnly="true"] { min-width: @IconButtonMinimum; max-width: @IconButtonMinimum; min-height: @IconButtonMinimum; max-height: @IconButtonMinimum; padding: 0; }
        QPushButton#homeRouteRow { min-height: @HomeControlRowMinimum; padding: 0; }
        QPushButton:hover, QToolButton:hover { background: @Hover; }
        QPushButton:pressed, QToolButton:pressed { background: @Pressed; }
        QPushButton[keyboardFocus="true"]:focus, QToolButton[keyboardFocus="true"]:focus { border: @StrokeOutline solid @Focus; }
        QPushButton[prototypeRow="true"]:hover, QPushButton[prototypeRow="true"]:pressed { background: transparent; border: none; }
        QPushButton[prototypeRow="true"][keyboardFocus="true"]:focus { border: none; }
        QToolButton::menu-indicator { image: none; width: 0px; }
        QListView#nodeList { background: @Surface; border: none; border-radius: @RadiusRow; outline: none; }
        QListWidget#groupChoices { background: transparent; border: none; outline: none; }
        QListWidget#groupChoices::item { padding: @SpaceOpticalText @Space2; border-radius: @RadiusSmall; }
        QListWidget#groupChoices::item:hover { background: @Hover; }
        QListWidget#groupChoices::item:selected { background: @Selection; color: @Ink; }
        QToolButton#testGroupButton { padding-right: @TrailingGlyphInset; }
        QToolButton#testGroupButton::menu-button { width: 20px; border: none; background: transparent; }
        QToolButton#testGroupButton::menu-arrow { image: none; }
        QPushButton#recentNodes { padding-right: @TrailingActionInset; }
        QPushButton#recentNodes::menu-indicator { image: none; width: 0; height: 0; }
        QPushButton[danger="true"]:enabled, QToolButton[danger="true"]:enabled { color: @Error; }
        QLabel#emptyState { color: @Secondary; padding: 0px; }
        QPushButton[primary="true"]:enabled, QToolButton[primary="true"]:enabled, QPushButton[visualPrimary="true"]:enabled { background: @Primary; color: @OnPrimary; border-color: @Primary; font-weight: @EmphasisWeight; }
        QPushButton[primary="true"]:hover:enabled, QToolButton[primary="true"]:hover:enabled, QPushButton[visualPrimary="true"]:hover:enabled { background: @PrimaryPressed; }
        QPushButton[primary="true"]:pressed:enabled, QToolButton[primary="true"]:pressed:enabled, QPushButton[visualPrimary="true"]:pressed:enabled { background: @PrimaryPressed; border-color: @Focus; }
        QPushButton[primary="true"][keyboardFocus="true"]:focus:enabled, QToolButton[primary="true"][keyboardFocus="true"]:focus:enabled, QPushButton[visualPrimary="true"][keyboardFocus="true"]:focus:enabled { border-color: @Focus; }
        QPushButton:checked, QToolButton:checked { background: @Selection; color: @Ink; border-color: @Border; }
        QLineEdit, QComboBox, QSpinBox { min-height: @ControlMinimum; padding: 0 @Space2; border: @StrokeOutline solid @Border; border-radius: @RadiusControl; background: @Surface; }
        QLineEdit[keyboardFocus="true"]:focus, QComboBox[keyboardFocus="true"]:focus, QSpinBox[keyboardFocus="true"]:focus { border: @StrokeOutline solid @Focus; }
        QLineEdit QToolButton { min-width: 0; min-height: 0; padding: 0; margin: 0; border: none; background: transparent; }
        QLineEdit QToolButton:hover { background: @Hover; }
        QComboBox::drop-down { border: none; width: 20px; }
        QComboBox[customChevron="true"]::down-arrow { image: none; }
        QHeaderView::section { background: @Surface; color: @Secondary; padding: @SpaceOpticalRow @SpaceOpticalTight; border: none; border-bottom: @StrokeOutline solid @Separator; }
        QTableView { border: none; border-radius: @RadiusSmall; selection-background-color: palette(highlight); selection-color: palette(highlighted-text); }
        QTableView::item:selected { background: @Selection; color: @Ink; }
        QTableView::item:hover:!selected { background: @Hover; }
        QTableView::item { padding: 0px 4px; border-bottom: @StrokeOutline solid @Separator; }
        QPlainTextEdit { background: @Surface; border: @StrokeOutline solid @Border; border-radius: @RadiusControl; padding: @Space2; }
        QTextEdit#versionChangesDetails { background: @Surface; border: @StrokeOutline solid @Border; border-radius: @RadiusControl; padding: 8px; }
        QTextEdit#versionChangesDetails[keyboardFocus="true"]:focus { border: @StrokeOutline solid @Focus; }
        QPlainTextEdit[formField="true"] { background: @Surface; border: @StrokeOutline solid @Border; border-radius: @RadiusControl; padding: @SpaceOpticalTight; }
        QPlainTextEdit[readingSurface="true"] { background: @Surface; border: @StrokeOutline solid @Separator; border-radius: @RadiusMenu; padding: @Space3; }
        QToolButton[filterActive="true"] { background: @Selection; color: @Primary; }
        QPlainTextEdit[keyboardFocus="true"]:focus { border: @StrokeOutline solid @Focus; }
        QScrollBar:vertical { background: transparent; width: 8px; margin: 0; }
        QScrollBar::handle:vertical { background: @Track; border-radius: @RadiusSmall; min-height: 24px; }
        QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
        QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: transparent; }
        QTabWidget::pane { background: @Surface; border: none; border-radius: @RadiusControl; }
        QTabBar { background: @Control; border-radius: @RadiusControl; }
        QTabBar::tab { padding: @SpaceOpticalCompact @Space3; margin: @SpaceHairline; min-height: 18px; background: transparent; color: @Secondary; border: @StrokeOutline solid transparent; border-radius: @RadiusTab; }
        QWidget[controlToolbar="true"] QTabBar::tab { min-height: @ControlMinimum; padding: 0 @Space3; margin: 0; }
        QTabBar::tab:selected { background: @Surface; color: @Ink; border: @StrokeOutline solid @Border; font-weight: @EmphasisWeight; }
        QTabBar::tab:hover:!selected { background: @Hover; }
        QTabBar[keyboardFocus="true"]::tab:selected { border-color: @Focus; }
        QTabBar[engineTabs="true"] { background: transparent; }
        QTabBar[engineTabs="true"]::tab { font-weight: @EmphasisWeight; }
        QTabBar[engineTabs="true"]::tab:selected { background: @Selection; border-color: @Border; font-weight: @EmphasisWeight; }
        QTabBar[engineTabs="true"][keyboardFocus="true"]::tab:selected { border-color: @Focus; }
        QTabWidget#wireGuardDetailTabs QPushButton,
        QPushButton#wireGuardOpenService, QLineEdit#wireGuardTarget,
        QLabel#wireGuardProfileStatus, QTableWidget#wireGuardPeerTable { font-weight: @EmphasisWeight; }
        QTableWidget#wireGuardPeerTable::item { padding: 0 @SpaceOpticalTight; }
        QLineEdit#wireGuardTarget { placeholder-text-color: @Secondary; }
        /* K8：设置页三组平铺行，52px 高，行间只用分隔线（原型 .setting-row）。 */
        QWidget#settingRow { min-height: @SettingRowHeight; }
        QLabel#settingIcon { background: transparent; border-radius: @RadiusControl; }
        QLabel#settingChevron { color: @Secondary; font-size: @BodyPoints; }
        QLabel#settingValue { color: @Secondary; }
        QWidget#settingsActions { border-top: @StrokeOutline solid @Separator; padding-top: @SpaceOpticalInset; }
        QDialog { background: @Window; }
        QDialogButtonBox QPushButton { min-width: 64px; min-height: @ButtonMinimum; padding: 0 @Space3; }
        QScrollBar:horizontal { background: transparent; height: 8px; margin: 0; }
        QScrollBar::handle:horizontal { background: @Track; border-radius: @RadiusSmall; min-width: 24px; }
        QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { width: 0; }
        QScrollBar::add-page:horizontal, QScrollBar::sub-page:horizontal { background: transparent; }
        QWidget:disabled { color: @Disabled; }
        QToolTip { background: @Surface; color: @Ink; border: @StrokeOutline solid @Border; padding: @SpaceOpticalTight; }
        QStatusBar { background: @Window; border-top: @StrokeOutline solid @Border; }
        QStatusBar::item { border: none; }
        QStatusBar QLabel#operationMessage { padding-left: @SpaceOpticalInset; color: @Secondary; }
        /* 控制区的失败原因行（V5）：用告警色，与普通说明文字区分；成功时不显示。 */
        QLabel#homeControlHint[state="error"] { color: @Error; }
        QLabel#nodeGroupHint { color: @Secondary; }
        /* 菜单分组标题（V4）：禁用 action 默认会被画成灰色，这里统一压低对比并缩小上下留白。 */
        QMenu::item:disabled { color: @Disabled; }
        QFrame#statusAlarm { background: @Window; border: @StrokeOutline solid @Border; border-radius: @RadiusControl; }
        QLabel#operationAlarm { color: @Ink; font-size: @CaptionPoints; font-weight: @EmphasisWeight; }
        QTextEdit#statusAlarmReason { background: @Window; border: @StrokeOutline solid @Border; border-radius: @RadiusControl; padding: @SpaceOpticalTight; }
        QTextEdit#statusAlarmReason[keyboardFocus="true"]:focus { border-color: @Focus; }
        QToolButton[statusAction="true"] { min-height: 0; padding: @SpaceOpticalHairline @SpaceOpticalCompact; background: transparent; color: @Secondary; font-size: @CaptionPoints; }
        QToolButton[statusAction="true"]:hover { background: @Hover; color: @Ink; }
        QToolButton[statusAction="true"]:pressed { background: @Pressed; }
        QToolButton[statusAction="true"][keyboardFocus="true"]:focus { border-color: @Focus; }
        QToolButton#websiteResultDetails { min-height: 0; padding: @SpaceOpticalText; }
        QToolButton#contextHelp, QToolButton#websiteMethod { min-width: 0; min-height: 0; padding: 0; border-radius: @RadiusGroup; color: @Secondary; }
        QToolButton#websiteResultDetails[keyboardFocus="true"]:focus { padding: @SpaceOpticalText; }
        QToolButton#statusDetails { min-height: 0; padding: @SpaceHairline @Space2; border-color: transparent; background: transparent; }
        QToolButton#statusDetails:hover { background: @Hover; }
        QToolButton#statusDetails[keyboardFocus="true"]:focus { border-color: @Focus; }
        QPushButton[mode] { min-width: 35px; }
        /* 配置卡片内的名称、来源和动作。 */
        QWidget#proxyProfileQuickImport { background: transparent; }
        QWidget#proxyProfileImportField { background: @Surface; border: @StrokeOutline solid @Border; border-radius: @RadiusControl; }
        QWidget#proxyProfileImportField[editing="true"] { border-color: @Focus; }
        QLineEdit#proxyProfileImportInput, QLineEdit#proxyProfileImportInput[keyboardFocus="true"]:focus {
            min-height: @ControlInnerHeight; padding: 0; background: transparent; border: none;
        }
        QToolButton#proxyProfileBrowse { min-height: @IconButtonMinimum; min-width: @IconButtonMinimum; padding: 0; }
        QPushButton#proxyProfileQuickSubmit, QPushButton#importSubscription { min-height: @ButtonMinimum; padding: 0 @Space3; border-radius: @RadiusControl; }
        QPushButton#proxyProfileQuickSubmit { min-width: 44px; }
        QPushButton#importSubscription { min-width: 37px; }
        QPushButton#importSubscription:enabled { background: @Control; border-color: transparent; }
        QPushButton#importSubscription:hover:enabled { background: @Hover; }
        QPushButton#importSubscription:pressed:enabled { background: @Pressed; }
        QPushButton#importSubscription[keyboardFocus="true"]:focus:enabled { border-color: @Focus; }
        QListView#proxyProfileList, QListView#tunnelProfileList { border: none; background: transparent; outline: none; }
        QListView#proxyProfileList::item, QListView#tunnelProfileList::item { border: none; background: transparent; }
        QWidget#profileDropMarker { background: @Primary; }
        QFrame#profileToolDivider { background: @Separator; border: none; }
        QFrame#profileCard { margin: @Space2; }
        QListView#proxyProfileList[keyboardFocus="true"]:focus QFrame#profileCard[selected="true"], QListView#tunnelProfileList[keyboardFocus="true"]:focus QFrame#profileCard[selected="true"] { border: @ProfileCurrentBorder solid @Focus; }
        QLabel#profileCardTitle[summaryTitle="true"] { font-size: @SectionPoints; font-weight: @EmphasisWeight; }
        QLabel#profileCardTime { color: @Secondary; font-size: @CaptionPoints; padding: 0; }
        QLabel[cardState="true"] { color: @Secondary; font-size: @CaptionPoints; }
        QLabel[cardState="true"][tone="success"] { color: @Success; }
        QLabel[cardState="true"][tone="warning"] { color: @Warning; }
        QLabel[cardState="true"][tone="error"] { color: @Error; }
        QFrame#proxyReadStatus { background: @Surface; border: @StrokeOutline solid @Border; border-radius: @RadiusMenu; }
        QToolButton[profileCardIcon="true"] { padding: 0; background: transparent; border-color: transparent; border-radius: @RadiusRow; }
        QToolButton[profileCardIcon="true"]:hover:enabled { background: @Hover; }
        QToolButton[profileCardIcon="true"]:pressed:enabled { background: @Pressed; }
        QToolButton[profileCardIcon="true"]:disabled { background: transparent; border-color: @Separator; }
        QLabel#profileRowMark { background: @Control; border-radius: @RadiusMenu; }
        /* K3：右侧抽屉（410px），原型 .drawer。 */
        QFrame#nodeDetailsDrawer { background: @Surface; border: none; }
QFrame#nodeDetailsDrawer[inspectorMode="side"] { border-left: @StrokeOutline solid @Border; }
QFrame#nodeDetailsDrawer QScrollArea#drawerScroll { background: transparent; border: none; }
QFrame#nodeDetailsDrawer QWidget#drawerBody { background: transparent; }
        QLabel#drawerTitle { font-size: @SectionPoints; font-weight: @EmphasisWeight; }
        QLabel#drawerSub { color: @Secondary; }
        QWidget#drawerKeyValue { border-bottom: @StrokeOutline solid @Separator; min-height: @RowStandard; }
        QLabel#drawerKey { color: @Secondary; }

        QFrame[surfaceRole="panel"], QFrame#panel, QFrame#homeControlCard,
        QFrame#overviewTrafficPanel,
        QFrame#backupForm, QFrame#profileImportGroup, QFrame#remoteProfileGroup, QFrame#localProfileGroup,
        QFrame#homeMetrics, QFrame#overview, QFrame#trafficChart {
            background: @Surface; border: @StrokeOutline solid @Border; border-radius: @RadiusMenu;
        }
        /* Content sections share one surface; Control belongs only to controls and explicit inset tools. */
        QFrame#settingsGroup, QFrame#prototypeGroup, QFrame#settingsDnsSection, QFrame[surfaceRole="card"][settingsCard="true"] {
            background: @Surface; border: @StrokeOutline solid @Border; border-radius: @RadiusMenu;
        }
        QFrame[surfaceRole="card"], QFrame[summaryCard="true"], QFrame#profileCard {
            background: @Surface; border: @StrokeOutline solid @Border; border-radius: @RadiusMenu;
        }
        QFrame#profileCard { border: @ProfileCardBorder solid @Track; }
        QFrame#profileCard:hover { border-color: @Secondary; }
        QFrame#profileCard[selected="true"] { background: @Surface; border-color: @Track; }
        QFrame#profileCard[currentSubscription="true"] { background: @Surface; border: @ProfileCurrentBorder solid @Primary; }
        QWidget[surfaceRole="inset"] { background: @Control; border: none; border-radius: @RadiusControl; }
        QLabel[textRole="body"] { font-size: @BodyPoints; font-weight: 400; }
        QLabel[textRole="body"][emphasized="true"] { font-weight: @EmphasisWeight; }
        QLabel[textRole="caption"], QLabel[caption="true"], QLabel#trafficSampledAt, QLabel#lastWebsiteTest {
            font-size: @CaptionPoints; font-weight: 400;
        }
        QLabel[textRole="section"] { font-size: @SectionPoints; font-weight: @EmphasisWeight; }
        QLabel[textRole="dialogTitle"] { font-size: @DialogPoints; font-weight: @EmphasisWeight; }
        QLabel[textRole="pageTitle"] { font-size: @TitlePoints; font-weight: @EmphasisWeight; }
        QLabel[textRole="metric"] { font-size: @ValuePoints; font-weight: @EmphasisWeight; }
        QPlainTextEdit[textRole="code"], QPlainTextEdit#proxyEntryYaml { font-family: @MonoFamily; font-size: @BodyPoints; }
    )");
}
} // namespace banapig::design::ShadowrocketStyle
