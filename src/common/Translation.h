#pragma once
#include <QLocale>
#include <QString>
#include <QTranslator>

namespace banapig {
// Application-thread owner; protocol identifiers and user content never pass through this class.
class Translation final {
public:
    static Translation& instance();
    static bool validPreference(const QString& preference);
    static QString resolve(const QString& preference,const QLocale& system=QLocale::system());
    bool setLanguage(const QString& preference);
    QString language() const { return language_; }
private:
    Translation();
    QTranslator translator_;
    QString language_;
};
}
