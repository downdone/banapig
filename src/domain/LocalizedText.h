#pragma once
#include <QByteArray>
#include <QString>
#include <QVector>
#include <concepts>

namespace banapig {
// Owned source and arguments survive asynchronous delivery and later language changes.
class LocalizedText final {
public:
    LocalizedText() = default;
    static LocalizedText literal(QString value);
    static LocalizedText source(const char* context,const char* value);
    LocalizedText arg(QString value) const;
    LocalizedText arg(LocalizedText value) const;
    template<std::integral T> LocalizedText arg(T value) const { return arg(QString::number(value)); }
    QString render() const;
    QString renderEnglish() const;
private:
    QString format(bool translated) const;
    QByteArray context_,source_;
    QString literal_;
    QVector<LocalizedText> arguments_;
};
inline LocalizedText localized(const char* context,const char* source) { return LocalizedText::source(context,source); }
}
