#pragma once
#include <QLocale>
#include <QString>
#include <QTranslator>
#include <memory>

namespace banapig {
// Application-thread owner; protocol identifiers and user content never pass through this class.
class Translation final : public QObject {
    Q_OBJECT
public:
    static Translation& instance();
    static bool validPreference(const QString& preference);
    static QString resolve(const QString& preference,const QLocale& system=QLocale::system());
    bool setLanguage(const QString& preference);
    QString language() const { return language_; }
signals:
    void languageChanged();
private:
    Translation();
    std::unique_ptr<QTranslator> translator_;
    std::unique_ptr<QTranslator> framework_;
    QString language_;
};
}
