cmake_minimum_required(VERSION 3.24)
project(Banapig VERSION 0.1.21 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
find_package(Qt6 6.10.2 EXACT REQUIRED COMPONENTS Core Widgets Network)
find_package(Qt6 6.10.2 EXACT REQUIRED COMPONENTS LinguistTools)
if(WIN32)
    find_package(Qt6 6.10.2 EXACT REQUIRED COMPONENTS ZlibPrivate)
    set(BANAPIG_ZLIB_TARGET Qt6::ZlibPrivate)
else()
    find_package(ZLIB REQUIRED)
    set(BANAPIG_ZLIB_TARGET ZLIB::ZLIB)
endif()
include(FetchContent)
set(YAML_CPP_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(YAML_CPP_BUILD_TOOLS OFF CACHE BOOL "" FORCE)
set(YAML_CPP_INSTALL OFF CACHE BOOL "" FORCE)
set(YAML_BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
FetchContent_Declare(yaml_cpp GIT_REPOSITORY https://github.com/jbeder/yaml-cpp.git
    GIT_TAG f7320141120f720aecc4c32be25586e7da9eb978 GIT_SHALLOW FALSE)
FetchContent_MakeAvailable(yaml_cpp)
set(ZSTD_BUILD_PROGRAMS OFF CACHE BOOL "" FORCE)
set(ZSTD_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(ZSTD_BUILD_SHARED OFF CACHE BOOL "" FORCE)
set(ZSTD_BUILD_STATIC ON CACHE BOOL "" FORCE)
set(ZSTD_LEGACY_SUPPORT OFF CACHE BOOL "" FORCE)
set(ZSTD_MULTITHREAD_SUPPORT OFF CACHE BOOL "" FORCE)
FetchContent_Declare(zstd
    URL https://codeload.github.com/facebook/zstd/tar.gz/ac66b19e6bd6b83238bf008eecc1298105298532
    URL_HASH SHA256=566ea800f5df33b0b76e3fb2b93f95ffb58e82449074341b11ff2882b10cbc64
    SOURCE_SUBDIR build/cmake DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_MakeAvailable(zstd)
FetchContent_Declare(qrcodegen
    URL https://codeload.github.com/nayuki/QR-Code-generator/tar.gz/720f62bddb7226106071d4728c292cb1df519ceb
    URL_HASH SHA256=d80795686f3e58448c7b76830bb5c40847b7eaae1996c28f0422a029b66c2bb0)
FetchContent_MakeAvailable(qrcodegen)
add_library(banapig_qrcode STATIC "${qrcodegen_SOURCE_DIR}/cpp/qrcodegen.cpp")
target_include_directories(banapig_qrcode PUBLIC "${qrcodegen_SOURCE_DIR}/cpp")

add_library(banapig_domain STATIC
    src/common/Translation.h src/common/Translation.cpp
    src/common/TranslationScope.h src/common/TranslationScope.cpp
    src/domain/LocalizedText.h src/domain/LocalizedText.cpp
    src/domain/ConfigBuilder.h src/domain/ConfigBuilder.cpp src/domain/RuleDraft.h src/domain/RuleDraft.cpp src/domain/ProviderEdits.h src/domain/ProviderEdits.cpp src/domain/ProxyEdits.h src/domain/ProxyEdits.cpp src/domain/MrsSnapshot.h src/domain/MrsSnapshot.cpp src/domain/WireGuardConfig.h src/domain/WireGuardConfig.cpp src/domain/TunPolicy.h src/domain/TunPolicy.cpp src/domain/RuntimeFailure.h src/domain/Completion.h src/domain/PreparedProfile.h src/domain/WireGuardProfile.h
    src/domain/Types.h src/domain/Types.cpp src/domain/ConnectionColumns.h
    src/domain/CleanupState.h src/domain/ErrorCategory.h src/domain/ErrorCategory.cpp
    src/domain/LinkState.h src/domain/LinkState.cpp
    src/domain/LinkProjection.h src/domain/LinkProjection.cpp
    src/domain/Validation.h src/domain/Validation.cpp
    src/domain/ConnectionViewPrefs.h src/domain/ConnectionViewPrefs.cpp
    src/domain/WebsiteTargets.h src/domain/WebsiteTargets.cpp
    src/domain/TunOptions.h src/domain/TunOptions.cpp
    src/domain/BackupPlanValue.h src/domain/BackupPlanValue.cpp
    src/domain/HotkeyBindings.h src/domain/HotkeyBindings.cpp
    src/domain/TrafficLedger.cpp
    src/domain/TrafficLedger.h)
target_include_directories(banapig_domain PUBLIC src)
target_link_libraries(banapig_domain PUBLIC Qt6::Core Qt6::Network yaml-cpp::yaml-cpp libzstd_static)
# Pin the upstream catalog as source, then compile it with this exact Qt toolchain.
file(SHA256 "${CMAKE_CURRENT_SOURCE_DIR}/resources/i18n/qt6/qtbase_zh_CN.ts" BANAPIG_QT_CATALOG_SHA)
if(NOT BANAPIG_QT_CATALOG_SHA STREQUAL "e63a70eedd900438ec1c63877c525bcda5c8292803bf0e228995de09fb9ddeb7")
    message(FATAL_ERROR "Qt framework translation source integrity mismatch")
endif()
qt_add_lrelease(TS_FILES resources/i18n/banapig_zh_CN.ts resources/i18n/banapig_en.ts resources/i18n/qt6/qtbase_zh_CN.ts QM_FILES_OUTPUT_VARIABLE BANAPIG_QM_FILES)
qt_add_resources(banapig_domain banapig_translations PREFIX "/i18n" BASE "${CMAKE_CURRENT_BINARY_DIR}" FILES ${BANAPIG_QM_FILES})
add_custom_target(update_translations COMMAND Qt6::lupdate "${CMAKE_CURRENT_SOURCE_DIR}/src" -tr-function-alias "translate+=localized" -no-obsolete -ts "${CMAKE_CURRENT_SOURCE_DIR}/resources/i18n/banapig_zh_CN.ts" VERBATIM)

add_library(banapig_engine STATIC
    src/app/OperationReceipts.h src/app/OperationReceipts.cpp
    src/app/StartupHealth.h src/app/StartupHealth.cpp
    src/app/ManagedAppUpdate.h src/app/ManagedAppUpdate.cpp src/app/UpdateArchive.h src/app/UpdateArchive.cpp
    src/common/Async.h src/app/AppUpdateSource.h src/app/AppUpdateSource.cpp src/app/ConnectivityProbe.h src/app/ConnectivityProbe.cpp src/app/AccessCheckSession.h src/app/AccessCheckSession.cpp src/app/AccessCheckBatch.h src/app/AccessCheckBatch.cpp src/app/AppController.h src/app/ListenerObservation.cpp src/app/ListenerObservation.h src/app/AppController.cpp
    src/app/AppControllerTraffic.cpp
    src/app/AppControllerTraffic.h
    src/app/TrafficLedgerStore.cpp
    src/app/TrafficLedgerStore.h src/app/AppControllerLiveViews.cpp src/app/AppControllerLinkState.cpp src/app/AppControllerRuntime.cpp src/app/AppControllerPreferences.cpp src/app/AppControllerDiagnostics.cpp src/app/AppControllerLifecycle.cpp src/app/RuntimeStop.h src/app/RuntimeStop.cpp src/app/AppControllerBackup.cpp src/app/AppControllerCoreUpdate.cpp src/app/AppControllerAppUpdate.cpp src/app/AppUpdateSchedule.h src/app/AppUpdateSchedule.cpp src/app/AppControllerProfiles.cpp src/app/AppControllerTransaction.cpp src/app/AppControllerProxySwitch.cpp
    src/app/ProfileMaintenance.h src/app/ProfileMaintenance.cpp
    src/app/AppControllerWireGuard.cpp
    src/app/ConnectionSession.h src/app/ConnectionSession.cpp
    src/app/HomeMetrics.h src/app/HomeMetrics.cpp
    src/app/HomeNodeProbe.h src/app/HomeNodeProbe.cpp
    src/app/ProtocolLink.h src/app/ProtocolLink.cpp src/app/ProtocolInbox.h src/app/ProtocolInbox.cpp
    src/app/OutboundDiagnostics.h src/app/OutboundDiagnostics.cpp
    src/app/ServiceDiagnostics.h src/app/ServiceDiagnostics.cpp
    src/app/WebsiteTests.h src/app/WebsiteTests.cpp src/app/GroupDelayTests.h src/app/GroupDelayTests.cpp
    src/core/CoreDtos.h src/core/CoreDtos.cpp src/core/CoreApi.h src/core/MihomoClient.h src/core/MihomoClient.cpp src/core/MihomoEndpoints.cpp src/core/CoreManager.h src/core/CoreManager.cpp
    src/core/CoreVersionProbe.h src/core/CoreVersionProbe.cpp
    src/profile/CoreUpdate.h src/profile/CoreUpdate.cpp src/profile/OfficialCoreSource.h src/profile/OfficialCoreSource.cpp
      src/core/TunSession.h src/core/TunSession.cpp src/platform/TunApiGate.h src/platform/TunApiGate.cpp
    src/core/WireGuardSession.h src/core/WireGuardSession.cpp


    src/profile/WireGuardStore.h src/profile/WireGuardStore.cpp

    src/profile/ProxyImpact.h src/profile/ProxyImpact.cpp

    src/profile/GeoData.h src/profile/GeoData.cpp
    src/profile/ProfileStore.h src/profile/ProfileStore.cpp
    src/profile/VersionChanges.h src/profile/VersionChanges.cpp

    src/profile/NodeLinks.h src/profile/NodeLinks.cpp
     src/profile/YamlFields.cpp  src/profile/ProviderPolicy.cpp
    src/profile/GeoDependencies.h src/profile/GeoDependencies.cpp
    src/app/NodeDirectorySession.h src/app/NodeDirectorySession.cpp
    src/profile/NodeDirectoryReader.h src/profile/NodeDirectoryReader.cpp
    src/app/PreparedGeo.h src/app/PreparedGeo.cpp
    src/app/AutomaticDownload.h src/app/AutomaticDownload.cpp
    src/app/InstallerIntegration.h src/app/InstallerIntegration.cpp
    src/app/InstallerCommand.h src/app/InstallerCommand.cpp
    src/app/ApplicationDataCleanup.h src/app/ApplicationDataCleanup.cpp
    src/storage/InstallerJournal.h src/storage/InstallerJournal.cpp src/storage/UpdateCheckStamp.h src/storage/UpdateCheckStamp.cpp
    src/profile/SubscriptionDownloader.h src/profile/SubscriptionDownloader.cpp
    src/profile/SubscriptionInfo.h src/profile/SubscriptionInfo.cpp
    src/profile/BackupArchive.h src/profile/BackupArchive.cpp src/profile/LocalBackup.h src/profile/LocalBackup.cpp
    src/profile/RemoteBackup.h src/profile/RemoteBackup.cpp src/profile/WebDavClient.h src/profile/WebDavClient.cpp
    src/common/AtomicFile.h src/common/AtomicFile.cpp
    src/platform/PlatformServices.h src/platform/ProxyCoordinator.h src/platform/ProxyCoordinator.cpp
    src/platform/GlobalHotkeys.h
    src/diagnostics/Diagnostics.h src/diagnostics/Diagnostics.cpp src/diagnostics/StartupProbe.h src/diagnostics/StartupProbe.cpp src/platform/ProcessMetrics.h)
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/resources/update-trust.json" BANAPIG_UPDATE_TRUST)
configure_file(resources/UpdateTrust.h.in "${CMAKE_CURRENT_BINARY_DIR}/generated/UpdateTrust.h" @ONLY)
target_include_directories(banapig_engine PUBLIC src PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
target_sources(banapig_engine PRIVATE src/app/SignedUpdateMetadata.h src/app/SignedUpdateMetadata.cpp src/platform/UpdateSignature.h)
target_link_libraries(banapig_engine PUBLIC banapig_domain Qt6::Core Qt6::Network yaml-cpp::yaml-cpp libzstd_static ${BANAPIG_ZLIB_TARGET})
target_compile_definitions(banapig_engine PUBLIC BANAPIG_VERSION="${PROJECT_VERSION}")
if(WIN32)
    add_library(banapig_distribution STATIC src/platform/windows/distribution/MetadataFile.cpp src/platform/windows/distribution/VersionReferences.cpp src/platform/windows/distribution/VerifiedRemoval.cpp src/platform/windows/distribution/DataRemoval.cpp src/platform/windows/distribution/PayloadRemoval.cpp src/platform/windows/distribution/VersionGc.cpp src/platform/windows/HelperIdentity.cpp src/platform/windows/distribution/UninstallCleanup.cpp src/platform/windows/distribution/Payload.cpp src/platform/windows/distribution/InstallState.cpp src/platform/windows/distribution/InstallProtection.cpp src/platform/windows/distribution/BootstrapProcess.cpp)
    set_target_properties(banapig_distribution PROPERTIES AUTOMOC OFF AUTORCC OFF)
    target_include_directories(banapig_distribution PUBLIC src)
    target_compile_definitions(banapig_distribution PRIVATE UNICODE _UNICODE)
    target_link_libraries(banapig_distribution PUBLIC bcrypt advapi32 shell32 user32)
    set_source_files_properties(resources/bootstrap.rc PROPERTIES OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/resources/brand/banapig-app-icon.ico;${CMAKE_CURRENT_BINARY_DIR}/generated/banapig_version.h")
    add_executable(BanapigLauncher WIN32 src/platform/windows/distribution/LauncherMain.cpp resources/bootstrap.rc)
    add_executable(BanapigUpdater WIN32 src/platform/windows/distribution/UpdaterMain.cpp resources/bootstrap.rc)
    foreach(role Launcher Updater)
        set_target_properties(Banapig${role} PROPERTIES AUTOMOC OFF AUTORCC OFF)
        target_link_libraries(Banapig${role} PRIVATE banapig_distribution)
        target_include_directories(Banapig${role} PRIVATE resources "${CMAKE_BINARY_DIR}/generated")
        target_compile_definitions(Banapig${role} PRIVATE UNICODE _UNICODE BANAPIG_VERSION_STRING="${PROJECT_VERSION}" BANAPIG_VERSION_MAJOR=${PROJECT_VERSION_MAJOR} BANAPIG_VERSION_MINOR=${PROJECT_VERSION_MINOR} BANAPIG_VERSION_PATCH=${PROJECT_VERSION_PATCH})
        if(MINGW)
            target_link_options(Banapig${role} PRIVATE -static -static-libgcc -static-libstdc++ -municode)
        endif()
    endforeach()
    target_link_libraries(banapig_engine PUBLIC banapig_distribution)
    target_sources(banapig_engine PRIVATE src/platform/windows/TunNative.h src/platform/windows/TunNative.cpp src/platform/windows/WindowChromeNative.h src/platform/windows/WindowChromeNative.cpp)
    target_sources(banapig_engine PRIVATE src/platform/windows/ProtocolRegistry.cpp src/platform/windows/UpdateSignature.cpp)
    target_sources(banapig_engine PRIVATE src/platform/windows/WindowsServices.cpp src/platform/windows/ProcessMetrics.cpp src/platform/windows/PortableCrypto.cpp src/platform/windows/GlobalHotkeys.cpp)
    target_link_libraries(banapig_engine PRIVATE wininet crypt32 advapi32 iphlpapi ws2_32 psapi bcrypt user32 shell32 ole32 dwmapi)
    target_compile_definitions(banapig_engine PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)
else()
    target_sources(banapig_engine PRIVATE src/platform/UnsupportedDistribution.cpp src/platform/UnsupportedServices.cpp src/platform/UnsupportedMetrics.cpp src/platform/UnsupportedCrypto.cpp src/platform/UnsupportedHotkeys.cpp src/platform/UnsupportedUpdateSignature.cpp)
endif()
if(MSVC)
    target_compile_options(banapig_engine PUBLIC /utf-8 /W4 /permissive-)
else()
    target_compile_options(banapig_engine PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_library(banapig_ui STATIC src/ui/UiText.h src/ui/UiText.cpp src/ui/UiDialogs.h src/ui/UiDialogs.cpp src/ui/ProfileCollectionTools.h src/ui/ProfileCollectionTools.cpp src/ui/NodeDirectoryView.h src/ui/NodeDirectoryView.cpp src/ui/LinkHelpers.h src/ui/LinkHelpers.cpp src/ui/PageServices.h src/ui/PageObjects.cpp src/ui/MainWindowPageServices.cpp src/ui/RouteKey.cpp src/ui/ContainerBinding.h src/ui/ContainerBinding.cpp src/ui/Route.h src/ui/Route.cpp src/ui/ViewIds.h src/ui/ViewIds.cpp src/ui/StatusSentence.h src/ui/StatusSentence.cpp src/ui/FeedbackSync.h src/ui/FeedbackSync.cpp src/ui/PageLifecycle.h src/ui/PageLifecycle.cpp src/ui/ToolWindowRegistry.h src/ui/ToolWindowRegistry.cpp src/ui/StatusShape.h src/ui/StatusShape.cpp src/ui/SkeletonBlock.h src/ui/SkeletonBlock.cpp src/ui/UsageDelegate.h src/ui/UsageDelegate.cpp src/ui/MenuSection.h src/ui/ContextNote.h src/ui/SettingsSearch.h src/ui/SettingsSearch.cpp src/ui/CompactSpinBox.h src/ui/MainWindow.h src/ui/BrandSignature.h src/ui/BrandSignature.cpp src/ui/BrandWordmark.h src/ui/BrandWordmark.cpp src/ui/ReadingFrame.h src/ui/ReadingFrame.cpp src/ui/WorkspaceSwitcher.h src/ui/WorkspaceSwitcher.cpp src/ui/WindowControls.h src/ui/WindowControls.cpp src/ui/SidebarLayout.h src/ui/SidebarLayout.cpp src/ui/SidebarTraffic.h src/ui/SidebarTraffic.cpp src/ui/FrostedMaterial.h src/ui/FrostedMaterial.cpp src/ui/NavigationItem.cpp src/ui/NavigationItem.h src/ui/NavigationButton.cpp src/ui/NavigationButton.h src/ui/MainWindow.cpp src/ui/MainWindowChrome.cpp src/ui/MainWindowData.cpp src/ui/MainWindowFeedback.cpp src/ui/MainWindowState.cpp src/ui/MainWindowRulesState.cpp src/ui/MainWindowNavigation.cpp src/ui/MainWindowHome.cpp src/ui/TunnelPeersPage.cpp src/ui/MainWindowSettings.cpp src/ui/MainWindowProxy.cpp src/ui/MainWindowNodeDetails.cpp src/ui/MainWindowProfiles.cpp src/ui/MainWindowProfileImport.cpp src/ui/MainWindowProfileActions.cpp src/ui/ProfileCardList.h src/ui/ProfileCardList.cpp src/ui/ProxyProfilesPage.h src/ui/ProxyProfilesPage.cpp
    src/ui/ProxyConnectionsPage.cpp src/ui/ProxyConnectionsPage.h src/ui/ProxyTestsPage.cpp src/ui/ProxyTestsPage.h src/ui/ProxyLogsPage.cpp src/ui/ProxyLogsPage.h src/ui/TunnelLogsPage.cpp src/ui/TunnelLogsPage.h src/ui/LogPanel.cpp src/ui/LogPanel.h src/ui/WindowOutline.cpp src/ui/WindowOutline.h src/ui/SelectionAccent.cpp src/ui/SelectionAccent.h src/ui/OverviewTrafficPanel.cpp src/ui/OverviewTrafficPanel.h src/ui/OverviewTrafficChart.cpp src/ui/OverviewTrafficChart.h  src/ui/TunnelProfilesPage.h src/ui/TunnelProfilesPage.cpp src/ui/ImportSource.h src/ui/ImportSource.cpp src/ui/SmokeRunner.cpp src/ui/DashboardCardButton.h src/ui/ChevronToolButton.h src/ui/MenuPushButton.h src/ui/WindowUiFactories.h src/ui/SettingRow.h src/ui/ProfileCardWidget.h src/ui/ProfileCardWidget.cpp src/ui/NodeNameDelegate.h src/ui/NodeCardDelegate.h src/ui/NodeCardView.h src/ui/ProxySwitch.h src/ui/DetailsDrawer.h src/ui/DetailsDrawer.cpp src/ui/NodeRowModel.h src/ui/NodeRowDelegate.h src/ui/NodeRowView.h src/ui/WindowChrome.h src/ui/NodeFilter.cpp
    src/ui/NodeSelectionHint.h src/ui/NodeSelectionHint.cpp
    src/ui/ProviderDefinitionDialog.h src/ui/YamlFormEditor.h src/ui/YamlFormEditor.cpp
    src/ui/TunnelPeersPage.h
    src/ui/ConnectionDetailsDialog.h src/ui/ConnectionDetailsDialog.cpp src/ui/ProviderDefinitionDialog.cpp src/ui/ProviderPolicyDialog.cpp
    src/ui/TaskWorkspace.h src/ui/TaskWorkspace.cpp
    src/ui/SettingsTaskWindow.h src/ui/SettingsTaskWindow.cpp src/ui/SettingsWindow.h src/ui/SettingsWindow.cpp
    src/ui/RuntimeSettingsDialog.h src/ui/RuntimeSettingsDialog.cpp
    src/ui/ValueWheelPolicy.h src/ui/ValueWheelPolicy.cpp
    src/ui/AlarmDialog.h src/ui/AlarmDialog.cpp
    src/ui/ProfileTaskWindow.h src/ui/ProfileTaskWindow.cpp
    src/ui/TaskWindowSpec.h src/ui/TaskWindowSpec.cpp
    src/ui/MenuToggleItem.h src/ui/MenuToggleItem.cpp
    src/ui/ProvidersDialog.h src/ui/ProvidersDialog.cpp src/ui/ProviderActionsToolbar.h
    src/ui/SettingsDnsSection.h src/ui/SettingsDnsSection.cpp
    src/ui/SettingsUpdateSection.h src/ui/SettingsUpdateSection.cpp
    src/ui/BackupPlanEditor.h src/ui/BackupPlanEditor.cpp
    src/ui/SettingsBackupSection.h src/ui/SettingsBackupSection.cpp
    src/ui/DialogDraftGuard.h src/ui/DialogDraftGuard.cpp
    src/ui/OperationClaim.h src/ui/OperationClaim.cpp
    src/ui/ProfileChangesDialog.h src/ui/ProfileChangesDialog.cpp
    src/ui/TunDialog.h src/ui/TunDialog.cpp
    src/ui/BackupDialog.h src/ui/BackupDialog.cpp src/ui/LocalBackupDialog.h src/ui/LocalBackupDialog.cpp
    src/ui/GuiHost.h src/ui/GuiHost.cpp
    src/ui/WebsiteTestsPage.h src/ui/WebsiteTestsPage.cpp
    src/ui/WebsiteTargetsDialog.h src/ui/WebsiteTargetsDialog.cpp
    src/ui/RuleOverlayDialog.h src/ui/RuleOverlayDialog.cpp
    src/ui/RuleBuilderPanel.h src/ui/RuleResultsToolbar.h
    src/ui/DnsDialog.h src/ui/DnsDialog.cpp
    src/ui/ProxyEditorDialog.h src/ui/ProxyEditorDialog.cpp src/ui/ProxyDefinitionDialog.h src/ui/ProxyDefinitionDialog.cpp
    src/ui/NodeLinksImportDialog.h src/ui/NodeLinksImportDialog.cpp src/ui/ProxyRemovalDialog.h src/ui/ProxyRemovalDialog.cpp
    src/ui/NodeLinksEditor.h src/ui/NodeLinksEditor.cpp
    src/ui/ProxyChainDialog.h src/ui/ProxyChainDialog.cpp
    src/ui/ProtocolImportQueue.h src/ui/ProtocolImportQueue.cpp
    src/ui/ProtocolSettingsDialog.h src/ui/ProtocolSettingsDialog.cpp
    src/ui/ProxyBypassDialog.h src/ui/ProxyBypassDialog.cpp
    src/ui/CoreUpdateDialog.h src/ui/CoreUpdateDialog.cpp
    src/ui/MainWindowWireGuard.cpp
    src/ui/MainWindowWorkspaces.cpp src/ui/MainWindowOverview.cpp
    src/ui/AppUpdateDialog.h src/ui/AppUpdateDialog.cpp
    src/ui/RemoteBackupDialog.h src/ui/RemoteBackupDialog.cpp
    src/ui/GeoDataDialog.h src/ui/GeoDataDialog.cpp
    src/ui/HomeMetricsView.h src/ui/HomeMetricsView.cpp
    src/ui/OutboundDialog.h src/ui/OutboundDialog.cpp
    src/ui/HotkeysDialog.h src/ui/HotkeysDialog.cpp
    src/ui/ConnectionOptions.h src/ui/ConnectionOptions.cpp src/ui/ConnectionSearchPopup.h src/ui/ConnectionSearchPopup.cpp src/ui/ConnectionColumnsPopup.h src/ui/ConnectionColumnsPopup.cpp
    src/ui/ActivityTableModel.h src/ui/ActivityTableModel.cpp resources/brand.qrc resources/flags.qrc
    src/ui/ImportDialog.h src/ui/ImportDialog.cpp src/ui/ImportSourceStack.h src/ui/ProxyTableModel.h src/ui/ProxyTableModel.cpp
    src/ui/NodePresentation.h src/ui/NodePresentation.cpp
    src/ui/WidgetStyle.h src/ui/WidgetStyle.cpp
    src/ui/UiTheme.h src/ui/UiTheme.cpp
    src/ui/UiDpi.h
    src/ui/design/UiDesignTokens.h src/ui/design/ShadowrocketStyle.h
    src/ui/design/ShadowrocketStyleSheet.h src/ui/design/ShadowrocketStyleSheet.cpp
    src/ui/UiIcons.h src/ui/UiIcons.cpp resources/services.qrc
    src/ui/ThemedIcon.h src/ui/ThemedIcon.cpp
    src/ui/EmptyState.h src/ui/EmptyState.cpp
    src/ui/PrivilegeServicePanel.h src/ui/PrivilegeServicePanel.cpp
    src/ui/FormLayout.h src/ui/FormLayout.cpp
    src/ui/TaskFooter.h src/ui/TaskFooter.cpp
    src/ui/TaskColumns.h src/ui/TaskColumns.cpp
    src/ui/SettingsGroup.h src/ui/SettingsGroup.cpp src/ui/SettingsIcon.h src/ui/SettingsIcon.cpp src/ui/TaskSection.h src/ui/TaskSection.cpp src/ui/ActionRow.h src/ui/CoreVersionCatalog.h
    src/ui/TaskEmbedding.h src/ui/TaskEmbedding.cpp
    src/ui/SettingsDisclosure.h src/ui/SettingsDisclosure.cpp
    src/ui/InlineTaskSection.h src/ui/InlineTaskSection.cpp
    src/ui/InlineDismiss.h src/ui/InlineDismiss.cpp
    src/ui/OverviewProjection.h src/ui/OverviewProjection.cpp
    src/ui/TrayController.h src/ui/TrayController.cpp)
target_link_libraries(banapig_ui PUBLIC banapig_engine Qt6::Widgets banapig_qrcode)
target_sources(banapig_ui PRIVATE src/ui/RuleBuilderPanel.h src/ui/RuleBuilderPanel.cpp)
target_sources(banapig_ui PRIVATE src/ui/LanguagePreferenceRow.h src/ui/LanguagePreferenceRow.cpp)
target_sources(banapig_ui PRIVATE src/ui/OverviewNodeSummary.h src/ui/OverviewNodeSummary.cpp src/ui/OverviewAccessCheck.h src/ui/OverviewAccessCheck.cpp src/ui/OverviewAccessCard.h src/ui/OverviewAccessCard.cpp src/ui/OverviewBanner.h src/ui/OverviewBanner.cpp src/ui/design/OverviewLayout.h src/ui/OverviewTargetGrid.h src/ui/OverviewPageLifecycle.cpp src/ui/OverviewAccessDetails.h src/ui/OverviewAccessDetails.cpp)

add_executable(Banapig WIN32 src/main.cpp src/qualification/QualificationRun.h src/qualification/QualificationRun.cpp)
set_target_properties(Banapig PROPERTIES OUTPUT_NAME Banapig)
target_link_libraries(Banapig PRIVATE banapig_ui)
if(WIN32)
    configure_file(resources/banapig_version.h.in "${CMAKE_CURRENT_BINARY_DIR}/generated/banapig_version.h" @ONLY)
    target_sources(Banapig PRIVATE resources/banapig.rc)
    set_source_files_properties(resources/banapig.rc PROPERTIES OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/resources/brand/banapig-app-icon.ico;${CMAKE_CURRENT_BINARY_DIR}/generated/banapig_version.h")
    target_include_directories(Banapig PRIVATE resources "${CMAKE_CURRENT_BINARY_DIR}/generated")
endif()
install(TARGETS Banapig RUNTIME DESTINATION .)
if(WIN32)
    find_program(BANAPIG_GO_EXECUTABLE go REQUIRED)
    set(wg_module "${CMAKE_CURRENT_SOURCE_DIR}/src/core/wireguard")
    set(wg_assets "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}")
    set(wg_hash "${CMAKE_CURRENT_BINARY_DIR}/generated/wireguard_hash.h")
    file(GLOB_RECURSE wg_sources CONFIGURE_DEPENDS "${wg_module}/*.go")
    add_custom_command(
        OUTPUT "${wg_assets}/BanapigWireGuard.exe" "${wg_hash}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${wg_assets}" "${CMAKE_CURRENT_BINARY_DIR}/generated"
        COMMAND "${CMAKE_COMMAND}" -E env GOTOOLCHAIN=local GOOS=windows GOARCH=amd64 CGO_ENABLED=0
            "${BANAPIG_GO_EXECUTABLE}" build -mod=readonly -trimpath -buildvcs=false -o "${wg_assets}/BanapigWireGuard.exe" ./cmd/banapig-wireguard
        COMMAND "${CMAKE_COMMAND}" "-DHELPER=${wg_assets}/BanapigWireGuard.exe" "-DOUTPUT=${wg_hash}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/scripts/write-wireguard-hash.cmake"
        DEPENDS ${wg_sources} "${wg_module}/go.mod" "${wg_module}/go.sum" scripts/write-wireguard-hash.cmake
        WORKING_DIRECTORY "${wg_module}"
        VERBATIM)
    add_executable(BanapigTunService src/platform/windows/TunServiceMain.cpp
        src/platform/windows/WireGuardService.cpp "${wg_hash}" resources/banapig.rc)
    set_target_properties(BanapigTunService PROPERTIES OUTPUT_NAME "BanapigTunService")
    target_link_libraries(BanapigTunService PRIVATE banapig_engine)
    target_compile_definitions(BanapigTunService PRIVATE BANAPIG_TUN_SERVICE_RESOURCE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)
    target_include_directories(BanapigTunService PRIVATE resources "${CMAKE_CURRENT_BINARY_DIR}/generated")
    install(TARGETS BanapigTunService RUNTIME DESTINATION .)
    install(PROGRAMS "${wg_assets}/BanapigWireGuard.exe" DESTINATION .)
endif()

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 6.10.2 EXACT REQUIRED COMPONENTS Test)
    add_executable(banapig_link_state_tests tests/LinkStateTests.cpp)
target_link_libraries(banapig_link_state_tests PRIVATE banapig_domain Qt6::Test)
add_test(NAME link_state_tests COMMAND banapig_link_state_tests -o "${CMAKE_BINARY_DIR}/link-state-tests.xml,xml")
set_tests_properties(link_state_tests PROPERTIES TIMEOUT 10 LABELS "unit")

add_executable(banapig_domain_contract_tests tests/DomainContractTests.cpp)
    target_link_libraries(banapig_domain_contract_tests PRIVATE banapig_domain Qt6::Test)
    add_test(NAME domain_contract_tests COMMAND banapig_domain_contract_tests -o "${CMAKE_BINARY_DIR}/domain-contract-tests.xml,xml")
    set_tests_properties(domain_contract_tests PROPERTIES TIMEOUT 10 LABELS "unit")
    add_executable(banapig_core_dto_tests tests/CoreDtoTests.cpp)
    target_link_libraries(banapig_core_dto_tests PRIVATE banapig_engine Qt6::Test)
    add_test(NAME core_dto_tests COMMAND banapig_core_dto_tests -o "${CMAKE_BINARY_DIR}/core-dto-tests.xml,xml")
    set_tests_properties(core_dto_tests PROPERTIES TIMEOUT 10 LABELS "unit;integration")
    add_executable(banapig_page_router_tests tests/PageRouterTests.cpp src/ui/PageLifecycle.h src/ui/PageLifecycle.cpp)
    target_include_directories(banapig_page_router_tests PRIVATE src)
    target_link_libraries(banapig_page_router_tests PRIVATE Qt6::Core Qt6::Test)
    add_test(NAME page_router_tests COMMAND banapig_page_router_tests -o "${CMAKE_BINARY_DIR}/page-router-tests.xml,xml")
    set_tests_properties(page_router_tests PROPERTIES TIMEOUT 10 LABELS "unit;ui")
    # Async.h 的线程与 QPointer 契约：只链接 Qt Core/Test，避免把引擎或界面拖进单元测试。
    add_executable(banapig_async_tests tests/AsyncTaskTests.cpp)
    target_include_directories(banapig_async_tests PRIVATE src)
    target_link_libraries(banapig_async_tests PRIVATE Qt6::Core Qt6::Test)
    add_test(NAME async_task_tests COMMAND banapig_async_tests -o "${CMAKE_BINARY_DIR}/async-task-tests.xml,xml")
    set_tests_properties(async_task_tests PROPERTIES TIMEOUT 30 LABELS "unit")
    # SessionGate 的租约语义：只链接 Qt Core/Test，不链接引擎或界面。
    add_executable(banapig_translation_tests tests/TranslationTests.cpp)
    target_link_libraries(banapig_translation_tests PRIVATE banapig_domain Qt6::Test)
    add_test(NAME translation_tests COMMAND banapig_translation_tests -o "${CMAKE_BINARY_DIR}/translation-tests.xml,xml")
    set_tests_properties(translation_tests PROPERTIES TIMEOUT 15 LABELS "unit")
    add_executable(banapig_ui_text_tests tests/UiTextTests.cpp src/ui/UiText.cpp)
    target_link_libraries(banapig_ui_text_tests PRIVATE banapig_domain Qt6::Widgets Qt6::Test)
    add_test(NAME ui_text_tests COMMAND banapig_ui_text_tests -o "${CMAKE_BINARY_DIR}/ui-text-tests.xml,xml")
    set_tests_properties(ui_text_tests PROPERTIES TIMEOUT 15 LABELS "unit;ui" ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    add_executable(banapig_session_gate_tests tests/SessionGateTests.cpp)
    target_include_directories(banapig_session_gate_tests PRIVATE src)
    target_link_libraries(banapig_session_gate_tests PRIVATE Qt6::Core Qt6::Test)
    add_test(NAME session_gate_tests COMMAND banapig_session_gate_tests -o "${CMAKE_BINARY_DIR}/session-gate-tests.xml,xml")
    set_tests_properties(session_gate_tests PROPERTIES TIMEOUT 10 LABELS "unit")
    add_executable(banapig_tun_tests tests/TunTests.cpp tests/MockHttp.cpp)
    target_link_libraries(banapig_tun_tests PRIVATE banapig_ui Qt6::Test)
    target_compile_definitions(banapig_tun_tests PRIVATE BANAPIG_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    add_dependencies(banapig_tun_tests fake_core)
    add_test(NAME tun_tests COMMAND banapig_tun_tests -o "${CMAKE_BINARY_DIR}/tun-tests.xml,xml")
    set_tests_properties(tun_tests PROPERTIES TIMEOUT 75 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    add_executable(banapig_listener_observation_tests tests/ListenerObservationTests.cpp)
target_link_libraries(banapig_listener_observation_tests PRIVATE banapig_engine Qt6::Test)
add_test(NAME listener_observation_tests COMMAND banapig_listener_observation_tests -o "${CMAKE_BINARY_DIR}/listener-observation-tests.xml,xml")
set_tests_properties(listener_observation_tests PROPERTIES TIMEOUT 30 LABELS "unit")
    add_executable(banapig_traffic_ledger_tests tests/TrafficLedgerTests.cpp)
target_link_libraries(banapig_traffic_ledger_tests PRIVATE banapig_domain Qt6::Core Qt6::Test)
add_test(NAME traffic_ledger_tests COMMAND banapig_traffic_ledger_tests -o "${CMAKE_BINARY_DIR}/traffic-ledger-tests.xml,xml")
set_tests_properties(traffic_ledger_tests PROPERTIES TIMEOUT 30 LABELS "unit")

add_executable(banapig_traffic_ledger_store_tests tests/TrafficLedgerStoreTests.cpp)
target_link_libraries(banapig_traffic_ledger_store_tests PRIVATE banapig_engine Qt6::Test)
add_test(NAME traffic_ledger_store_tests COMMAND banapig_traffic_ledger_store_tests -o "${CMAKE_BINARY_DIR}/traffic-ledger-store-tests.xml,xml")
set_tests_properties(traffic_ledger_store_tests PROPERTIES TIMEOUT 30 LABELS "unit")

add_executable(banapig_overview_traffic_tests tests/OverviewTrafficTests.cpp)
target_link_libraries(banapig_overview_traffic_tests PRIVATE banapig_ui banapig_engine Qt6::Test)
add_test(NAME overview_traffic_tests COMMAND banapig_overview_traffic_tests -o "${CMAKE_BINARY_DIR}/overview-traffic-tests.xml,xml")
set_tests_properties(overview_traffic_tests PROPERTIES TIMEOUT 30 LABELS "unit;ui" ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

add_executable(banapig_node_directory_tests tests/NodeDirectoryTests.cpp)
target_link_libraries(banapig_node_directory_tests PRIVATE banapig_engine Qt6::Test)
add_test(NAME node_directory_tests COMMAND banapig_node_directory_tests -o "${CMAKE_BINARY_DIR}/node-directory-tests.xml,xml")
set_tests_properties(node_directory_tests PROPERTIES TIMEOUT 30)
add_executable(banapig_tests tests/EngineTests.cpp tests/MockHttp.h tests/MockHttp.cpp tests/ManualSubscriptionJourney.h tests/ManualSubscriptionJourney.cpp)
    target_link_libraries(banapig_tests PRIVATE banapig_engine Qt6::Test)
    target_compile_definitions(banapig_tests PRIVATE BANAPIG_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    add_executable(fake_core tests/FakeCore.cpp tests/MockHttp.cpp)
    target_link_libraries(fake_core PRIVATE Qt6::Core Qt6::Network yaml-cpp::yaml-cpp)
    add_executable(fake_core_update tests/FakeCore.cpp tests/MockHttp.cpp)
    target_compile_definitions(fake_core_update PRIVATE BANAPIG_UPDATE_FIXTURE)
    target_link_libraries(fake_core_update PRIVATE Qt6::Core Qt6::Network yaml-cpp::yaml-cpp)
    add_executable(banapig_readiness_tests tests/CoreReadinessTests.cpp)
    target_link_libraries(banapig_readiness_tests PRIVATE banapig_engine Qt6::Test)
    target_compile_definitions(banapig_readiness_tests PRIVATE BANAPIG_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    add_dependencies(banapig_readiness_tests fake_core)
    add_test(NAME core_readiness_tests COMMAND banapig_readiness_tests -o "${CMAKE_BINARY_DIR}/core-readiness-tests.xml,xml")
    set_tests_properties(core_readiness_tests PROPERTIES TIMEOUT 30)
    add_test(NAME engine COMMAND banapig_tests -o "${CMAKE_BINARY_DIR}/engine-tests.xml,xml")
    add_test(NAME wireguard_profile_tests COMMAND banapig_tests wireGuardSelectionPersistsWithoutConnecting wireGuardServiceFailurePreservesOwnedProxy wireGuardConfigurationValidation wireGuardImportAndEncryptedCandidate wireGuardWindowsStorage wireGuardPreviewBindsInput wireGuardClientLeaseAndCleanup
        -o "${CMAKE_BINARY_DIR}/wireguard-profile-tests.xml,xml")
    set_tests_properties(wireguard_profile_tests PROPERTIES TIMEOUT 30 LABELS "integration")
    add_executable(banapig_wireguard_profile_language_tests tests/WireGuardProfileTests.cpp)
    target_link_libraries(banapig_wireguard_profile_language_tests PRIVATE banapig_ui Qt6::Test)
    add_test(NAME wireguard_profile_language_ui COMMAND banapig_wireguard_profile_language_tests -o "${CMAKE_BINARY_DIR}/wireguard-profile-language-ui.xml,xml")
    set_tests_properties(wireguard_profile_language_ui PROPERTIES TIMEOUT 60 ENVIRONMENT "QT_QPA_PLATFORM=offscreen" LABELS "ui")
    set_tests_properties(engine PROPERTIES TIMEOUT 180 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    add_executable(banapig_ui_model_tests tests/UiModelTests.cpp src/ui/ProxyTableModel.h src/ui/ProxyTableModel.cpp)
    target_link_libraries(banapig_ui_model_tests PRIVATE banapig_domain Qt6::Gui Qt6::Test)
    target_include_directories(banapig_ui_model_tests PRIVATE src)
    add_test(NAME ui_model_tests COMMAND banapig_ui_model_tests -o "${CMAKE_BINARY_DIR}/ui-model-tests.xml,xml")
    set_tests_properties(ui_model_tests PROPERTIES TIMEOUT 15 LABELS "unit;ui")
    add_test(NAME gui_smoke COMMAND Banapig --smoke-test --data-dir "${CMAKE_BINARY_DIR}/smoke-data")
    set_tests_properties(gui_smoke PROPERTIES TIMEOUT 15 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    add_executable(banapig_geo_dependency_tests tests/GeoDependencyTests.cpp)
    target_link_libraries(banapig_geo_dependency_tests PRIVATE banapig_engine Qt6::Test)
    target_compile_definitions(banapig_geo_dependency_tests PRIVATE BANAPIG_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    add_test(NAME geo_dependency_tests COMMAND banapig_geo_dependency_tests -o "${CMAKE_BINARY_DIR}/geo-dependency-tests.xml,xml")
    set_tests_properties(geo_dependency_tests PROPERTIES TIMEOUT 30 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    add_executable(banapig_flat_workspace_tests tests/UiFlowTestMain.cpp tests/FlatWorkspaceTests.cpp tests/SettingsDnsTests.cpp)
    target_link_libraries(banapig_flat_workspace_tests PRIVATE banapig_ui Qt6::Test)
    add_test(NAME settings_dns_ui COMMAND banapig_flat_workspace_tests -o "${CMAKE_BINARY_DIR}/settings-dns-ui.xml,xml")
    set_tests_properties(settings_dns_ui PROPERTIES TIMEOUT 30 ENVIRONMENT "QT_QPA_PLATFORM=offscreen;BANAPIG_UI_SUITE=dns" LABELS "ui")
    add_test(NAME flat_workspace_tests COMMAND banapig_flat_workspace_tests -o "${CMAKE_BINARY_DIR}/flat-workspace-tests.xml,xml")
    set_tests_properties(flat_workspace_tests PROPERTIES TIMEOUT 60 ENVIRONMENT "QT_QPA_PLATFORM=offscreen;BANAPIG_UI_SUITE=flat")
    add_test(NAME design_system_tests COMMAND banapig_ui_tests windowContractsIgnoreLegacyGeometryAndClampScreens disclosureAndMenuStatesKeepDistinctMeaning nativeRoleSamples -o "${CMAKE_BINARY_DIR}/design-system-tests.xml,xml")
    set_tests_properties(design_system_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60)
    add_executable(banapig_ui_tests tests/UiTests.cpp tests/MockHttp.cpp)
    # 性能采样夹具：默认 1 秒内跳过（未设 BANAPIG_PERF_SECONDS 即 QSKIP），不拖慢常规回归。
    add_executable(banapig_perf_tests tests/PerfHarnessTests.cpp)
    target_link_libraries(banapig_perf_tests PRIVATE banapig_ui Qt6::Test)
    add_executable(banapig_perf_gui_tests tests/PerfGuiTests.cpp tests/MockHttp.cpp)
    target_sources(banapig_perf_gui_tests PRIVATE src/qualification/QualificationRun.cpp)
    target_link_libraries(banapig_perf_gui_tests PRIVATE banapig_ui Qt6::Test)
    add_test(NAME perf_gui COMMAND banapig_perf_gui_tests -o "${CMAKE_BINARY_DIR}/perf-gui.xml,xml")
    set_tests_properties(perf_gui PROPERTIES TIMEOUT 30 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    add_test(NAME perf_harness COMMAND banapig_perf_tests -o "${CMAKE_BINARY_DIR}/perf-harness.xml,xml")
    set_tests_properties(perf_harness PROPERTIES TIMEOUT 30 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    add_executable(banapig_workflow_depth_tests tests/WorkflowDepthTests.cpp tests/MockHttp.cpp)
    target_link_libraries(banapig_workflow_depth_tests PRIVATE banapig_ui Qt6::Test)
    add_test(NAME workflow_depth_tests COMMAND banapig_workflow_depth_tests baselineContextAndReturnPaths runtimeReadbackFailureRemovesCurrentClaims optInSelectionOnlyClosesPreexistingAffectedConnections maintenanceReportsActualRetryBeforeRegularInterval batchUpdatesPreserveVersionsContinueFailuresAndStopQueue sourceEditValidatesBeforeCommitAndRejectsStaleDraft droppedImportsAndQrShareRequireExplicitAction versionChangesAreBoundedPrivateAndStaleSafe homeModeRulesMetricsAndTunMeaning profilePolicyFailureRetainsEditorAndOldIndex childDraftAndPendingPreventSilentGuiRelease -o "${CMAKE_BINARY_DIR}/workflow-depth-tests.xml,xml")
    add_test(NAME workflow_data_tests COMMAND banapig_workflow_depth_tests unchangedFileWatchDoesNotResaveItsOwnIndexForever perGroupDelayUrlsDoNotShareCachedResults groupDelayUsesBoundedParallelRequestsAndCancels nodeFiltersAndPreferenceValidation nodePreferencesPersistAndLightweightRestoresContext -o "${CMAKE_BINARY_DIR}/workflow-data-tests.xml,xml")
    add_test(NAME workflow_search_tests COMMAND banapig_workflow_depth_tests settingsSearchLocatesWithoutEditingOrDiscardingDrafts settingsSearchSeparatesRuleEditingAndRuntimeInspection -o "${CMAKE_BINARY_DIR}/workflow-search-tests.xml,xml")
    add_test(NAME workflow_surface_tests COMMAND banapig_workflow_depth_tests allDestinationsUseUnifiedTypeAndSurfaces navigationShellKeepsHierarchyAcrossWidths sharedMenuButtonSuppressesNativeSecondIndicator -o "${CMAKE_BINARY_DIR}/workflow-surface-tests.xml,xml")
    add_test(NAME workflow_composition_tests COMMAND banapig_workflow_depth_tests pagePurposeHierarchyAndProgressiveTools taskFirstContentAndAdaptiveCards -o "${CMAKE_BINARY_DIR}/workflow-composition-tests.xml,xml")
    set_tests_properties(workflow_depth_tests workflow_data_tests workflow_search_tests workflow_surface_tests workflow_composition_tests PROPERTIES TIMEOUT 90 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    set_tests_properties(workflow_data_tests PROPERTIES LABELS "scenario")
    set_tests_properties(workflow_search_tests workflow_surface_tests workflow_composition_tests PROPERTIES LABELS "ui")
    target_link_libraries(banapig_ui_tests PRIVATE banapig_ui Qt6::Test)
    add_test(NAME settings_receipt_timing COMMAND banapig_ui_tests settingsReceiptTimerPreservesLaterFailure -o "${CMAKE_BINARY_DIR}/settings-receipt-timing.xml,xml")
    set_tests_properties(settings_receipt_timing PROPERTIES TIMEOUT 30 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

    target_compile_definitions(banapig_ui_tests PRIVATE BANAPIG_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    # Separate the long end-to-end fixture from independent components. Keep
    # each existing 30s budget; no runtime or identity checks are relaxed.
    add_test(NAME prototype_ui_tests COMMAND banapig_ui_tests prototypeSystemPagesAndResponsiveInspector -o "${CMAKE_BINARY_DIR}/prototype-ui-tests.xml,xml")
    set_tests_properties(prototype_ui_tests PROPERTIES TIMEOUT 60 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    add_test(NAME navigation_contract_tests COMMAND banapig_ui_tests
        routesCarryHomeAnchorAndSettingsCategory titleSlotIsSingleAndWindowTitleFollowsRoute
        settingsWindowRetainsWorkspaceAndDirectory unifiedConnectionKeepsBothLinksAndProfileCollections
        -o "${CMAKE_BINARY_DIR}/navigation-contract-tests.xml,xml")
    set_tests_properties(navigation_contract_tests PROPERTIES TIMEOUT 30 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    add_test(NAME ui_interactions COMMAND banapig_ui_tests currentGroupSelectionAndNativePreview -o "${CMAKE_BINARY_DIR}/ui-tests.xml,xml")
    set_tests_properties(ui_interactions PROPERTIES TIMEOUT 100 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    add_test(NAME profile_rename_ui COMMAND banapig_ui_tests subscriptionCardEditingAndReturnPreserveObject -o "${CMAKE_BINARY_DIR}/profile-rename-ui.xml,xml")
    add_test(NAME node_directory_ui COMMAND banapig_ui_tests savedNodesRemainBrowsableWithoutRuntime -o "${CMAKE_BINARY_DIR}/node-directory-ui.xml,xml")
    set_tests_properties(node_directory_ui PROPERTIES TIMEOUT 30 ENVIRONMENT "QT_QPA_PLATFORM=offscreen" LABELS "ui")
    add_test(NAME subscription_cards_ui COMMAND banapig_ui_tests cardRenameUsesInlineDraftAndPreservesCurrent collectionToolsRespectScopeAndBatchSelection subscriptionUpdateTimeUsesLastSuccessfulTimestamp quickImportCreatesProfileAndOffersAdvancedWindow subscriptionCardsRouteActionsWithoutChangingUse subscriptionOrderKeepsSelectedObject subscriptionRollbackRequiresExplicitConfirmation -o "${CMAKE_BINARY_DIR}/subscription-cards-ui.xml,xml")
    add_test(NAME wireguard_ui COMMAND banapig_ui_tests observationKeysReachTheProjection configuredButIdleTunnelProjectsAsConfigured peerNumberingStartsAtOne runningTunnelShowsConnectedState wireGuardCardAndTrafficUseTypedDetails wireGuardVersionsServiceAndLayout -o "${CMAKE_BINARY_DIR}/wireguard-ui.xml,xml")
    set_tests_properties(wireguard_ui PROPERTIES TIMEOUT 30 ENVIRONMENT "QT_QPA_PLATFORM=offscreen" LABELS "ui")
    set_tests_properties(subscription_cards_ui PROPERTIES TIMEOUT 100 ENVIRONMENT "QT_QPA_PLATFORM=offscreen" LABELS "ui")
    set_tests_properties(profile_rename_ui PROPERTIES TIMEOUT 100 ENVIRONMENT "QT_QPA_PLATFORM=offscreen" LABELS "ui")
    add_test(NAME profile_navigation_ui COMMAND banapig_ui_tests subscriptionCardReturnRestoresGridPosition changingSectionRestoresNetworkSettingsDraft settingsSearchDoesNotRearrangeDirtyNetworkTask changingSectionRestoresEmbeddedTaskDraft settingsSearchKeepsDirtyTaskVisible -o "${CMAKE_BINARY_DIR}/profile-navigation-ui.xml,xml")
    set_tests_properties(profile_navigation_ui PROPERTIES TIMEOUT 25 ENVIRONMENT "QT_QPA_PLATFORM=offscreen" LABELS "ui")
    add_test(NAME node_view_navigation_ui COMMAND banapig_ui_tests nodeViewSwitchAndBookmarkUseVisibleSelection -o "${CMAKE_BINARY_DIR}/node-view-navigation-ui.xml,xml")
    set_tests_properties(node_view_navigation_ui PROPERTIES TIMEOUT 15 ENVIRONMENT "QT_QPA_PLATFORM=offscreen" LABELS "ui")
    add_test(NAME profile_import_ui COMMAND banapig_ui_tests fileProfileOffersSourceSyncAndReplacement -o "${CMAKE_BINARY_DIR}/profile-import-ui.xml,xml")
    set_tests_properties(profile_import_ui PROPERTIES TIMEOUT 25 ENVIRONMENT "QT_QPA_PLATFORM=offscreen" LABELS "ui")
    # W2：配置拆分为代理配置页与隧道配置页；共享 ProfileCardList。
    add_test(NAME workspace_profiles_ui COMMAND banapig_ui_tests
        tunnelCardSelectsWithoutConnectingOrOpeningEditor
        profileCardListShowsOnlyTheGivenDataset
        profileCardListKeepsStateThroughRemovalAndReorder
        proxyProfilesPageKeepsWireGuardOutAndAcceptsOnlyUrlOrYaml
        tunnelProfilesPageKeepsSubscriptionsOutAndOffersOnlyConfOrPaste
        retiredProfileCapabilitiesLiveOnTheSplitPages
        -o "${CMAKE_BINARY_DIR}/workspace-profiles-ui.xml,xml")
    set_tests_properties(workspace_profiles_ui PROPERTIES TIMEOUT 90 ENVIRONMENT "QT_QPA_PLATFORM=offscreen" LABELS "ui")
    add_test(NAME legacy_profile_key_ui COMMAND banapig_ui_tests
        legacyProfileKeyLandsOnSplitPages
        -o "${CMAKE_BINARY_DIR}/legacy-profile-key-ui.xml,xml")
    set_tests_properties(legacy_profile_key_ui PROPERTIES TIMEOUT 30 ENVIRONMENT "QT_QPA_PLATFORM=offscreen" LABELS "ui")
    add_test(NAME settings_inline_ui COMMAND banapig_ui_tests settingsDirectoryOwnsNetworkAndCoreTasks desktopPreferencesAndEnvironmentCopy settingsApplyFeedbackKeepsTone -o "${CMAKE_BINARY_DIR}/settings-inline-ui.xml,xml")
    set_tests_properties(settings_inline_ui PROPERTIES TIMEOUT 25 ENVIRONMENT "QT_QPA_PLATFORM=offscreen" LABELS "ui")
    add_test(NAME tray_quick_menu_ui COMMAND banapig_ui_tests trayQuickSubscriptionsKeepCurrentAndBoundMenu -o "${CMAKE_BINARY_DIR}/tray-quick-menu-ui.xml,xml")
    set_tests_properties(tray_quick_menu_ui PROPERTIES TIMEOUT 100 ENVIRONMENT "QT_QPA_PLATFORM=offscreen" LABELS "ui")
    add_test(NAME log_pause_clear_ui COMMAND banapig_ui_tests logPauseClearAndDiagnosticPrivacy logLevelsStayViewOnlyAndPagesShareOneActionSet ordinaryLogsAndTemporaryDebugHaveSeparateLifetimes logLanguageKeepsPausedDocumentSelectionAndFilters -o "${CMAKE_BINARY_DIR}/log-pause-clear-ui.xml,xml")
    set_tests_properties(log_pause_clear_ui PROPERTIES TIMEOUT 100 ENVIRONMENT "QT_QPA_PLATFORM=offscreen" LABELS "ui" RESOURCE_LOCK system_clipboard)
    # W3：四个数据页退役 Data 视图后的独立可达、连接页离开停采样、两个日志页按工作区隔离。
    add_test(NAME workspace_pages_ui COMMAND banapig_ui_tests
        dataPagesAreIndependentAndRetireTheDataView
        proxyNodesLiveOnRunPageAndPeersKeepTheirPage
        connectionsPageStopsSamplingOnLeave
        logsPagesFilterByWorkspaceAndKeepOwnState
        -o "${CMAKE_BINARY_DIR}/workspace-pages-ui.xml,xml")
    set_tests_properties(workspace_pages_ui PROPERTIES TIMEOUT 100 ENVIRONMENT "QT_QPA_PLATFORM=offscreen" LABELS "ui")
    add_test(NAME overview_readonly_tests COMMAND banapig_ui_tests overviewIssuesNoCommands overviewFailureRowsExplainWithoutCommands overviewCardsKeepTheirOwnErrorSource overviewAccessCardsShareEditableTargetsWithoutImplicitChecks overviewQuickControlsFollowObservedState overviewCurrentNodeUsesExplicitProbeAndExactResults -o "${CMAKE_BINARY_DIR}/overview-readonly-tests.xml,xml")
set_tests_properties(overview_readonly_tests PROPERTIES TIMEOUT 60 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

add_test(NAME ui_components COMMAND banapig_ui_tests switchKnobKeepsContrastAcrossThemes providerToolbarWrapsInsideOneScrollingTask profileUpdateActivityUsesAcceptedObjectAndClearsAfterCompletion profileCardsShareCompactStateAndIdentitySlots importModesKeepCompactRowsAndConditionalPolicy profileTaskWindowRetainsGuardsAndChildDraft emphasisFontProducesHeavierGlyphs toolbarControlsAlignActualBounds trayBaseDoesNotNeedOptionalImagePlugins profileSelectionKeepsWhiteSurface disabledControlsUseDisabledColour interactiveTargetsMeetMinimum fixedHeightsFollowTextScale groupPickerShowsNoMatchHint popupShellSharesDismissalAndFocusContract groupPickerEmptyStateDoesNotReserveBottomSpace rulesReadOnlyPageHasSingleSurface stateFillStepsArePerceptible dialogButtonsMeetControlHeight settingsRowsFitAtNarrowWidthAndLargeText fontTiersAreUnified menuRowsShareOneHeight drawerGeometryUsesNamedTokens
        navigationVisualHierarchyAndSelection navigationEntryPointsReachEveryView
        repeatNavigationShowsTransientNotice navigationAndCloseDuringPendingWriteGiveFeedback
        navigationMovesFocusIntoPage sidebarToolButtonsActivateWithReturn
        taskWorkspaceEscapeReturnsAndRestoresFocus trayShowKeepsOpenTask
        lightweightReopenKeepsStatusQuiet overviewRefreshIsQuiet
        overviewPrimaryActionFollowsConfigurationState overviewFailureRowsShowReasonAndRetry
        overviewIsReadOnly overviewFieldsAlignAndElide
        routeKeysRoundTripAndLegacyStaysStable
        statusWordsAgreeWithEachOther unknownObservationIsNotAUserStatus
        profileTaskContainersAppearOnlyWhenOpened
        trayMenuContainerIsAddressable
        dataTabContainersAreAddressable
        viewContainersAreAddressable
        statusFactsPreferTheLiveProjection
        externalProxyConsentUsesExplicitDecisionAndRecovery
        trayDistinguishesTunFromSystemProxy
        groupedRowHoverCoversWholeInterior pageToolbarsStayHorizontal homeOwnsNodeSectionInOneScrollView
        compactNodeDelayDoesNotSelectAndProfileBrowseDoesNotApply popupSurfacesWithoutMainWindow groupPickerSearchKeepsStablePopupAndSelection responsivePageGeometry
        historyReadingAndDraftFeedback profilePolicyDialogPersistsOnlyOnSave
        providerAndCompatibilityDialogsRespectVersions
        trayGroupDwellCacheAndSelection trayAppearancePriorityAndResources lightweightLifecycleAndQuickReopen confirmDialogHelperDefaultsToNo
        importValidationAndSecretVisibility failedImportRetainsDraftUntilExplicitRetry unchangedSnapshotsPreserveRowsAndChoices refinedTaskGeometryAndSemantics refinedContextFitsAutomaticGroupsAndLargeText emptyStateCannotIssueInvalidCommands
        coherentActionsAndBilingualRuleTokens nodeLocationHints dashboardTabsAndSettingsFocus quietMouseFocusAndGroupedSettings emptyStatesOfferFocusableNextStep
        -o "${CMAKE_BINARY_DIR}/ui-components.xml,xml")
    # 该系统剪贴板是进程外共享资源：并行 ctest 时与其他用例互相覆盖。
    # 用 RESOURCE_LOCK 串行化，而不是放宽断言。
    # DPI 用例已拆到独立的 dpi_components（1.5 缩放）（离屏无法真实换屏；档位过渡由 test-only 覆盖点制造）。
    set_tests_properties(ui_components PROPERTIES TIMEOUT 120 ENVIRONMENT "QT_QPA_PLATFORM=offscreen" RESOURCE_LOCK system_clipboard)
    add_test(NAME operation_claim COMMAND banapig_ui_tests operationClaimOnlyAdmitsItsOwnOperation operationReceiptsKeepSourcesPrivateAndReentryOrdered operationReceiptDeliveryYieldsAndStopsAfterDestruction -o "${CMAKE_BINARY_DIR}/operation-claim.xml,xml")
    set_tests_properties(operation_claim PROPERTIES TIMEOUT 30 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    add_test(NAME status_bar_tests COMMAND banapig_ui_tests persistentStatusBarDoesNotMovePages readOnlyAlarmKeepsFailureDetails statusCoversEveryFactKind alarmLanguageRetainsReasonAndRecoveryTarget -o "${CMAKE_BINARY_DIR}/status-bar-tests.xml,xml")
    # P4.1 反馈路由：页面级结果不进状态栏、告警与最近操作两段并存、归属表逐条固定。
    add_test(NAME feedback_routing_tests COMMAND banapig_ui_tests rulesNextStepOnlyNavigatesWithoutOpeningTheEditor operationResultsGoToTheirOwnPage feedbackTargetsStayExplicit pageFeedbackKeepsToneAcrossPages startupUpdateWarningsStayIndependent -o "${CMAKE_BINARY_DIR}/feedback-routing-tests.xml,xml")
    set_tests_properties(feedback_routing_tests PROPERTIES TIMEOUT 60 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    # S1 页面生命周期：进入/离开各触发一次，视图 2 归一化不留双份副作用。
    add_test(NAME page_lifecycle_tests COMMAND banapig_ui_tests showAndHideDriveThePageObjects pageObjectsDriveTheHostThroughServices viewSwitchingKeepsControllerSideEffects -o "${CMAKE_BINARY_DIR}/page-lifecycle-tests.xml,xml")
    set_tests_properties(page_lifecycle_tests PROPERTIES TIMEOUT 60 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    # S2 工具窗口：同键复用、对象删除关闭、失效指针不复用。
    add_test(NAME tool_window_tests COMMAND banapig_ui_tests toolWindowsAreReusedPerObject -o "${CMAKE_BINARY_DIR}/tool-window-tests.xml,xml")
    set_tests_properties(tool_window_tests PROPERTIES TIMEOUT 30 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    # V1 状态形状编码与骨架屏：形状互不相同，加载态与空态可区分。
    add_test(NAME status_shape_tests COMMAND banapig_ui_tests statusStatesUseDistinctShapes skeletonBlockOccupiesContentSpace rulesTableHasSkeletonWired -o "${CMAKE_BINARY_DIR}/status-shape-tests.xml,xml")
    set_tests_properties(status_shape_tests PROPERTIES TIMEOUT 30 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    # V2 订阅用量条：有额度显示、无额度整列隐藏、状态列后移不错位。
    add_test(NAME profile_usage_tests COMMAND banapig_ui_tests profileUsageColumnFollowsAvailableData -o "${CMAKE_BINARY_DIR}/profile-usage-tests.xml,xml")
    set_tests_properties(profile_usage_tests PROPERTIES TIMEOUT 60 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    # V3 设置行内当前值：只加到值不在控件里的行，且 840×560 不出现横向滚动。
    add_test(NAME settings_value_tests COMMAND banapig_ui_tests settingsRowsShowCurrentValue -o "${CMAKE_BINARY_DIR}/settings-value-tests.xml,xml")
    set_tests_properties(settings_value_tests PROPERTIES TIMEOUT 60 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    # V4 菜单分组标题：五组各有标题，标题不可触发。
    add_test(NAME menu_section_tests COMMAND banapig_ui_tests menuSectionsLabelGroupsWithoutAddingCommands -o "${CMAKE_BINARY_DIR}/menu-section-tests.xml,xml")
    set_tests_properties(menu_section_tests PROPERTIES TIMEOUT 60 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    # V5 首页控制区：组选路说明、控制区失败原因。
    add_test(NAME home_control_tests COMMAND banapig_ui_tests homeControlAreaStatesRoutingRulesAndFailure nodeFilterResetAndStaleValuesStayVisible homeControlRejectionsCarryTheirOperationAttribution -o "${CMAKE_BINARY_DIR}/home-control-tests.xml,xml")
    set_tests_properties(home_control_tests PROPERTIES TIMEOUT 60 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    set_tests_properties(status_bar_tests PROPERTIES TIMEOUT 100 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    add_executable(banapig_website_tests tests/WebsiteTests.cpp tests/MockHttp.cpp)
    add_executable(banapig_backup_tests tests/BackupTests.cpp)
    add_executable(banapig_official_core_tests tests/OfficialCoreTests.cpp)
    target_link_libraries(banapig_official_core_tests PRIVATE banapig_ui Qt6::Test)
    target_compile_definitions(banapig_official_core_tests PRIVATE BANAPIG_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    add_dependencies(banapig_official_core_tests fake_core_update)
    add_test(NAME official_core_tests COMMAND banapig_official_core_tests -o "${CMAKE_BINARY_DIR}/official-core-tests.xml,xml")
    set_tests_properties(official_core_tests PROPERTIES TIMEOUT 30 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    add_executable(banapig_yaml_forms_tests tests/YamlFormsTests.cpp)
    add_executable(banapig_rules_tests tests/RulesTests.cpp)
    add_executable(banapig_node_links_tests tests/NodeLinksTests.cpp)
    target_link_libraries(banapig_node_links_tests PRIVATE banapig_ui Qt6::Test)
    target_compile_definitions(banapig_node_links_tests PRIVATE BANAPIG_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    add_test(NAME node_links_tests COMMAND banapig_node_links_tests -o "${CMAKE_BINARY_DIR}/node-links-tests.xml,xml")
    set_tests_properties(node_links_tests PROPERTIES TIMEOUT 75 ENVIRONMENT "QT_QPA_PLATFORM=offscreen" RESOURCE_LOCK system_clipboard)
    add_executable(banapig_provider_edits_tests tests/ProviderEditsTests.cpp)
    add_executable(banapig_dns_tests tests/DnsTests.cpp)
    add_executable(banapig_mrs_tests tests/MrsTests.cpp)
    add_executable(banapig_geo_tests tests/GeoTests.cpp tests/MockHttp.cpp)
    add_executable(banapig_home_tests tests/HomeMetricsTests.cpp tests/MockHttp.cpp)
    add_executable(banapig_outbound_tests tests/OutboundTests.cpp tests/MockHttp.cpp)
    add_executable(banapig_service_tests tests/ServiceTests.cpp tests/MockHttp.cpp)
    add_executable(banapig_hotkey_tests tests/HotkeyTests.cpp tests/MockHttp.cpp)
    target_compile_definitions(banapig_hotkey_tests PRIVATE BANAPIG_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    add_executable(banapig_connection_view_tests tests/ConnectionViewTests.cpp tests/MockHttp.cpp)
    if(WIN32)
        add_executable(banapig_application_data_cleanup_tests tests/ApplicationDataCleanupTests.cpp src/platform/windows/distribution/DistributionTestSupport.cpp)
        target_link_libraries(banapig_application_data_cleanup_tests PRIVATE banapig_engine Qt6::Test)
        target_compile_definitions(banapig_application_data_cleanup_tests PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)
        add_test(NAME application_data_cleanup_tests COMMAND banapig_application_data_cleanup_tests)
        set_tests_properties(application_data_cleanup_tests PROPERTIES TIMEOUT 30)
    endif()
    add_executable(banapig_installer_integration_tests tests/InstallerIntegrationTests.cpp)
    target_link_libraries(banapig_installer_integration_tests PRIVATE banapig_engine Qt6::Test)
    add_test(NAME installer_integration_tests COMMAND banapig_installer_integration_tests)
    set_tests_properties(installer_integration_tests PROPERTIES TIMEOUT 20)
    add_executable(banapig_appearance_prefs_tests tests/AppearancePrefsTests.cpp tests/MockHttp.cpp)
    add_executable(banapig_proxy_edits_tests tests/ProxyEditsTests.cpp)
    add_executable(banapig_proxy_chain_tests tests/ProxyChainTests.cpp tests/MockHttp.cpp)
    add_executable(banapig_access_check_tests tests/AccessCheckTests.cpp)
    target_link_libraries(banapig_access_check_tests PRIVATE banapig_engine Qt6::Test)
    add_test(NAME access_check_tests COMMAND banapig_access_check_tests)
    set_tests_properties(access_check_tests PROPERTIES TIMEOUT 15)
    add_executable(banapig_home_probe_tests tests/HomeProbeTests.cpp tests/MockHttp.cpp)
    add_executable(banapig_protocol_tests tests/ProtocolTests.cpp)
    add_executable(banapig_proxy_bypass_tests tests/ProxyBypassTests.cpp)
    add_executable(banapig_core_update_tests tests/CoreUpdateTests.cpp)
    add_executable(banapig_update_archive_tests tests/UpdateArchiveTests.cpp)
    target_link_libraries(banapig_update_archive_tests PRIVATE banapig_engine Qt6::Test)
    add_test(NAME update_archive_tests COMMAND banapig_update_archive_tests -o "${CMAKE_BINARY_DIR}/update-archive-tests.xml,xml")
    set_tests_properties(update_archive_tests PROPERTIES TIMEOUT 30 LABELS "unit")
    if(WIN32)
        add_executable(fake_banapig_bootstrap WIN32 src/platform/windows/distribution/BootstrapFixtureMain.cpp)
        set_target_properties(fake_banapig_bootstrap PROPERTIES AUTOMOC OFF AUTORCC OFF OUTPUT_NAME BanapigBootstrapFixture)
        target_link_libraries(fake_banapig_bootstrap PRIVATE banapig_distribution)
        if(MINGW)
            target_link_options(fake_banapig_bootstrap PRIVATE -static -static-libgcc -static-libstdc++ -municode)
        endif()
        add_executable(banapig_managed_install_tests tests/ManagedInstallTests.cpp)
        add_dependencies(banapig_managed_install_tests BanapigLauncher BanapigUpdater fake_banapig_bootstrap)
        target_link_libraries(banapig_managed_install_tests PRIVATE banapig_distribution Qt6::Core Qt6::Test)
        target_sources(banapig_managed_install_tests PRIVATE src/platform/windows/distribution/DistributionTestSupport.cpp)
        add_test(NAME version_gc_tests COMMAND banapig_managed_install_tests gcRemovesOnlyConfirmedOlderPayloads gcProtectsStateAndConfiguredReferences gcPreservesUnknownModifiedAndLateFiles gcRejectsCorruptLedgerAndIncompleteOrLateReferences gcRejectsRedirectedVersionAndNestedDirectory gcWriteRefusalDoesNotUndoHealth gcObservesRealRunningVersionWithoutSystemWrites -o "${CMAKE_BINARY_DIR}/version-gc-tests.xml,xml")
        set_tests_properties(version_gc_tests PROPERTIES TIMEOUT 90 LABELS "unit")
        add_test(NAME managed_install_tests COMMAND banapig_managed_install_tests protectedHelperCommandsStayExact launcherPromotesAndRollsBackRealChild obsoletePayloadRejected installerStagesExplicitRoot installationGateBlocksLaunchAndOccupantWrites pathBoundary integrityAndExtras stageAndBootRollback zeroExitDoesNotAcknowledgeAndDiagnosticDoesNotPromote confirmationWriteRefusalRetainsTrial cancellationAndInvalidPending immutableAndDowngrade concurrentPublication cleanupBlockedPayloadRetainsProofAndRetries cleanupRemovesCompleteVersions cleanupRequiresProofAndPreservesUnknown corruptedStateFailsClosed -o "${CMAKE_BINARY_DIR}/managed-install-tests.xml,xml")
        set_tests_properties(managed_install_tests PROPERTIES TIMEOUT 45 LABELS "unit")
    endif()
    add_executable(banapig_app_update_tests tests/AppUpdateTests.cpp)
    target_link_libraries(banapig_app_update_tests PRIVATE banapig_engine Qt6::Test)
    add_test(NAME app_update_tests COMMAND banapig_app_update_tests -o "${CMAKE_BINARY_DIR}/app-update-tests.xml,xml")
    set_tests_properties(app_update_tests PROPERTIES TIMEOUT 15 LABELS "unit")
    add_executable(banapig_remote_backup_tests tests/RemoteBackupTests.cpp tests/MockHttp.cpp)
    target_link_libraries(banapig_remote_backup_tests PRIVATE banapig_ui Qt6::Test)
    target_compile_definitions(banapig_remote_backup_tests PRIVATE BANAPIG_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    add_test(NAME remote_backup_tests COMMAND banapig_remote_backup_tests -o "${CMAKE_BINARY_DIR}/remote-backup-tests.xml,xml")
    set_tests_properties(remote_backup_tests PROPERTIES TIMEOUT 45 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    target_link_libraries(banapig_core_update_tests PRIVATE banapig_ui Qt6::Test)
    target_compile_definitions(banapig_core_update_tests PRIVATE BANAPIG_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    add_dependencies(banapig_core_update_tests fake_core fake_core_update)
    add_test(NAME core_update_tests COMMAND banapig_core_update_tests copyBoundsHashAndExplicitCleanup versionBoundCancelAndUnknownOutput realCoreApplyRollbackAndMismatchedRuntime changedPreviewAndStoppedDialogApply stoppedIndexFailureKeepsOldPathAndCleansValidation -o "${CMAKE_BINARY_DIR}/core-update-tests.xml,xml")
    add_test(NAME core_history_tests COMMAND banapig_core_update_tests coreHistoryKeepsBoundedSwitchableVersions -o "${CMAKE_BINARY_DIR}/core-history-tests.xml,xml")
    add_test(NAME core_update_ui COMMAND banapig_core_update_tests versionCatalogKeepsConfiguredAndPreviousIdentity previewTaskFitsActualHost updateWindowsFitHostAndKeepActionSizing -o "${CMAKE_BINARY_DIR}/core-update-ui.xml,xml")
    set_tests_properties(core_update_tests core_history_tests core_update_ui PROPERTIES TIMEOUT 60 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    set_tests_properties(core_history_tests PROPERTIES LABELS "scenario")
    set_tests_properties(core_update_ui PROPERTIES LABELS "ui")
    target_link_libraries(banapig_proxy_bypass_tests PRIVATE banapig_ui Qt6::Test)
    add_test(NAME proxy_bypass_tests COMMAND banapig_proxy_bypass_tests -o "${CMAKE_BINARY_DIR}/proxy-bypass-tests.xml,xml")
    set_tests_properties(proxy_bypass_tests PROPERTIES TIMEOUT 30 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    if(WIN32)
        target_sources(banapig_protocol_tests PRIVATE src/platform/windows/ProtocolTestSupport.cpp)
        target_compile_definitions(banapig_protocol_tests PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)
    endif()
    target_link_libraries(banapig_protocol_tests PRIVATE banapig_ui Qt6::Test)
    add_test(NAME protocol_tests COMMAND banapig_protocol_tests -o "${CMAKE_BINARY_DIR}/protocol-tests.xml,xml")
    set_tests_properties(protocol_tests PROPERTIES TIMEOUT 30 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    target_link_libraries(banapig_home_probe_tests PRIVATE banapig_ui Qt6::Test)
    target_compile_definitions(banapig_home_probe_tests PRIVATE BANAPIG_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    add_test(NAME home_probe_tests COMMAND banapig_home_probe_tests -o "${CMAKE_BINARY_DIR}/home-probe-tests.xml,xml")
    set_tests_properties(home_probe_tests PROPERTIES TIMEOUT 30 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    target_link_libraries(banapig_proxy_chain_tests PRIVATE banapig_ui Qt6::Test)
    target_compile_definitions(banapig_proxy_chain_tests PRIVATE BANAPIG_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    add_test(NAME proxy_chain_tests COMMAND banapig_proxy_chain_tests -o "${CMAKE_BINARY_DIR}/proxy-chain-tests.xml,xml")
    set_tests_properties(proxy_chain_tests PROPERTIES TIMEOUT 45 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    target_link_libraries(banapig_proxy_edits_tests PRIVATE banapig_ui Qt6::Test)
    target_compile_definitions(banapig_proxy_edits_tests PRIVATE BANAPIG_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    add_test(NAME proxy_edits_tests COMMAND banapig_proxy_edits_tests -o "${CMAKE_BINARY_DIR}/proxy-edits-tests.xml,xml")
    set_tests_properties(proxy_edits_tests PROPERTIES TIMEOUT 45 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    target_link_libraries(banapig_appearance_prefs_tests PRIVATE banapig_ui Qt6::Test)
    target_compile_definitions(banapig_appearance_prefs_tests PRIVATE BANAPIG_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    add_test(NAME appearance_prefs_tests COMMAND banapig_appearance_prefs_tests -o "${CMAKE_BINARY_DIR}/appearance-prefs-tests.xml,xml")
    set_tests_properties(appearance_prefs_tests PROPERTIES TIMEOUT 45 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    target_link_libraries(banapig_connection_view_tests PRIVATE banapig_ui Qt6::Test)
    add_test(NAME connection_view_tests COMMAND banapig_connection_view_tests -o "${CMAKE_BINARY_DIR}/connection-view-tests.xml,xml")
    set_tests_properties(connection_view_tests PROPERTIES TIMEOUT 60 ENVIRONMENT "QT_QPA_PLATFORM=offscreen" RESOURCE_LOCK system_clipboard)
    add_test(NAME connection_return_ui COMMAND banapig_connection_view_tests returningToConnectionsRestoresFilterSelectionAndPosition -o "${CMAKE_BINARY_DIR}/connection-return-ui.xml,xml")
    set_tests_properties(connection_return_ui PROPERTIES TIMEOUT 100 ENVIRONMENT "QT_QPA_PLATFORM=offscreen" LABELS "ui")
    add_test(NAME log_commands_ui COMMAND banapig_connection_view_tests logCommandsHaveOneVisibleEntryAndCopySelection -o "${CMAKE_BINARY_DIR}/log-commands-ui.xml,xml")
    set_tests_properties(log_commands_ui PROPERTIES TIMEOUT 100 ENVIRONMENT "QT_QPA_PLATFORM=offscreen" LABELS "ui" RESOURCE_LOCK system_clipboard)
    add_test(NAME connection_columns_ui COMMAND banapig_connection_view_tests optionalColumnsAndLegacyPreferences searchFlagsErrorsAndColumnPersistence -o "${CMAKE_BINARY_DIR}/connection-columns-ui.xml,xml")
    set_tests_properties(connection_columns_ui PROPERTIES TIMEOUT 15 ENVIRONMENT "QT_QPA_PLATFORM=offscreen" LABELS "ui")
    target_link_libraries(banapig_hotkey_tests PRIVATE banapig_ui Qt6::Test)
    if(WIN32)
        target_sources(banapig_hotkey_tests PRIVATE src/platform/windows/HotkeyTestSupport.cpp)
        target_compile_definitions(banapig_hotkey_tests PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)
    endif()
    add_test(NAME hotkey_tests COMMAND banapig_hotkey_tests -o "${CMAKE_BINARY_DIR}/hotkey-tests.xml,xml")
    set_tests_properties(hotkey_tests PROPERTIES TIMEOUT 60 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    target_link_libraries(banapig_service_tests PRIVATE banapig_engine Qt6::Test)
    add_test(NAME service_tests COMMAND banapig_service_tests -o "${CMAKE_BINARY_DIR}/service-tests.xml,xml")
    set_tests_properties(service_tests PROPERTIES TIMEOUT 30)
    target_link_libraries(banapig_outbound_tests PRIVATE banapig_ui Qt6::Test)
    add_test(NAME outbound_tests COMMAND banapig_outbound_tests -o "${CMAKE_BINARY_DIR}/outbound-tests.xml,xml")
    set_tests_properties(outbound_tests PROPERTIES TIMEOUT 30 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    target_link_libraries(banapig_home_tests PRIVATE banapig_ui Qt6::Test)
    add_test(NAME home_metrics_tests COMMAND banapig_home_tests -o "${CMAKE_BINARY_DIR}/home-metrics-tests.xml,xml")
    set_tests_properties(home_metrics_tests PROPERTIES TIMEOUT 30 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    target_link_libraries(banapig_geo_tests PRIVATE banapig_ui Qt6::Test)
    target_compile_definitions(banapig_geo_tests PRIVATE BANAPIG_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    add_test(NAME geo_tests COMMAND banapig_geo_tests -o "${CMAKE_BINARY_DIR}/geo-tests.xml,xml")
    set_tests_properties(geo_tests PROPERTIES TIMEOUT 45 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    target_link_libraries(banapig_mrs_tests PRIVATE banapig_engine Qt6::Test)
    target_compile_definitions(banapig_mrs_tests PRIVATE BANAPIG_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    add_test(NAME mrs_tests COMMAND banapig_mrs_tests -o "${CMAKE_BINARY_DIR}/mrs-tests.xml,xml")
    set_tests_properties(mrs_tests PROPERTIES TIMEOUT 30)
    target_link_libraries(banapig_dns_tests PRIVATE banapig_ui Qt6::Test)
    target_compile_definitions(banapig_dns_tests PRIVATE BANAPIG_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    add_test(NAME dns_tests COMMAND banapig_dns_tests -o "${CMAKE_BINARY_DIR}/dns-tests.xml,xml")
    set_tests_properties(dns_tests PROPERTIES TIMEOUT 60 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    target_link_libraries(banapig_provider_edits_tests PRIVATE banapig_ui Qt6::Test)
    target_compile_definitions(banapig_provider_edits_tests PRIVATE BANAPIG_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    add_test(NAME provider_edits_tests COMMAND banapig_provider_edits_tests -o "${CMAKE_BINARY_DIR}/provider-edits-tests.xml,xml")
    set_tests_properties(provider_edits_tests PROPERTIES TIMEOUT 75 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    target_link_libraries(banapig_yaml_forms_tests PRIVATE banapig_ui Qt6::Test)
    target_compile_definitions(banapig_yaml_forms_tests PRIVATE BANAPIG_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    add_test(NAME yaml_forms_tests COMMAND banapig_yaml_forms_tests -o "${CMAKE_BINARY_DIR}/yaml-forms-tests.xml,xml")
    set_tests_properties(yaml_forms_tests PROPERTIES TIMEOUT 60 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    target_link_libraries(banapig_rules_tests PRIVATE banapig_ui Qt6::Test)
    target_compile_definitions(banapig_rules_tests PRIVATE BANAPIG_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    add_test(NAME rules_tests COMMAND banapig_rules_tests -o "${CMAKE_BINARY_DIR}/rules-tests.xml,xml")
    set_tests_properties(rules_tests PROPERTIES TIMEOUT 45 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    target_link_libraries(banapig_backup_tests PRIVATE banapig_ui Qt6::Test)
    target_compile_definitions(banapig_backup_tests PRIVATE BANAPIG_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    add_test(NAME backup_tests COMMAND banapig_backup_tests -o "${CMAKE_BINARY_DIR}/backup-tests.xml,xml")
    set_tests_properties(backup_tests PROPERTIES TIMEOUT 60 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    target_link_libraries(banapig_website_tests PRIVATE banapig_ui Qt6::Test)
    target_compile_definitions(banapig_website_tests PRIVATE BANAPIG_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    add_test(NAME website_tests COMMAND banapig_website_tests -o "${CMAKE_BINARY_DIR}/website-tests.xml,xml")
    set_tests_properties(website_tests PROPERTIES TIMEOUT 30 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    add_executable(banapig_appearance_tests tests/AppearanceTests.cpp tests/MockHttp.cpp)
    target_link_libraries(banapig_appearance_tests PRIVATE banapig_ui Qt6::Test)
    target_compile_definitions(banapig_appearance_tests PRIVATE BANAPIG_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    add_test(NAME appearance_tests COMMAND banapig_appearance_tests -o "${CMAKE_BINARY_DIR}/appearance-tests.xml,xml")
    # 2026-11-02：45s 与实际耗时长期不符（基线 57.3s、本轮 49.4~64.4s），整轮里必然撞限被杀，
    # 而被杀的是用例整体、不是某条断言。放宽到 140s 留出余量；它仍是上限，不是性能断言。
    # 2026-12-10：并行整轮下实测 88–95s，100s 会在负载抖动时误杀；只调上限，不改断言。
    set_tests_properties(appearance_tests PROPERTIES TIMEOUT 140 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    if(NOT WIN32)
        add_test(NAME ui_refinement_tests COMMAND banapig_appearance_tests
            semanticContrastAndArtwork themeChangesPreserveDraftAndPopupFirstFrame
            allPagesAndDialogsAcrossAppearances groupedSettingsAndPopulatedPagesRemainUsable
            toolWindowsKeepActionsAndDraftsAccessible quietDefaultsKeepErrorsDraftsAndHelp
            taskEntryPointsAndSettingsStayCoherent ruleListAndHomeSelectionRequireExplicitApply
            -o "${CMAKE_BINARY_DIR}/ui-refinement-tests.xml,xml")
        set_tests_properties(ui_refinement_tests PROPERTIES TIMEOUT 45 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    endif()
    if(WIN32)
        target_sources(banapig_flat_workspace_tests PRIVATE tests/WindowResizeTests.cpp src/platform/windows/WindowFrameTestSupport.cpp)
        target_compile_definitions(banapig_flat_workspace_tests PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)
        add_test(NAME window_resize_tests COMMAND banapig_flat_workspace_tests -o "${CMAKE_BINARY_DIR}/window-resize-tests.xml,xml")
        set_tests_properties(window_resize_tests PROPERTIES TIMEOUT 30 ENVIRONMENT "QT_QPA_PLATFORM=windows:fontengine=freetype;BANAPIG_UI_SUITE=resize" LABELS "ui")
        add_executable(banapig_system_tests tests/WindowsReleaseTests.cpp src/platform/windows/WindowsReleaseSupport.cpp)
        target_link_libraries(banapig_system_tests PRIVATE banapig_engine Qt6::Test)
        target_compile_definitions(banapig_system_tests PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)
        add_test(NAME system_test_guard COMMAND banapig_system_tests)
        set_tests_properties(system_test_guard PROPERTIES TIMEOUT 10 SKIP_RETURN_CODE 77)
    endif()
    find_package(Python3 COMPONENTS Interpreter QUIET)
    if(Python3_Interpreter_FOUND)
        add_test(NAME translation_catalog COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/check_translations.py")
        add_test(NAME translation_catalog_self_test COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/check_translations.py" --self-test)
        # 源码键集合与已提交目录的同步：纯 Python（本机 Qt 的 lupdate.exe 缺 Qt6Qml.dll，无法在门禁里跑）。
        add_test(NAME translation_catalog_sync COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/check_translation_catalog_sync.py")
        set_tests_properties(translation_catalog_sync PROPERTIES TIMEOUT 30 LABELS "unit")
        add_test(NAME translation_catalog_sync_self_test COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/check_translation_catalog_sync.py" --self-test)
        # 源码侧界面文案规则；允许清单 scripts/i18n-source-rules.json 是只减不增的棘轮。
        add_test(NAME i18n_source_rules COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/check_i18n_source_rules.py")
        add_test(NAME i18n_source_rules_self_test COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/check_i18n_source_rules.py" --self-test)
        add_test(NAME product_identity COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/check_product_identity.py")
        set_tests_properties(product_identity PROPERTIES LABELS "unit" TIMEOUT 30)
        add_test(NAME architecture_boundaries COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/test_architecture_boundaries.py")
        add_test(NAME architecture_boundaries_self_test COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/test_architecture_boundaries.py" --self-test)
        add_test(NAME architecture_metrics COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/measure-architecture.py" --check)
        add_test(NAME architecture_metrics_self_test COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/measure-architecture.py" --self-test)
        add_test(NAME ui_tokens COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/check_ui_tokens.py")
        add_test(NAME ui_tokens_self_test COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/check_ui_tokens.py" --self-test)
add_test(NAME qss_selector_contract COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/check_ui_qss_selectors.py")
add_test(NAME qss_selector_contract_self_test COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/check_ui_qss_selectors.py" --self-test)
add_test(NAME ui_component_spec COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/check_ui_component_spec.py")
add_test(NAME ui_component_spec_self_test COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/check_ui_component_spec.py" --self-test)
        add_test(NAME contract_headers COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/check_contract_headers.py")
        add_test(NAME contract_headers_self_test COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/check_contract_headers.py" --self-test)
        add_test(NAME feature_outline COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/check_feature_outline.py")
        add_test(NAME feature_outline_self_test COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/check_feature_outline.py" --self-test)
        add_test(NAME documentation_links COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/check_docs.py")
    add_test(NAME documentation_links_self_test COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/check_docs.py" --self-test)
        add_test(NAME document_privacy COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/check_document_privacy.py")
    add_test(NAME document_privacy_self_test COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/check_document_privacy.py" --self-test)
            add_test(NAME ui_resource_budget COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/measure_ui_resources.py" --check)
    add_test(NAME ui_resource_budget_self_test COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/measure_ui_resources.py" --self-test)
    add_test(NAME doc_claims COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/check_doc_claims.py")
    add_test(NAME doc_claims_self_test COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/check_doc_claims.py" --self-test)
    add_test(NAME assertion_completeness COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/check_assertion_completeness.py")
    add_test(NAME assertion_completeness_self_test COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/check_assertion_completeness.py" --self-test)
    add_test(NAME visual_token_index COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/check_visual_tokens.py")
    add_test(NAME visual_token_index_self_test COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/check_visual_tokens.py" --self-test)
    add_test(NAME ui_colours COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/check_ui_colors.py")
    add_test(NAME ui_colours_self_test COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/check_ui_colors.py" --self-test)
    add_test(NAME ui_state_matrix COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/check_ui_states.py")
    add_test(NAME ui_state_matrix_self_test COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/check_ui_states.py" --self-test)
    add_test(NAME ui_a11y_names COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/check_a11y_names.py")
    add_test(NAME ui_a11y_names_self_test COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/check_a11y_names.py" --self-test)
    add_test(NAME ui_vocabulary COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/check_ui_vocabulary.py")
    add_test(NAME ui_vocabulary_self_test COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/check_ui_vocabulary.py" --self-test)
    add_test(NAME container_binding COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/check_container_binding.py")
    add_test(NAME container_binding_self_test COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/check_container_binding.py" --self-test)
    add_test(NAME ui_selector_contract COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/check_ui_selectors.py" --check)
    add_test(NAME ui_selector_contract_self_test COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/check_ui_selectors.py" --self-test)
    add_test(NAME ui_test_wiring COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/check_test_wiring.py")
    add_test(NAME ui_test_wiring_self_test COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/check_test_wiring.py" --self-test)
add_test(NAME documentation_tools COMMAND "${Python3_EXECUTABLE}" -m unittest discover -s "${CMAKE_SOURCE_DIR}/tests" -p test_documentation_tools.py)
        add_test(NAME distribution_evidence_tests COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/test_distribution_evidence.py")
        add_test(NAME release_tools COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/test_release_tools.py")
        set_tests_properties(release_tools PROPERTIES TIMEOUT 20)
        add_test(NAME release_verification_tests COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/test_release_verification.py")
        add_test(NAME release_ledger_tests COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/test_release_ledger.py")
        add_test(NAME visual_manifest_tests COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/test_visual_manifest.py")
        set_tests_properties(release_verification_tests release_ledger_tests visual_manifest_tests PROPERTIES LABELS "integration" TIMEOUT 120)
        add_test(NAME failure_collection_tools COMMAND "${Python3_EXECUTABLE}" -m unittest discover -s "${CMAKE_SOURCE_DIR}/tests" -p test_failure_collection.py)
        set_tests_properties(failure_collection_tools PROPERTIES LABELS "integration" TIMEOUT 20)
        set_tests_properties(architecture_boundaries architecture_boundaries_self_test
            architecture_metrics architecture_metrics_self_test
            ui_tokens ui_tokens_self_test qss_selector_contract qss_selector_contract_self_test ui_component_spec ui_component_spec_self_test
            contract_headers contract_headers_self_test
            feature_outline feature_outline_self_test
            documentation_links document_privacy PROPERTIES LABELS "unit" TIMEOUT 60)
        set_tests_properties(release_tools PROPERTIES LABELS "integration")
    endif()
    set_tests_properties(engine core_readiness_tests official_core_tests service_tests home_probe_tests
        home_metrics_tests website_tests dns_tests protocol_tests mrs_tests geo_tests
        PROPERTIES LABELS "integration")
    set_tests_properties(tun_tests workflow_depth_tests remote_backup_tests core_update_tests
        proxy_chain_tests proxy_edits_tests provider_edits_tests rules_tests backup_tests
        yaml_forms_tests node_links_tests outbound_tests proxy_bypass_tests hotkey_tests
        PROPERTIES LABELS "scenario")
    set_tests_properties(flat_workspace_tests prototype_ui_tests navigation_contract_tests
        ui_interactions ui_components status_bar_tests feedback_routing_tests
        page_lifecycle_tests tool_window_tests status_shape_tests profile_usage_tests
        settings_value_tests menu_section_tests home_control_tests appearance_tests
        appearance_prefs_tests connection_view_tests PROPERTIES LABELS "ui")
add_test(NAME dpi_components COMMAND banapig_ui_tests dpiIconCacheFollowsDpr dpiWatcherDrivesPixmapRefresh popupBorderStaysOneDevicePixel websiteStatusDotsFollowDevicePixelRatio)
set_tests_properties(dpi_components PROPERTIES TIMEOUT 60 LABELS "ui" ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_SCALE_FACTOR=1.5")
    if(NOT WIN32)
        set_tests_properties(ui_refinement_tests PROPERTIES LABELS "ui")
    endif()
    if(WIN32)
        set_tests_properties(system_test_guard PROPERTIES LABELS "system-gated")
    endif()
    set_tests_properties(gui_smoke PROPERTIES LABELS "ui")
    # Legacy mixed suites retain both labels until their cases move to focused targets.
    set_property(TEST engine ui_components appearance_tests APPEND PROPERTY LABELS "scenario")
    set_property(TEST website_tests APPEND PROPERTY LABELS "ui")
endif()
