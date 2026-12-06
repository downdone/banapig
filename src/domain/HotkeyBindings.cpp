// CONTRACT owner=domain layer=domain
// invariant: saved action identities and normalized key chords share one conflict validator
// forbidden: registering system shortcuts while parsing or accepting duplicate chords
// lifecycle: pure conversion precedes the Controller registration transaction
// tests: hotkey_tests
// spec: docs/architecture.md
#include "HotkeyBindings.h"
#include <QCoreApplication>
#include <QSet>
#include <QRegularExpression>
namespace banapig {
const QList<HotkeyAction>& hotkeyActions() {
    // Append only: Windows registration IDs retain these indices.
    static const QList<HotkeyAction> actions{{"show-window",QT_TRANSLATE_NOOP("Hotkeys","Show window")},{"show-proxy",QT_TRANSLATE_NOOP("Hotkeys","Open proxy page")},{"show-connections",QT_TRANSLATE_NOOP("Hotkeys","Open connections")},{"cycle-mode",QT_TRANSLATE_NOOP("Hotkeys","Cycle proxy mode"),true},{"toggle-system-proxy",QT_TRANSLATE_NOOP("Hotkeys","Toggle app system proxy"),true},{"toggle-tun",QT_TRANSLATE_NOOP("Hotkeys","Toggle TUN"),true},{"reload-active",QT_TRANSLATE_NOOP("Hotkeys","Reload active configuration"),true}}; return actions;
}
int hotkeyActionIndex(const QString& action) { const auto& values=hotkeyActions(); for (int i=0;i<values.size();++i) if (values[i].id==action) return i; return -1; }
QString hotkeyActionTitle(const QString& id){const int index=hotkeyActionIndex(id);if(index<0)return id;return QCoreApplication::translate("Hotkeys",hotkeyActions()[index].titleSource.toUtf8().constData());}

Result parseHotkeys(const QJsonObject& bindings,QList<HotkeyBinding>& parsed) {
    parsed.clear(); QJsonObject normalized; QSet<QString> used;
    if (bindings.size()>hotkeyActions().size()) return Result::fail(QCoreApplication::translate("Hotkeys","Too many global shortcut actions"));
    for (auto it=bindings.begin();it!=bindings.end();++it) {
        if (hotkeyActionIndex(it.key())<0||!it.value().isString()||it.value().toString().size()>40) return Result::fail(QCoreApplication::translate("Hotkeys","Invalid shortcut action or format"));
        const auto value=it.value().toString().trimmed().toUpper(); if (value.isEmpty()) continue;
        const auto parts=value.split('+'); if (parts.size()<2||parts.size()>4) return Result::fail(QCoreApplication::translate("Hotkeys","Use Ctrl/Alt/Shift with a letter, digit or function key"));
        HotkeyBinding binding; binding.action=it.key(); binding.key=parts.last();
        if (!QRegularExpression("^[A-Z0-9]$|^F([1-9]|1[0-9]|2[0-4])$").match(binding.key).hasMatch()||binding.key=="F12") return Result::fail(QCoreApplication::translate("Hotkeys","Use a letter, digit or F1–F24; F12 is reserved by the system"));
        QSet<QString> modifiers;
        for (int i=0;i<parts.size()-1;++i) { const auto mod=parts[i]; if (!QStringList{"CTRL","ALT","SHIFT"}.contains(mod)||modifiers.contains(mod)) return Result::fail(QCoreApplication::translate("Hotkeys","Use Ctrl/Alt/Shift modifiers without duplicates")); modifiers.insert(mod); }
        binding.control=modifiers.contains("CTRL"); binding.alt=modifiers.contains("ALT"); binding.shift=modifiers.contains("SHIFT"); if (!binding.control&&!binding.alt) return Result::fail(QCoreApplication::translate("Hotkeys","Global shortcuts require Ctrl or Alt"));
        QStringList canonical; if (binding.control) canonical.append("Ctrl"); if (binding.alt) canonical.append("Alt"); if (binding.shift) canonical.append("Shift"); canonical.append(binding.key); binding.sequence=canonical.join('+'); if (used.contains(binding.sequence)) return Result::fail(QCoreApplication::translate("Hotkeys","Actions cannot share the same shortcut")); used.insert(binding.sequence); normalized[binding.action]=binding.sequence; parsed.append(binding);
    }
    return {true,{},{{"bindings",normalized}}};
}
}
