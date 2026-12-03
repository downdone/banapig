#pragma once
#include "ui/MainWindow.h"
#include <QDialog>
#include <QPushButton>
#include <QCoreApplication>

namespace banapig::test {
inline QDialog* openRuntimeSettings(MainWindow& window) {
    window.setPage(6);
    auto* entry=window.findChild<QPushButton*>("settingsRuntimeRow");
    if (!entry) return nullptr;
    entry->click();
    QCoreApplication::processEvents();
    return window.findChild<QDialog*>("runtimeSettingsDialog");
}
}
