#include "ShadowrocketStyleSheet.h"

namespace banapig::design::ShadowrocketStyle {
QString templateStyleSheet() {
    return QString::fromUtf8(R"(
        /* The application font owns the fallback list; a global QSS family would discard it. */
        QWidget { color: @Ink; }

        QWidget#websiteSurface, QWidget#pageSurface, QWidget#mainSurface, QWidget#proxyProfilesPage, QWidget#tunnelProfilesPage { background: @Window; }
        QStackedWidget, QScrollArea { background: transparent; }
        QScrollArea#connectionColumnScroll, QWidget#connectionColumnRows { background: transparent; border: none; }
        QStackedWidget#nodeViews { background: transparent; border-radius: @RadiusMenu; }
        QDialog#importDialog, QDialog#profilePolicyDialog { background: @Window; }
        QDialog#proxyEditorDialog[embeddedTask="true"] { background: @Window; }
        QTabWidget#proxyEditorTabs::pane { background: transparent; border: none; top: @Space1; }
        QListWidget#editableNodes, QListWidget#editableGroups { background: @Surface; border: @StrokeOutline solid @Border; border-radius: @RadiusMenu; outline: none; }
        QWidget#importBody { background: transparent; }
        QScrollArea#importScroll { background: transparent; border: none; }

        QLabel#proxyProfileCollectionCount, QLabel#tunnelProfileCollectionCount { color: @Secondary; padding-left: @Space1; }
        /* K1: The top bar aligns the title and the window actions. */
        QWidget#topbar { background: @Window; border: none; }
        QToolButton[windowChromeButton="true"] { background: transparent; border: none; border-radius: @RadiusSmall; color: @Secondary; font-size: @BodyPoints; padding: 0; }
        QToolButton[windowChromeButton="true"]:hover:enabled { background: @Hover; color: @Ink; }
        QToolButton[windowChromeButton="true"]:pressed:enabled { background: @Pressed; }
        QToolButton[destructiveChrome="true"]:hover:enabled { background: @Error; color: @OnPrimary; }
        QPushButton[directoryAction="true"] { text-align: left; background: transparent; border: none; border-bottom: @StrokeOutline solid @Separator; border-radius: 0; padding: @Space2 @SpaceOpticalTight; }
        QPushButton[directoryAction="true"]:hover:enabled { background: @Hover; }
        QPushButton[directoryAction="true"]:focus[keyboardFocus="true"] { border: @StrokeOutline solid @Focus; border-radius: @RadiusSmall; }
        QLabel#remoteProfileHeading, QLabel#localProfileHeading, QLabel#prototypeSection { padding: @Space1 @Space3 0 @Space3; }
        QPushButton[prototypeRow="true"] { text-align: left; background: transparent; border: none; border-radius: 0; padding: 0; }
        QPushButton[taskBack="true"] { background: @Control; color: @Ink; padding: 0; min-width: @ControlInnerHeight; min-height: @ControlInnerHeight; }
        QPushButton[taskBack="true"]:hover:enabled { background: @Hover; }
        QPushButton[backLink="true"] { background: transparent; border: none; color: @Brand; padding: @SpaceOpticalText 0; }
        QWidget#settingsSearchStrip { background: @Window; }
        QLineEdit#settingsSearch { min-height: @ControlMinimum; padding-top: 0; padding-bottom: 0; }
        QPushButton#settingsSearchResults { background: transparent; border: none; color: @Secondary; padding: @SpaceOpticalText @Space1; }
        QPushButton#settingsSearchResults:hover:enabled { background: @Hover; color: @Ink; }
        QListWidget#settingsInlineResults { background: @Surface; border: @StrokeOutline solid @Border; border-radius: @RadiusMenu; }
        QListWidget#settingsInlineResults::item { min-height: @SettingRowHeight; padding: 0 @Space3; border-bottom: @StrokeOutline solid @Separator; }
        QListWidget#settingsInlineResults::item:hover { background: @Hover; }
        QListWidget#settingsInlineResults::item:selected { background: @Selection; color: @Brand; }

        QToolButton[prototypeIcon="true"] { background: transparent; border: none; padding: 0 @Space1; min-height: @IconButtonMinimum; color: @Brand; }
        QToolButton#browseGroup { color: @Ink; background: transparent; border: none; border-radius: @RadiusControl; padding: 0 @Space1; text-align: left; }
        QToolButton#browseGroup:hover:enabled { background: @Hover; }
        QToolButton[prototypeIcon="true"]:hover:enabled { background: @Hover; }
        QWidget#settingsDirectory, QWidget#profileDetailsPage, QDialog#settingsWindow { background: @Window; }
        QListWidget#settingsWindowCategories { outline: none; background: @Sidebar; border: none; border-right: @StrokeOutline solid @Separator; padding: @Space2; }
        QListWidget#settingsWindowCategories::item { padding: 0 @Space2; border-radius: @RadiusControl; }
        QListWidget#settingsWindowCategories::item:hover { background: @Hover; }
        QListWidget#settingsWindowCategories::item:selected { background: @Selection; color: @Brand; font-weight: @EmphasisWeight; }
        QFrame#homeControlSeparator { background: @Separator; border: none; margin-left: @SpaceOpticalSeparatorInset; }


        QDialog[embeddedTask="true"] { background: transparent; }

        QLabel#topbarTitle[headingTone="blue"] { color: @Ink; }
        QLabel#topbarTitle[headingTone="purple"] { color: @Ink; }
        QLabel#topbarTitle[headingTone="orange"] { color: @Ink; }
        QLabel#topbarTitle[headingTone="gray"] { color: @Ink; }
        QLabel#topbarTitle[headingTone="pink"] { color: @Ink; }
        QLabel#topbarSubtitle { color: @Secondary; }
        QWidget#topbarStatus { border: @StrokeOutline solid @Border; border-radius: @RadiusControl; background: @Surface; }
        QLabel#topbarDot[state="success"] { color: @Success; }
        QLabel#topbarDot[state="warning"] { color: @Warning; }
        QLabel#topbarDot[state="error"] { color: @Error; }
        QLabel#topbarDot[state="active"] { color: @Brand; }
        QLabel#topbarDot[state="idle"] { color: @Secondary; }

        QLabel#sectionCount { color: @Secondary; }
        QWidget#sidebar { background: @Sidebar; border: none; border-right: @StrokeOutline solid @Separator; }

        QPushButton[engineAction="true"]:enabled { color: @Brand; background: @Selection; border-color: @Track; font-weight: @EmphasisWeight; }
        QPushButton[engineAction="true"]:hover:enabled { background: @Hover; }
        QPushButton[engineAction="true"][keyboardFocus="true"]:focus:enabled { border-color: @Focus; }
        QWidget#homeControlRow[first="true"] { border: none; }
        /* K2: The menu trigger and passive rows share the row geometry. */
        QPushButton[controlRow="true"] { background: transparent; border: none; border-radius: @RadiusControl; padding: 0; margin: 0; text-align: left; }
        QPushButton[controlRow="true"]:hover:enabled { background: @Hover; }
        QPushButton[controlRow="true"]:pressed:enabled { background: @Pressed; }
        QPushButton[controlRow="true"][expanded="true"] { background: @Selection; }
        QPushButton[controlRow="true"][keyboardFocus="true"]:focus { border: @StrokeOutline solid @Focus; }
                QToolButton#homeStatDetails { color: @Brand; }

        QLabel[secondary="true"] { color: @Secondary; }
        QLabel#secondaryText { color: @Secondary; }
        QLabel#statusDot[state="success"] { color: @Success; }
        QLabel#statusDot[state="warning"] { color: @Warning; }
        QLabel#statusDot[state="error"] { color: @Error; }
        QLabel#statusDot[state="active"] { color: @Brand; }
        QLabel#statusDot[state="idle"] { color: @Secondary; }
        QLabel#logEmptyState { color: @Secondary; }
        QListView#nodeCards[flat="true"] { border: none; background: transparent; outline: none; }
        QLabel#websiteDelay[state="ok"] { color: @Success; }
        QLabel#websiteDelay[state="failed"] { color: @Error; }
        QLabel#websiteDelay[state="cancelled"] { color: @Secondary; }
        QLabel#websiteDelay[state="untested"] { color: @Secondary; }
        QLabel#websiteDelay[state="pending"] { color: @Brand; }

        QLabel#settingsSubheading { padding-bottom: @SpaceOpticalText; }
        QPushButton#proxyManagement::menu-indicator { image: none; width: 0; height: 0; }

        QWidget#settingRow[located="true"] { background: @Selection; border-radius: @RadiusControl; }

        QPushButton[quiet="true"], QToolButton[quiet="true"] { background: transparent; border-color: transparent; }
        QPushButton[quiet="true"]:hover:enabled, QToolButton[quiet="true"]:hover:enabled { background: @Hover; }
        QPushButton[quiet="true"]:pressed:enabled, QToolButton[quiet="true"]:pressed:enabled { background: @Pressed; }
        QPushButton[quiet="true"][keyboardFocus="true"]:focus, QToolButton[quiet="true"][keyboardFocus="true"]:focus { border-color: @Focus; }
        QLabel[summaryMark="true"] { background: @Control; border-radius: @RadiusControl; }
        QLabel#websiteMark[summaryMark="true"] { background: @ArtworkSurface; }


        QListWidget#proxyGroups { border: none; background: transparent; outline: none; }
        QListWidget#navigation { border: none; background: transparent; outline: none; }
        QLabel[groupTitle="true"] { padding-left: @Space2; }
        QToolButton#toggleSidebar { min-height: @NavButtonInnerHeight; max-height: @NavButtonInnerHeight; padding: 0; border: @StrokeOutline solid transparent; border-radius: @RadiusControl; }
        QToolButton#nodeLocateButton:enabled, QToolButton#nodeToolsButton:enabled { color: @Secondary; }
        QToolButton[navigationItem="true"] { min-height: @RowStandard; max-height: @RowStandard; margin: 0; padding: 0; border: none; background: transparent; }

        QLabel#nodeHeadingCount { color: @Secondary; }
        /* Visible surfaces and outer hit regions derive from the same font-aware metrics. */
QPushButton, QToolButton { min-height: @ControlMinimum; margin: @ControlVisualInset 0; padding: 0 @Space3; border: @StrokeOutline solid transparent; border-radius: @RadiusControl; background: @Control; }
        QToolButton { min-height: @IconButtonMinimum; padding: 0 @Space2; }
        /* S2: WindowParts declares the button tiers.
           Control height includes the border. */
        QPushButton[buttonTier="primary"] { min-height: @ButtonMinimum; padding: 0 @Space4; }
        QPushButton[buttonTier="secondary"] { min-height: @ButtonMinimum; padding: 0 @Space3; border-color: @Border; }
        QPushButton[buttonTier="quiet"] { min-height: @ButtonMinimum; padding: 0 @Space2; }
        QPushButton[buttonTier="quiet"][iconOnly="true"] { min-width: @IconButtonWidthMinimum; max-width: @IconButtonWidthMinimum; min-height: @ButtonMinimum; max-height: @ButtonMinimum; padding: 0; }
        QPushButton#homeRouteRow { padding: 0; }
        QPushButton:hover:enabled, QToolButton:hover:enabled { background: @Hover; }
        QPushButton:pressed:enabled, QToolButton:pressed:enabled { background: @Pressed; }
        QPushButton[keyboardFocus="true"]:focus, QToolButton[keyboardFocus="true"]:focus { border: @StrokeOutline solid @Focus; }
        QPushButton[prototypeRow="true"], QPushButton[prototypeRow="true"]:hover, QPushButton[prototypeRow="true"]:pressed, QPushButton[prototypeRow="true"]:checked { background: transparent; border: none; padding: 0; margin: 0; }
        QPushButton[prototypeRow="true"][keyboardFocus="true"]:focus { border: none; }
        QToolButton[menuItem="true"], QToolButton[menuItem="true"]:checked, QToolButton[menuItem="true"][keyboardFocus="true"]:focus { min-height: 0; padding: 0; border: none; background: transparent; }
        QToolButton::menu-indicator { image: none; width: 0; }
        QListView#nodeList { background: @Surface; border: none; border-radius: @RadiusRow; outline: none; }
        QFrame#connectionNodesCard QListView#nodeList { background: transparent; border-radius: 0; }
        QListWidget#groupChoices { background: transparent; border: none; outline: none; }
        QListWidget#groupChoices::item { padding: @SpaceOpticalText @Space2; border-radius: @RadiusSmall; }
        QListWidget#groupChoices::item:hover { background: @Hover; }
        QListWidget#groupChoices::item:selected { background: @Selection; color: @Ink; }
        QToolButton#testGroupButton { padding-right: @TrailingGlyphInset; }
        QToolButton#testGroupButton::menu-button { width: @MenuIndicatorWidth; border: none; background: transparent; }
        QToolButton#testGroupButton::menu-arrow { image: none; }
        QPushButton#recentNodes { padding-right: @TrailingActionInset; }
        QPushButton#recentNodes::menu-indicator { image: none; width: 0; height: 0; }
        QPushButton[danger="true"]:enabled, QToolButton[danger="true"]:enabled { color: @Error; }
        QLabel#emptyState { color: @Secondary; padding: 0; }
        QPushButton[primary="true"]::menu-indicator { subcontrol-origin: padding; subcontrol-position: center right; right: @Space1; width: @Space3; height: @Space3; }
        QPushButton[primary="true"]:enabled, QToolButton[primary="true"]:enabled { background: @Primary; color: @OnPrimary; border-color: @Primary; font-weight: @EmphasisWeight; }
        QPushButton[primary="true"]:hover:enabled, QToolButton[primary="true"]:hover:enabled { background: @PrimaryHover; border-color: @PrimaryHover; }
        QPushButton[primary="true"]:pressed:enabled, QToolButton[primary="true"]:pressed:enabled { background: @PrimaryPressed; border-color: @Focus; }
        QPushButton[primary="true"][keyboardFocus="true"]:focus:enabled, QToolButton[primary="true"][keyboardFocus="true"]:focus:enabled { border-color: @Focus; }
        QPushButton:checked, QToolButton:checked { background: @Selection; color: @Brand; border-color: transparent; }
        QProgressBar { min-height: @Space2; max-height: @Space2; border: none; border-radius: @RadiusSmall; background: @Control; }
        QProgressBar::chunk { background: @Primary; border-radius: @RadiusSmall; }
        QLineEdit, QComboBox { min-height: @ControlMinimum; margin: @ControlVisualInset 0; padding: 0 @Space2; border: @StrokeOutline solid @Border; border-radius: @RadiusControl; background: @Surface; }
        QLineEdit:hover:enabled, QComboBox:hover:enabled { border-color: @Track; }
        QLineEdit[keyboardFocus="true"]:focus, QComboBox[keyboardFocus="true"]:focus { border: @StrokeOutline solid @Focus; }
        QLineEdit QToolButton { min-width: 0; min-height: 0; padding: 0; margin: 0; border: none; background: transparent; }
        QLineEdit QToolButton:hover:enabled { background: @Hover; }
        QAbstractSpinBox QLineEdit { min-height: 0; margin: 0; padding: 0; border: none; background: transparent; }
        QComboBox::drop-down { border: none; width: @MenuIndicatorWidth; }
        QComboBox[customChevron="true"]::down-arrow { image: none; }
        QHeaderView::section { background: @Control; color: @Secondary; padding: @SpaceOpticalRow @SpaceOpticalTight; border: none; border-bottom: @StrokeOutline solid @Separator; }
        QTableView { border: none; border-radius: @RadiusSmall; selection-background-color: palette(highlight); selection-color: palette(highlighted-text); }
        QTableView::item:selected { background: @Selection; color: @Ink; }
        QTableView::item:hover:!selected { background: @Hover; }
        QTableView::item { padding: 0 @Space1; border-bottom: @StrokeOutline solid @Separator; }
        QPlainTextEdit { background: @Surface; border: @StrokeOutline solid @Border; border-radius: @RadiusControl; padding: @Space2; }
        QTextEdit#versionChangesDetails { background: @Surface; border: @StrokeOutline solid @Border; border-radius: @RadiusControl; padding: @Space2; }
        QTextEdit#versionChangesDetails[keyboardFocus="true"]:focus { border: @StrokeOutline solid @Focus; }
        QPlainTextEdit[formField="true"] { background: @Surface; border: @StrokeOutline solid @Border; border-radius: @RadiusControl; padding: @SpaceOpticalTight; }
        QPlainTextEdit[readingSurface="true"] { background: @Surface; border: @StrokeOutline solid @Separator; border-radius: @RadiusMenu; padding: @Space3; }
        QToolButton[filterActive="true"] { background: @Selection; color: @Brand; }
        QPlainTextEdit[keyboardFocus="true"]:focus { border: @StrokeOutline solid @Focus; }
        QScrollBar:vertical { background: transparent; width: @ScrollBarThickness; margin: 0; }
        QScrollBar::handle:vertical { background: @Track; border-radius: @RadiusSmall; min-height: @ScrollBarHandleMinimum; }
        QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
        QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: transparent; }
        QTabWidget::pane { background: @Surface; border: none; border-radius: @RadiusControl; }
        QTabBar { background: @Control; border-radius: @RadiusControl; }
        QTabBar::tab { padding: @SpaceOpticalCompact @Space3; margin: @SpaceHairline; min-height: @TabLabelMinimumHeight; background: transparent; color: @Secondary; border: @StrokeOutline solid transparent; border-radius: @RadiusTab; }
        QWidget[controlToolbar="true"] QTabBar::tab { min-height: @ControlInnerHeight; padding: 0 @Space3; margin: 0; }
        QTabBar::tab:selected { background: @Surface; color: @Brand; border: @StrokeOutline solid @Border; font-weight: @EmphasisWeight; }
        QTabBar::tab:hover:!selected { background: @Hover; color: @Ink; }
        QTabBar[keyboardFocus="true"]::tab:selected { border-color: @Focus; }
        QTabBar[engineTabs="true"] { background: transparent; }
        QTabBar[engineTabs="true"]::tab { font-weight: @EmphasisWeight; }
        QTabBar[engineTabs="true"]::tab:selected { background: @Selection; border-color: @Border; font-weight: @EmphasisWeight; }
        QTabBar[engineTabs="true"][keyboardFocus="true"]::tab:selected { border-color: @Focus; }
        QTabWidget#wireGuardDetailTabs QPushButton,
        QPushButton#wireGuardOpenService, QLineEdit#wireGuardTarget,

        QTableWidget#wireGuardPeerTable::item { padding: 0 @SpaceOpticalTight; }
        QLineEdit#wireGuardTarget { placeholder-text-color: @Secondary; }
        /* K8: Separators divide settings rows within a group. */
        QLabel#settingIcon { background: transparent; border-radius: @RadiusControl; }
        QLabel#settingChevron { color: @Secondary; }
        QLabel#settingValue { color: @Secondary; }
        QDialog { background: @Window; }
        QDialogButtonBox QPushButton { min-width: @DialogActionMinimumWidth; min-height: @ButtonMinimum; padding: 0 @Space3; }
        QScrollBar:horizontal { background: transparent; height: @ScrollBarThickness; margin: 0; }
        QScrollBar::handle:horizontal { background: @Track; border-radius: @RadiusSmall; min-width: @ScrollBarHandleMinimum; }
        QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { width: 0; }
        QScrollBar::add-page:horizontal, QScrollBar::sub-page:horizontal { background: transparent; }
        QWidget:disabled { color: @Disabled; }
        QToolTip { background: @Surface; color: @Ink; border: @StrokeOutline solid @Border; padding: @SpaceOpticalTight; }
        QStatusBar { background: @Window; border-top: @StrokeOutline solid @Border; }
        QStatusBar::item { border: none; }
        QStatusBar QLabel#operationMessage { padding-left: @SpaceOpticalInset; color: @Secondary; }
        /* V5: The control area uses error styling for failed actions. */
        QLabel#nodeGroupHint { color: @Secondary; }
        /* V4: Menu section labels use the shared secondary color and spacing. */
        QMenu::item:disabled { color: @Disabled; }
        QFrame#statusAlarm { background: @Window; border: @StrokeOutline solid @Border; border-radius: @RadiusControl; }
        QLabel#operationAlarm { color: @Ink; }
        QTextEdit#statusAlarmReason { background: @Window; border: @StrokeOutline solid @Border; border-radius: @RadiusControl; padding: @SpaceOpticalTight; }
        QTextEdit#statusAlarmReason[keyboardFocus="true"]:focus { border-color: @Focus; }
        QToolButton[statusAction="true"] { min-height: 0; padding: @SpaceOpticalHairline @SpaceOpticalCompact; background: transparent; color: @Secondary; font-size: @CaptionPoints; }
        QToolButton[statusAction="true"]:hover:enabled { background: @Hover; color: @Ink; }
        QToolButton[statusAction="true"]:pressed:enabled { background: @Pressed; }
        QToolButton[statusAction="true"][keyboardFocus="true"]:focus { border-color: @Focus; }
        QToolButton#websiteResultDetails { min-height: 0; padding: @SpaceOpticalText; }
        QToolButton#contextHelp { min-width: 0; min-height: 0; padding: 0; border-radius: @RadiusGroup; color: @Secondary; }
        QToolButton#websiteResultDetails[keyboardFocus="true"]:focus { padding: @SpaceOpticalText; }
        QToolButton#statusDetails { min-height: 0; padding: @SpaceHairline @Space2; border-color: transparent; background: transparent; }
        QToolButton#statusDetails:hover:enabled { background: @Hover; }
        QToolButton#statusDetails[keyboardFocus="true"]:focus { border-color: @Focus; }
        QPushButton[mode] { min-width: @ModeButtonMinimumWidth; }
        /* Names, sources and actions inside profile cards. */
        QWidget#proxyProfileQuickImport { background: transparent; }
        QWidget#proxyProfileImportField { background: @Surface; border: @StrokeOutline solid @Border; border-radius: @RadiusControl; }
        QWidget#proxyProfileImportField[editing="true"] { border-color: @Focus; }
        QLineEdit#proxyProfileImportInput, QLineEdit#proxyProfileImportInput[keyboardFocus="true"]:focus {
            min-height: @ControlInnerHeight; margin: 0; padding: 0; background: transparent; border: none;
        }
        QToolButton#proxyProfileBrowse { min-height: @IconButtonMinimum; min-width: @IconButtonWidthMinimum; margin: 0; padding: 0; }
        QPushButton#proxyProfileQuickSubmit, QPushButton#importSubscription { min-height: @ButtonMinimum; padding: 0 @Space3; border-radius: @RadiusControl; }
        QPushButton#proxyProfileQuickSubmit { min-width: @QuickSubmitMinimumWidth; }
        QPushButton#importSubscription { min-width: @ImportActionMinimumWidth; }
        QPushButton#importSubscription:enabled { background: @Control; border-color: transparent; }
        QPushButton#importSubscription:hover:enabled { background: @Hover; }
        QPushButton#importSubscription:pressed:enabled { background: @Pressed; }
        QPushButton#importSubscription[keyboardFocus="true"]:focus:enabled { border-color: @Focus; }
        QListView#proxyProfileList, QListView#tunnelProfileList { border: none; background: transparent; outline: none; }
        QListView#proxyProfileList::item, QListView#tunnelProfileList::item { border: none; background: transparent; }
        QWidget#profileDropMarker { background: @Primary; }
        QFrame#profileToolDivider, QFrame#runtimeRouteDivider { background: @Separator; border: none; }
        QFrame#profileCard { margin: 0; }
        QListView#proxyProfileList[keyboardFocus="true"]:focus QFrame#profileCard[selected="true"], QListView#tunnelProfileList[keyboardFocus="true"]:focus QFrame#profileCard[selected="true"] { border: @ProfileCurrentBorder solid @Focus; }

        QLabel#profileCardTime { color: @Secondary; padding: 0; }
        QLabel[cardState="true"] { color: @Secondary; }
        QLabel[cardState="true"][tone="success"] { color: @Success; }
        QLabel[cardState="true"][tone="warning"] { color: @Warning; }
        QLabel[cardState="true"][tone="error"] { color: @Error; }
        QFrame#proxyReadStatus { background: @Surface; border: @StrokeOutline solid @Border; border-radius: @RadiusMenu; }
        QToolButton[profileCardIcon="true"] { padding: 0; background: transparent; border-color: transparent; border-radius: @RadiusRow; }
        QToolButton[profileCardIcon="true"]:hover:enabled { background: @Hover; }
        QToolButton[profileCardIcon="true"]:pressed:enabled { background: @Pressed; }
        QToolButton[profileCardIcon="true"]:disabled { background: transparent; border-color: @Separator; }
        QLabel#profileRowMark { background: @Control; border-radius: @RadiusMenu; }
        /* K3: Right-side details drawer. */
        QFrame#nodeDetailsDrawer { background: @Surface; border: none; }
QFrame#nodeDetailsDrawer[inspectorMode="side"] { border-left: @StrokeOutline solid @Border; }
QFrame#nodeDetailsDrawer QScrollArea#drawerScroll { background: transparent; border: none; }
QFrame#nodeDetailsDrawer QWidget#drawerBody { background: transparent; }

        QLabel#drawerSub { color: @Secondary; }
        QWidget#drawerKeyValue { border-bottom: @StrokeOutline solid @Separator; min-height: @RowStandard; }
        QLabel#drawerKey { color: @Secondary; }

        QFrame[surfaceRole="panel"], QFrame#panel, QFrame#homeControlCard,
        QFrame#overviewTrafficPanel,
        QFrame#profileImportGroup, QFrame#remoteProfileGroup, QFrame#localProfileGroup,
        QFrame#homeMetrics, QFrame#trafficChart {
            background: @Surface; border: @StrokeOutline solid @Border; border-radius: @RadiusMenu;
        }
        /* Content sections share one surface; Control belongs only to controls and explicit inset tools. */
        QFrame#settingsGroup, QFrame#prototypeGroup, QFrame#settingsDnsSection, QFrame[surfaceRole="card"][settingsCard="true"] {
            background: @Surface; border: @StrokeOutline solid @Border; border-radius: @RadiusMenu;
        }
        QFrame[surfaceRole="card"], QFrame[summaryCard="true"], QFrame#profileCard {
            background: @Surface; border: @StrokeOutline solid @Border; border-radius: @RadiusMenu;
        }
        QFrame#profileCard { border: none; border-bottom: 1px solid @Separator; border-radius: 0; }
        QFrame#profileCard:hover { background: @Hover; border-color: @Border; }
        QFrame#profileCard[selected="true"] { background: @Surface; border-color: @Border; }
        QFrame#profileCard[currentSubscription="true"] { background: @Surface; border-color: @Separator; }
        QWidget[surfaceRole="inset"] { background: @Control; border: none; border-radius: @RadiusControl; }







        QPlainTextEdit[textRole="code"], QPlainTextEdit#proxyEntryYaml { font-family: @MonoFamily; font-size: @BodyPoints; }
    )");
}
} // namespace banapig::design::ShadowrocketStyle
